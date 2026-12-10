#include "imagedownload.h"

#include "imagedrop.h"
#include <QEventLoop>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QTemporaryFile>
#include <QTimer>
#include <stdexcept>
#include <memory>

void downloadImage(QNetworkAccessManager &network, const QUrl &url, QTemporaryFile &output,
                   const std::function<bool()> &cancelled)
{
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("Asteria/0.1"));
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    request.setMaximumRedirectsAllowed(10);
    request.setTransferTimeout(30000);
    std::unique_ptr<QNetworkReply> reply(network.get(request));
    reply->setReadBufferSize(1024 * 1024);
    QEventLoop loop;
    QString writeError;
    const auto drain = [&] {
        while (reply->bytesAvailable() > 0 && writeError.isEmpty()) {
            const auto bytes = reply->read(1024 * 1024);
            if (output.write(bytes) != bytes.size()) {
                writeError = output.errorString();
                reply->abort();
            }
        }
    };
    QObject::connect(reply.get(), &QNetworkReply::readyRead, &loop, drain);
    QObject::connect(reply.get(), &QNetworkReply::finished, &loop, &QEventLoop::quit);
    QTimer cancellation;
    cancellation.setInterval(50);
    QObject::connect(&cancellation, &QTimer::timeout, &loop, [&] { if (cancelled()) reply->abort(); });
    cancellation.start();
    if (!reply->isFinished()) loop.exec();
    drain();
    if (cancelled()) throw std::runtime_error("导入已取消");
    if (!writeError.isEmpty()) throw std::runtime_error(writeError.toUtf8().constData());
    if (reply->error() != QNetworkReply::NoError)
        throw std::runtime_error(reply->errorString().toUtf8().constData());
    if (!ImageDrop::isWebUrl(reply->url())) throw std::runtime_error("图片网址无效");
    if (!output.flush()) throw std::runtime_error(output.errorString().toUtf8().constData());
    output.close();
}
