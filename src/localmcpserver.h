#pragma once
#include "mcpwork.h"
#include <QHash>
#include <QJsonValue>
#include <QLocalServer>
#include <QLocalSocket>
#include <QPointer>

class LibraryController;
class LocalMcpServer : public QObject {
    Q_OBJECT
public:
    LocalMcpServer(const QString &directory, LibraryController *library, QObject *parent = nullptr);
    ~LocalMcpServer() override;
private:
    struct Session { QByteArray buffer; bool initialized = false, ready = false; };
    struct Pending {
        QPointer<QLocalSocket> peer;
        QJsonValue id;
        std::shared_ptr<std::atomic_bool> cancelled;
    };
    void read(QLocalSocket *peer);
    void dispatch(QLocalSocket *peer, const QJsonObject &request);
    void send(QLocalSocket *peer, const QJsonValue &id, const QJsonObject &result);
    void error(QLocalSocket *peer, const QJsonValue &id, int code, const QString &message);
    void write(QLocalSocket *peer, const QJsonObject &message);
    void disconnect(QLocalSocket *peer);
    QLocalServer m_server;
    QHash<QLocalSocket*,Session> m_sessions;
    QHash<qint64,Pending> m_pending;
    LibraryController *m_library;
    QString m_endpoint;
    qint64 m_serial = 0;
    bool m_attempted = false;
};
