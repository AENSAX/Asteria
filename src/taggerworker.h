#pragma once
#include "taggerengine.h"
#include "tagtranslation.h"
#include <QObject>
#include <QMutex>

class TaggerWorker : public QObject {
    Q_OBJECT
public:
    explicit TaggerWorker(QObject *parent=nullptr):QObject(parent){}
    ~TaggerWorker() override;
    void cancelRun();
public slots:
    void loadPreferences(const QString &path);
    void savePreferences(const QString &path,const TaggerPreferences &preferences);
    void prepare(const TaggerPreferences &preferences, TaggerTask task, int operation, const TaggerCancellation &cancel);
    void predict(const TaggerTarget &file,TaggerTask task,int operation,const TaggerCancellation &cancel);
    void release(int operation);
signals:
    void preferencesLoaded(const TaggerPreferences &preferences,const QString &error);
    void preferencesSaved(const TaggerPreferences &preferences,const QString &error);
    void advanced(const QString &stage,qint64 done,qint64 total,int operation);
    void prepared(const QString &device,const QString &error,int operation);
    void predicted(qint64 postId,const TaggerResult &result,const QString &error,int operation);
    void released(int operation);
private:
    QMutex m_engineMutex;
    std::unique_ptr<TaggerEngine> m_engine;
    std::unique_ptr<TagTranslation> m_translation;
};
