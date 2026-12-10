#pragma once
#include <QList>
#include <QMetaType>
#include <QStringList>
#include <QVariantList>

struct ArtistRecord {
    qint64 id = 0;
    QString name;
    int fileCount = 0;
};
struct ArtistProfile : ArtistRecord {
    QVariantList workTags;
    QStringList styles;
    QVariantList homepages;
    QString note;
    QString baseline;
};
struct ArtistPage {
    QList<ArtistRecord> records;
    int total = 0;
    int preferredRow = -1;
    ArtistRecord preferred;
};
Q_DECLARE_METATYPE(ArtistPage)
Q_DECLARE_METATYPE(ArtistProfile)

struct ArtistDraft {
    QString name;
    QStringList workTags;
    QString styles;
    QVariantList homepages;
    QString note;
};
Q_DECLARE_METATYPE(ArtistDraft)
