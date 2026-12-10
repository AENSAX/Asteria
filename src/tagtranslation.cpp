#include "tagtranslation.h"
#include <QCache>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSet>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QUuid>
#include <stdexcept>

namespace {
[[noreturn]] void fail(const char *message) { throw std::runtime_error(message); }
bool usable(const QString &value, bool namespaced)
{
    return !value.isEmpty() && !value.contains(',') && !value.contains(QChar(0xff0c))
        && !value.contains('\n') && !value.contains('\r') && !value.contains(QChar::Null)
        && (namespaced || !value.contains(':'));
}
}
struct TagTranslation::Impl {
    QString connection = QUuid::createUuid().toString();
    QSqlDatabase database;
    std::unique_ptr<QSqlQuery> query;
    QCache<QString, QString> cache{1024};
    ~Impl()
    {
        query.reset();
        if (database.isValid()) database.close();
        database = QSqlDatabase();
        QSqlDatabase::removeDatabase(connection);
    }
};
TagTranslation::TagTranslation(const QString &path)
{
    const auto source = path.isEmpty()
        ? QDir(QCoreApplication::applicationDirPath()).filePath("data/ffdkj/tag.sqlite") : path;
    const QFileInfo info(source);
    if (info.isSymLink() || info.isJunction() || info.size() != ASTERIA_TAG_DICTIONARY_BYTES)
        fail("中文标签词典缺失或损坏，请重新部署程序");
    QFile file(source);
    if (!file.open(QIODevice::ReadOnly)) fail("无法读取中文标签词典");
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!hash.addData(&file) || hash.result().toHex() != ASTERIA_TAG_DICTIONARY_SHA256)
        fail("中文标签词典校验失败，请重新部署程序");
    file.close();
    m = std::make_unique<Impl>();
    m->database = QSqlDatabase::addDatabase("QSQLITE", m->connection);
    m->database.setConnectOptions("QSQLITE_OPEN_READONLY;QSQLITE_BUSY_TIMEOUT=1000");
    m->database.setDatabaseName(source);
    if (!m->database.open()) fail("无法打开中文标签词典");
    m->query = std::make_unique<QSqlQuery>(m->database);
    if (!m->query->prepare("SELECT cn_name FROM tags WHERE name=?")) fail("中文标签词典格式无效");
}
TagTranslation::~TagTranslation() = default;
QStringList TagTranslation::translate(const QStringList &tags, const std::function<bool()> &cancelled)
{
    QStringList result;
    QSet<QString> seen;
    for (const auto &tag : tags) {
        if (cancelled()) fail("已取消");
        const int colon = tag.indexOf(':');
        const auto prefix = colon < 0 ? QString{} : tag.left(colon + 1);
        const auto key = colon < 0 ? tag : tag.mid(colon + 1);
        QString value;
        if (const auto cached = m->cache.object(key)) value = *cached;
        else {
            m->query->bindValue(0, key);
            if (!m->query->exec()) fail("读取中文标签词典失败");
            if (m->query->next()) value = m->query->value(0).toString().trimmed();
            m->query->finish();
            m->cache.insert(key, new QString(value));
        }
        const auto translated = usable(value, colon >= 0) && prefix.size() + value.size() <= 4096
            ? prefix + value : tag;
        if (!seen.contains(translated)) { seen.insert(translated); result.append(translated); }
    }
    return result;
}
