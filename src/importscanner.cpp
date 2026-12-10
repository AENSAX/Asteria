#include "importscanner.h"
#include "importpreviewcache.h"
#include "imagedrop.h"
#include "dragfiles.h"
#include "filecopy.h"
#include <QDirIterator>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QNetworkAccessManager>
#include <QScopeGuard>
#include <algorithm>

ImportScanner::ImportScanner(QObject *parent) : QThread(parent)
{
    setObjectName("Asteria import preview");
}
ImportScanner::~ImportScanner() { requestInterruption(); cancel(); wait(); }

void ImportScanner::cancel()
{
    m_previewCancelled = true;
    QMutexLocker lock(&m_mutex);
    ++m_generation;
    m_wake.wakeOne();
}
void ImportScanner::push(Command command)
{
    QMutexLocker lock(&m_mutex);
    m_commands.enqueue(std::move(command));
    m_wake.wakeOne();
}
void ImportScanner::scan(const QList<ImportSource> &sources, int generation, bool reset)
{
    if (reset) {
        QMutexLocker lock(&m_mutex);
        m_generation = generation;
        m_previewCancelled = true;
        m_focusRow = -1;
        // Retain drag requests so their owners receive an explicit cancelled result.
        m_commands.removeIf([](const Command &queued) { return queued.kind != Command::Drag; });
    }
    Command command{Command::Scan, generation};
    command.reset = reset;
    command.sources = sources;
    push(command);
    if (!isRunning()) start();
}
bool ImportScanner::thumbnail(int row, int generation)
{
    QMutexLocker lock(&m_mutex);
    if (row<0 || generation != m_generation.load()) return false;
    if (m_activeGeneration == generation && m_activeRow == row) return true;
    if (std::any_of(m_commands.cbegin(), m_commands.cend(), [&](const Command &command) {
        return (command.kind == Command::Thumbnail || command.kind == Command::Focus)
            && command.generation == generation && command.row == row;
    })) return true;
    const auto queued = std::count_if(m_commands.cbegin(), m_commands.cend(), [&](const Command &command) {
        return command.kind == Command::Thumbnail && command.generation == generation;
    });
    if (queued + (m_activeThumbnail && m_activeGeneration == generation ? 1 : 0) >= ImportLimits::PendingPreviews)
        return false;
    m_commands.enqueue({Command::Thumbnail, generation, row});
    m_wake.wakeOne();
    return true;
}
void ImportScanner::focus(int row, int generation)
{
    QMutexLocker lock(&m_mutex);
    if (generation != m_generation.load()) return;
    m_focusRow = row;
    // Keep only the latest full preview. It has its own slot beyond the bounded grid queue.
    m_commands.removeIf([](const Command &command) { return command.kind == Command::Focus; });
    m_commands.prepend({Command::Focus, generation, row});
    m_wake.wakeOne();
}
void ImportScanner::seal(const QList<int> &rows, int generation)
{
    m_previewCancelled = true;
    Command command{Command::Seal, generation};
    command.rows = rows;
    QMutexLocker lock(&m_mutex);
    m_commands.prepend(command);
    m_wake.wakeOne();
}
void ImportScanner::thaw(int generation) { push({Command::Thaw, generation}); }
void ImportScanner::prepareDrag(int row, int generation, const QString &directory, int transferGeneration,
                                const TransferCancellation &cancel)
{
    Command command{Command::Drag,generation,row};
    command.directory=directory;command.transferGeneration=transferGeneration;command.cancel=cancel;
    QMutexLocker lock(&m_mutex);
    m_commands.prepend(command);m_wake.wakeOne();
}

void ImportScanner::run()
{
    QList<ImportSource> sources;
    QSet<QPair<QUrl,QUrl>> seen;
    ImportPreviewCache cache;
    QNetworkAccessManager network;
    bool frozen = false;
    int activeGeneration = 0;
    const auto trim = [&](int row, int generation) {
        for (int evicted : cache.evict(row, m_focusRow.load())) emit previewEvicted(evicted, generation);
    };
    const auto readPreview = [&](const Command &command) {
        {
            QMutexLocker lock(&m_mutex);
            m_activeRow = command.row; m_activeGeneration = command.generation;
            m_activeThumbnail = command.kind == Command::Thumbnail;
        }
        const auto release = qScopeGuard([&] {
            QMutexLocker lock(&m_mutex);
            m_activeRow = -1; m_activeThumbnail = false;
        });
        const auto cancelled = [&] {
            const int focused = m_focusRow.load();
            return isInterruptionRequested() || command.generation != m_generation.load()
                || m_previewCancelled.load()
                || (command.kind == Command::Focus ? focused != command.row : focused >= 0 && focused != command.row);
        };
        if (command.row < 0 || command.row >= sources.size() || cancelled()
            || (frozen && ImageDrop::isWebUrl(sources[command.row].url) && !cache.contains(command.row))) {
            return;
        }
        try {
            const auto preview = cache.load(command.row, sources[command.row], network, cancelled);
            if (!cancelled()) emit previewReady(command.row, preview, {}, command.generation);
        } catch (const std::exception &error) {
            if (!cancelled()) emit previewReady(command.row, {}, QString::fromUtf8(error.what()), command.generation);
        }
        trim(command.row, command.generation);
    };
    while (!isInterruptionRequested()) {
        Command command;
        {
            QMutexLocker lock(&m_mutex);
            while (m_commands.isEmpty() && !isInterruptionRequested()) m_wake.wait(&m_mutex);
            if (isInterruptionRequested()) break;
            command = m_commands.dequeue();
            if (command.kind == Command::Thumbnail || command.kind == Command::Focus) {
                m_activeRow = command.row; m_activeGeneration = command.generation;
                m_activeThumbnail = command.kind == Command::Thumbnail;
            }
        }
        if (command.generation != m_generation.load()) {
            if (command.kind == Command::Drag) {
                PreparedDrag result;result.result.cancelled=true;
                emit dragPrepared(result,{},command.transferGeneration);
            }
            continue;
        }
        const auto cancelled = [&] { return isInterruptionRequested() || command.generation != m_generation.load(); };
        switch (command.kind) {
        case Command::Scan: {
            if (command.reset) {
                sources.clear(); sources.squeeze(); seen.clear(); cache.clear(); frozen = false;
                activeGeneration = command.generation;
                m_previewCancelled = false;
            }
            if (activeGeneration != command.generation || frozen) break;
            QString warning;
            const auto previousCount = sources.size();
            QList<ImportSource> chunk;
            QElapsedTimer updates;
            updates.start();
            const auto flush = [&] {
                if (!chunk.isEmpty()) { emit discovered(chunk, command.generation); chunk.clear(); updates.restart(); }
                // Interleave visible local previews; remote downloads never stall enumeration.
                Command previewCommand;
                bool found = false;
                {
                    QMutexLocker lock(&m_mutex);
                    const auto next = std::find_if(m_commands.begin(), m_commands.end(), [&](const Command &queued) {
                        return (queued.kind == Command::Thumbnail || queued.kind == Command::Focus)
                            && queued.generation == command.generation && queued.row >= 0 && queued.row < sources.size()
                            && sources[queued.row].url.isLocalFile();
                    });
                    if (next != m_commands.end()) {
                        previewCommand = *next; m_commands.erase(next); found = true;
                        m_activeRow = previewCommand.row; m_activeGeneration = previewCommand.generation;
                        m_activeThumbnail = previewCommand.kind == Command::Thumbnail;
                    }
                }
                if (found && !cancelled()) readPreview(previewCommand);
            };
            const auto add = [&](ImportSource source) {
                const auto identity = qMakePair(source.url, source.sourcePage);
                if (sources.size() >= ImportLimits::Candidates || seen.contains(identity)) return;
                source.preparedUrl = {};
                seen.insert(identity); sources.append(source); chunk.append(source);
                if (chunk.size() >= ImportLimits::ResultBatch || updates.elapsed() >= ImportLimits::UpdateIntervalMs) flush();
            };
            static const QStringList extensions{"png","jpg","jpeg","webp","gif","bmp","tif","tiff"};
            for (const auto &source : command.sources) {
                if (cancelled()) break;
                if (ImageDrop::isWebUrl(source.url)) { add(source); continue; }
                if (!source.url.isLocalFile()) continue;
                const QFileInfo info(source.url.toLocalFile());
                if (info.isSymLink() || info.isJunction()) { warning = tr("已跳过符号链接或目录联接"); continue; }
                if (!info.exists()) { warning = tr("部分文件不存在或无法访问"); continue; }
                if (info.isFile()) { add(source); continue; }
                QStringList directories{info.absoluteFilePath()};
                while (!directories.isEmpty() && !cancelled() && sources.size() < ImportLimits::Candidates) {
                    QDirIterator entries(directories.takeLast(), QDir::Files|QDir::Dirs|QDir::NoDotAndDotDot|QDir::NoSymLinks);
                    while (entries.hasNext() && !cancelled() && sources.size() < ImportLimits::Candidates) {
                        entries.next();
                        const auto entry = entries.fileInfo();
                        if (entry.isSymLink() || entry.isJunction()) continue;
                        if (entry.isDir()) directories.append(entry.absoluteFilePath());
                        else if (extensions.contains(entry.suffix().toLower()))
                            add({QUrl::fromLocalFile(entry.absoluteFilePath()), source.sourcePage, {}});
                    }
                }
            }
            if (sources.size() >= ImportLimits::Candidates) warning = tr("单次最多添加 %1 个文件，请分批导入").arg(ImportLimits::Candidates);
            else if (!command.sources.isEmpty() && sources.size() == previousCount && warning.isEmpty()) warning = tr("未找到可添加的新文件");
            flush();
            if (!cancelled()) emit scanned(warning, command.generation);
            break;
        }
        case Command::Drag: {
            PreparedDrag result;QString error;
            const auto stopped=[&] { return cancelled() || !command.cancel || command.cancel->load(); };
            try {
                if (stopped()) result.result.cancelled=true;
                else {
                    if (command.row<0 || command.row>=sources.size()) throw std::runtime_error("导入候选已变化");
                    const auto preview=cache.load(command.row,sources[command.row],network,stopped);
                    const auto source=preview.value("mediaUrl").toUrl();
                    auto name=sources[command.row].url.fileName();
                    if (name.isEmpty()) name="image."+preview.value("mimeType").toString().section('/',-1);
                    // Cache and original download remain owned by this serial scanner until copying finishes.
                    result=DragFiles::prepare(command.directory,[&](const QString &directory) {
                        ExportResult copied;
                        copied.cancelled=copyOriginalFile(source.toLocalFile(),directory,name,stopped).isEmpty();
                        copied.copied=copied.cancelled?0:1;
                        return copied;
                    },stopped);
                }
            } catch (const std::exception &e) {
                if (stopped()) result.result.cancelled=true;
                else error=QString::fromUtf8(e.what());
            }
            emit dragPrepared(result,error,command.transferGeneration);
            trim(command.row,command.generation);
            break;
        }
        case Command::Seal: {
            frozen = true;
            m_previewCancelled = false;
            QList<ImportSource> selected;
            selected.reserve(command.rows.size());
            for (int row : command.rows) if (row >= 0 && row < sources.size()) {
                auto source = sources[row];
                source.preparedUrl = cache.pinDownload(row);
                selected.append(source);
            }
            emit sealed(selected, command.generation);
            break;
        }
        case Command::Thaw:
            frozen = false; cache.releasePins(); m_previewCancelled = false;
            if (const int row = m_focusRow.load(); row >= 0) readPreview({Command::Focus, command.generation, row});
            else trim(-1, command.generation);
            break;
        case Command::Focus:
            if (command.row >= 0) readPreview(command);
            else trim(-1, command.generation);
            break;
        case Command::Thumbnail:
            readPreview(command);
            break;
        }
    }
}
