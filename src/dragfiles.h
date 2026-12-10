#pragma once
#include "mediatransfertypes.h"
#include <functional>

namespace DragFiles {
void clean(const QString &root);
void discard(const QString &directory, const QString &root);
PreparedDrag prepare(const QString &root, const std::function<ExportResult(const QString &)> &copy,
                     const std::function<bool()> &cancelled);
}
