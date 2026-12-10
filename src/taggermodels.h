#pragma once
#include "taggertypes.h"
#include <QByteArray>
#include <QVariantList>

struct TaggerAsset { QString remoteName, localName; qint64 bytes; QByteArray sha256; };
struct TaggerModel {
    QString key, label, repository, revision;
    bool pixai = false;
    int edge = 448;
    QList<TaggerAsset> assets;
};
struct TaggerLabel { QString category, key; float threshold; };
namespace TaggerModels {
const QList<TaggerModel> &catalog();
const TaggerModel &find(const QString &key);
QVariantList options();
QList<TaggerLabel> labels(const QByteArray &csv, bool pixai);
QStringList namespaced(const QList<TaggerPrediction> &predictions);
QString rating(const QList<TaggerPrediction> &predictions);
}
