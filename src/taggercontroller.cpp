#include "taggercontroller.h"
#include "taggerworker.h"
#include "libraryworker.h"
#include <QDir>
#include <exception>
#include <utility>

TaggerController::TaggerController(QString path, LibraryWorker *libraryWorker, QObject *parent)
    : QObject(parent), m_path(std::move(path)), m_worker(new TaggerWorker)
{
    qRegisterMetaType<TaggerPreferences>();
    qRegisterMetaType<TaggerCancellation>();
    qRegisterMetaType<TaggerTarget>();
    qRegisterMetaType<TaggerPlan>();
    qRegisterMetaType<TaggerResult>();
    m_worker->moveToThread(&m_thread);
    connect(&m_thread, &QThread::finished, m_worker, &QObject::deleteLater);
    connect(m_worker, &TaggerWorker::preferencesLoaded, this, [this](const TaggerPreferences &value, const QString &error) {
        if (m_stopping) return;
        m_preferences = m_saved = value;
        m_ready = true;
        emit changed();
        if (!error.isEmpty()) emit errorOccurred(error);
    });
    connect(m_worker, &TaggerWorker::preferencesSaved, this, [this](const TaggerPreferences &value, const QString &error) {
        if (m_stopping) return;
        m_saving = false;
        if (error.isEmpty()) {
            const bool prepareModel = value.enabled && (!m_saved.enabled || value.model != m_saved.model || value.directory != m_saved.directory);
            m_saved = value;
            emit changed();
            if (prepareModel) downloadModel();
        } else {
            m_preferences = m_saved;
            emit changed();
            emit errorOccurred(error);
        }
    });
    connect(this, &TaggerController::prepareRequested, libraryWorker, &LibraryWorker::prepareTagging);
    connect(this, &TaggerController::applyRatingRequested, libraryWorker, &LibraryWorker::applyGeneratedRating);
    connect(this, &TaggerController::applyRequested, libraryWorker, &LibraryWorker::applyGeneratedTags);
    connect(libraryWorker, &LibraryWorker::taggingPrepared, this, [this](const TaggerPlan &plan, const QString &error, int operation) {
        if (!accepts(Phase::Selection, operation)) return;
        if (m_cancel->load()) { finish(); return; }
        if (!error.isEmpty()) { finish(error); return; }
        m_plan = plan;
        if (m_plan.files.isEmpty()) { finish(tr("选区中没有可打标的图片")); return; }
        if (m_mode == TaggerTask::Overwrite || m_mode == TaggerTask::Rating) {
            m_phase = Phase::Confirmation;
            emit confirmationRequested(int(plan.files.size()), plan.skipped, m_mode == TaggerTask::Rating);
        } else startEngine();
    });
    connect(m_worker, &TaggerWorker::advanced, this, [this](const QString &stage, qint64 done, qint64 total, int operation) {
        if (accepts(Phase::Loading, operation)) progress(stage, done, total);
    });
    connect(m_worker, &TaggerWorker::prepared, this, [this](const QString &device, const QString &error, int operation) {
        if (!accepts(Phase::Loading, operation)) return;
        if (m_cancel->load() || !error.isEmpty() || m_mode == TaggerTask::Download) { finish(error); return; }
        m_device = device;
        next();
    });
    connect(m_worker, &TaggerWorker::predicted, this, [this](qint64 id, const TaggerResult &result, const QString &error, int operation) {
        if (!acceptsFile(Phase::Predicting, id, operation)) return;
        if (m_cancel->load()) { finish(); return; }
        if (!error.isEmpty()) { fileFailed(error); return; }
        m_phase = Phase::Applying;
        if (m_mode == TaggerTask::Rating)
            emit applyRatingRequested(m_plan.files[m_current], result.rating, m_operation, m_cancel);
        else emit applyRequested(m_plan.files[m_current], result.tags, m_mode == TaggerTask::Overwrite, m_operation, m_cancel);
    });
    connect(libraryWorker, &LibraryWorker::generatedMetadataApplied, this, [this](qint64 id, const QString &error, int operation) {
        if (!acceptsFile(Phase::Applying, id, operation)) return;
        if (!error.isEmpty()) {
            if (m_cancel->load()) finish();
            else fileFailed(error);
            return;
        }
        ++m_done;
        ++m_current;
        next();
    });
    connect(m_worker, &TaggerWorker::released, this, [this](int operation) {
        if (accepts(Phase::Releasing, operation)) complete();
    });
    m_thread.setObjectName("Asteria local tagger");
    m_thread.start();
    const auto settingsPath = m_path;
    QMetaObject::invokeMethod(m_worker, [worker = m_worker, settingsPath] { worker->loadPreferences(settingsPath); }, Qt::QueuedConnection);
}
TaggerController::~TaggerController() { shutdown(); }
QVariantList TaggerController::models() const { return TaggerModels::options(); }
bool TaggerController::canConfigure() const { return m_ready && !busy() && !m_saving && !m_stopping; }
bool TaggerController::accepts(Phase phase, int operation) const
{
    return !m_stopping && m_operation == operation && m_phase == phase;
}
bool TaggerController::acceptsFile(Phase phase, qint64 id, int operation) const
{
    return accepts(phase, operation) && m_current < m_plan.files.size() && m_plan.files[m_current].id == id;
}
void TaggerController::save()
{
    m_saving = true;
    const auto value = m_preferences;
    const auto path = m_path;
    QMetaObject::invokeMethod(m_worker, [worker = m_worker, path, value] { worker->savePreferences(path, value); }, Qt::QueuedConnection);
    emit changed();
}
void TaggerController::setEnabled(bool value)
{
    if (!canConfigure() || value == enabled()) return;
    m_preferences.enabled = value;
    save();
}
void TaggerController::setChineseTags(bool value)
{
    if (!canConfigure() || value == chineseTags()) return;
    m_preferences.chineseTags = value;
    save();
}
void TaggerController::setModel(const QString &key)
{
    if (!canConfigure() || key == model()) return;
    try { TaggerModels::find(key); } catch (const std::exception &) { return; }
    m_preferences.model = key;
    save();
}
void TaggerController::setDirectory(const QUrl &url)
{
    if (!canConfigure()) return;
    if (!url.isLocalFile() || !QDir::isAbsolutePath(url.toLocalFile())) {
        emit errorOccurred(tr("请选择本地模型目录"));
        return;
    }
    const auto path = QDir::cleanPath(url.toLocalFile());
    if (path == directory()) return;
    m_preferences.directory = path;
    save();
}
void TaggerController::begin(TaggerTask mode)
{
    m_mode = mode;
    m_phase = mode == TaggerTask::Download ? Phase::Loading : Phase::Selection;
    m_cancel = std::make_shared<std::atomic_bool>(false);
    ++m_operation;
    m_plan = {};
    m_done = m_failed = m_current = 0;
    m_errors.clear();
    m_fatalError.clear();
    m_device.clear();
    m_started = false;
    m_status = tr("准备任务");
    emit changed();
}
void TaggerController::downloadModel()
{
    if (!canConfigure() || !enabled()) return;
    begin(TaggerTask::Download);
    if (!m_stopping) startEngine();
}
void TaggerController::generate(const PostRanges &ranges, int queryGeneration, TaggerTask task)
{
    if (!canConfigure() || !enabled() || task == TaggerTask::Download) return;
    begin(task);
    if (!m_stopping) emit prepareRequested(ranges, queryGeneration, task == TaggerTask::Rating, m_operation, m_cancel);
}
void TaggerController::startEngine()
{
    m_phase = Phase::Loading;
    m_started = true;
    const auto value = m_preferences;
    const auto token = m_cancel;
    const auto operation = m_operation;
    const auto task = m_mode;
    const bool inference = task != TaggerTask::Download;
    emit taskStarted(inference ? (task == TaggerTask::Rating ? tr("生成分级 · %1 张图片") : tr("生成标签 · %1 张图片")).arg(m_plan.files.size()) : tr("下载模型"));
    if (!accepts(Phase::Loading, operation)) return;
    QMetaObject::invokeMethod(m_worker, [worker = m_worker, value, task, operation, token] {
        worker->prepare(value, task, operation, token);
    }, Qt::QueuedConnection);
}
void TaggerController::confirmGeneration()
{
    if (m_stopping || m_phase != Phase::Confirmation) return;
    if (m_cancel->load()) finish();
    else startEngine();
}
void TaggerController::rejectGeneration() { if (m_phase == Phase::Confirmation) cancel(); }
void TaggerController::cancel()
{
    if (m_stopping || !busy() || !m_cancel) return;
    m_cancel->store(true);
    m_worker->cancelRun();
    m_status = tr("正在取消…");
    if (m_phase == Phase::Confirmation) finish();
    emit changed();
}
void TaggerController::progress(const QString &stage, qint64 done, qint64 total)
{
    if (m_status != stage) { m_status = stage; emit changed(); }
    emit taskProgress(stage, done, total);
}
void TaggerController::fileFailed(const QString &error)
{
    ++m_failed;
    if (m_errors.size() < 50) m_errors.append(m_plan.files[m_current].name + "：" + error);
    ++m_current;
    next();
}
void TaggerController::next()
{
    if (m_stopping) return;
    if (m_cancel->load() || m_current >= m_plan.files.size()) { finish(); return; }
    m_phase = Phase::Predicting;
    const auto target = m_plan.files[m_current];
    const auto token = m_cancel;
    const auto operation = m_operation;
    const auto task = m_mode;
    progress((task == TaggerTask::Rating ? tr("生成分级 · %1 / %2 · %3") : tr("生成标签 · %1 / %2 · %3")).arg(m_current + 1).arg(m_plan.files.size()).arg(m_device), m_current, m_plan.files.size());
    if (!accepts(Phase::Predicting, operation)) return;
    QMetaObject::invokeMethod(m_worker, [worker = m_worker, target, task, token, operation] {
        worker->predict(target, task, operation, token);
    }, Qt::QueuedConnection);
}
void TaggerController::finish(const QString &error)
{
    if (m_stopping || m_phase == Phase::Releasing) return;
    m_phase = Phase::Releasing;
    m_fatalError = error;
    const int operation = m_operation;
    QMetaObject::invokeMethod(m_worker, [worker = m_worker, operation] { worker->release(operation); }, Qt::QueuedConnection);
}
void TaggerController::complete()
{
    const bool cancelled = m_cancel->load();
    QString message;
    if (m_mode == TaggerTask::Download)
        message = cancelled ? tr("下载已取消") : m_fatalError.isEmpty() ? tr("模型已就绪") : tr("模型下载未完成");
    else {
        message = tr("已生成 %1 · 失败 %2 · 跳过 %3").arg(m_done).arg(m_failed).arg(m_plan.skipped);
        if (cancelled) message += tr(" · 已取消");
        else if (!m_fatalError.isEmpty()) message = (m_mode == TaggerTask::Rating ? tr("生成分级未完成 · ") : tr("生成标签未完成 · ")) + message;
    }
    if (!m_fatalError.isEmpty()) m_errors.prepend(m_fatalError);
    const auto severity = cancelled || m_failed || !m_fatalError.isEmpty() ? QStringLiteral("warning") : QStringLiteral("success");
    const auto details = m_errors.join('\n');
    const auto fatalError = m_fatalError;
    const bool presented = m_started, updated = m_done > 0;
    m_plan = {};
    m_cancel.reset();
    m_errors.clear();
    m_started = false;
    m_status = message;
    // Invalidation completes while still busy; terminal observers may then safely start another job.
    if (updated) emit metadataUpdated();
    m_phase = Phase::Idle;
    if (presented) emit taskFinished(message, severity, details);
    else if (!fatalError.isEmpty()) emit errorOccurred(fatalError);
    emit changed();
}
void TaggerController::shutdown()
{
    if (m_stopping) return;
    m_stopping = true;
    if (m_cancel) m_cancel->store(true);
    m_worker->cancelRun();
    if (m_thread.isRunning()) {
        QMetaObject::invokeMethod(m_worker, [worker = m_worker] { worker->release(-1); }, Qt::BlockingQueuedConnection);
        m_thread.quit();
        m_thread.wait();
    }
    m_plan = {};
    m_cancel.reset();
    m_phase = Phase::Idle;
}
