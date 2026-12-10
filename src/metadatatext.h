#pragma once

#include <QStringList>

namespace MetadataText {
// Text syntax only. Identity, namespace validation and deduplication belong to storage.
QStringList splitTags(const QString &text);
QStringList splitSources(const QString &text);
}
