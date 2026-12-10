#pragma once
#include "taggertypes.h"
#include "collectionquery.h"
#include <QObject>
#include <QThread>
#include <QUrl>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>
class TaggerWorker;
class LibraryWorker;

class TaggerController : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("由应用创建")
    Q_PROPERTY(bool ready READ ready NOTIFY changed)
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY changed)
    Q_PROPERTY(bool chineseTags READ chineseTags WRITE setChineseTags NOTIFY changed)
    Q_PROPERTY(QString model READ model WRITE setModel NOTIFY changed)
    Q_PROPERTY(QString directory READ directory NOTIFY changed)
    Q_PROPERTY(QVariantList models READ models CONSTANT)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool saving READ saving NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
public:
    TaggerController(QString settingsPath, LibraryWorker *libraryWorker,QObject *parent=nullptr);
    ~TaggerController() override;
    bool ready()const{return m_ready;}
    bool enabled()const{return m_preferences.enabled;}
    bool chineseTags()const{return m_preferences.chineseTags;}
    QString model()const{return m_preferences.model;}
    QString directory()const{return m_preferences.directory;}
    QVariantList models()const;
    bool busy()const{return m_phase != Phase::Idle;}
    bool saving()const{return m_saving;}
    QString status()const{return m_status;}
    void setEnabled(bool enabled);
    void setChineseTags(bool chinese);
    void setModel(const QString &model);
    Q_INVOKABLE void setDirectory(const QUrl &directory);
    Q_INVOKABLE void downloadModel();
    Q_INVOKABLE void cancel();
    Q_INVOKABLE void confirmGeneration();
    Q_INVOKABLE void rejectGeneration();
    void generate(const PostRanges &ranges,int queryGeneration,TaggerTask task);
    void shutdown();
signals:
    void changed();
    void errorOccurred(const QString &message);
    void confirmationRequested(int images,int skipped,bool rating);
    void taskStarted(const QString &title);
    void taskProgress(const QString &stage,qint64 done,qint64 total);
    void taskFinished(const QString &message,const QString &severity,const QString &details);
    void metadataUpdated();
    void prepareRequested(const PostRanges &ranges,int queryGeneration,bool ratingOnly,int operation,const TaggerCancellation &cancel);
    void applyRatingRequested(const TaggerTarget &target,const QString &rating,int operation,const TaggerCancellation &cancel);
    void applyRequested(const TaggerTarget &target,const QStringList &tags,bool overwrite,int operation,const TaggerCancellation &cancel);
private:
    enum class Phase { Idle, Selection, Confirmation, Loading, Predicting, Applying, Releasing };
    bool canConfigure() const;
    bool accepts(Phase phase, int operation) const;
    bool acceptsFile(Phase phase, qint64 id, int operation) const;
    void begin(TaggerTask mode);
    void complete();
    void fileFailed(const QString &error);
    void save();
    void startEngine();
    void next();
    void finish(const QString &error={});
    void progress(const QString &stage,qint64 done,qint64 total);
    QString m_path,m_status,m_device,m_fatalError;
    TaggerPreferences m_preferences,m_saved;
    TaggerPlan m_plan;
    QStringList m_errors;
    int m_operation=0,m_current=0,m_done=0,m_failed=0;
    Phase m_phase = Phase::Idle;
    TaggerTask m_mode = TaggerTask::Download;
    bool m_ready = false, m_saving = false, m_started = false, m_stopping = false;
    TaggerCancellation m_cancel;
    QThread m_thread;
    TaggerWorker *m_worker;
};
