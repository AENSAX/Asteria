#include "postselection.h"
#include <algorithm>
PostSelection::PostSelection(QAbstractItemModel *model) : m_model(model)
{
    connect(model, &QAbstractItemModel::modelAboutToBeReset, this, &PostSelection::clear);
}
int PostSelection::count() const
{
    return int(m_rows.size());
}
bool PostSelection::contains(int row) const
{
    return m_rows.contains(row);
}
PostRanges PostSelection::ranges() const
{
    auto sorted = m_rows.values();
    std::sort(sorted.begin(), sorted.end());
    PostRanges result;
    for (const int row : sorted) {
        if (result.isEmpty() || row != result.last().second + 1)
            result.append({row, row});
        else
            result.last().second = row;
    }
    return result;
}
void PostSelection::replace(const QSet<int> &rows)
{
    if (m_rows == rows)
        return;
    m_rows = rows;
    emit changed();
}
void PostSelection::setPage(int first, int count)
{
    if (first != m_first)
        clear();
    m_first = first;
    m_count = count;
    auto kept = m_rows;
    for (auto it = kept.begin(); it != kept.end();) {
        if (*it < first || *it >= first + count)
            it = kept.erase(it);
        else
            ++it;
    }
    if (m_anchor < first || m_anchor >= first + count)
        m_anchor = -1;
    replace(kept);
}
void PostSelection::single(int row)
{
    m_anchor = row;
    replace(row >= 0 && row < m_model->rowCount() ? QSet<int>{row} : QSet<int>());
}
void PostSelection::choose(int row, int modifiers)
{
    if (row < m_first || row >= m_first + m_count)
        return;
    const bool add = modifiers & Qt::ControlModifier;
    if ((modifiers & Qt::ShiftModifier) && m_anchor >= m_first && m_anchor < m_first + m_count) {
        QSet<int> rows = add ? m_rows : QSet<int>();
        for (int i = std::min(row, m_anchor); i <= std::max(row, m_anchor); ++i)
            rows.insert(i);
        replace(rows);
        emit focusRequested(row);
        return;
    }
    if (add) {
        m_anchor = row;
        auto rows = m_rows;
        if (rows.contains(row))
            rows.remove(row);
        else
            rows.insert(row);
        replace(rows);
        if (contains(row))
            emit focusRequested(row);
        else
            focusLast();
    } else {
        single(row);
        emit focusRequested(row);
    }
}
void PostSelection::context(int row)
{
    if (row < 0)
        return;
    if (!contains(row))
        choose(row, 0);
    else
        emit focusRequested(row);
}
void PostSelection::all()
{
    if (m_count <= 0)
        return;
    m_anchor = m_first;
    QSet<int> rows;
    for (int i = m_first; i < m_first + m_count; ++i)
        rows.insert(i);
    replace(rows);
    emit focusRequested(m_first);
}
void PostSelection::clear()
{
    m_anchor = -1;
    m_boxBase.clear();
    replace({});
}
void PostSelection::beginBox(bool additive)
{
    m_boxBase = additive ? m_rows : QSet<int>();
}
void PostSelection::box(const QList<int> &rows)
{
    auto selected = m_boxBase;
    for (const int row : rows)
        if (row >= m_first && row < m_first + m_count)
            selected.insert(row);
    replace(selected);
    focusLast();
}
void PostSelection::focusLast()
{
    const int last = m_rows.isEmpty() ? -1 : *std::max_element(m_rows.cbegin(), m_rows.cend());
    emit focusRequested(last);
}
