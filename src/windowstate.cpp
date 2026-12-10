#include "windowstate.h"
#include "libraryworker.h"
#include <QScreen>
#include <QGuiApplication>

WindowState::WindowState(QString path, LibraryWorker *worker, QObject *parent)
    : QObject(parent), m_path(std::move(path)), m_worker(worker)
{
    m_timer.setSingleShot(true); m_timer.setInterval(300);
    connect(this, &WindowState::loadRequested, worker, &LibraryWorker::loadWindowPreferences);
    connect(this, &WindowState::saveRequested, worker, &LibraryWorker::saveWindowPreferences);
    connect(&m_timer, &QTimer::timeout, this, [this] { emit saveRequested(m_path, m_value, m_generation); });
    connect(worker, &LibraryWorker::windowPreferencesLoaded, this, [this](const WindowPreferences &value, const QString &warning) {
        m_value = value;
        restore(); m_ready = true; emit readyChanged();
        if (!warning.isEmpty()) emit errorOccurred(warning);
    });
    connect(worker, &LibraryWorker::windowPreferencesSaved, this, [this](int generation, const QString &error) {
        if (generation != m_generation) return;
        m_pending = !error.isEmpty();
        if (!error.isEmpty()) emit errorOccurred(error);
    });
    // The queued request is delivered when the existing library thread starts.
    emit loadRequested(m_path);
}
void WindowState::attach(QWindow *window)
{
    if (m_window == window) return;
    if (m_window) disconnect(m_window, nullptr, this, nullptr);
    m_window = window;
    if (!window) return;
    // Read the settled geometry/state after native move/maximize notifications.
    connect(window, &QWindow::xChanged, this, &WindowState::remember, Qt::QueuedConnection);
    connect(window, &QWindow::yChanged, this, &WindowState::remember, Qt::QueuedConnection);
    connect(window, &QWindow::widthChanged, this, &WindowState::remember, Qt::QueuedConnection);
    connect(window, &QWindow::heightChanged, this, &WindowState::remember, Qt::QueuedConnection);
    connect(window, &QWindow::windowStateChanged, this, &WindowState::remember, Qt::QueuedConnection);
    if (m_ready) restore();
}
void WindowState::restore()
{
    if (!m_window) return;
    m_restoring = true;
    const auto screens = QGuiApplication::screens();
    QList<QRect> workAreas;
    for (const auto screen : screens) workAreas.append(screen->availableGeometry());
    const auto geometry = restoredWindowGeometry(m_value, workAreas, m_window->minimumSize(), screens.indexOf(m_window->screen()));
    for (const auto screen : screens)
        if (screen->availableGeometry().contains(geometry.topLeft())) { m_window->setScreen(screen); break; }
    m_window->setGeometry(geometry);
    m_window->setWindowState(m_value.maximized ? Qt::WindowMaximized : Qt::WindowNoState);
    m_restoring = false;
}
void WindowState::remember()
{
    if (!m_ready || m_restoring || !m_window || !m_window->isVisible()) return;
    const auto state = m_window->windowState();
    if (state == Qt::WindowMinimized || state == Qt::WindowFullScreen) return;
    auto next = m_value;
    next.maximized = state == Qt::WindowMaximized;
    if (state == Qt::WindowNoState) {
        next.size = m_window->size().expandedTo(m_window->minimumSize());
        next.position = m_window->position();
    }
    if (next == m_value) return;
    m_value = next; m_pending = true;
    m_worker->setWindowPreferencesGeneration(++m_generation);
    m_timer.start();
}
void WindowState::flush()
{
    // A final resize can precede Qt's queued width/height notifications.
    remember();
    m_timer.stop();
    if (!m_pending) return;
    m_pending = false;
    QMetaObject::invokeMethod(m_worker, [this] { m_worker->saveWindowPreferences(m_path, m_value, m_generation); }, Qt::BlockingQueuedConnection);
}
