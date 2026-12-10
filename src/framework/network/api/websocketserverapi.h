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
#pragma once

#include <functional>
#include <memory>

#include "global/api/apiobject.h"

class QWebSocket;
class QHttpServer;
class QTcpServer;
class QHttpServerRequest;
class QHttpServerResponder;
namespace muse::network::api {
class WebSocketServerApi : public muse::api::ApiObject
{
    Q_OBJECT
public:
    using ConnectCallback = std::function<void(int id)>;
    using MessageCallback = std::function<void(int id, const QString& message)>;
    //! Returns the bootstrap JSON body; called per request so the token stays per-launch.
    using BootstrapProvider = std::function<QByteArray()>;

    WebSocketServerApi(muse::api::IApiEngine* e);
    ~WebSocketServerApi();

    Q_INVOKABLE void listen(int port, QJSValue onNewConnected /* void(int id)*/);
    Q_INVOKABLE void onMessage(int id, QJSValue onMessage);
    Q_INVOKABLE void send(int id, const QString& msg);

    //! NOTE C++ callbacks, for in-tree servers (the bridge) that have no QML engine
    void listen(int port, ConnectCallback onNewConnected);
    void onMessage(int id, MessageCallback onMessage);
    QString origin(int id) const;
    bool isListening() const;
    int port() const;
    //! Port of the most recently bound server in this process (0 if none).
    //! Used to give per-instance human-readable names (e.g. Link Audio peers).
    static int lastListenPort();
    void close(int id);

    //! Static bundle over HTTP, served on the same loopback port. Empty root disables it.
    void setStaticRoot(const QString& root);
    void setBootstrapProvider(BootstrapProvider provider);
    //! Body for GET /roll/instances.json (the per-instance registry). Served even
    //! when no static root is configured.
    void setInstancesProvider(BootstrapProvider provider);

private:
    struct SocketData {
        int id = -1;
        QWebSocket* socket = nullptr;
        QJSValue onMessage;
    };

    void doListen(int port);
    void configureServer();
    void addClient(QWebSocket* socket);
    void handleHttpRequest(const QHttpServerRequest& request, QHttpServerResponder& responder);

    std::unique_ptr<QHttpServer> m_http;
    QTcpServer* m_tcp = nullptr;
    QJSValue m_onNewConnected;
    ConnectCallback m_onNewConnectedCpp;
    std::map<int /*id*/, SocketData> m_clients;

    QString m_staticRoot;
    BootstrapProvider m_bootstrapProvider;
    BootstrapProvider m_instancesProvider;
};
}
