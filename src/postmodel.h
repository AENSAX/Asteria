#pragma once
#include "librarytypes.h"
#include <QAbstractListModel>
#include <QCache>
#include <QSet>
#include <QQueue>

// Virtual rows over a bounded, demand-loaded cache. Row numbers are collection-global.
class PostModel : public QAbstractListModel
{
    Q_OBJECT
  public:
    enum Role {
        PostIdRole = Qt::UserRole + 1,
        FileNameRole,
        ThumbnailUrlRole,
        RatingRole,
        TrashedRole
    };
    explicit PostModel(QObject *parent = nullptr);
    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    bool canFetchMore(const QModelIndex &parent = {}) const override;
    void fetchMore(const QModelIndex &parent = {}) override;
    int totalCount() const;
    bool loading() const { return !m_countKnown; }
    int generation() const { return m_generation; }
    qint64 idAt(int row) const;
    int indexOfId(qint64 id) const;
    void reload();
    void ensureRow(int row);
    void updateRating(qint64 id, const QString &rating);
    void updateThumbnail(qint64 id, const QUrl &url);
  public slots:
    void applyPage(const PostPage &page, int offset, int generation);
    void failPage(int generation);
  signals:
    void pageRequested(int offset, int generation);
    void totalCountChanged();
    void cacheUpdated();
    void collectionReloaded(int generation);

  private:
    const PostRecord *record(int row) const;
    void request(int offset);
    void drain();
    QCache<int, QList<PostRecord>> m_pages{8};
    QHash<qint64, int> m_rowsById;
    QSet<int> m_inflight;
    QQueue<int> m_pending;
    int m_totalCount = 0;
    int m_generation = 0;
    bool m_countKnown = false;
};
