#include "artistmetadata.h"
#include "sqlhelpers.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>
#include <QUrl>

using LibrarySql::fail;

namespace
{
QString trimmedText(const QString &raw)
{
    const auto value = raw.trimmed();
    // Optional text is empty TEXT, not a null QString that SQL binds as NULL.
    return value.isEmpty() ? QStringLiteral("") : value;
}
} // namespace

ArtistProfile ArtistMetadata::normalize(const QString &styles, const QVariantList &homepages, const QString &note)
{
    if (styles.size() > 4096)
        fail(QStringLiteral("风格标签输入不能超过 4096 个字符"));
    ArtistProfile result;
    QSet<QString> seen;
    static const QRegularExpression separators(QStringLiteral("[,，\\r\\n]+"));
    for (const auto &raw : styles.split(separators, Qt::SkipEmptyParts)) {
        const auto value = raw.trimmed();
        if (value.isEmpty() || seen.contains(value))
            continue;
        if (value.size() > 64)
            fail(QStringLiteral("风格标签不能超过 64 个字符"));
        seen.insert(value);
        result.styles.append(value);
    }
    if (result.styles.size() > 32)
        fail(QStringLiteral("风格标签不能超过 32 项"));
    if (homepages.size() > 16)
        fail(QStringLiteral("主页不能超过 16 条"));
    seen.clear();
    for (int i = 0; i < homepages.size(); ++i) {
        if (!homepages[i].canConvert<QVariantMap>())
            fail(QStringLiteral("第 %1 条主页格式无效").arg(i + 1));
        const auto row = homepages[i].toMap();
        for (const auto &key : {QStringLiteral("label"), QStringLiteral("url")})
            if (row.contains(key) && row.value(key).metaType().id() != QMetaType::QString)
                fail(QStringLiteral("第 %1 条主页需要文字内容").arg(i + 1));
        const auto label = trimmedText(row.value("label").toString()), url = trimmedText(row.value("url").toString());
        if (label.isEmpty() && url.isEmpty())
            continue;
        if (label.size() > 64 || url.size() > 2048)
            fail(QStringLiteral("第 %1 条主页名称或网址过长").arg(i + 1));
        const QUrl address(url, QUrl::StrictMode);
        if (url.isEmpty() || !address.isValid() || address.isRelative() || address.host().isEmpty() ||
            (address.scheme() != QStringLiteral("http") && address.scheme() != QStringLiteral("https")))
            fail(QStringLiteral("第 %1 条主页需要有效的 HTTP/HTTPS 绝对网址").arg(i + 1));
        if (seen.contains(url))
            continue;
        seen.insert(url);
        result.homepages.append(QVariantMap{{"label", label}, {"url", url}});
    }
    if (note.size() > 4000)
        fail(QStringLiteral("备注不能超过 4000 个字符"));
    result.note = trimmedText(note);
    return result;
}

QStringList ArtistMetadata::decodeStyles(const QString &json)
{
    if (json.size() > 20000)
        fail(QStringLiteral("画师风格标签超出存储边界"));
    QJsonParseError error;
    const auto document = QJsonDocument::fromJson(json.toUtf8(), &error);
    if (error.error != QJsonParseError::NoError || !document.isArray() || document.array().size() > 32)
        fail(QStringLiteral("画师风格标签存储格式无效"));
    QStringList styles;
    QSet<QString> seen;
    for (const auto &value : document.array()) {
        const auto text = value.toString();
        if (!value.isString() || text.trimmed().isEmpty() || text.trimmed() != text || text.size() > 64 ||
            seen.contains(text) || text.contains(',') || text.contains(QChar(0xff0c)) || text.contains('\r') ||
            text.contains('\n'))
            fail(QStringLiteral("画师风格标签存储格式无效"));
        seen.insert(text);
        styles.append(text);
    }
    return styles;
}

ArtistProfile ArtistMetadata::decode(const QString &stylesJson, const QString &homepagesJson, const QString &note)
{
    ArtistProfile result;
    result.styles = decodeStyles(stylesJson);
    if (homepagesJson.size() > 250000 || note.size() > 4000)
        fail(QStringLiteral("画师资料超出存储边界"));
    QJsonParseError error;
    const auto document = QJsonDocument::fromJson(homepagesJson.toUtf8(), &error);
    if (error.error != QJsonParseError::NoError || !document.isArray() || document.array().size() > 16)
        fail(QStringLiteral("画师主页存储格式无效"));
    for (const auto &value : document.array()) {
        if (!value.isObject())
            fail(QStringLiteral("画师主页存储格式无效"));
        const auto row = value.toObject();
        if (row.size() != 2 || !row.value("label").isString() || !row.value("url").isString())
            fail(QStringLiteral("画师主页存储格式无效"));
        result.homepages.append(row.toVariantMap());
    }
    const auto validated = normalize({}, result.homepages, note);
    if (validated.homepages != result.homepages || validated.note != note)
        fail(QStringLiteral("画师资料存储格式无效"));
    result.note = note;
    return result;
}
QString ArtistMetadata::stylesJson(const ArtistProfile &profile)
{
    return QString::fromUtf8(QJsonDocument(QJsonArray::fromStringList(profile.styles)).toJson(QJsonDocument::Compact));
}
QString ArtistMetadata::homepagesJson(const ArtistProfile &profile)
{
    return QString::fromUtf8(
        QJsonDocument(QJsonArray::fromVariantList(profile.homepages)).toJson(QJsonDocument::Compact));
}
bool ArtistMetadata::empty(const ArtistProfile &profile)
{
    return profile.styles.isEmpty() && profile.homepages.isEmpty() && profile.note.isEmpty();
}
bool ArtistMetadata::equal(const ArtistProfile &a, const ArtistProfile &b)
{
    return a.styles == b.styles && a.homepages == b.homepages && a.note == b.note;
}
