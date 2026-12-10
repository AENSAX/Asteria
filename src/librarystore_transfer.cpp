#include "librarystore.h"
#include "sqlhelpers.h"
#include "dragfiles.h"
#include <QDir>
#include <QImageReader>
#include <QThread>

using namespace LibrarySql;
QImage LibraryStore::clipboardImage(qint64 id, const std::function<bool()> &cancelled)
{
    auto row = query(m_database, "SELECT f.relative_path,f.mime_type FROM posts p JOIN files f ON f.id=p.file_id WHERE p.id=?", {id});
    if (!row.next() || !row.value(1).toString().startsWith("image/")) fail(QStringLiteral("请选择一张图片"));
    const auto path = originalPath(row.value(0).toString()); row.finish();
    if (cancelled() || QThread::currentThread()->isInterruptionRequested()) return {};
    QImageReader reader(path); reader.setAutoTransform(true);
    auto image = reader.read();
    if (cancelled() || QThread::currentThread()->isInterruptionRequested()) return {};
    if (image.isNull()) fail(QStringLiteral("无法复制图片：%1").arg(reader.errorString()));
    return image;
}

void LibraryStore::cleanDragCache()
{
    DragFiles::clean(QDir(m_directory).filePath("transfers"));
}
PreparedDrag LibraryStore::prepareDrag(const QList<qint64> &ids, const std::function<bool()> &cancelled,
                                      const std::function<void(int,int)> &progress)
{
    return DragFiles::prepare(QDir(m_directory).filePath("transfers"),
        [&](const QString &directory) { return exportPosts(ids,directory,cancelled,progress); },cancelled);
}
void LibraryStore::discardDrag(const QString &directory)
{
    DragFiles::discard(directory,QDir(m_directory).filePath("transfers"));
}
