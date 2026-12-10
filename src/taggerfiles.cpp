#include "taggerfiles.h"
#include <QCryptographicHash>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSaveFile>
#include <QTimer>
#include <memory>
#include <stdexcept>

namespace {
[[noreturn]] void fail(const QString &message){throw std::runtime_error(message.toUtf8().constData());}
bool verified(const QString &path,const TaggerAsset &asset,const std::function<bool()> &cancelled)
{
    QFile file(path);
    if(!file.open(QIODevice::ReadOnly) || file.size()!=asset.bytes) return false;
    QCryptographicHash hash(QCryptographicHash::Sha256);
    while(!file.atEnd()) {
        if(cancelled()) fail(QStringLiteral("已取消"));
        const auto bytes=file.read(1024*1024);
        if(bytes.isEmpty()&&file.error()!=QFileDevice::NoError) return false;
        hash.addData(bytes);
    }
    return hash.result().toHex()==asset.sha256;
}
void download(QNetworkAccessManager &network,const QUrl &url,const QString &path,const TaggerAsset &asset,
              const std::function<bool()> &cancelled,const std::function<void(qint64)> &progress)
{
    QSaveFile output(path);
    if(!output.open(QIODevice::WriteOnly)) fail(output.errorString());
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader,"Asteria");
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::NoLessSafeRedirectPolicy);
    request.setMaximumRedirectsAllowed(10);request.setTransferTimeout(30000);
    std::unique_ptr<QNetworkReply> reply(network.get(request));reply->setReadBufferSize(1024*1024);
    QEventLoop loop;QCryptographicHash hash(QCryptographicHash::Sha256);qint64 received=0;QString error;
    const auto drain=[&]{
        while(reply->bytesAvailable()>0&&error.isEmpty()){
            if(cancelled()){reply->abort();break;}
            const auto bytes=reply->read(1024*1024);received+=bytes.size();
            if(received>asset.bytes){error=QStringLiteral("下载内容超过预期大小");reply->abort();break;}
            if(output.write(bytes)!=bytes.size()){error=output.errorString();reply->abort();break;}
            hash.addData(bytes);progress(received);
        }
    };
    QObject::connect(reply.get(),&QNetworkReply::readyRead,&loop,drain);
    QObject::connect(reply.get(),&QNetworkReply::finished,&loop,&QEventLoop::quit);
    QTimer timer;timer.setInterval(50);
    QObject::connect(&timer,&QTimer::timeout,&loop,[&]{if(cancelled())reply->abort();});timer.start();
    if(!reply->isFinished())loop.exec();drain();
    if(cancelled())fail(QStringLiteral("已取消"));
    if(!error.isEmpty())fail(error);
    if(reply->error()!=QNetworkReply::NoError)fail(reply->errorString());
    if(received!=asset.bytes||hash.result().toHex()!=asset.sha256)fail(QStringLiteral("模型文件校验失败，请重试下载"));
    if(!output.commit())fail(output.errorString());
}
}
QString TaggerFiles::ensure(const TaggerModel &model,const QString &directory,
                            const std::function<bool()> &cancelled,const Progress &progress)
{
    if(cancelled())fail(QStringLiteral("已取消"));
    if(!QDir::isAbsolutePath(directory))fail(QStringLiteral("请选择绝对路径的模型目录"));
    const auto root=QDir(directory).filePath(model.key);
    for(const auto &path:{directory,root}){
        const QFileInfo info(path);
        if(info.isSymLink()||info.isJunction())fail(QStringLiteral("模型目录不能是符号链接或目录联接"));
    }
    if(!QDir().mkpath(root))fail(QStringLiteral("无法创建模型目录"));
    qint64 total=0,offset=0;for(const auto &asset:model.assets)total+=asset.bytes;
    QNetworkAccessManager network;
    for(const auto &asset:model.assets){
        const auto path=QDir(root).filePath(asset.localName);
        if(QFileInfo(path).isSymLink()||QFileInfo(path).isJunction())fail(QStringLiteral("模型文件不能是链接"));
        progress(QStringLiteral("校验模型 · %1").arg(model.label),offset,total);
        if(!verified(path,asset,cancelled)){
            download(network,QUrl("https://huggingface.co/"+model.repository+"/resolve/"+model.revision+"/"+asset.remoteName),path,asset,cancelled,
                [&](qint64 bytes){progress(QStringLiteral("下载模型 · %1").arg(model.label),offset+bytes,total);});
        }
        offset+=asset.bytes;progress(QStringLiteral("模型已下载 · %1").arg(model.label),offset,total);
    }
    return root;
}
