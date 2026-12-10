#include "postpagemodel.h"

#include <algorithm>

PostPageModel::PostPageModel(PostModel *source) : m_source(source)
{
    setSourceModel(source);
    connect(source, &QAbstractItemModel::modelAboutToBeReset, this, [this] { beginResetModel(); });
    connect(source, &QAbstractItemModel::modelReset, this, [this] {
        m_page = std::clamp(m_page, 1, std::max(1, pageCount()));
        endResetModel();
        emit pageChanged();
    });
    connect(source, &QAbstractItemModel::dataChanged, this,
            [this](const QModelIndex &first, const QModelIndex &last, const QList<int> &roles) {
                const int a = std::max(first.row(), firstSourceRow()) - firstSourceRow();
                const int b = std::min(last.row(), firstSourceRow() + rowCount() - 1) - firstSourceRow();
                if (a <= b)
                    emit dataChanged(index(a, 0), index(b, 0), roles);
            });
}

int PostPageModel::pageSize() const
{
    return m_pageSize;
}
int PostPageModel::pageNumber() const
{
    return m_page;
}
int PostPageModel::pageCount() const
{
    const int count = m_source->totalCount();
    return count / m_pageSize + (count % m_pageSize != 0);
}
int PostPageModel::firstSourceRow() const
{
    return (m_page - 1) * m_pageSize;
}

int PostPageModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : std::max(0, std::min(m_pageSize, m_source->totalCount() - firstSourceRow()));
}
QModelIndex PostPageModel::index(int row, int column, const QModelIndex &parent) const
{
    return !parent.isValid() && column == 0 && row >= 0 && row < rowCount() ? createIndex(row, column) : QModelIndex();
}
QModelIndex PostPageModel::mapToSource(const QModelIndex &proxy) const
{
    return proxy.isValid() ? m_source->index(proxy.row() + firstSourceRow()) : QModelIndex();
}
QModelIndex PostPageModel::mapFromSource(const QModelIndex &source) const
{
    return source.isValid() ? index(source.row() - firstSourceRow(), source.column()) : QModelIndex();
}
QVariant PostPageModel::data(const QModelIndex &i, int role) const
{
    return m_source->data(mapToSource(i), role);
}
bool PostPageModel::canFetchMore(const QModelIndex &) const
{
    return false;
}
void PostPageModel::fetchMore(const QModelIndex &) {}
void PostPageModel::ensureLoaded()
{
    m_source->ensureRow(firstSourceRow());
}

void PostPageModel::setPage(int page)
{
    page = std::clamp(page, 1, std::max(1, pageCount()));
    if (page == m_page) {
        ensureLoaded();
        return;
    }
    beginResetModel();
    m_page = page;
    endResetModel();
    ensureLoaded();
    emit pageChanged();
}

void PostPageModel::setPageSize(int size, int anchorRow)
{
    if (size < GridPreferences::MinimumPageSize || size > GridPreferences::MaximumPageSize || size == m_pageSize)
        return;
    const int anchor = anchorRow >= 0 ? anchorRow : firstSourceRow();
    beginResetModel();
    m_pageSize = size;
    m_page = std::clamp(anchor / size + 1, 1, std::max(1, pageCount()));
    endResetModel();
    ensureLoaded();
    emit pageChanged();
}

void PostPageModel::revealRow(int row)
{
    if (row >= 0)
        setPage(row / m_pageSize + 1);
}
