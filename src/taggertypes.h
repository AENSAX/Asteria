#pragma once
#include <QList>
#include <QByteArray>
#include <QStringList>
#include <QMetaType>
#include <atomic>
#include <memory>

using TaggerCancellation = std::shared_ptr<std::atomic_bool>;
enum class TaggerTask { Download, Append, Overwrite, Rating };
struct TaggerResult { QStringList tags; QString rating; };
struct TaggerPreferences {
    bool enabled = false;
    QString model = QStringLiteral("pixai-fp16");
    QString directory;
    bool chineseTags = false;
    bool operator==(const TaggerPreferences &) const = default;
};
struct TaggerTarget {
    qint64 id = 0;
    QString path, name;
    QByteArray tagRevision;
    QString rating;
};
struct TaggerPlan { QList<TaggerTarget> files; int skipped = 0; };
struct TaggerPrediction { QString category, key; float confidence = 0; };
Q_DECLARE_METATYPE(TaggerPreferences)
Q_DECLARE_METATYPE(TaggerCancellation)
Q_DECLARE_METATYPE(TaggerTarget)
Q_DECLARE_METATYPE(TaggerPlan)
Q_DECLARE_METATYPE(TaggerResult)
