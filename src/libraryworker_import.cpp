#include "libraryworker.h"
#include "librarystore.h"
#include "imagedrop.h"
#include "imagedownload.h"
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QNetworkAccessManager>
#include <QRegularExpression>
#include <QSet>
#include <QTemporaryFile>
#include <QThread>
#include <stdexcept>

void LibraryWorker::importFiles(const QList<ImportSource> &sources, const QString &taskId)
{
    ImportBatchResult result;
    int processed = 0;
    QSet<qint64> duplicates;
    QElapsedTimer updates; updates.start();
    QList<ImportItemResult> items;
    const auto flush = [&] {
        if (items.isEmpty()) return;
        emit importItemsFinished(items, taskId);
        emit importProgress(processed, int(sources.size()), taskId);
        items.clear(); updates.restart();
    };
    std::unique_ptr<QNetworkAccessManager> network;
    const auto cancelled = [this] {
        return m_importCancelled.load() || QThread::currentThread()->isInterruptionRequested();
    };
    for (const auto &source : sources) {
        if (cancelled()) { result.cancelled = true; break; }
        const auto &url = source.url;
        try {
            if (!m_store) throw std::runtime_error("收藏库尚未就绪");
            if (!result.importTaskId) {
                result.importTaskId = m_store->createImportTask();
                emit importTaskAllocated(result.importTaskId, taskId);
            }
            const auto page = ImageDrop::isWebUrl(source.sourcePage) ? source.sourcePage.toString(QUrl::FullyEncoded) : QString{};
            ImportOutcome outcome;
            if (url.isLocalFile()) {
                outcome = m_store->importImage(url.toLocalFile(), result.importTaskId, page);
            } else {
                if (!ImageDrop::isWebUrl(url)) throw std::runtime_error("只支持 HTTP/HTTPS 图片网址");
                auto name = url.fileName();
                name.replace(QRegularExpression(QStringLiteral("[<>:\"/\\\\|?*\\x00-\\x1f]")), "_");
                if (name.isEmpty()) name = QStringLiteral("image");
                if (source.preparedUrl.isLocalFile() && QFileInfo::exists(source.preparedUrl.toLocalFile())) {
                    outcome = m_store->importImage(source.preparedUrl.toLocalFile(), result.importTaskId, page, name);
                } else {
                    QTemporaryFile download(QDir(m_directory).filePath("staging/web-XXXXXX"));
                    if (!download.open()) throw std::runtime_error(download.errorString().toUtf8().constData());
                    if (!network) network = std::make_unique<QNetworkAccessManager>();
                    downloadImage(*network, url, download, cancelled);
                    outcome = m_store->importImage(download.fileName(), result.importTaskId, page, name);
                }
            }
            if (outcome.added) ++result.imported;
            else { ++result.duplicates; duplicates.insert(outcome.postId); }
            items.append({processed, outcome.added ? ImportStatus::Added : ImportStatus::Duplicate, {}});
        } catch (const std::exception &error) {
            if (cancelled()) { result.cancelled = true; break; }
            ++result.failed;
            // Preview files belong to the current workspace, not a reusable retry record.
            result.failedSources.append({source.url,source.sourcePage,{}});
            const auto message = QString::fromUtf8(error.what());
            items.append({processed, ImportStatus::Failed, message});
            if (result.errors.size() < 50)
                result.errors.append(QStringLiteral("%1：%2").arg(url.isLocalFile() ? QFileInfo(url.toLocalFile()).fileName() : url.toDisplayString(),message));
        }
        ++processed;
        if (items.size() >= ImportLimits::ResultBatch || updates.elapsed() >= ImportLimits::UpdateIntervalMs) flush();
    }
    flush();
    result.duplicateIds = duplicates.values();
    if (result.cancelled) result.errors.append(QStringLiteral("导入已取消"));
    if (result.failed > result.errors.size()) result.errors.append(QStringLiteral("另有 %1 个文件导入失败").arg(result.failed - result.errors.size()));
    m_knownTotal = -1;
    emit importFinished(result, taskId);
}
