#include "mcpendpoint.h"
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QLocalSocket>
#include <QProcess>
#include <QStandardPaths>
#include <QTimer>
#include <atomic>
#include <cstdio>
#include <thread>
#ifdef Q_OS_WIN
#include <qt_windows.h>
#include <fcntl.h>
#include <io.h>
#else
#include <poll.h>
#include <unistd.h>
#endif

// stdout is exclusively MCP JSON-RPC. The desktop owns the library and protocol.
int main(int argc, char **argv)
{
    QCoreApplication app(argc,argv);
    app.setApplicationName("Asteria");
    app.setOrganizationName("Asteria");
    app.setApplicationVersion(ASTERIA_VERSION);
    QCommandLineParser parser;
    parser.setApplicationDescription("Asteria local MCP stdio server");
    parser.addHelpOption(); parser.addVersionOption();
    QCommandLineOption library("library","Library directory","directory",
        QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)).filePath("library"));
    parser.addOption(library); parser.process(app);
#ifdef Q_OS_WIN
    _setmode(_fileno(stdout),_O_BINARY);
#endif
    QLocalSocket socket;
    socket.setReadBufferSize(8*1024*1024);
    QTimer retry; retry.setInterval(100);
    QElapsedTimer elapsed; elapsed.start();
    std::atomic_bool running{true};
    std::atomic_int queuedInput{0};
    std::thread reader;
    bool launched = false, connected = false;
    const auto failure = [&](const QString &message) {
        fprintf(stderr,"Asteria MCP: %s\n",qPrintable(message));
        app.exit(EXIT_FAILURE);
    };
    QObject::connect(&socket,&QLocalSocket::readyRead,&app,[&] {
        const auto bytes = socket.readAll();
        if (fwrite(bytes.constData(),1,size_t(bytes.size()),stdout) != size_t(bytes.size()) || fflush(stdout) != 0)
            failure("Cannot write stdout");
    });
    QObject::connect(&socket,&QLocalSocket::disconnected,&app,[&] {
        if (connected) failure("Desktop connection closed");
    });
    QObject::connect(&socket,&QLocalSocket::connected,&app,[&] {
        retry.stop(); connected = true;
        reader = std::thread([&] {
            char bytes[16384];
            while (running.load()) {
#ifdef Q_OS_WIN
                const auto input = GetStdHandle(STD_INPUT_HANDLE);
                DWORD available = 0;
                if (GetFileType(input) == FILE_TYPE_PIPE) {
                    if (!PeekNamedPipe(input,nullptr,0,nullptr,&available,nullptr)) break;
                    if (!available) { std::this_thread::sleep_for(std::chrono::milliseconds(10)); continue; }
                }
                DWORD count = 0;
                if (!ReadFile(input,bytes,available ? qMin<DWORD>(available,sizeof(bytes)) : sizeof(bytes),&count,nullptr) || !count) break;
#else
                pollfd input{STDIN_FILENO,POLLIN,0};
                if (poll(&input,1,100) <= 0) continue;
                const auto count = ::read(STDIN_FILENO,bytes,sizeof(bytes));
                if (count <= 0) break;
#endif
                if (queuedInput.fetch_add(int(count)) + int(count) > 8*1024*1024) {
                    QMetaObject::invokeMethod(&app,[&] { failure("Input queue limit exceeded"); },Qt::QueuedConnection);
                    return;
                }
                QMetaObject::invokeMethod(&app,[&,chunk=QByteArray(bytes,int(count))] {
                    queuedInput.fetch_sub(int(chunk.size()));
                    if (socket.bytesToWrite()+chunk.size() > 8*1024*1024) failure("Input queue limit exceeded");
                    else socket.write(chunk);
                },Qt::QueuedConnection);
            }
            if (running.load()) QMetaObject::invokeMethod(&app,&QCoreApplication::quit,Qt::QueuedConnection);
        });
    });
    QObject::connect(&retry,&QTimer::timeout,&app,[&] {
        if (elapsed.elapsed() >= 10000) { retry.stop(); failure("Cannot connect to Asteria. Check the library path and whether the desktop can open it."); return; }
        if (socket.state() == QLocalSocket::ConnectingState) return;
        if (!launched && elapsed.elapsed() >= 200) {
            launched = true;
            const auto executable = QDir(app.applicationDirPath()).filePath(
#ifdef Q_OS_WIN
                "Asteria.exe"
#else
                "Asteria"
#endif
            );
            QProcess desktop;
            desktop.setProgram(executable);
            desktop.setArguments({"--library",parser.value(library)});
            desktop.setStandardInputFile(QProcess::nullDevice());
            desktop.setStandardOutputFile(QProcess::nullDevice());
            desktop.setStandardErrorFile(QProcess::nullDevice());
            if (!desktop.startDetached()) {
                retry.stop(); failure("Cannot start the matching Asteria desktop"); return;
            }
        }
        socket.abort(); socket.connectToServer(mcpEndpoint(parser.value(library)));
    });
    retry.start();
    socket.connectToServer(mcpEndpoint(parser.value(library)));
    const int status = app.exec();
    connected = false;
    retry.stop();
    socket.abort();
    running.store(false);
    if (reader.joinable()) {
#ifdef Q_OS_WIN
        // Cancel repeatedly to cover the race between the flag check and ReadFile.
        while (WaitForSingleObject(reader.native_handle(),20) == WAIT_TIMEOUT)
            CancelSynchronousIo(reader.native_handle());
#endif
        reader.join();
    }
    return status;
}
