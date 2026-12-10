#pragma once
#include <QUrl>
#include <functional>
class QNetworkAccessManager;
class QTemporaryFile;
void downloadImage(QNetworkAccessManager &network, const QUrl &url, QTemporaryFile &output,
                   const std::function<bool()> &cancelled);
