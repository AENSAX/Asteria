#include "libraryworker.h"
#include "librarystore.h"
#include <QThread>
#include <stdexcept>

void LibraryWorker::copyImage(qint64 id, int generation)
{
    if (generation != m_transferGeneration.load()) return;
    const auto cancelled = [this, generation] { return m_transferCancelled.load() || generation != m_transferGeneration.load(); };
    try {
        if (!m_store) throw std::runtime_error("收藏库尚未就绪");
        const auto image = m_store->clipboardImage(id, cancelled);
        emit imageCopied(image, {}, generation);
    } catch (const std::exception &e) { emit imageCopied({}, QString::fromUtf8(e.what()), generation); }
}
void LibraryWorker::prepareDrag(const QList<qint64> &ids, int generation)
{
    if (generation != m_transferGeneration.load()) return;
    const auto cancelled = [this, generation] { return m_transferCancelled.load() || generation != m_transferGeneration.load(); };
    try {
        if (!m_store) throw std::runtime_error("收藏库尚未就绪");
        const auto payload = m_store->prepareDrag(ids, cancelled,
            [this](int done, int total) { emit transferProgress(done, total); });
        emit dragPrepared(payload, {}, generation);
    } catch (const std::exception &e) { emit dragPrepared({}, QString::fromUtf8(e.what()), generation); }
}
void LibraryWorker::discardDrag(const QString &directory)
{
    if (m_store) m_store->discardDrag(directory);
}
