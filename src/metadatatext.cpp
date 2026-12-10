#include "metadatatext.h"
#include <QRegularExpression>

namespace
{
QStringList split(const QString &text, const QRegularExpression &separators)
{
    QStringList values;
    for (const auto &raw : text.split(separators, Qt::SkipEmptyParts)) {
        const auto value = raw.trimmed();
        if (!value.isEmpty())
            values.append(value);
    }
    return values;
}
} // namespace
QStringList MetadataText::splitTags(const QString &text)
{
    static const QRegularExpression separators(QStringLiteral("[,，\r\n]+"));
    return split(text, separators);
}
QStringList MetadataText::splitSources(const QString &text)
{
    static const QRegularExpression separators(QStringLiteral("[\r\n]+"));
    return split(text, separators);
}
