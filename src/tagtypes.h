#pragma once
#include <QList>
#include <QMetaType>
#include <QString>
#include <QVariantList>

struct TagRecord {
    qint64 id = 0, namespaceId = 0;
    QString nameSpace, name;
    int fileCount = 0, trashCount = 0;
    QString fullName() const { return nameSpace.isEmpty() ? name : nameSpace + ':' + name; }
};
struct TagSnapshot {
    TagRecord tag;
    int artistCount = 0;
    QString baseline;
};
struct TagDirectoryQuery {
    QString text;
    qint64 namespaceId = -1;
    bool unusedOnly = false;
    QString order = QStringLiteral("created");
    int page = 1;
    qint64 preferredId = 0;
};
struct TagPage {
    static constexpr int Size = 100;
    QList<TagRecord> records;
    QVariantList namespaces;
    int total = 0, page = 1;
};
Q_DECLARE_METATYPE(TagSnapshot)
Q_DECLARE_METATYPE(TagDirectoryQuery)
Q_DECLARE_METATYPE(TagPage)
