#pragma once
#include "librarytypes.h"
#include <QImage>
#include <atomic>
#include <memory>
using TransferCancellation = std::shared_ptr<std::atomic_bool>;
struct PreparedDrag {
    QList<QUrl> urls;
    QString directory;
    ExportResult result;
};
Q_DECLARE_METATYPE(PreparedDrag)
