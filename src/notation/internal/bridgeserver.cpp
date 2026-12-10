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
#include "bridgeserver.h"
#include "bridgeclock.h"

#include <algorithm>
#include <chrono>
#include <cmath>

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonValue>
#include <QRandomGenerator>
#include <QSaveFile>
#include <QStringList>
#include <QUrl>

#include <errno.h>
#include <QVariantMap>

#if defined(Q_OS_UNIX)
#include <signal.h>
#endif

#include "network/api/websocketserverapi.h"
#include "global/settings.h"
#include "log.h"

#include "bridgescorewriter.h"
#include "bridgestatepublisher.h"

#include "notation/imasternotation.h"
#include "notation/inotationplayback.h"
#include "notation/inotationelements.h"
#include "project/inotationproject.h"

#include "engraving/dom/score.h"
#include "engraving/dom/segment.h"
#include "engraving/types/fraction.h"
#include "engraving/dom/part.h"
#include "engraving/dom/staff.h"

using namespace mu::notation;
using namespace mu::engraving;

static constexpr int DEFAULT_PORT = 8766;
static constexpr int SCORE_CHUNK_SIZE = 50000;
static constexpr int SCORE_REV_COALESCE_MS = 100;

static QString generateToken()
{
    QByteArray bytes(32, 0);
    for (char& b : bytes) {
        b = static_cast<char>(QRandomGenerator::global()->generate() & 0xff);
    }
    return QString::fromLatin1(bytes.toHex());
}

static QString jsonString(const QJsonValue& value)
{
    return value.toString();
}

BridgeServer::BridgeServer(const muse::modularity::ContextPtr& iocCtx)
    : muse::Contextable(iocCtx)
{
}

BridgeServer::~BridgeServer()
{
    deinit();
}

void BridgeServer::init()
{
    const QString envPort = qEnvironmentVariable("MUSESCORE_BRIDGE_PORT");
    const bool forcedPort = !envPort.isEmpty();
    const int startPort = forcedPort ? envPort.toInt() : DEFAULT_PORT;

    m_apiEngine = std::make_unique<muse::api::JsApiEngine>(&m_jsEngine, iocContext());
    m_server = std::make_unique<muse::network::api::WebSocketServerApi>(m_apiEngine.get());

    //! The piano-roll bundle is served from a user-chosen directory (preference
    //! application/bridge/staticDir; empty disables the static routes). The token is
    //! never baked into the assets: /roll/bootstrap.json hands it out per launch.
    QString staticDir = qEnvironmentVariable("MUSESCORE_BRIDGE_STATIC_DIR");
    if (staticDir.isEmpty()) {
        staticDir = muse::settings()->value(muse::Settings::Key("global", "application/bridge/staticDir")).toQString();
    }
    m_server->setStaticRoot(staticDir);
    m_server->setBootstrapProvider([this]() {
        const QJsonObject obj {
            { "ws", QString("ws://127.0.0.1:%1").arg(port()) },
            { "token", m_token },
        };
        return QJsonDocument(obj).toJson(QJsonDocument::Compact);
    });
    m_server->setInstancesProvider([this]() { return instancesRegistryJson(); });

    const auto onConnect = [this](int clientId) { onNewConnection(clientId); };

    //! NOTE Two instances on one machine must both expose a bridge, so without an
    //! explicit MUSESCORE_BRIDGE_PORT pick the first free port in 8766..8775.
    if (forcedPort) {
        m_server->listen(startPort, onConnect);
    } else {
        for (int p = DEFAULT_PORT; p < DEFAULT_PORT + 10; ++p) {
            m_server->listen(p, onConnect);
            if (m_server->isListening()) {
                break;
            }
        }
    }

    m_revTimer.setSingleShot(true);
    QObject::connect(&m_revTimer, &QTimer::timeout, [this]() { publishScoreRev(); });

    m_registryTimer.setSingleShot(true);
    QObject::connect(&m_registryTimer, &QTimer::timeout, [this]() { writeInstanceRegistryNow(); });

    if (!m_server->isListening()) {
        LOGE() << "bridge: failed to listen on 127.0.0.1:" << startPort;
        return;
    }

    m_port = m_server->port();
    loadToken(m_port);

    //! Single startup line: operators (and the regression harness) locate the port
    //! and the token file from here.
    LOGI() << "bridge: listening on 127.0.0.1:" << m_port << ", token file: " << m_tokenFile;

    writeInstanceRegistry();
    //! Drop entries left behind by instances that were SIGKILLed (their destructors
    //! never ran). Done at startup and on every instances.json read.
    instancesRegistryJson();

    m_statePublisher = std::make_unique<BridgeStatePublisher>(iocContext(), [this](const QJsonObject& obj) {
        broadcast(obj);
    });
    m_statePublisher->start();

    globalContext()->currentNotationChanged().onNotify(this, [this]() { bindNotation(); });
    bindNotation();
}

void BridgeServer::deinit()
{
    removeInstanceRegistry();
    m_revTimer.stop();
    m_server.reset();
    m_statePublisher.reset();
    m_apiEngine.reset();
}

bool BridgeServer::isListening() const
{
    return m_server && m_server->isListening();
}

int BridgeServer::port() const
{
    return m_server ? m_server->port() : m_port;
}

QString BridgeServer::tokenPathForPort(int port) const
{
    return (globalConfiguration()->appConfigPath() + QString("/bridge-token-%1").arg(port)).toQString();
}

void BridgeServer::loadToken(int port)
{
    const QString envToken = qEnvironmentVariable("MUSESCORE_BRIDGE_TOKEN");
    const QString envFile = qEnvironmentVariable("MUSESCORE_BRIDGE_TOKEN_FILE");

    m_token = envToken.isEmpty() ? generateToken() : envToken;
    m_tokenFile = envFile.isEmpty() ? tokenPathForPort(port) : envFile;

    const auto writeToken = [this](const QString& path) {
        QFile file(path);
        if (!file.open(QFile::WriteOnly | QFile::Truncate)) {
            LOGE() << "bridge: cannot write token file: " << path;
            return;
        }
        file.write(m_token.toLatin1());
        file.close();
        QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    };

    writeToken(m_tokenFile);

    //! NOTE Keep the legacy unversioned path for the default port so existing
    //! clients (and scripts) that read `bridge-token` keep working; higher ports
    //! are always discoverable via `bridge-token-<port>` / the instance registry.
    if (envFile.isEmpty() && port == DEFAULT_PORT) {
        writeToken((globalConfiguration()->appConfigPath() + "/bridge-token").toQString());
    }
}

void BridgeServer::writeInstanceRegistry()
{
    //! Coalesce: this fires on notation changes, and a synchronous QSaveFile (fsync) per
    //! edit showed up as input lag. One write 300 ms after the last change is enough for
    //! discovery; readers tolerate a slightly stale mtime.
    if (m_registryTimer.isActive()) {
        return;
    }
    m_registryTimer.start(300);
}

void BridgeServer::writeInstanceRegistryNow()
{
    const QString dir = (globalConfiguration()->appConfigPath() + "/bridge-instances").toQString();
    QDir().mkpath(dir);
    m_registryFile = QString("%1/%2.json").arg(dir).arg(QCoreApplication::applicationPid());

    QString title;
    QString path;
    if (m_notation) {
        title = m_notation->name();
        if (const project::INotationProject* prj = m_notation->project()) {
            path = prj->path().toQString();
        }
    }

    const QJsonObject obj {
        { "pid", static_cast<qint64>(QCoreApplication::applicationPid()) },
        { "port", port() },
        { "token", m_token },
        { "scoreTitle", title },
        { "scorePath", path },
        { "mtime", QDateTime::currentMSecsSinceEpoch() },
    };

    //! NOTE Atomic replace (tmp + rename): a reader must never see a half-written
    //! entry while the app is starting or rewriting its metadata.
    QSaveFile file(m_registryFile);
    if (!file.open(QFile::WriteOnly | QFile::Truncate)) {
        LOGE() << "bridge: cannot write instance registry: " << m_registryFile;
        return;
    }
    file.write(QJsonDocument(obj).toJson(QJsonDocument::Compact));
    if (!file.commit()) {
        LOGE() << "bridge: cannot commit instance registry: " << m_registryFile;
    }
}

void BridgeServer::removeInstanceRegistry()
{
    if (m_registryFile.isEmpty()) {
        return;
    }
    QFile::remove(m_registryFile);
    m_registryFile.clear();
}

QByteArray BridgeServer::instancesRegistryJson() const
{
    const QString dir = (globalConfiguration()->appConfigPath() + "/bridge-instances").toQString();
    QJsonArray instances;

    const QStringList files = QDir(dir).entryList({ "*.json" }, QDir::Files);
    for (const QString& name : files) {
        const QString filePath = QDir(dir).filePath(name);
        QFile file(filePath);
        if (!file.open(QFile::ReadOnly)) {
            continue;
        }
        const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
        file.close();
        if (!doc.isObject()) {
            QFile::remove(filePath);
            continue;
        }

        const QJsonObject obj = doc.object();
        const qint64 pid = static_cast<qint64>(obj.value("pid").toDouble());
        bool alive = false;
#if defined(Q_OS_UNIX)
        //! EPERM means the process exists but is owned by someone else: keep it.
        errno = 0;
        alive = pid > 0 && (::kill(static_cast<pid_t>(pid), 0) == 0 || errno != ESRCH);
#else
        alive = pid > 0;
#endif
        if (!alive) {
            //! Stale entry from a crashed instance: drop it on read.
            QFile::remove(filePath);
            continue;
        }
        instances.append(obj);
    }

    return QJsonDocument(instances).toJson(QJsonDocument::Compact);
}

void BridgeServer::bindNotation()
{
    const INotationPtr notation = globalContext()->currentNotation();
    if (notation == m_notation) {
        return;
    }
    m_notation = notation;
    writeInstanceRegistry();

    if (!notation) {
        return;
    }

    //! Keep the discovered metadata honest when the user opens/saves another file
    //! in the same window (the PID and port do not change).
    if (const project::INotationProject* prj = notation->project()) {
        prj->pathChanged().onNotify(this, [this]() { writeInstanceRegistry(); });
        prj->displayNameChanged().onNotify(this, [this]() { writeInstanceRegistry(); });
    }
    notation->notationChanged().onNotify(this, [this]() { writeInstanceRegistry(); });

    notation->midiInput()->liveNotesChanged().onReceive(this,
                                                        [this](const std::vector<INotationMidiInput::LiveNote>& notes) {
        for (const INotationMidiInput::LiveNote& note : notes) {
            broadcast(QJsonObject {
                { "type", "liveNote" },
                { "pitch", note.pitch },
                { "velocity", note.velocity },
                { "on", note.on },
                { "trackId", static_cast<qint64>(note.trackId) },
                //! NOTE All timestamps are monotonic microseconds (steady_clock epoch).
                //! t_driver is the OS packet timestamp normalised by the MIDI backend (0 if
                //! the backend cannot supply one); t_midi_cb is stamped on entry to the
                //! notation MIDI path; t_bridge_emit when the frame is handed to the socket.
                { "t_driver", static_cast<qint64>(note.tDriver) },
                { "t_midi_cb", static_cast<qint64>(note.tMidiCb) },
                { "t_bridge_emit", static_cast<qint64>(steadyMicros()) },
            });
        }
    });

    //! NOTE Exactly one ScoreChanges per committed undo command (push or undo/redo),
    //! so the revision advances once per undo-stack mutation.
    notation->undoStack()->changesChannel().onReceive(this, [this](const ScoreChanges&) {
        ++m_scoreRev;
        publishScoreRev();
    });
}

void BridgeServer::onNewConnection(int clientId)
{
    LOGI() << "bridge: client connected: " << clientId << ", origin: " << m_server->origin(clientId);

    //! NOTE The message callback must be installed per connection, before the client speaks.
    //! Installing it lazily in handleHello() deadlocks the handshake: the first "hello" frame
    //! is never delivered, so the callback that would deliver it is never installed.
    m_server->onMessage(clientId, [this](int id, const QString& message) { onMessage(id, message); });
}

void BridgeServer::onMessage(int clientId, const QString& message)
{
    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(message.toUtf8(), &error);
    if (error.error != QJsonParseError::NoError || !doc.isObject()) {
        sendError(clientId, QJsonObject(), "bad_json", "message is not a JSON object");
        return;
    }

    const QJsonObject request = doc.object();
    const QString type = request.value("type").toString();

    if (m_authenticated.find(clientId) == m_authenticated.end()) {
        if (type != "hello") {
            sendError(clientId, request, "unauthorized", "hello with a token is required first");
            return;
        }

        if (!originAllowed(m_server->origin(clientId))) {
            sendError(clientId, request, "forbidden_origin", "origin not allowed");
            m_server->close(clientId);
            return;
        }

        if (jsonString(request.value("token")) != m_token) {
            sendError(clientId, request, "invalid_token", "token mismatch");
            m_server->close(clientId);
            return;
        }

        handleHello(clientId, request);
        return;
    }

    if (type == "hello") {
        handleHello(clientId, request);
    } else if (type == "score.get") {
        sendScore(clientId, request);
    } else if (type == "score.open") {
        handleOpenScore(clientId, request);
    } else if (type == "transport.play") {
        dispatcher()->dispatch("play-start");
    } else if (type == "transport.stop") {
        dispatcher()->dispatch("stop");
    } else if (type == "transport.seek") {
        handleSeek(clientId, request);
    } else if (type == "transport.loop") {
        handleLoop(clientId, request);
    } else if (type == "transport.speed") {
        const double multiplier = std::clamp(request.value("multiplier").toDouble(1.0), 0.1, 3.0);
        dispatcher()->dispatch("playback-set-tempo-multiplier", muse::actions::ActionData::make_arg1<double>(multiplier));
        broadcast(m_statePublisher->anchorJson(m_statePublisher->lastTick()));
    } else if (type == "mixer.set") {
        handleMixer(clientId, request);
    } else if (type == "metronome.set") {
        handleMetronome(clientId, request);
    }
    //! NOTE Unknown types are ignored, not fatal (BRIDGE-PROTOCOL.md)
}

void BridgeServer::handleHello(int clientId, const QJsonObject& request)
{
    if (m_authenticated.find(clientId) == m_authenticated.end()) {
        m_authenticated.insert(clientId);
    }

    QJsonObject reply {
        { "type", "hello" },
        { "app", "MuseScore Studio" },
        { "version", QCoreApplication::applicationVersion() },
        { "protocol", "0" },
        { "rev", static_cast<qint64>(m_scoreRev) },
        { "capabilities", QJsonArray { "score.semantics" } },
    };
    echoId(request, reply);
    sendJson(clientId, reply);

    sendScore(clientId, request);
}

void BridgeServer::handleOpenScore(int clientId, const QJsonObject& request)
{
    //! Lets a client (the MIDI streamer, the piano roll) open a score without GUI automation.
    //! The path is local-file only; anything else is rejected rather than handed to the opener.
    const QString path = request.value("path").toString();
    if (path.isEmpty()) {
        sendError(clientId, request, "bad_request", "score.open needs a path");
        return;
    }

    const QUrl url = QUrl::fromLocalFile(path);
    dispatcher()->dispatch("file-open", muse::actions::ActionData::make_arg1<QUrl>(url));
    LOGI() << "bridge: score.open requested" << path;
}

void BridgeServer::handleSeek(int clientId, const QJsonObject& request)
{
    const INotationPtr notation = globalContext()->currentNotation();
    if (!notation || !notation->masterNotation()->playback()) {
        sendError(clientId, request, "no_score", "no score is open");
        return;
    }

    const double totalMs = playbackController()->totalPlayTime() * 1000.0;
    const double requestedMs = request.value("ms").toDouble();
    const double clampedMs = std::clamp(requestedMs, 0.0, totalMs);

    const INotationPlaybackPtr playback = notation->masterNotation()->playback();
    const muse::midi::tick_t tick = playback->secToPlayedTick(clampedMs / 1000.0);

    Score* score = notation->elements()->msScore();
    Segment* segment = score ? score->tick2segmentMM(Fraction::fromTicks(tick), true, SegmentType::ChordRest) : nullptr;
    EngravingItem* element = nullptr;
    if (segment) {
        for (track_idx_t t = 0; t < score->ntracks(); ++t) {
            if (segment->element(t)) {
                element = segment->element(t);
                break;
            }
        }
    }

    if (element) {
        playbackController()->seekElement(element, true);
    } else {
        const MeasureBeat mb = playback->beat(tick);
        playbackController()->seekBeat(mb.measureIndex, std::max(0, static_cast<int>(mb.beat)), true);
    }

    QJsonObject position = m_statePublisher->positionJson(clampedMs / 1000.0, tick);
    echoId(request, position);
    sendJson(clientId, position);
    broadcast(m_statePublisher->anchorJson(tick));
}

void BridgeServer::handleLoop(int clientId, const QJsonObject& request)
{
    const INotationPtr notation = globalContext()->currentNotation();
    if (!notation || !notation->masterNotation()->playback()) {
        sendError(clientId, request, "no_score", "no score is open");
        return;
    }

    const INotationPlaybackPtr playback = notation->masterNotation()->playback();
    const QJsonValue from = request.value("fromMs");
    const QJsonValue to = request.value("toMs");

    if (from.isNull() || to.isNull()) {
        //! NOTE No pause message in the protocol: clearing the loop must not start playback
        dispatcher()->dispatch("loop-off");
    } else {
        const double totalMs = playbackController()->totalPlayTime() * 1000.0;
        const double fromMs = std::clamp(from.toDouble(), 0.0, totalMs);
        const double toMs = std::clamp(to.toDouble(), 0.0, totalMs);
        playback->addLoopBoundary(LoopBoundaryType::LoopIn, playback->secToPlayedTick(fromMs / 1000.0));
        playback->addLoopBoundary(LoopBoundaryType::LoopOut, playback->secToPlayedTick(toMs / 1000.0));
        playback->setLoopBoundariesEnabled(true);
    }

    broadcast(m_statePublisher->transportJson());
}

void BridgeServer::handleMixer(int clientId, const QJsonObject& request)
{
    const INotationPtr notation = globalContext()->currentNotation();
    if (!notation || !notation->elements() || !notation->elements()->msScore()) {
        sendError(clientId, request, "no_score", "no score is open");
        return;
    }

    Score* score = notation->elements()->msScore();
    const QJsonValue trackIdValue = request.value("trackId");
    const uint64_t wanted = static_cast<uint64_t>(
        trackIdValue.isString() ? trackIdValue.toString().toULongLong() : static_cast<qint64>(trackIdValue.toDouble()));

    int staffIdx = -1;
    for (staff_idx_t i = 0; i < score->nstaves(); ++i) {
        const Part* part = score->staff(i)->part();
        if (part && part->id().toUint64() == wanted) {
            staffIdx = static_cast<int>(i);
            break;
        }
    }
    if (staffIdx < 0) {
        sendError(clientId, request, "unknown_track", "no staff for trackId");
        return;
    }

    QVariantMap mix;
    mix.insert("staff", staffIdx);
    if (request.contains("mute")) {
        mix.insert("mute", request.value("mute").toBool());
    }
    if (request.contains("solo")) {
        mix.insert("solo", request.value("solo").toBool());
    }
    if (request.contains("volume")) {
        const double volume = std::clamp(request.value("volume").toDouble(1.0), 0.0, 1.0);
        const double db = volume <= 0.001 ? -60.0 : 20.0 * std::log10(volume);
        mix.insert("volumeDb", std::clamp(db, -60.0, 12.0));
    }

    dispatcher()->dispatch("playback-set-instrument-mix", muse::actions::ActionData::make_arg1<QVariantMap>(mix));
}

void BridgeServer::handleMetronome(int clientId, const QJsonObject& request)
{
    Q_UNUSED(clientId);
    const bool enabled = request.value("enabled").toBool();
    if (playbackController()->actionChecked("metronome") != enabled) {
        dispatcher()->dispatch("metronome");
    }
}

void BridgeServer::sendScore(int clientId, const QJsonObject& request)
{
    const INotationPtr notation = globalContext()->currentNotation();
    if (!notation) {
        sendError(clientId, request, "no_score", "no score is open");
        return;
    }

    const BridgeScoreWriter::Dump dump = BridgeScoreWriter::write(notation);
    const int total = static_cast<int>(dump.notes.size());
    const int chunks = std::max(1, (total + SCORE_CHUNK_SIZE - 1) / SCORE_CHUNK_SIZE);

    for (int chunk = 0; chunk < chunks; ++chunk) {
        QJsonObject envelope {
            { "type", "score" },
            { "rev", static_cast<qint64>(m_scoreRev) },
            { "division", dump.division },
            { "tempoMap", dump.tempoMap },
            { "measures", dump.measures },
            { "tracks", dump.tracks },
            { "dynamics", dump.dynamics },
            { "hairpins", dump.hairpins },
            { "slurs", dump.slurs },
        };

        const int from = chunk * SCORE_CHUNK_SIZE;
        const int to = std::min(total, from + SCORE_CHUNK_SIZE);
        QJsonArray notes;
        for (int i = from; i < to; ++i) {
            notes.append(dump.notes.at(i));
        }
        envelope.insert("notes", notes);

        if (chunks > 1) {
            envelope.insert("chunk", chunk);
            envelope.insert("chunks", chunks);
            envelope.insert("totalNotes", total);
        }

        echoId(request, envelope);
        sendJson(clientId, envelope);
    }
}

void BridgeServer::sendJson(int clientId, const QJsonObject& obj)
{
    if (!m_server) {
        return;
    }
    m_server->send(clientId, QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact)));
}

void BridgeServer::broadcast(const QJsonObject& obj)
{
    if (!m_server || m_authenticated.empty()) {
        return;
    }
    const QString json = QString::fromUtf8(QJsonDocument(obj).toJson(QJsonDocument::Compact));
    for (int clientId : m_authenticated) {
        m_server->send(clientId, json);
    }
}

void BridgeServer::publishScoreRev()
{
    const int elapsed = m_revThrottle.isValid() ? static_cast<int>(m_revThrottle.elapsed()) : SCORE_REV_COALESCE_MS;

    if (elapsed >= SCORE_REV_COALESCE_MS) {
        m_revThrottle.restart();
        m_revTimer.stop();
        broadcast(QJsonObject {
            { "type", "score.rev" },
            { "rev", static_cast<qint64>(m_scoreRev) },
        });
    } else if (!m_revTimer.isActive()) {
        m_revTimer.start(SCORE_REV_COALESCE_MS - elapsed);
    }
}

void BridgeServer::sendError(int clientId, const QJsonObject& request, const QString& code, const QString& message)
{
    QJsonObject reply {
        { "type", "error" },
        { "code", code },
        { "message", message },
    };
    echoId(request, reply);
    sendJson(clientId, reply);
}

void BridgeServer::echoId(const QJsonObject& request, QJsonObject& reply)
{
    if (request.contains("id")) {
        reply.insert("id", request.value("id"));
    }
}

bool BridgeServer::originAllowed(const QString& origin)
{
    //! NOTE Native clients send no Origin; browsers send one. Only local pages are accepted.
    if (origin.isEmpty() || origin == "null") {
        return true;
    }

    const QUrl url(origin);
    const QString host = url.host();
    return host == "localhost" || host == "127.0.0.1" || host == "::1" || host == "[::1]";
}
