#include "artistmodel.h"

ArtistModel::ArtistModel(QObject *parent):QAbstractListModel(parent) {}
int ArtistModel::rowCount(const QModelIndex &parent) const { return parent.isValid()?0:m_total; }
QHash<int,QByteArray> ArtistModel::roleNames() const { return {{ArtistIdRole,"artistId"},{NameRole,"artistName"},{FileCountRole,"fileCount"}}; }
ArtistRecord ArtistModel::at(int row) const
{
    if (row<0 || row>=m_total) return {};
    if (const auto page=m_pages.object(row/50*50);page && row%50<page->size()) return page->at(row%50);
    ensureRow(row);
    return {};
}
QVariant ArtistModel::data(const QModelIndex &index,int role) const
{
    if (!index.isValid() || index.row()<0 || index.row()>=m_total) return {};
    const auto record=at(index.row());
    if (!record.id) return {};
    switch (role) {
    case ArtistIdRole:return record.id;
    case NameRole:return record.name;
    case FileCountRole:return record.fileCount;
    default:return {};
    }
}
void ArtistModel::request(int offset) const
{
    if (m_pages.contains(offset) || m_inFlight==offset) return;
    if (m_inFlight>=0) {
        if (!m_pending.contains(offset)) {
            if (m_pending.size()>=6) m_pending.dequeue();
            m_pending.enqueue(offset);
        }
        return;
    }
    m_inFlight=offset;
    emit const_cast<ArtistModel*>(this)->pageRequested(offset,m_generation);
}
void ArtistModel::ensureRow(int row) const { if (row>=0 && row<m_total) request(row/50*50); }
void ArtistModel::reload()
{
    beginResetModel();
    ++m_generation;m_total=0;m_pages.clear();m_inFlight=-1;m_pending.clear();
    endResetModel();request(0);
}
void ArtistModel::apply(const ArtistPage &page,int offset,int generation)
{
    if (generation!=m_generation) return;
    const bool reset=m_total!=page.total;
    if (reset) beginResetModel();
    m_total=page.total;
    m_pages.insert(offset,new QList<ArtistRecord>(page.records));
    m_inFlight=-1;
    if (reset) endResetModel();
    else if (!page.records.isEmpty()) emit dataChanged(index(offset),index(offset+page.records.size()-1));
    while (!m_pending.isEmpty() && m_inFlight<0) {
        const auto pending=m_pending.dequeue();
        if (pending<m_total) request(pending);
    }
}
void ArtistModel::fail(int generation) { if (generation==m_generation) {m_inFlight=-1;m_pending.clear();} }
