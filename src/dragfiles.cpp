#include "dragfiles.h"
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QFile>
#include <QThread>
#include <QUuid>
#include <stdexcept>

namespace {
bool linked(const QFileInfo &info) { return info.isSymLink() || info.isJunction(); }
}
void DragFiles::discard(const QString &path, const QString &root)
{
    const QFileInfo info(path);
    if (linked(QFileInfo(root)) || info.absolutePath() != QDir(root).absolutePath() || linked(info) || !info.isDir()
        || !info.fileName().startsWith("drag-") || QUuid(info.fileName().mid(5)).isNull()) return;
    const QDir directory(path);
    const auto entries = directory.entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden);
    for (const auto &entry : entries) if (!entry.isFile() || linked(entry)) return;
    for (const auto &entry : entries) QFile::remove(entry.absoluteFilePath());
    QDir(root).rmdir(info.fileName());
}
void DragFiles::clean(const QString &root)
{
    if (!QDir::isAbsolutePath(root)) throw std::runtime_error("拖出缓存目录必须为绝对路径");
    if (linked(QFileInfo(root))) throw std::runtime_error("拖出缓存目录不能是符号链接");
    const auto cutoff = QDateTime::currentDateTimeUtc().addDays(-1);
    for (const auto &entry : QDir(root).entryInfoList({"drag-*"}, QDir::Dirs | QDir::NoDotAndDotDot)) {
        if (QThread::currentThread()->isInterruptionRequested()) return;
        if (entry.lastModified().toUTC() < cutoff) discard(entry.absoluteFilePath(), root);
    }
}
PreparedDrag DragFiles::prepare(const QString &root, const std::function<ExportResult(const QString &)> &copy,
                                const std::function<bool()> &cancelled)
{
    clean(root);
    if (linked(QFileInfo(root)) || !QDir().mkpath(root)) throw std::runtime_error("无法创建拖出缓存目录");
    PreparedDrag prepared;
    prepared.directory = QDir(root).filePath("drag-" + QUuid::createUuid().toString(QUuid::WithoutBraces));
    if (!QDir().mkdir(prepared.directory)) throw std::runtime_error("无法创建拖出缓存");
    try {
        prepared.result = copy(prepared.directory);
        if (prepared.result.cancelled || cancelled() || QThread::currentThread()->isInterruptionRequested()) {
            prepared.result.cancelled = true;
            discard(prepared.directory, root); prepared.directory.clear(); return prepared;
        }
        for (const auto &file : QDir(prepared.directory).entryInfoList(QDir::Files, QDir::Name))
            prepared.urls.append(QUrl::fromLocalFile(file.absoluteFilePath()));
        if (prepared.urls.isEmpty()) { discard(prepared.directory, root); prepared.directory.clear(); }
        // Native targets may still read these copies after QDrag::exec returns.
        return prepared;
    } catch (...) { discard(prepared.directory, root); throw; }
}
