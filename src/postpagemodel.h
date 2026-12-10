#pragma once

#include "postmodel.h"
#include "gridpreferences.h"

#include <QAbstractProxyModel>

// A presentation window over the shared collection; the detail queue stays continuous.
class PostPageModel : public QAbstractProxyModel
{
    Q_OBJECT
  public:
    explicit PostPageModel(PostModel *source);
    int pageSize() const;
    int pageNumber() const;
    int pageCount() const;
    int firstSourceRow() const;
    void setPage(int page);
    void setPageSize(int size, int anchorRow = -1);
    void revealRow(int row);
    bool canFetchMore(const QModelIndex &parent = {}) const override;
    void fetchMore(const QModelIndex &parent = {}) override;

  signals:
    void pageChanged();

  public:
    QModelIndex mapToSource(const QModelIndex &proxy) const override;
    QModelIndex mapFromSource(const QModelIndex &source) const override;
    QModelIndex index(int row, int column, const QModelIndex &parent = {}) const override;
    QModelIndex parent(const QModelIndex &) const override { return {}; }
    int rowCount(const QModelIndex &parent = {}) const override;
    int columnCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : 1; }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override { return m_source->roleNames(); }

  private:
    void ensureLoaded();
    PostModel *m_source;
    int m_pageSize = GridPreferences::DefaultPageSize;
    int m_page = 1;
};
