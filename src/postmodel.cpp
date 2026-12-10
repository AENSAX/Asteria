#include "postmodel.h"
PostModel::PostModel(QObject *parent) : QAbstractListModel(parent) {}
int PostModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_totalCount;
}
int PostModel::totalCount() const
{
    return m_totalCount;
}
const PostRecord *PostModel::record(int row) const
{
    if (row < 0 || row >= m_totalCount)
        return nullptr;
    const auto *page = m_pages.object(row / 200 * 200);
    return page && row % 200 < page->size() ? &page->at(row % 200) : nullptr;
}
QVariant PostModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= m_totalCount)
        return {};
    const auto *r = record(index.row());
    if (!r)
        const_cast<PostModel *>(this)->ensureRow(index.row());
    switch (role) {
    case PostIdRole:
        return r ? r->id : qint64(0);
    case FileNameRole:
        return r ? r->fileName : QString();
    case ThumbnailUrlRole:
        return r ? r->thumbnailUrl : QUrl();
    case RatingRole:
        return r ? r->rating : ContentRating::Unrated;
    case TrashedRole:
        return r ? r->trashed : false;
    default:
        return {};
    }
}
QHash<int, QByteArray> PostModel::roleNames() const
{
    return {{PostIdRole, "postId"}, {FileNameRole, "fileName"}, {ThumbnailUrlRole, "thumbnailUrl"},
            {RatingRole, "rating"}, {TrashedRole, "trashed"}};
}
qint64 PostModel::idAt(int row) const
{
    const auto *r = record(row);
    return r ? r->id : 0;
}
int PostModel::indexOfId(qint64 id) const
{
    return m_rowsById.value(id, -1);
}

bool PostModel::canFetchMore(const QModelIndex &parent) const
{
    return !parent.isValid() && !m_countKnown && m_inflight.isEmpty();
}
void PostModel::fetchMore(const QModelIndex &parent)
{
    if (canFetchMore(parent))
        request(0);
}
void PostModel::request(int offset)
{
    if (m_pages.contains(offset) || m_inflight.contains(offset))
        return;
    if (m_inflight.size() >= 2) {
        if (!m_pending.contains(offset)) {
            if (m_pending.size() >= 8)
                m_pending.dequeue();
            m_pending.enqueue(offset);
        }
        return;
    }
    m_inflight.insert(offset);
    emit pageRequested(offset, m_generation);
}
void PostModel::ensureRow(int row)
{
    if (row >= 0 && row < m_totalCount)
        request(row / 200 * 200);
}
void PostModel::reload()
{
    beginResetModel();
    m_pages.clear();
    m_rowsById.clear();
    m_totalCount = 0;
    m_countKnown = false;
    m_inflight.clear();
    m_pending.clear();
    ++m_generation;
    // Install the worker query and reserve the first request before views can
    // call fetchMore from modelReset. Otherwise a new page can run on old criteria.
    emit collectionReloaded(m_generation);
    request(0);
    endResetModel();
    emit totalCountChanged();
}
void PostModel::drain()
{
    while (m_inflight.size() < 2 && !m_pending.isEmpty())
        request(m_pending.dequeue());
}
void PostModel::applyPage(const PostPage &page, int offset, int generation)
{
    if (generation != m_generation || !m_inflight.remove(offset))
        return;
    const bool reset = !m_countKnown || m_totalCount != page.totalCount;
    if (reset)
        beginResetModel();
    m_countKnown = true;
    m_totalCount = page.totalCount;
    m_pages.insert(offset, new QList<PostRecord>(page.records));
    for (auto it = m_rowsById.begin(); it != m_rowsById.end();) {
        if (!m_pages.contains(it.value() / 200 * 200))
            it = m_rowsById.erase(it);
        else
            ++it;
    }
    for (int i = 0; i < page.records.size(); ++i)
        m_rowsById.insert(page.records[i].id, offset + i);
    if (reset)
        endResetModel();
    else if (!page.records.isEmpty())
        emit dataChanged(index(offset), index(offset + page.records.size() - 1));
    if (reset) emit totalCountChanged();
    emit cacheUpdated();
    drain();
}
void PostModel::failPage(int generation)
{
    if (generation != m_generation)
        return;
    m_inflight.clear();
    m_pending.clear();
}
void PostModel::updateRating(qint64 id, const QString &rating)
{
    const int row = indexOfId(id);
    if (row < 0)
        return;
    auto *p = m_pages.object(row / 200 * 200);
    if (!p || p->at(row % 200).rating == rating) return;
    p->operator[](row % 200).rating = rating;
    emit dataChanged(index(row), index(row), {RatingRole});
}
void PostModel::updateThumbnail(qint64 id, const QUrl &url)
{
    if (url.isEmpty())
        return;
    const int row = indexOfId(id);
    if (row < 0)
        return;
    auto *p = m_pages.object(row / 200 * 200);
    if (!p || p->at(row % 200).thumbnailUrl == url) return;
    p->operator[](row % 200).thumbnailUrl = url;
    emit dataChanged(index(row), index(row), {ThumbnailUrlRole});
}
