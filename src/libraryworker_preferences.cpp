#include "libraryworker.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <cmath>

namespace {
bool validCoordinate(double value)
{
    return std::isfinite(value) && value >= -1000000 && value <= 1000000 && value == std::floor(value);
}
}

void LibraryWorker::loadWindowPreferences(const QString &path)
{
    WindowPreferences value;
    QString warning;
    QFile file(path);
    if (file.exists()) {
        if (!file.open(QIODevice::ReadOnly)) warning = tr("无法读取窗口设置：%1").arg(file.errorString());
        else {
            const auto doc = QJsonDocument::fromJson(file.readAll());
            const auto object = doc.object();
            const auto width = object.value("width").toDouble(-1), height = object.value("height").toDouble(-1);
            if (!doc.isObject() || object.value("version").toInt() != 1 || !object.value("maximized").isBool()
                || width < 640 || height < 480 || width > 32768 || height > 32768 || width != int(width) || height != int(height))
                warning = tr("窗口设置无效，已使用默认尺寸");
            else {
                value.size = QSize(int(width), int(height));
                value.maximized = object.value("maximized").toBool();
                if (object.contains("x") || object.contains("y")) {
                    const auto x = object.value("x"), y = object.value("y");
                    if (x.isDouble() && y.isDouble() && validCoordinate(x.toDouble()) && validCoordinate(y.toDouble()))
                        value.position = QPoint(int(x.toDouble()), int(y.toDouble()));
                    else warning = tr("窗口位置无效，已居中显示");
                }
            }
        }
    }
    emit windowPreferencesLoaded(value, warning);
}
void LibraryWorker::saveWindowPreferences(const QString &path, const WindowPreferences &value, int generation)
{
    if (generation != m_windowPreferencesGeneration.load()) return;
    QString error;
    if (value.size.width() < 640 || value.size.height() < 480 || value.size.width() > 32768 || value.size.height() > 32768
        || (value.position && (!validCoordinate(value.position->x()) || !validCoordinate(value.position->y())))
        || !QDir().mkpath(QFileInfo(path).absolutePath()))
        error = tr("无法保存窗口设置");
    else {
        QSaveFile file(path);
        QJsonObject object{{"version", 1}, {"width", value.size.width()},
            {"height", value.size.height()}, {"maximized", value.maximized}};
        if (value.position) { object.insert("x", value.position->x()); object.insert("y", value.position->y()); }
        const auto bytes = QJsonDocument(object).toJson(QJsonDocument::Compact);
        if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size()) error = tr("无法保存窗口设置：%1").arg(file.errorString());
        else if (generation != m_windowPreferencesGeneration.load()) { file.cancelWriting(); return; }
        else if (!file.commit()) error = tr("无法保存窗口设置：%1").arg(file.errorString());
    }
    emit windowPreferencesSaved(generation, error);
}

void LibraryWorker::loadAppearancePreferences(const QString &path)
{
    QFile file(path);
    QByteArray data;
    QString error;
    if (file.exists()) {
        if (!file.open(QIODevice::ReadOnly)) error = tr("无法读取外观设置：%1").arg(file.errorString());
        else {
            data = file.readAll();
            if (file.error() != QFileDevice::NoError) error = tr("无法读取外观设置：%1").arg(file.errorString());
            else if (data.isEmpty()) error = tr("外观设置格式无效");
        }
    }
    emit appearancePreferencesLoaded(data, error);
}
void LibraryWorker::saveAppearancePreferences(const QString &path, const QByteArray &data, int generation)
{
    if (generation != m_appearanceGeneration.load() || generation == m_savedAppearanceGeneration) return;
    QString error;
    if (!QDir().mkpath(QFileInfo(path).absolutePath())) error = tr("无法创建外观设置目录");
    else {
        QSaveFile file(path);
        if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size()) error = tr("无法保存外观设置：%1").arg(file.errorString());
        else if (generation != m_appearanceGeneration.load()) { file.cancelWriting(); return; }
        else if (!file.commit()) error = tr("无法保存外观设置：%1").arg(file.errorString());
        else m_savedAppearanceGeneration = generation;
    }
    emit appearancePreferencesSaved(data, generation, error);
}
