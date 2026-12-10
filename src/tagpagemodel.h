#pragma once
#include "tagtypes.h"
#include <QAbstractListModel>

class TagPageModel : public QAbstractListModel {
    Q_OBJECT
public:
    enum Role { IdRole = Qt::UserRole + 1, NameRole, FileCountRole, TrashCountRole };
    explicit TagPageModel(QObject *parent = nullptr) : QAbstractListModel(parent) {}
    int rowCount(const QModelIndex &parent = {}) const override { return parent.isValid() ? 0 : m_records.size(); }
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    TagRecord at(int row) const { return row >= 0 && row < m_records.size() ? m_records[row] : TagRecord{}; }
    int indexOf(qint64 id) const;
    void apply(const QList<TagRecord> &records);
private:
    QList<TagRecord> m_records;
};
