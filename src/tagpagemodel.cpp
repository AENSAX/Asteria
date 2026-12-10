#include "tagpagemodel.h"
QVariant TagPageModel::data(const QModelIndex &index, int role) const
{
    const auto record = at(index.isValid() ? index.row() : -1);
    if (!record.id) return {};
    switch (role) {
    case IdRole: return record.id;
    case NameRole: return record.fullName();
    case FileCountRole: return record.fileCount;
    case TrashCountRole: return record.trashCount;
    default: return {};
    }
}
QHash<int, QByteArray> TagPageModel::roleNames() const
{
    return {{IdRole, "tagId"}, {NameRole, "tagName"}, {FileCountRole, "fileCount"}, {TrashCountRole, "trashCount"}};
}
int TagPageModel::indexOf(qint64 id) const
{
    for (int i = 0; i < m_records.size(); ++i) if (m_records[i].id == id) return i;
    return -1;
}
void TagPageModel::apply(const QList<TagRecord> &records)
{
    beginResetModel(); m_records = records; endResetModel();
}
