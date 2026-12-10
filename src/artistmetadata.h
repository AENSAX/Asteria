#pragma once
#include "artisttypes.h"

namespace ArtistMetadata
{
ArtistProfile normalize(const QString &styles, const QVariantList &homepages, const QString &note);
QStringList decodeStyles(const QString &json);
ArtistProfile decode(const QString &stylesJson, const QString &homepagesJson, const QString &note);
QString stylesJson(const ArtistProfile &profile);
QString homepagesJson(const ArtistProfile &profile);
bool empty(const ArtistProfile &profile);
bool equal(const ArtistProfile &a, const ArtistProfile &b);
} // namespace ArtistMetadata
