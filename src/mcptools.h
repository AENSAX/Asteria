#pragma once
#include <QJsonArray>
#include "mcpwork.h"
class LibraryStore;

namespace McpTools {
QJsonArray definitions();
bool isWrite(const QString &tool);
QJsonObject execute(LibraryStore &store, const McpWork &work);
QJsonObject error(const QString &message);
}
