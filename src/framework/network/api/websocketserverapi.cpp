/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-CLA-applies
 *
 * MuseScore
 * Music Composition & Notation
 *
 * Copyright (C) 2024 MuseScore Limited and others
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 3 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */
#include "websocketserverapi.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHostAddress>
#include <QHttpHeaders>
#include <QRegularExpression>
#include <QTcpServer>
#include <QWebSocket>

#include <QtHttpServer/qabstracthttpserver.h>
#include <QtHttpServer/qhttpserver.h>
#include <QtHttpServer/qhttpserverrequest.h>
#include <QtHttpServer/qhttpserverresponder.h>
#include <QtHttpServer/qhttpserverwebsocketupgraderesponse.h>

#include "log.h"

using namespace muse::network::api;

static const QString ROLL_PREFIX = QStringLiteral("/roll/");

static int sClientLastId = 2000;
static int sLastListenPort = 0;

namespace {
QByteArray mimeForPath(const QString& path)
{
    const QString suffix = QFileInfo(path).suffix().toLower();
    if (suffix == "html" || suffix == "htm") {
        return "text/html; charset=utf-8";
    }
    if (suffix == "js" || suffix == "mjs") {
        return "text/javascript; charset=utf-8";
    }
    if (suffix == "css") {
        return "text/css; charset=utf-8";
    }
    if (suffix == "map" || suffix == "json") {
        return "application/json; charset=utf-8";
    }
    if (suffix == "svg") {
        return "image/svg+xml";
    }
    if (suffix == "woff2") {
        return "font/woff2";
    }
    if (suffix == "woff") {
        return "font/woff";
    }
    if (suffix == "png") {
        return "image/png";
    }
    if (suffix == "ico") {
        return "image/x-icon";
    }
    if (suffix == "wasm") {
        return "application/wasm";
    }
    if (suffix == "txt") {
        return "text/plain; charset=utf-8";
    }
    return "application/octet-stream";
}

//! A content hash in the file name (e.g. index-C3f9a1b2.js) is the only signal that an
//! asset is immutable. Everything else gets revalidated so a rebuilt bundle is picked up.
bool isHashedAsset(const QString& fileName)
{
    static const QRegularExpression re("[.-][0-9a-fA-F]{8,}");
    return re.match(fileName).hasMatch();
}

void writeBody(QHttpServerResponder& responder, QHttpServerResponder::StatusCode status,
               const QByteArray& body, const QByteArray& contentType, const QByteArray& cacheControl)
{
    QHttpHeaders headers;
    headers.append(QHttpHeaders::WellKnownHeader::ContentType, contentType);
    headers.append(QHttpHeaders::WellKnownHeader::CacheControl, cacheControl);
    headers.append(QHttpHeaders::WellKnownHeader::XContentTypeOptions, "nosniff");
    responder.write(body, headers, status);
}
}

WebSocketServerApi::WebSocketServerApi(muse::api::IApiEngine* e)
    : muse::api::ApiObject(e)
{
}

WebSocketServerApi::~WebSocketServerApi()
{
    m_http.reset();
    m_tcp = nullptr;
}

void WebSocketServerApi::setStaticRoot(const QString& root)
{
    m_staticRoot = root;
}

void WebSocketServerApi::setBootstrapProvider(BootstrapProvider provider)
{
    m_bootstrapProvider = std::move(provider);
}

void WebSocketServerApi::setInstancesProvider(BootstrapProvider provider)
{
    m_instancesProvider = std::move(provider);
}

void WebSocketServerApi::listen(int port, QJSValue onNewConnected)
{
    if (port < 0) {
        port = 8084;
    }

    if (!onNewConnected.isCallable()) {
        LOGE() << "onNewConnected must be a function";
        return;
    }

    m_onNewConnected = onNewConnected;

    doListen(port);
}

void WebSocketServerApi::listen(int port, ConnectCallback onNewConnected)
{
    if (port < 0) {
        port = 8766;
    }

    m_onNewConnectedCpp = onNewConnected;

    doListen(port);
}

void WebSocketServerApi::configureServer()
{
    m_http = std::make_unique<QHttpServer>();

    QObject::connect(m_http.get(), &QAbstractHttpServer::newWebSocketConnection, this, [this]() {
        while (m_http && m_http->hasPendingWebSocketConnections()) {
            addClient(m_http->nextPendingWebSocketConnection().release());
        }
    });

    //! NOTE Any path may be upgraded; authorisation happens in the `hello` handshake.
    m_http->addWebSocketUpgradeVerifier(this, [](const QHttpServerRequest&) {
        return QHttpServerWebSocketUpgradeResponse::accept();
    });

    m_http->setMissingHandler(this, [this](const QHttpServerRequest& request, QHttpServerResponder& responder) {
        handleHttpRequest(request, responder);
    });
}

void WebSocketServerApi::doListen(int port)
{
    if (m_tcp && m_tcp->isListening()) {
        //! NOTE Listening again (e.g. a plugin was restarted) hands the server to the new caller.
        //! The connections made so far would still deliver their messages to the previous caller,
        //! so they are closed; their clients reconnect.
        std::vector<QWebSocket*> sockets;
        for (const auto& client : m_clients) {
            sockets.push_back(client.second.socket);
        }
        for (QWebSocket* socket : sockets) {
            socket->close(QWebSocketProtocol::CloseCodeGoingAway);
        }

        if (m_tcp->serverPort() == port) {
            return;
        }
        m_http.reset();
        m_tcp = nullptr;
    }

    //! NOTE Only this computer may connect: a client can change the open score
    LOGD() << "server listen port: " << port;
    configureServer();

    m_tcp = new QTcpServer(this);
    if (!m_tcp->listen(QHostAddress::LocalHost, port)) {
        LOGE() << "failed to listen on port " << port << ": " << m_tcp->errorString();
        m_http.reset();
        m_tcp = nullptr;
        return;
    }

    if (!m_http->bind(m_tcp)) {
        LOGE() << "failed to bind HTTP server on port " << port;
        m_http.reset();
        m_tcp = nullptr;
        return;
    }

    sLastListenPort = m_tcp->serverPort();
}

void WebSocketServerApi::addClient(QWebSocket* socket)
{
    if (!socket) {
        return;
    }

    int id = ++sClientLastId;

    LOGD() << "onNewConnection client id: " << id;

    socket->setParent(this);

    SocketData sd;
    sd.id = id;
    sd.socket = socket;

    m_clients.insert({ sd.id, sd });

    QObject::connect(socket, &QWebSocket::disconnected, this, [this, id]() {
        auto it = m_clients.find(id);
        IF_ASSERT_FAILED(it != m_clients.end()) {
            return;
        }

        LOGD() << "disconnected client id: " << id << ", error: " << it->second.socket->errorString();

        it->second.socket->deleteLater();
        m_clients.erase(id);
    });

    m_onNewConnected.call({ id });

    if (m_onNewConnectedCpp) {
        m_onNewConnectedCpp(id);
    }
}

void WebSocketServerApi::handleHttpRequest(const QHttpServerRequest& request, QHttpServerResponder& responder)
{
    const QString path = request.url().path();
    const bool rollPath = path == "/roll" || path.startsWith(ROLL_PREFIX);

    if (!rollPath) {
        responder.write(QHttpServerResponder::StatusCode::NotFound);
        return;
    }

    if (request.method() != QHttpServerRequest::Method::Get) {
        writeBody(responder, QHttpServerResponder::StatusCode::MethodNotAllowed,
                  "method not allowed", "text/plain; charset=utf-8", "no-store");
        return;
    }

    //! NOTE The bootstrap and instance registry are generated per launch, not read
    //! from the (optional) static bundle, so they answer even without a static dir.
    if (path == "/roll/bootstrap.json") {
        if (!m_bootstrapProvider) {
            writeBody(responder, QHttpServerResponder::StatusCode::NotFound,
                      "not found", "text/plain; charset=utf-8", "no-store");
            return;
        }
        writeBody(responder, QHttpServerResponder::StatusCode::Ok,
                  m_bootstrapProvider(), "application/json; charset=utf-8", "no-store");
        return;
    }

    if (path == "/roll/instances.json") {
        if (!m_instancesProvider) {
            writeBody(responder, QHttpServerResponder::StatusCode::NotFound,
                      "not found", "text/plain; charset=utf-8", "no-store");
            return;
        }
        writeBody(responder, QHttpServerResponder::StatusCode::Ok,
                  m_instancesProvider(), "application/json; charset=utf-8", "no-store");
        return;
    }

    //! NOTE With no static dir configured the bundle routes are not served. Answer
    //! with an explicit 404 + no-store so a client never hangs or caches the miss.
    if (m_staticRoot.isEmpty()) {
        writeBody(responder, QHttpServerResponder::StatusCode::NotFound,
                  "no static bundle configured", "text/plain; charset=utf-8", "no-store");
        return;
    }

    QString rel = path == "/roll" ? QString() : path.mid(ROLL_PREFIX.size());

    //! Reject traversal before touching the filesystem. Dotfiles are never served.
    if (rel.contains(QLatin1Char('\0')) || rel.contains(QLatin1Char('\\'))) {
        writeBody(responder, QHttpServerResponder::StatusCode::BadRequest,
                  "bad request", "text/plain; charset=utf-8", "no-store");
        return;
    }
    const QStringList segments = rel.split(QLatin1Char('/'), Qt::KeepEmptyParts);
    for (const QString& segment : segments) {
        if (segment == ".." || segment == ".") {
            writeBody(responder, QHttpServerResponder::StatusCode::BadRequest,
                      "bad request", "text/plain; charset=utf-8", "no-store");
            return;
        }
        if (segment.startsWith(QLatin1Char('.')) && segment != "..") {
            responder.write(QHttpServerResponder::StatusCode::NotFound);
            return;
        }
    }

    if (rel.isEmpty() || rel.endsWith(QLatin1Char('/'))) {
        //! Directories are never listed; the bundle root maps to index.html.
        if (path != "/roll" && path != "/roll/") {
            responder.write(QHttpServerResponder::StatusCode::NotFound);
            return;
        }
        rel = "index.html";
    }

    const QString canonicalRoot = QFileInfo(m_staticRoot).canonicalFilePath();
    if (canonicalRoot.isEmpty()) {
        responder.write(QHttpServerResponder::StatusCode::NotFound);
        return;
    }

    const QString candidate = QDir(canonicalRoot).filePath(rel);
    const QFileInfo fileInfo(candidate);
    if (!fileInfo.exists() || !fileInfo.isFile()) {
        responder.write(QHttpServerResponder::StatusCode::NotFound);
        return;
    }

    //! Resolve symlinks and refuse anything that escapes the configured root.
    const QString canonicalFile = fileInfo.canonicalFilePath();
    if (canonicalFile.isEmpty() || !canonicalFile.startsWith(canonicalRoot + QLatin1Char('/'))) {
        responder.write(QHttpServerResponder::StatusCode::NotFound);
        return;
    }

    QFile file(canonicalFile);
    if (!file.open(QFile::ReadOnly)) {
        LOGE() << "bridge: cannot open static file " << canonicalFile;
        responder.write(QHttpServerResponder::StatusCode::NotFound);
        return;
    }
    const QByteArray body = file.readAll();

    QByteArray cacheControl;
    if (fileInfo.fileName() == "index.html") {
        cacheControl = "no-store";
    } else if (isHashedAsset(fileInfo.fileName())) {
        cacheControl = "public, max-age=31536000, immutable";
    } else {
        cacheControl = "no-cache";
    }

    writeBody(responder, QHttpServerResponder::StatusCode::Ok, body, mimeForPath(canonicalFile), cacheControl);
}

void WebSocketServerApi::onMessage(int id, QJSValue onMessage)
{
    if (!onMessage.isCallable()) {
        LOGE() << "onMessage must be a function";
        return;
    }

    auto it = m_clients.find(id);
    IF_ASSERT_FAILED(it != m_clients.end()) {
        return;
    }

    it->second.onMessage = onMessage;

    QObject::connect(it->second.socket, &QWebSocket::textMessageReceived, this, [this, id](const QString& message) {
        LOGD() << "messageReceived client id: " << id << ", message: " << message;
        auto it = m_clients.find(id);
        IF_ASSERT_FAILED(it != m_clients.end()) {
            return;
        }
        it->second.onMessage.call({ message });
    });
}

void WebSocketServerApi::send(int id, const QString& msg)
{
    LOGD() << "send client id: " << id << ", message: " << msg;
    auto it = m_clients.find(id);
    IF_ASSERT_FAILED(it != m_clients.end()) {
        return;
    }
    it->second.socket->sendTextMessage(msg);
}

void WebSocketServerApi::onMessage(int id, MessageCallback onMessage)
{
    auto it = m_clients.find(id);
    IF_ASSERT_FAILED(it != m_clients.end()) {
        return;
    }

    const QWebSocket* socket = it->second.socket;
    QObject::connect(socket, &QWebSocket::textMessageReceived, this, [onMessage, id](const QString& message) {
        onMessage(id, message);
    });
}

QString WebSocketServerApi::origin(int id) const
{
    auto it = m_clients.find(id);
    if (it == m_clients.end() || !it->second.socket) {
        return {};
    }
    return it->second.socket->origin();
}

bool WebSocketServerApi::isListening() const
{
    return m_tcp && m_tcp->isListening();
}

int WebSocketServerApi::port() const
{
    return m_tcp ? m_tcp->serverPort() : 0;
}

int WebSocketServerApi::lastListenPort()
{
    return sLastListenPort;
}

void WebSocketServerApi::close(int id)
{
    auto it = m_clients.find(id);
    if (it == m_clients.end() || !it->second.socket) {
        return;
    }
    it->second.socket->close(QWebSocketProtocol::CloseCodePolicyViolated, "unauthorized");
}
