#pragma once

#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>
#include <stdexcept>

namespace LibrarySql
{
[[noreturn]] inline void fail(const QString &message) { throw std::runtime_error(message.toUtf8().constData()); }

inline QSqlQuery query(const QSqlDatabase &database, const QString &sql, const QVariantList &values = {})
{
    QSqlQuery result(database);
    if (!result.prepare(sql))
        fail(result.lastError().text());
    for (const auto &value : values)
        result.addBindValue(value);
    if (!result.exec())
        fail(result.lastError().text());
    return result;
}

class Transaction
{
  public:
    explicit Transaction(QSqlDatabase &database) : m_database(database)
    {
        if (!m_database.transaction())
            fail(m_database.lastError().text());
    }
    ~Transaction()
    {
        if (m_active)
            m_database.rollback();
    }
    Transaction(const Transaction &) = delete;
    Transaction &operator=(const Transaction &) = delete;
    void commit()
    {
        if (!m_database.commit())
            fail(m_database.lastError().text());
        m_active = false;
    }

  private:
    QSqlDatabase &m_database;
    bool m_active = true;
};
} // namespace LibrarySql
