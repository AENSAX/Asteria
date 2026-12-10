#include "libraryworker.h"
#include "librarystore.h"

void LibraryWorker::movePost(qint64 id, qint64 target, bool after, const CollectionQuery &filter, int queryGeneration, int operation)
{
    const auto current = [this, queryGeneration] { return m_queryGeneration.load() == queryGeneration; };
    try {
        if (!m_store) throw std::runtime_error("收藏库尚未就绪");
        m_store->movePost(id, target, after, filter, current);
        m_knownTotal = -1;
        emit postMoved({}, operation);
    } catch (const std::exception &e) { emit postMoved(QString::fromUtf8(e.what()), operation); }
}
