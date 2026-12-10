#include "librarycontroller.h"
#include "appearancesettings.h"
#include "localmcpserver.h"

#include <QCommandLineParser>
#include <QDir>
#include <QApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QScopeGuard>
#include <QStandardPaths>

#include <cstdlib>

#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setQuitOnLastWindowClosed(false);
    QGuiApplication::setApplicationName(QStringLiteral("Asteria"));
    QGuiApplication::setApplicationVersion(QStringLiteral(ASTERIA_VERSION));
    QGuiApplication::setOrganizationName(QStringLiteral("Asteria"));
    QGuiApplication::setWindowIcon(QIcon(QStringLiteral(":/resources/icons/app.ico")));
    QQuickWindow::setTextRenderType(QQuickWindow::NativeTextRendering);

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Asteria 本地媒体收藏库"));
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption libraryOption(QStringLiteral("library"),
        QStringLiteral("收藏库目录"), QStringLiteral("directory"),
        QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation))
            .filePath(QStringLiteral("library")));
    parser.addOption(libraryOption);
    parser.process(app);

#ifdef Q_OS_WIN
    // Presence only: multiple libraries remain usable, but setup/uninstall must wait.
    const HANDLE applicationMarker = CreateMutexW(nullptr, FALSE, L"Local\\Asteria.Application");
    if (!applicationMarker)
        return EXIT_FAILURE;
    const auto releaseMarker = qScopeGuard([applicationMarker] { CloseHandle(applicationMarker); });
#endif

    LibraryController library(parser.value(libraryOption), nullptr,
        QDir(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation)).filePath(QStringLiteral("window.json")),
        QDir(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation)).filePath(QStringLiteral("ai.json")));
    auto *appearance = library.createAppearanceSettings(QDir(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation))
        .filePath(QStringLiteral("appearance.json")));
    LocalMcpServer mcp(parser.value(libraryOption), &library);
    QQmlApplicationEngine engine;
    engine.setInitialProperties({{QStringLiteral("library"), QVariant::fromValue(&library)},
                                {QStringLiteral("appearance"), QVariant::fromValue(appearance)}});
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed,
                     &app, [] { QCoreApplication::exit(EXIT_FAILURE); },
                     Qt::QueuedConnection);
    engine.loadFromModule("Asteria", "Main");

    return app.exec();
}
