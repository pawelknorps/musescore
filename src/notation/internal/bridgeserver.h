/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2026 MuseScore Limited and others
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

#include <memory>
#include <set>

#include <QElapsedTimer>
#include <QJSEngine>
#include <QJsonObject>
#include <QString>
#include <QTimer>

#include "modularity/ioc.h"
#include "async/asyncable.h"
#include "global/api/iapiengine.h"
#include "global/iglobalconfiguration.h"
#include "context/iglobalcontext.h"
#include "playback/iplaybackcontroller.h"
#include "actions/iactionsdispatcher.h"

#include "notation/inotation.h"

namespace muse::network::api {
class WebSocketServerApi;
}

namespace mu::notation {
class BridgeStatePublisher;

//! NOTE The in-process bridge server described in docs/fork/BRIDGE-PROTOCOL.md.
//! Binds 127.0.0.1 only; a token from the app config dir is required in `hello`.
class BridgeServer : public muse::Contextable, public muse::async::Asyncable
{
    muse::GlobalInject<muse::IGlobalConfiguration> globalConfiguration;
    muse::ContextInject<mu::context::IGlobalContext> globalContext = { this };
    muse::ContextInject<mu::playback::IPlaybackController> playbackController = { this };
    muse::ContextInject<muse::actions::IActionsDispatcher> dispatcher = { this };

public:
    BridgeServer(const muse::modularity::ContextPtr& iocCtx);
    ~BridgeServer();

    void init();
    void deinit();

    bool isListening() const;
    int port() const;
    QString tokenFilePath() const { return m_tokenFile; }

private:
    void loadToken(int port);
    QString tokenPathForPort(int port) const;
    void bindNotation();

    //! Per-instance discovery: bridge-instances/<pid>.json, written on start and
    //! on score bind, removed on clean exit, and pruned of dead PIDs when read.
    void writeInstanceRegistry();
    void writeInstanceRegistryNow();
    void removeInstanceRegistry();
    QByteArray instancesRegistryJson() const;

    void onNewConnection(int clientId);
    void onMessage(int clientId, const QString& message);

    void handleHello(int clientId, const QJsonObject& request);
    void handleSeek(int clientId, const QJsonObject& request);
    void handleOpenScore(int clientId, const QJsonObject& request);
    void handleLoop(int clientId, const QJsonObject& request);
    void handleMixer(int clientId, const QJsonObject& request);
    void handleMetronome(int clientId, const QJsonObject& request);
    void sendScore(int clientId, const QJsonObject& request);

    void sendJson(int clientId, const QJsonObject& obj);
    void broadcast(const QJsonObject& obj);
    void publishScoreRev();
    void sendError(int clientId, const QJsonObject& request, const QString& code, const QString& message);

    static void echoId(const QJsonObject& request, QJsonObject& reply);
    static bool originAllowed(const QString& origin);

    std::unique_ptr<muse::network::api::WebSocketServerApi> m_server;
    std::unique_ptr<muse::api::JsApiEngine> m_apiEngine;
    QJSEngine m_jsEngine;

    std::unique_ptr<BridgeStatePublisher> m_statePublisher;

    QString m_token;
    QString m_tokenFile;
    QString m_registryFile;
    int m_port = 8766;
    std::set<int> m_authenticated;

    //! Monotonic score revision, bumped on every undo-stack push. The frame is
    //! coalesced to at most one per SCORE_REV_COALESCE_MS.
    quint64 m_scoreRev = 0;
    QElapsedTimer m_revThrottle;
    QTimer m_revTimer;
    QTimer m_registryTimer;

    INotationPtr m_notation;
};
}
