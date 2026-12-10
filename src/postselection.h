#pragma once
#include "librarytypes.h"
#include <QAbstractItemModel>
#include <QSet>

// Current-page selection uses row ranges, independently of the active detail item.
class PostSelection : public QObject
{
    Q_OBJECT
  public:
    explicit PostSelection(QAbstractItemModel *model);
    int count() const;
    bool contains(int row) const;
    PostRanges ranges() const;
    void setPage(int first, int count);
    void single(int row);
    void choose(int row, int modifiers);
    void context(int row);
    void all();
    void clear();
    void beginBox(bool additive);
    void box(const QList<int> &rows);
  signals:
    void changed();
    void focusRequested(int row);

  private:
    void replace(const QSet<int> &rows);
    void focusLast();
    QAbstractItemModel *m_model;
    QSet<int> m_rows;
    QSet<int> m_boxBase;
    int m_first = 0, m_count = 0, m_anchor = -1;
};
