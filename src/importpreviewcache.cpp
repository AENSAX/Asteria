#include "importpreviewcache.h"
#include "imagedownload.h"
#include "imagedrop.h"
#include <QDir>
#include <QFileInfo>
#include <QImageReader>
#include <QNetworkAccessManager>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <QTemporaryFile>
#include <algorithm>
#include <stdexcept>

ImportPreviewCache::ImportPreviewCache() = default;
ImportPreviewCache::~ImportPreviewCache() = default;
bool ImportPreviewCache::contains(int row) const { return m_entries.contains(row); }

QVariantMap ImportPreviewCache::load(int row, const ImportSource &source, QNetworkAccessManager &network,
                                    const std::function<bool()> &cancelled)
{
    if (m_entries.contains(row)) {
        m_lru.removeAll(row);
        m_lru.enqueue(row);
        return m_entries.value(row).preview;
    }
    if (!m_directory) m_directory = std::make_unique<QTemporaryDir>(QDir::tempPath()+"/Asteria-import-XXXXXX");
    if (!m_directory->isValid()) throw std::runtime_error("无法创建导入预览缓存");

    QString path = source.url.toLocalFile();
    std::unique_ptr<QTemporaryFile> download;
    if (ImageDrop::isWebUrl(source.url)) {
        download = std::make_unique<QTemporaryFile>(m_directory->filePath("web-XXXXXX"));
        if (!download->open()) throw std::runtime_error(download->errorString().toUtf8().constData());
        downloadImage(network, source.url, *download, cancelled);
        path = download->fileName();
    }
    if (cancelled()) throw std::runtime_error("预览已取消");
    QImageReader reader(path);
    reader.setAutoTransform(true);
    const auto size = reader.size();
    if (size.isEmpty()) throw std::runtime_error("无法读取图片");
    auto orientedSize = size;
    if (reader.transformation() & QImageIOHandler::TransformationRotate90) orientedSize.transpose();
    const bool animated = reader.supportsAnimation();
    const auto mime = QStringLiteral("image/")+QString::fromLatin1(reader.format());
    reader.setScaledSize(size.scaled(ImportLimits::ThumbnailEdge, ImportLimits::ThumbnailEdge, Qt::KeepAspectRatio));
    const auto image = reader.read();
    if (image.isNull()) throw std::runtime_error(reader.errorString().toUtf8().constData());
    if (cancelled()) throw std::runtime_error("预览已取消");

    const auto thumbnail = m_directory->filePath(QString::number(row)+".png");
    const auto discard = qScopeGuard([&] { if (!m_entries.contains(row)) QFile::remove(thumbnail); });
    if (!image.save(thumbnail, "PNG")) throw std::runtime_error("无法保存预览缓存");
    const QVariantMap preview{{"postId", row+1}, {"mediaUrl", QUrl::fromLocalFile(path)},
        {"thumbnailUrl", QUrl::fromLocalFile(thumbnail)}, {"imageWidth", orientedSize.width()},
        {"imageHeight", orientedSize.height()}, {"mimeType", mime}, {"animated", animated}};
    const qint64 bytes = QFileInfo(thumbnail).size()+(download ? QFileInfo(path).size() : 0);
    m_entries.insert(row, {preview, thumbnail, download ? path : QString{}, bytes});
    if (download) download->setAutoRemove(false);
    m_bytes += bytes;
    m_lru.enqueue(row);
    return preview;
}

QUrl ImportPreviewCache::pinDownload(int row)
{
    const auto entry = m_entries.constFind(row);
    if (entry == m_entries.cend() || entry->download.isEmpty()) return {};
    m_pinned.insert(row);
    return QUrl::fromLocalFile(entry->download);
}

void ImportPreviewCache::releasePins() { m_pinned.clear(); }

QList<int> ImportPreviewCache::evict(int currentRow, int focusedRow)
{
    QList<int> removed;
    while (m_lru.size() > ImportLimits::CachedPreviews ||
           (m_bytes > ImportLimits::CacheBytes && m_lru.size() > 1)) {
        const auto candidate = std::find_if(m_lru.begin(), m_lru.end(), [&](int row) {
            return row != currentRow && row != focusedRow && !m_pinned.contains(row);
        });
        if (candidate == m_lru.end()) break;
        const int row = *candidate;
        m_lru.erase(candidate);
        const auto entry = m_entries.take(row);
        m_bytes -= entry.bytes;
        QFile::remove(entry.thumbnail);
        if (!entry.download.isEmpty()) QFile::remove(entry.download);
        removed.append(row);
    }
    return removed;
}

void ImportPreviewCache::clear()
{
    m_entries.clear();
    m_lru.clear();
    m_pinned.clear();
    m_bytes = 0;
    m_directory.reset();
}
