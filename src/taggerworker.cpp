#include "taggerworker.h"
#include "taggerfiles.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QThread>
#include <QElapsedTimer>

TaggerWorker::~TaggerWorker()=default;
void TaggerWorker::cancelRun(){QMutexLocker lock(&m_engineMutex);if(m_engine)m_engine->cancel();}
void TaggerWorker::loadPreferences(const QString &path)
{
    TaggerPreferences value;value.directory=QFileInfo(path).absoluteDir().filePath("models");QString error;
    QFile file(path);
    if(file.exists()){
        if(!file.open(QIODevice::ReadOnly)||file.size()>65536)error=tr("无法读取人工智能设置");
        else try{
            const auto document=QJsonDocument::fromJson(file.readAll());const auto object=document.object();
            const auto model=object.value("model"),directory=object.value("directory"),enabled=object.value("enabled");
            if(!document.isObject()||object.value("version").toInt()!=1||!enabled.isBool()||!model.isString()
               ||!directory.isString()||!QDir::isAbsolutePath(directory.toString())
               ||!object.value("chineseTags").isBool())throw std::runtime_error("格式无效");
            TaggerModels::find(model.toString());value={enabled.toBool(),model.toString(),QDir::cleanPath(directory.toString()),object.value("chineseTags").toBool()};
        }catch(const std::exception &){error=tr("人工智能设置无效，已使用默认值");}
    }
    emit preferencesLoaded(value,error);
}
void TaggerWorker::savePreferences(const QString &path,const TaggerPreferences &preferences)
{
    QString error;
    if(!QDir().mkpath(QFileInfo(path).absolutePath()))error=tr("无法创建设置目录");
    else{
        QSaveFile file(path);const auto data=QJsonDocument(QJsonObject{{"version",1},{"enabled",preferences.enabled},
            {"model",preferences.model},{"directory",preferences.directory},{"chineseTags",preferences.chineseTags}}).toJson(QJsonDocument::Compact);
        if(!file.open(QIODevice::WriteOnly)||file.write(data)!=data.size()||!file.commit())error=tr("无法保存人工智能设置：%1").arg(file.errorString());
    }
    emit preferencesSaved(preferences,error);
}
void TaggerWorker::prepare(const TaggerPreferences &preferences,TaggerTask task,int operation,const TaggerCancellation &cancel)
{
    QString device,error;
    const auto cancelled=[&]{return cancel->load()||QThread::currentThread()->isInterruptionRequested();};
    try{
        const auto &model=TaggerModels::find(preferences.model);
        QElapsedTimer updates;updates.start();QString lastStage;
        const auto path=TaggerFiles::ensure(model,preferences.directory,cancelled,
            [&](const QString &stage,qint64 done,qint64 total){
                if(stage!=lastStage||done==total||updates.elapsed()>=50){
                    lastStage=stage;updates.restart();
                    constexpr qint64 MiB=1024*1024;
                    const auto units=(total+MiB-1)/MiB;
                    emit advanced(stage+tr(" · MiB"),done==total?units:done/MiB,units,operation);
                }
            });
        if(task!=TaggerTask::Download&&!cancelled()){
            if(preferences.chineseTags && task!=TaggerTask::Rating){
                emit advanced(tr("加载中文标签词典"),0,0,operation);
                m_translation=std::make_unique<TagTranslation>();
            }
            emit advanced(tr("加载模型 · %1").arg(model.label),0,0,operation);
            auto engine=std::make_unique<TaggerEngine>(model,path);
            device=engine->device();
            QMutexLocker lock(&m_engineMutex);if(!cancelled())m_engine=std::move(engine);
        }
    }catch(const std::exception &e){error=QString::fromUtf8(e.what());}
    emit prepared(device,error,operation);
}
void TaggerWorker::predict(const TaggerTarget &file,TaggerTask task,int operation,const TaggerCancellation &cancel)
{
    TaggerResult result;QString error;
    try{
        if(!m_engine)throw std::runtime_error("模型尚未加载");
        result=m_engine->predict(file.path,[&]{return cancel->load()||QThread::currentThread()->isInterruptionRequested();},task==TaggerTask::Rating);
        if(m_translation)result.tags=m_translation->translate(result.tags,[&]{return cancel->load()||QThread::currentThread()->isInterruptionRequested();});
        if(task!=TaggerTask::Rating && result.tags.isEmpty())throw std::runtime_error("模型未生成标签，文件未修改");
    }catch(const std::exception &e){error=QString::fromUtf8(e.what());}
    emit predicted(file.id,result,error,operation);
}
void TaggerWorker::release(int operation)
{
    {QMutexLocker lock(&m_engineMutex);m_engine.reset();}
    m_translation.reset();
    emit released(operation);
}
