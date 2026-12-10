#pragma once
#include "artisttypes.h"
#include <QAbstractListModel>
#include <QCache>
#include <QQueue>

class ArtistModel : public QAbstractListModel {
    Q_OBJECT
public:
    enum Role { ArtistIdRole=Qt::UserRole+1,NameRole,FileCountRole };
    explicit ArtistModel(QObject *parent=nullptr);
    int rowCount(const QModelIndex &parent={}) const override;
    QVariant data(const QModelIndex &index,int role) const override;
    QHash<int,QByteArray> roleNames() const override;
    int generation() const { return m_generation; }
    ArtistRecord at(int row) const;
    void reload();
    void ensureRow(int row) const;
    void apply(const ArtistPage &page,int offset,int generation);
    void fail(int generation);
signals:
    void pageRequested(int offset,int generation);
private:
    void request(int offset) const;
    int m_total=0,m_generation=0;
    mutable QCache<int,QList<ArtistRecord>> m_pages{6};
    mutable int m_inFlight=-1;
    mutable QQueue<int> m_pending;
};
