#include "appearancesettings.h"
#include "libraryworker.h"

#include <QColor>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

#include <algorithm>
#include <utility>

namespace
{
bool validHex(const QString &hex)
{
    static const QRegularExpression pattern(QStringLiteral("^#[0-9a-fA-F]{6}$"));
    return pattern.match(hex).hasMatch();
}
const QString NamespacePrefix = QStringLiteral("namespace:");

bool validColorKey(const QString &key)
{
    if (AppearanceSettings::colorKeys().contains(key)) return true;
    if (!key.startsWith(NamespacePrefix)) return false;
    const auto name = key.mid(NamespacePrefix.size());
    static const QRegularExpression forbidden(QStringLiteral("[:,，\r\n]"));
    return name.size() <= 4096 && name.trimmed() == name && !name.contains(forbidden);
}
QStringList namespaceNamesIn(const QVariantMap &colors)
{
    QStringList names;
    for (auto it = colors.cbegin(); it != colors.cend(); ++it)
        if (it.key().startsWith(NamespacePrefix)) names.append(it.key().mid(NamespacePrefix.size()));
    return names;
}
} // namespace

AppearanceSettings::AppearanceSettings(QString filePath, LibraryWorker *worker, QObject *parent)
    : QObject(parent), m_filePath(std::move(filePath)), m_worker(worker)
{
    m_fontFamilies = QFontDatabase::families();
    m_fontFamilies.sort(Qt::CaseInsensitive);
    m_defaultFontFamily = canonicalFontFamily(QStringLiteral("Noto Sans SC"));
    if (m_defaultFontFamily.isEmpty()) m_defaultFontFamily = QGuiApplication::font().family();
    m_fontFamily = m_defaultFontFamily;
    m_savedDocument = serialize();
    connect(this, &AppearanceSettings::loadRequested, worker, &LibraryWorker::loadAppearancePreferences);
    connect(this, &AppearanceSettings::saveRequested, worker, &LibraryWorker::saveAppearancePreferences);
    connect(worker, &LibraryWorker::appearancePreferencesLoaded, this, [this](const QByteArray &data, const QString &error) {
        QString warning = error;
        if (warning.isEmpty() && !data.isEmpty() && !applyDocument(data)) warning = tr("外观设置格式无效");
        m_savedDocument = serialize();
        m_ready = true;
        emit readyChanged();
        if (!warning.isEmpty()) fail(warning);
    });
    connect(worker, &LibraryWorker::appearancePreferencesSaved, this,
        [this](const QByteArray &data, int generation, const QString &error) {
            if (error.isEmpty()) m_savedDocument = data;
            if (generation != m_generation) return;
            m_saving = false;
            m_pendingDocument.clear();
            if (!error.isEmpty()) { applyDocument(m_savedDocument); fail(error); }
            emit savingChanged();
        });
    emit loadRequested(m_filePath);
}

bool AppearanceSettings::applyDocument(const QByteArray &data)
{
    QJsonParseError error;
    const auto document = QJsonDocument::fromJson(data, &error);
    if (error.error != QJsonParseError::NoError || !document.isObject() ||
        document.object().value(QStringLiteral("version")).toInt() != 1 ||
        !document.object().value(QStringLiteral("colors")).isObject()) {
        return false;
    }
    m_colors.clear();
    m_fontFamily = m_defaultFontFamily;
    m_fontPixelSize = 13;
    m_gridPageSize = GridPreferences::DefaultPageSize;
    m_thumbnailSize = m_previewThumbnailSize = GridPreferences::DefaultThumbnailSize;
    const auto saved = document.object().value(QStringLiteral("colors")).toObject();
    for (auto it = saved.begin(); it != saved.end(); ++it) {
        const QString hex = it.value().toString();
        if (validColorKey(it.key()) && validHex(hex))
            m_colors.insert(it.key(), QColor(hex).name().toUpper());
    }
    const auto typography = document.object().value(QStringLiteral("typography")).toObject();
    const auto family = canonicalFontFamily(typography.value(QStringLiteral("family")).toString());
    if (!family.isEmpty())
        m_fontFamily = family;
    const double size = typography.value(QStringLiteral("pixelSize")).toDouble(13);
    if (size >= minimumFontPixelSize() && size <= maximumFontPixelSize() && size == int(size))
        m_fontPixelSize = int(size);
    const double pageSize = document.object()
                                .value(QStringLiteral("grid"))
                                .toObject()
                                .value(QStringLiteral("pageSize"))
                                .toDouble(GridPreferences::DefaultPageSize);
    if (pageSize >= minimumGridPageSize() && pageSize <= maximumGridPageSize() && pageSize == int(pageSize))
        m_gridPageSize = int(pageSize);
    const double thumb = document.object()
                             .value("grid")
                             .toObject()
                             .value("thumbnailSize")
                             .toDouble(GridPreferences::DefaultThumbnailSize);
    if (thumb >= minimumThumbnailSize() && thumb <= maximumThumbnailSize() && thumb == int(thumb))
        m_thumbnailSize = m_previewThumbnailSize = int(thumb);
    updateEffectiveColors();
    emit namespaceNamesChanged();
    emit typographyChanged();
    emit gridSettingsChanged();
    emit thumbnailSizeChanged();
    return true;
}

QVariantMap AppearanceSettings::colors() const
{
    return m_effectiveColors;
}

QStringList AppearanceSettings::namespaceNames() const { return namespaceNamesIn(m_colors); }

void AppearanceSettings::updateEffectiveColors()
{
    auto effective = m_colors;
    for (auto it = m_previewColors.cbegin(); it != m_previewColors.cend(); ++it)
        effective.insert(it.key(), it.value());
    if (effective == m_effectiveColors)
        return;
    m_effectiveColors = std::move(effective);
    emit colorsChanged();
}
QString AppearanceSettings::errorDetails() const
{
    return m_errorDetails;
}
QStringList AppearanceSettings::fontFamilies() const
{
    return m_fontFamilies;
}
QString AppearanceSettings::fontFamily() const
{
    return m_fontFamily;
}
int AppearanceSettings::fontPixelSize() const
{
    return m_fontPixelSize;
}
int AppearanceSettings::gridPageSize() const
{
    return m_gridPageSize;
}

QString AppearanceSettings::canonicalFontFamily(const QString &family) const
{
    const QString trimmed = family.trimmed();
    const auto found =
        std::find_if(m_fontFamilies.cbegin(), m_fontFamilies.cend(), [&trimmed](const QString &candidate) {
            return candidate.compare(trimmed, Qt::CaseInsensitive) == 0;
        });
    return found == m_fontFamilies.cend() ? QString() : *found;
}

const QStringList &AppearanceSettings::colorKeys()
{
    static const QStringList keys{"windowBackground",
                                  "titleBarBackground",
                                  "surfaceBackground",
                                  "text",
                                  "sectionTitleText",
                                  "mutedText",
                                  "inputBackground",
                                  "inputBorder",
                                  "accent",
                                  "textSelection",
                                  "selectedInputText",
                                  "errorText",
                                  "warningText",
                                  "progressTrack",
                                  "link",
                                  "linkHover",
                                  "selectedText",
                                  "selectedHoverText",
                                  "focus",
                                  "thumbnailSelection",
                                  "trashOverlay",
                                  "importExcludedOverlay",
                                  "captionInk",
                                  "ratingGeneralBorder",
                                  "ratingUnratedBorder",
                                  "ratingSensitiveBorder",
                                  "ratingQuestionableBorder",
                                  "ratingExplicitBorder"};
    return keys;
}

bool AppearanceSettings::setColor(const QString &key, const QString &hex)
{
    if (!validColorKey(key) || !validHex(hex))
        return fail(tr("颜色值无效"));
    auto next = m_colors;
    next.insert(key, QColor(hex).name().toUpper());
    return persist(next, m_fontFamily, m_fontPixelSize, m_gridPageSize);
}

bool AppearanceSettings::previewColor(const QString &key, const QString &hex)
{
    if (!validColorKey(key) || !validHex(hex))
        return false;
    const QString normalized = QColor(hex).name().toUpper();
    if (m_previewColors.value(key).toString() == normalized)
        return true;
    m_previewColors.insert(key, normalized);
    updateEffectiveColors();
    return true;
}

void AppearanceSettings::clearPreview()
{
    if (m_previewColors.isEmpty())
        return;
    m_previewColors.clear();
    updateEffectiveColors();
}

bool AppearanceSettings::resetColor(const QString &key)
{
    if (!validColorKey(key))
        return fail(tr("颜色项无效"));
    auto next = m_colors;
    next.remove(key);
    return persist(next, m_fontFamily, m_fontPixelSize, m_gridPageSize);
}

bool AppearanceSettings::resetColors()
{
    auto next = m_colors;
    for (const auto &key : colorKeys()) next.remove(key);
    return persist(next, m_fontFamily, m_fontPixelSize, m_gridPageSize);
}
bool AppearanceSettings::resetNamespaceColors()
{
    auto next = m_colors;
    for (const auto &name : namespaceNames()) next.remove(NamespacePrefix + name);
    return persist(next, m_fontFamily, m_fontPixelSize, m_gridPageSize);
}

bool AppearanceSettings::setFontFamily(const QString &family)
{
    const QString canonical = canonicalFontFamily(family);
    if (canonical.isEmpty())
        return fail(tr("字体不可用"));
    return persist(m_colors, canonical, m_fontPixelSize, m_gridPageSize);
}

bool AppearanceSettings::setFontPixelSize(int size)
{
    if (size < minimumFontPixelSize() || size > maximumFontPixelSize())
        return fail(tr("字号无效"));
    return persist(m_colors, m_fontFamily, size, m_gridPageSize);
}

bool AppearanceSettings::resetTypography()
{
    return persist(m_colors, m_defaultFontFamily, 13, m_gridPageSize);
}

bool AppearanceSettings::setGridPageSize(int size)
{
    if (size < minimumGridPageSize() || size > maximumGridPageSize())
        return fail(tr("每页文件数无效"));
    return persist(m_colors, m_fontFamily, m_fontPixelSize, size);
}

bool AppearanceSettings::resetGridSettings()
{
    return persist(m_colors, m_fontFamily, m_fontPixelSize, GridPreferences::DefaultPageSize,
                   GridPreferences::DefaultThumbnailSize);
}

bool AppearanceSettings::persist(const QVariantMap &colors, const QString &family, int size, int gridPageSize,
                                 int thumbnailSize)
{
    if (!m_ready) return fail(tr("外观设置尚未载入"));
    if (thumbnailSize < 0)
        thumbnailSize = m_thumbnailSize;
    const bool thumbDiffers = thumbnailSize != m_thumbnailSize;
    const bool colorsDiffer = colors != m_colors;
    const bool namespaceNamesDiffer = namespaceNamesIn(colors) != namespaceNames();
    const bool typographyDiffers = family != m_fontFamily || size != m_fontPixelSize;
    const bool gridDiffers = gridPageSize != m_gridPageSize;
    if (!colorsDiffer && !typographyDiffers && !gridDiffers && !thumbDiffers && m_errorDetails.isEmpty()) {
        if (m_previewThumbnailSize != m_thumbnailSize) {
            m_previewThumbnailSize = m_thumbnailSize;
            emit thumbnailSizeChanged();
        }
        return true;
    }
    m_errorDetails.clear();
    m_colors = colors;
    m_fontFamily = family;
    m_fontPixelSize = size;
    m_gridPageSize = gridPageSize;
    if (thumbDiffers || m_previewThumbnailSize != thumbnailSize) {
        m_thumbnailSize = m_previewThumbnailSize = thumbnailSize;
        emit thumbnailSizeChanged();
    }
    if (colorsDiffer)
        updateEffectiveColors();
    if (namespaceNamesDiffer) emit namespaceNamesChanged();
    if (typographyDiffers)
        emit typographyChanged();
    if (gridDiffers)
        emit gridSettingsChanged();
    m_pendingDocument = serialize();
    m_worker->setAppearanceGeneration(++m_generation);
    if (!m_saving) { m_saving = true; emit savingChanged(); }
    emit saveRequested(m_filePath, m_pendingDocument, m_generation);
    return true;
}

QByteArray AppearanceSettings::serialize() const
{
    return QJsonDocument(QJsonObject{{"version", 1}, {"colors", QJsonObject::fromVariantMap(m_colors)},
        {"typography", QJsonObject{{"family", m_fontFamily}, {"pixelSize", m_fontPixelSize}}},
        {"grid", QJsonObject{{"pageSize", m_gridPageSize}, {"thumbnailSize", m_thumbnailSize}}}}).toJson(QJsonDocument::Indented);
}

void AppearanceSettings::flush()
{
    if (!m_saving || m_pendingDocument.isEmpty()) return;
    const auto data = m_pendingDocument;
    const int generation = m_generation;
    QMetaObject::invokeMethod(m_worker, [this, data, generation] {
        m_worker->saveAppearancePreferences(m_filePath, data, generation);
    }, Qt::BlockingQueuedConnection);
}

bool AppearanceSettings::fail(const QString &message)
{
    m_errorDetails = message;
    emit errorOccurred();
    return false;
}

bool AppearanceSettings::previewThumbnailSize(int size)
{
    if (size < minimumThumbnailSize() || size > maximumThumbnailSize())
        return false;
    if (m_previewThumbnailSize != size) {
        m_previewThumbnailSize = size;
        emit thumbnailSizeChanged();
    }
    return true;
}
bool AppearanceSettings::setThumbnailSize(int size)
{
    if (size < minimumThumbnailSize() || size > maximumThumbnailSize())
        return fail(tr("缩略图大小无效"));
    if (persist(m_colors, m_fontFamily, m_fontPixelSize, m_gridPageSize, size))
        return true;
    m_previewThumbnailSize = m_thumbnailSize;
    emit thumbnailSizeChanged();
    return false;
}
