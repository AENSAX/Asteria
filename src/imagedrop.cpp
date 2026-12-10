#include "imagedrop.h"
#include <QRegularExpression>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextDocumentFragment>
#include <QTextFragment>
#include <QTextImageFormat>

bool ImageDrop::isWebUrl(const QUrl &url)
{
    return url.isValid() && !url.host().isEmpty() && (url.scheme() == "https" || url.scheme() == "http");
}

namespace {
QUrl validatedPage(const QString &value, const QList<QUrl> &images)
{
    if (value.size() > 16384 || value.contains(QChar::Null) || value.contains('\r') || value.contains('\n')) return {};
    const QUrl page(value.trimmed());
    if (!ImageDrop::isWebUrl(page)) return {};
    for (const auto &image : images)
        if (page.adjusted(QUrl::RemoveFragment) == image.adjusted(QUrl::RemoveFragment)) return {};
    return page;
}
}

QUrl ImageDrop::pageUrl(const QString &windowsHtml, const QList<QUrl> &images, const QString &html)
{
    // The optional browser helper explicitly supplies the document URL, not an anchor or image URL.
    static const QRegularExpression marker(QStringLiteral("<!--asteria-page-source:v1:([A-Za-z0-9+/=]{1,65535})-->"));
    const auto encoded = marker.match(html).captured(1).toLatin1();
    if (!encoded.isEmpty()) {
        const auto bytes = QByteArray::fromBase64Encoding(encoded,QByteArray::AbortOnBase64DecodingErrors);
        if (bytes) {
            const auto value = QString::fromUtf8(bytes.decoded);
            if (value.toUtf8() == bytes.decoded) {
                const auto page = validatedPage(value,images);
                if (!page.isEmpty()) return page;
            }
        }
    }
    // CF_HTML carries the document URL separately from the image src and anchor href.
    if (!windowsHtml.startsWith("Version:")) return {};
    const auto markup = windowsHtml.indexOf('<');
    const auto header = markup < 0 ? windowsHtml : windowsHtml.left(markup);
    static const QRegularExpression source(QStringLiteral("(?:^|[\r\n])SourceURL:([^\r\n]+)"));
    return validatedPage(source.match(header).captured(1),images);
}

QList<QUrl> ImageDrop::imageUrls(const QList<QUrl> &urls, const QString &html)
{
    QList<QUrl> images;
    if (!html.isEmpty()) {
        QTextDocument document;
        document.setHtml(html);
        for (auto block = document.begin(); block.isValid(); block = block.next())
            for (auto it = block.begin(); !it.atEnd(); ++it) {
                const auto format = it.fragment().charFormat();
                if (!format.isImageFormat()) continue;
                const QUrl image(QTextDocumentFragment::fromHtml(format.toImageFormat().name()).toPlainText());
                if (isWebUrl(image) && !images.contains(image)) images.append(image);
            }
    }
    if (!images.isEmpty()) return images;
    for (const auto &url : urls) {
        // File/directory classification belongs to the background staging scan.
        if (!isWebUrl(url) && !url.isLocalFile())
            return {};
        if (!images.contains(url)) images.append(url);
    }
    return images;
}
