#include "localmcpserver.h"
#include "librarycontroller.h"
#include "mcpendpoint.h"
#include "mcptools.h"
#include <QJsonDocument>
#include <QJsonArray>

namespace {
constexpr qsizetype MaximumMessage = 8 * 1024 * 1024;
bool sameId(const QJsonValue &a, const QJsonValue &b) { return a.type() == b.type() && a == b; }
}

LocalMcpServer::LocalMcpServer(const QString &directory, LibraryController *library, QObject *parent)
    : QObject(parent), m_library(library), m_endpoint(mcpEndpoint(directory))
{
    m_server.setSocketOptions(QLocalServer::UserAccessOption);
    const auto listen = [this] {
        if (m_attempted || !m_library->ready()) return;
        m_attempted = true;
        if (!m_server.listen(m_endpoint)) qWarning().noquote() << "MCP:" << m_server.errorString();
    };
    connect(library,&LibraryController::stateChanged,this,listen);
    listen();
    connect(&m_server,&QLocalServer::newConnection,this,[this] {
        while (auto peer = m_server.nextPendingConnection()) {
            if (m_sessions.size() >= 8) { peer->disconnectFromServer(); peer->deleteLater(); continue; }
            peer->setReadBufferSize(MaximumMessage);
            m_sessions.insert(peer,{});
            connect(peer,&QLocalSocket::readyRead,this,[this,peer] { read(peer); });
            connect(peer,&QLocalSocket::disconnected,this,[this,peer] { disconnect(peer); });
            read(peer);
        }
    });
    connect(library,&LibraryController::mcpCompleted,this,[this](qint64 operation,const QJsonObject &result) {
        const auto found = m_pending.find(operation);
        if (found == m_pending.end()) return;
        const auto pending = found.value();
        m_pending.erase(found);
        if (pending.peer) send(pending.peer,pending.id,result);
    });
}

LocalMcpServer::~LocalMcpServer()
{
    for (const auto &pending : m_pending) pending.cancelled->store(true);
    m_server.close();
    for (auto peer : m_sessions.keys()) QObject::disconnect(peer,nullptr,this,nullptr);
}

void LocalMcpServer::disconnect(QLocalSocket *peer)
{
    m_sessions.remove(peer);
    for (auto it = m_pending.begin(); it != m_pending.end();) {
        if (it->peer == peer) { it->cancelled->store(true); it = m_pending.erase(it); }
        else ++it;
    }
    peer->deleteLater();
}

void LocalMcpServer::write(QLocalSocket *peer, const QJsonObject &message)
{
    if (!peer || peer->state() != QLocalSocket::ConnectedState) return;
    const auto bytes = QJsonDocument(message).toJson(QJsonDocument::Compact) + '\n';
    if (peer->bytesToWrite() + bytes.size() > MaximumMessage) { peer->disconnectFromServer(); return; }
    peer->write(bytes);
}
void LocalMcpServer::send(QLocalSocket *peer, const QJsonValue &id, const QJsonObject &result)
{
    write(peer,{{"jsonrpc","2.0"},{"id",id},{"result",result}});
}
void LocalMcpServer::error(QLocalSocket *peer, const QJsonValue &id, int code, const QString &message)
{
    write(peer,{{"jsonrpc","2.0"},{"id",id},{"error",QJsonObject{{"code",code},{"message",message}}}});
}
void LocalMcpServer::read(QLocalSocket *peer)
{
    auto session = m_sessions.find(peer);
    if (session == m_sessions.end()) return;
    session->buffer += peer->readAll();
    if (session->buffer.size() > MaximumMessage) { peer->disconnectFromServer(); return; }
    while ((session = m_sessions.find(peer)) != m_sessions.end()) {
        auto &buffer = session->buffer;
        const auto newline = buffer.indexOf('\n');
        if (newline < 0) break;
        const auto line = buffer.left(newline).trimmed();
        buffer.remove(0,newline+1);
        if (line.isEmpty()) continue;
        QJsonParseError parse;
        const auto document = QJsonDocument::fromJson(line,&parse);
        if (parse.error != QJsonParseError::NoError) error(peer,QJsonValue::Null,-32700,"Parse error");
        else if (!document.isObject()) error(peer,QJsonValue::Null,-32600,"Invalid request");
        else dispatch(peer,document.object());
    }
}

void LocalMcpServer::dispatch(QLocalSocket *peer, const QJsonObject &request)
{
    const auto id = request.value("id");
    const auto method = request.value("method").toString();
    if (request.value("jsonrpc") != "2.0" || method.isEmpty()
        || (request.contains("id") && !id.isString() && !id.isDouble())
        || (request.contains("params") && !request.value("params").isObject())) {
        error(peer,QJsonValue::Null,-32600,"Invalid request"); return;
    }
    const auto params = request.value("params").toObject();
    auto &session = m_sessions[peer];
    if (!request.contains("id")) {
        if (method == "notifications/initialized" && session.initialized) session.ready = true;
        if (method == "notifications/cancelled")
            for (const auto &pending : m_pending)
                if (pending.peer == peer && sameId(pending.id,params.value("requestId"))) pending.cancelled->store(true);
        return;
    }
    if (method == "ping") { send(peer,id,{}); return; }
    if (method == "initialize") {
        if (session.initialized || !params.value("protocolVersion").isString()) {
            error(peer,id,-32602,"Invalid initialization"); return;
        }
        const QStringList supported{"2025-11-25","2025-06-18","2025-03-26","2024-11-05"};
        const auto requested = params.value("protocolVersion").toString();
        session.initialized = true;
        send(peer,id,{{"protocolVersion",supported.contains(requested) ? requested : supported.first()},
            {"capabilities",QJsonObject{{"tools",QJsonObject{}}}},
            {"serverInfo",QJsonObject{{"name","Asteria"},{"version",ASTERIA_VERSION}}}});
        return;
    }
    if (!session.ready) { error(peer,id,-32000,"Initialize the MCP session first"); return; }
    if (method == "tools/list") { send(peer,id,{{"tools",McpTools::definitions()}}); return; }
    if (method != "tools/call") { error(peer,id,-32601,"Method not found"); return; }
    const auto name = params.value("name").toString();
    bool known = false;
    for (const auto &tool : McpTools::definitions()) if (tool.toObject().value("name") == name) known = true;
    if (!known || (params.contains("arguments") && !params.value("arguments").isObject())) {
        error(peer,id,-32602,"Invalid tool or arguments"); return;
    }
    if (m_pending.size() >= 64) { send(peer,id,McpTools::error("Too many pending requests")); return; }
    for (const auto &pending : m_pending)
        if (pending.peer == peer && sameId(pending.id,id)) { error(peer,id,-32600,"Duplicate request ID"); return; }
    auto arguments = params.value("arguments").toObject();
    if (QJsonDocument(arguments).toJson(QJsonDocument::Compact).size() > 256*1024) {
        send(peer,id,McpTools::error("Tool arguments exceed 256 KiB")); return;
    }
    if ((name == "get_file" || name == "view_file") && !arguments.contains("id"))
        arguments.insert("id",QString::number(m_library->selectedPostId()));
    McpWork work{++m_serial,name,arguments,std::make_shared<std::atomic_bool>(false)};
    m_pending.insert(work.operation,{peer,id,work.cancelled});
    m_library->executeMcp(work);
}
