#pragma once
#include <QJsonObject>
#include <QMetaType>
#include <atomic>
#include <memory>

struct McpWork {
    qint64 operation = 0;
    QString tool;
    QJsonObject arguments;
    std::shared_ptr<std::atomic_bool> cancelled;
};
Q_DECLARE_METATYPE(McpWork)
