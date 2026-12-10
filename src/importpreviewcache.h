#pragma once

#include "importtypes.h"
#include <QHash>
#include <QQueue>
#include <QSet>
#include <QVariantMap>
#include <functional>
#include <memory>

class QNetworkAccessManager;
class QTemporaryDir;

// Owned and used only by ImportScanner::run(). No database or UI state.
class ImportPreviewCache {
public:
    ImportPreviewCache();
    ~ImportPreviewCache();
    bool contains(int row) const;
    QVariantMap load(int row, const ImportSource &source, QNetworkAccessManager &network,
                     const std::function<bool()> &cancelled);
    QUrl pinDownload(int row);
    void releasePins();
    QList<int> evict(int currentRow, int focusedRow);
    void clear();
private:
    struct Entry {
        QVariantMap preview;
        QString thumbnail, download;
        qint64 bytes = 0;
    };
    std::unique_ptr<QTemporaryDir> m_directory;
    QHash<int, Entry> m_entries;
    QQueue<int> m_lru;
    QSet<int> m_pinned;
    qint64 m_bytes = 0;
};
