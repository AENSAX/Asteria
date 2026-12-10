#pragma once
#include <QList>
#include <QUrl>

namespace ImageDrop {
bool isWebUrl(const QUrl &url);
QList<QUrl> imageUrls(const QList<QUrl> &urls, const QString &html);
QUrl pageUrl(const QString &windowsHtml, const QList<QUrl> &images, const QString &html = {});
}
