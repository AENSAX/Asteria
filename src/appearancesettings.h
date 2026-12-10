#pragma once

#include "gridpreferences.h"

#include <QObject>
#include <QStringList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>
class LibraryWorker;

class AppearanceSettings : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("由应用创建")
    Q_PROPERTY(bool ready READ ready NOTIFY readyChanged)
    Q_PROPERTY(bool saving READ saving NOTIFY savingChanged)
    Q_PROPERTY(QVariantMap colors READ colors NOTIFY colorsChanged)
    Q_PROPERTY(QStringList namespaceNames READ namespaceNames NOTIFY namespaceNamesChanged)
    Q_PROPERTY(QStringList fontFamilies READ fontFamilies CONSTANT)
    Q_PROPERTY(QString fontFamily READ fontFamily NOTIFY typographyChanged)
    Q_PROPERTY(int fontPixelSize READ fontPixelSize NOTIFY typographyChanged)
    Q_PROPERTY(int minimumFontPixelSize READ minimumFontPixelSize CONSTANT)
    Q_PROPERTY(int maximumFontPixelSize READ maximumFontPixelSize CONSTANT)
    Q_PROPERTY(int minimumThumbnailSize READ minimumThumbnailSize CONSTANT)
    Q_PROPERTY(int maximumThumbnailSize READ maximumThumbnailSize CONSTANT)
    Q_PROPERTY(int thumbnailSize READ thumbnailSize NOTIFY thumbnailSizeChanged)
    Q_PROPERTY(int gridPageSize READ gridPageSize NOTIFY gridSettingsChanged)
    Q_PROPERTY(int minimumGridPageSize READ minimumGridPageSize CONSTANT)
    Q_PROPERTY(int maximumGridPageSize READ maximumGridPageSize CONSTANT)
    Q_PROPERTY(QString errorDetails READ errorDetails NOTIFY errorOccurred)

  public:
    AppearanceSettings(QString filePath, LibraryWorker *worker, QObject *parent = nullptr);
    bool ready() const { return m_ready; }
    bool saving() const { return m_saving; }
    void flush();
    QVariantMap colors() const;
    QStringList namespaceNames() const;
    QStringList fontFamilies() const;
    QString fontFamily() const;
    int fontPixelSize() const;
    static constexpr int minimumFontPixelSize() { return 10; }
    static constexpr int maximumFontPixelSize() { return 24; }
    int gridPageSize() const;
    static constexpr int minimumThumbnailSize() { return GridPreferences::MinimumThumbnailSize; }
    static constexpr int maximumThumbnailSize() { return GridPreferences::MaximumThumbnailSize; }
    int thumbnailSize() const { return m_previewThumbnailSize; }
    Q_INVOKABLE bool previewThumbnailSize(int size);
    Q_INVOKABLE bool setThumbnailSize(int size);
    static constexpr int minimumGridPageSize() { return GridPreferences::MinimumPageSize; }
    static constexpr int maximumGridPageSize() { return GridPreferences::MaximumPageSize; }
    QString errorDetails() const;
    static const QStringList &colorKeys();
    Q_INVOKABLE bool setColor(const QString &key, const QString &hex);
    Q_INVOKABLE bool previewColor(const QString &key, const QString &hex);
    Q_INVOKABLE void clearPreview();
    Q_INVOKABLE bool resetColor(const QString &key);
    Q_INVOKABLE bool resetColors();
    Q_INVOKABLE bool resetNamespaceColors();
    Q_INVOKABLE bool setFontFamily(const QString &family);
    Q_INVOKABLE bool setFontPixelSize(int size);
    Q_INVOKABLE bool resetTypography();
    Q_INVOKABLE bool setGridPageSize(int size);
    Q_INVOKABLE bool resetGridSettings();

  signals:
    void readyChanged();
    void savingChanged();
    void loadRequested(const QString &path);
    void saveRequested(const QString &path, const QByteArray &data, int generation);
    void thumbnailSizeChanged();
    void colorsChanged();
    void namespaceNamesChanged();
    void typographyChanged();
    void gridSettingsChanged();
    void errorOccurred();

  private:
    bool persist(const QVariantMap &colors, const QString &family, int size, int gridPageSize, int thumbnailSize = -1);
    QString canonicalFontFamily(const QString &family) const;
    void updateEffectiveColors();
    bool fail(const QString &message);
    QByteArray serialize() const;
    bool applyDocument(const QByteArray &data);
    QString m_filePath;
    LibraryWorker *m_worker;
    QByteArray m_savedDocument, m_pendingDocument;
    int m_generation = 0;
    bool m_ready = false, m_saving = false;
    QVariantMap m_colors;
    QVariantMap m_previewColors;
    QVariantMap m_effectiveColors;
    QStringList m_fontFamilies;
    QString m_defaultFontFamily;
    QString m_fontFamily;
    int m_fontPixelSize = 13;
    int m_gridPageSize = GridPreferences::DefaultPageSize;
    int m_thumbnailSize = GridPreferences::DefaultThumbnailSize;
    int m_previewThumbnailSize = GridPreferences::DefaultThumbnailSize;
    QString m_errorDetails;
};
