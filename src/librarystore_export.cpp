#include "librarystore.h"
#include "sqlhelpers.h"
#include "filecopy.h"
#include <QDir>
#include <QThread>
#include <algorithm>

using namespace LibrarySql;

ExportResult LibraryStore::exportFiles(const PostRanges &ranges, const CollectionQuery &filter,
    const QString &destination, const std::function<bool()> &cancelled, const std::function<void(int,int)> &progress)
{
    const auto selection = resolveSelection(ranges, filter);
    return exportPosts(selection.active + selection.trashed, destination, cancelled, progress);
}

ExportResult LibraryStore::exportPosts(QList<qint64> ids, const QString &destination,
    const std::function<bool()> &cancelled, const std::function<void(int,int)> &progress)
{
    const QDir directory(destination);
    if (!directory.isAbsolute() || !directory.exists()) fail(QStringLiteral("导出目录不存在"));
    if (ids.isEmpty() || ids.size()>1000) fail(QStringLiteral("请选择1至1000个文件"));
    std::sort(ids.begin(),ids.end(),std::greater<qint64>());
    ids.erase(std::unique(ids.begin(),ids.end()),ids.end());
    const auto interrupted = [&] { return QThread::currentThread()->isInterruptionRequested() || cancelled(); };
    ExportResult result;
    int processed = 0;
    progress(0,int(ids.size()));
    for (const auto id : ids) {
        if (interrupted()) { result.cancelled=true; break; }
        QString name = QString::number(id);
        try {
            auto row=query(m_database,"SELECT p.original_name,f.relative_path FROM posts p JOIN files f ON f.id=p.file_id WHERE p.id=?",{id});
            if (!row.next()) fail(QStringLiteral("文件已不存在"));
            name=row.value(0).toString();
            const auto source=originalPath(row.value(1).toString());row.finish();
            if (copyOriginalFile(source,destination,name,interrupted).isEmpty()) { result.cancelled=true; break; }
            ++result.copied;
        } catch (const std::exception &error) {
            ++result.failed;
            if (result.errors.size()<50) result.errors.append(name+QStringLiteral("：")+QString::fromUtf8(error.what()));
        }
        progress(++processed,int(ids.size()));
    }
    return result;
}
