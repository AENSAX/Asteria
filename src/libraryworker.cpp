#include "libraryworker.h"
#include "librarystore.h"

#include <QFileInfo>
#include <QSet>
#include <QElapsedTimer>
#include <QThread>

#include <exception>
#include <stdexcept>
#include <utility>

LibraryWorker::LibraryWorker(QString directory) : m_directory(std::move(directory))
{
    qRegisterMetaType<McpWork>();
    qRegisterMetaType<ImportBatchResult>();
    qRegisterMetaType<QList<ImportSource>>();
    qRegisterMetaType<QList<ImportItemResult>>();
    qRegisterMetaType<ExportResult>();
    qRegisterMetaType<CollectionQuery>();
    qRegisterMetaType<CollectionFilters>();
    qRegisterMetaType<PostRanges>();
    qRegisterMetaType<PostSelectionSnapshot>();
    qRegisterMetaType<WindowPreferences>();
    qRegisterMetaType<PreparedDrag>();
    qRegisterMetaType<QImage>();
    qRegisterMetaType<TagPage>();
    qRegisterMetaType<TagSnapshot>();
    qRegisterMetaType<TagDirectoryQuery>();
    qRegisterMetaType<ArtistPage>();
    qRegisterMetaType<ArtistProfile>();
    qRegisterMetaType<ArtistDraft>();
    qRegisterMetaType<PostPage>();
    qRegisterMetaType<PostDetails>();
    qRegisterMetaType<PostEditBatch>();
    qRegisterMetaType<PostMetadataPatch>();
}

LibraryWorker::~LibraryWorker() = default;

void LibraryWorker::setPostGeneration(int generation)
{
    m_postGeneration.store(generation, std::memory_order_relaxed);
}

void LibraryWorker::initialize()
{
    try {
        m_store = std::make_unique<LibraryStore>(m_directory);
        m_store->open();
        emit storagePathsChanged(m_store->mediaDirectory(), m_store->thumbnailDirectory());
        QString warning;
        const auto filters = m_store->collectionFilters(&warning);
        try { m_store->cleanDragCache(); }
        catch (const std::exception &e) { if (!warning.isEmpty()) warning += '\n'; warning += QString::fromUtf8(e.what()); }
        emit ready(filters, warning);
    } catch (const std::exception &error) {
        m_store.reset();
        emit initializationFailed(QString::fromUtf8(error.what()));
    }
}

void LibraryWorker::saveFilters(const CollectionFilters &filters, int generation)
{
    // Bounded preference writes also drain during graceful shutdown after task interruption.
    const auto current = [this, generation] { return generation == m_filtersGeneration.load(); };
    if (!current()) return;
    try {
        if (!m_store) throw std::runtime_error("收藏库尚未就绪");
        m_store->saveCollectionFilters(filters, current);
        // Even an older completed commit is the durable rollback point for a newer failed request.
        emit filtersSaved(filters, generation);
    } catch (const std::exception &error) {
        if (current()) {
            if (QThread::currentThread()->isInterruptionRequested())
                qWarning("Failed to save filters during shutdown: %s", error.what());
            emit filtersSaveFailed(QString::fromUtf8(error.what()), generation);
        }
    }
}

void LibraryWorker::fetchPage(int offset, int generation)
{
    if (!m_store || QThread::currentThread()->isInterruptionRequested() ||
        generation != m_queryGeneration.load())
        return;
    try {
        const auto page = m_store->page(offset, 200, m_query, m_knownTotal);
        m_knownTotal = page.totalCount;
        emit pageLoaded(page, offset, generation);
    } catch (const std::exception &error) {
        emit pageFailed(QString::fromUtf8(error.what()), generation);
    }
}

void LibraryWorker::fetchPost(qint64 postId, int generation)
{
    const auto current = [this, generation] {
        const int latest = m_postGeneration.load(std::memory_order_relaxed);
        return generation == latest;
    };
    if (!current())
        return;
    if (!m_store || QThread::currentThread()->isInterruptionRequested())
        return;
    try {
        const auto post = m_store->post(postId);
        if (current())
            emit postLoaded(post, generation);
    } catch (const std::exception &error) {
        if (current())
            emit postFailed(QString::fromUtf8(error.what()), generation);
    }
}

void LibraryWorker::savePost(qint64 postId, const QStringList &tags, const QStringList &sources, const QString &rating)
{
    try {
        if (!m_store)
            throw std::runtime_error("收藏库尚未就绪");
        const auto saved = m_store->savePost(postId, tags, sources, rating);
        m_knownTotal = -1;
        emit postSaved(saved);
    } catch (const std::exception &error) {
        emit postSaveFailed(postId, QString::fromUtf8(error.what()));
    }
}

void LibraryWorker::setQueryGeneration(int generation)
{
    m_queryGeneration.store(generation);
}
void LibraryWorker::setCollection(const CollectionQuery &query, int generation)
{
    Q_UNUSED(generation);
    m_query = query;
    m_knownTotal = -1;
}
void LibraryWorker::locatePost(qint64 id, int generation)
{
    if (!m_store || generation != m_queryGeneration.load())
        return;
    try {
        emit positionLoaded(id, m_store->positionOf(id, m_query), generation);
    } catch (const std::exception &) {
        emit positionLoaded(id, -1, generation);
    }
}
void LibraryWorker::suggestTags(const QString &prefix, int generation)
{
    if (generation != m_suggestionGeneration.load())
        return;
    try {
        emit suggestionsLoaded(m_store ? m_store->suggestTags(prefix) : QStringList(), generation);
    } catch (const std::exception &) {
        emit suggestionsLoaded({}, generation);
    }
}
void LibraryWorker::ensureThumbnail(qint64 id)
{
    QUrl url;
    try {
        if (m_store)
            url = m_store->ensureThumbnail(id);
    } catch (const std::exception &) {
    }
    emit thumbnailReady(id, url);
}
void LibraryWorker::restorePost(qint64 id)
{
    try {
        m_store->setTrashed(id, false);
        emit mutationFinished({}, {});
    } catch (const std::exception &e) {
        emit mutationFinished({}, QString::fromUtf8(e.what()));
    }
}
void LibraryWorker::migrateStorage(bool originals, const QString &destination)
{
    try {
        QElapsedTimer updates;
        updates.start();
        const auto warning =
            m_store->migrateStorage(originals, destination, [this, &updates](qint64 done, qint64 total) {
                if (done == 0 || done == total || updates.elapsed() >= 50) {
                    emit storageProgress(done, total);
                    updates.restart();
                }
            });
        emit storagePathsChanged(m_store->mediaDirectory(), m_store->thumbnailDirectory());
        emit storageFinished(warning, {});
    } catch (const std::exception &e) {
        emit storageFinished({}, QString::fromUtf8(e.what()));
    }
}

void LibraryWorker::prepareDeletion(const PostRanges &ranges, int generation)
{
    try {
        if (!m_store || generation != m_queryGeneration.load())
            throw std::runtime_error("选区已失效");
        emit deletionPrepared(m_store->resolveSelection(ranges, m_query));
    } catch (const std::exception &e) {
        emit deletionFinished(0, 0, QString::fromUtf8(e.what()));
    }
}
void LibraryWorker::deleteBatch(const PostSelectionSnapshot &plan)
{
    int deleted = 0, failed = 0, done = 0;
    QStringList messages;
    QList<qint64> removed;
    const auto finish = [&] {
        if (!removed.isEmpty()) emit postsRemoved(removed);
        m_knownTotal = -1;
        emit deletionFinished(deleted, failed, messages.join('\n'));
    };
    QElapsedTimer updates;
    updates.start();
    for (const bool permanent : {false, true})
        for (const auto id : permanent ? plan.trashed : plan.active) {
            if (QThread::currentThread()->isInterruptionRequested()) {
                messages << QStringLiteral("删除已停止");
                finish();
                return;
            }
            try {
                if (permanent) {
                    const auto warning = m_store->permanentlyDelete(id);
                    removed.append(id);
                    if (!warning.isEmpty() && messages.size() < 20)
                        messages << warning;
                } else
                    m_store->setTrashed(id, true);
                ++deleted;
            } catch (const std::exception &e) {
                ++failed;
                if (messages.size() < 20)
                    messages << QStringLiteral("%1：%2").arg(id).arg(QString::fromUtf8(e.what()));
            }
            if (++done == plan.count() || updates.elapsed() >= 50) {
                emit deletionProgress(done, plan.count());
                updates.restart();
            }
        }
    finish();
}

void LibraryWorker::prepareEditBatch(const PostRanges &ranges, int queryGeneration, int editGeneration)
{
    try {
        if (!m_store || queryGeneration != m_queryGeneration.load()) throw std::runtime_error("选区已失效");
        emit editBatchPrepared(m_store->editBatch(ranges,m_query),editGeneration);
    } catch (const std::exception &e) {
        emit editBatchFailed(QString::fromUtf8(e.what()),editGeneration);
    }
}
void LibraryWorker::saveEditBatch(const QList<qint64> &ids, const PostMetadataPatch &patch, int editGeneration)
{
    try {
        if (!m_store) throw std::runtime_error("收藏库尚未就绪");
        m_store->saveBatch(ids,patch);
        m_knownTotal = -1;
        emit editBatchSaved(editGeneration);
    } catch (const std::exception &e) {
        emit editBatchFailed(QString::fromUtf8(e.what()),editGeneration);
    }
}

void LibraryWorker::fetchArtists(const QString &text,int offset,qint64 preferredId,int generation)
{
    const auto current=[this,generation] { return generation==m_artistListGeneration.load(); };
    if (!current() || !m_store || QThread::currentThread()->isInterruptionRequested()) return;
    try {
        const auto page=m_store->artistPage(text,offset,preferredId,current);
        if (current()) emit artistsLoaded(page,offset,generation);
    } catch(const std::exception &e) { if(current()) emit artistsFailed(QString::fromUtf8(e.what()),generation); }
}
void LibraryWorker::fetchArtist(qint64 id,int generation)
{
    if (generation!=m_artistDetailGeneration.load() || !m_store || QThread::currentThread()->isInterruptionRequested()) return;
    try {
        const auto profile=m_store->artistProfile(id);
        if(generation==m_artistDetailGeneration.load()) emit artistLoaded(profile,generation);
    } catch(const std::exception &e) { if(generation==m_artistDetailGeneration.load()) emit artistFailed(id,QString::fromUtf8(e.what()),generation); }
}
void LibraryWorker::saveArtist(qint64 id,const QString &baseline,const ArtistDraft &draft,int generation)
{
    try {
        if(!m_store) throw std::runtime_error("收藏库尚未就绪");
        emit artistSaved(m_store->saveArtist(id,baseline,draft),generation);
    } catch(const std::exception &e) { emit artistSaveFailed(QString::fromUtf8(e.what()),generation); }
}

void LibraryWorker::deleteArtist(qint64 id, const QString &baseline, int generation)
{
    try {
        if (!m_store) throw std::runtime_error("收藏库尚未就绪");
        m_store->deleteArtist(id, baseline);
        emit artistDeleted(id, generation);
    } catch (const std::exception &error) { emit artistDeleteFailed(QString::fromUtf8(error.what()), generation); }
}
void LibraryWorker::exportFiles(const PostRanges &ranges, const CollectionQuery &query, const QString &destination)
{
    try {
        if (!m_store) throw std::runtime_error("收藏库尚未就绪");
        QElapsedTimer updates; updates.start();
        const auto result = m_store->exportFiles(ranges, query, destination, [this] { return m_exportCancelled.load(); },
            [this, &updates](int done, int total) {
                if (done == 0 || done == total || updates.elapsed() >= 50) { emit exportProgress(done, total); updates.restart(); }
            });
        emit exportFinished(result);
    } catch (const std::exception &error) {
        ExportResult result; result.failed = 1; result.errors.append(QString::fromUtf8(error.what()));
        emit exportFinished(result);
    }
}

void LibraryWorker::fetchSidebarTags(int limit, int generation)
{
    const auto current = [this, generation] {
        return generation == m_sidebarTagsGeneration.load() && !QThread::currentThread()->isInterruptionRequested();
    };
    if (!m_store || !current()) return;
    try {
        const auto tags = m_store->tagsInCreationOrder(limit);
        if (current()) emit sidebarTagsLoaded(tags, generation);
    } catch (const std::exception &error) {
        if (current()) emit sidebarTagsFailed(QString::fromUtf8(error.what()), generation);
    }
}

void LibraryWorker::fetchNamespaces(int generation)
{
    const auto current = [this, generation] {
        return generation == m_namespaceGeneration.load() && !QThread::currentThread()->isInterruptionRequested();
    };
    if (!m_store || !current()) return;
    try {
        const auto names = m_store->namespaces();
        if (current()) emit namespacesLoaded(names, generation);
    } catch (const std::exception &error) {
        if (current()) emit namespacesFailed(QString::fromUtf8(error.what()), generation);
    }
}

void LibraryWorker::restoreSelection(const PostRanges &ranges, int generation)
{
    try {
        if (!m_store || generation != m_queryGeneration.load()) throw std::runtime_error("选区已失效");
        const int restored = m_store->restoreSelection(ranges, m_query);
        m_knownTotal = -1;
        emit mutationFinished(restored > 0 ? QString() : QStringLiteral("选区中没有回收站文件"), {});
    } catch (const std::exception &error) {
        emit mutationFinished({}, QString::fromUtf8(error.what()));
    }
}
