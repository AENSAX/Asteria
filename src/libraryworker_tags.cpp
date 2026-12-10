#include "libraryworker.h"
#include "librarystore.h"
#include <QThread>
#include <stdexcept>

void LibraryWorker::fetchTagPage(const TagDirectoryQuery &filter, int generation)
{
    const auto current = [this, generation] { return generation == m_tagListGeneration.load(); };
    if (!current()) return;
    try {
        if (!m_store) throw std::runtime_error("收藏库尚未就绪");
        const auto page = m_store->tagPage(filter, current);
        if (current()) emit tagPageLoaded(page, generation);
    } catch (const std::exception &e) { if (current()) emit tagPageFailed(QString::fromUtf8(e.what()), generation); }
}
void LibraryWorker::fetchTagSnapshot(qint64 id, int generation, bool withBaseline)
{
    const auto current = [this, generation] { return generation == m_tagDetailGeneration.load(); };
    if (!current()) return;
    try {
        if (!m_store) throw std::runtime_error("收藏库尚未就绪");
        const auto snapshot = m_store->tagSnapshot(id, current, withBaseline);
        if (current()) emit tagSnapshotLoaded(snapshot, generation);
    } catch (const std::exception &e) { if (current()) emit tagSnapshotFailed(QString::fromUtf8(e.what()), generation); }
}
void LibraryWorker::renameTag(const TagSnapshot &snapshot, const QString &nameSpace, const QString &name, int generation)
{
    const auto current = [this, generation] { return generation == m_tagActionGeneration.load(); };
    if (!current()) return;
    try {
        if (!m_store) throw std::runtime_error("收藏库尚未就绪");
        const auto fullName = m_store->renameTag(snapshot, nameSpace, name, current);
        m_knownTotal = -1;
        emit tagMutated(snapshot.tag.id, fullName, false, generation);
    } catch (const std::exception &e) { if (current()) emit tagMutationFailed(QString::fromUtf8(e.what()), generation); }
}
void LibraryWorker::deleteTag(const TagSnapshot &snapshot, int generation)
{
    const auto current = [this, generation] { return generation == m_tagActionGeneration.load(); };
    if (!current()) return;
    try {
        if (!m_store) throw std::runtime_error("收藏库尚未就绪");
        m_store->deleteTag(snapshot, current);
        m_knownTotal = -1;
        emit tagMutated(snapshot.tag.id, snapshot.tag.fullName(), true, generation);
    } catch (const std::exception &e) { if (current()) emit tagMutationFailed(QString::fromUtf8(e.what()), generation); }
}
