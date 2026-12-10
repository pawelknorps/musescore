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
 * along with this program. If not, see <https://www.gnu.org/licenses/>.
 */

#include "linkcontroller.h"

#include <algorithm>
#include <cmath>

#include <QMetaObject>
#include <QTimer>

#include "actions/actiontypes.h"
#include "log.h"

using namespace mu::link;
using namespace mu::notation;
using namespace mu::playback;
using namespace muse;
using namespace muse::actions;

static constexpr int TIMER_INTERVAL_MS = 100;
static constexpr double TEMPO_EPSILON = 0.01;
static constexpr double MULTIPLIER_EPSILON = 0.001;
static constexpr double DRIFT_THRESHOLD_SECS = 0.050;
static constexpr int MIN_SEEK_INTERVAL_MS = 250;

//! Local transport leads by default: we publish our tempo and play state to the Link
//! session, but we do NOT chase a remote peer's beat. Chasing here fought the local
//! transport (seek storms every 250 ms that stopped/restarted playback and re-triggered
//! notes) and the mapping is only correct when the peer drives our tempo too.
//! Follow mode becomes a preference once the mapping is validated against a real peer.
static constexpr bool FOLLOW_REMOTE_TRANSPORT = false;

LinkController::LinkController(const modularity::ContextPtr& iocCtx)
    : Contextable(iocCtx)
{
}

void LinkController::init()
{
    m_timer = new QTimer(this);
    m_timer->setInterval(TIMER_INTERVAL_MS);
    connect(m_timer, &QTimer::timeout, this, &LinkController::onTimer);

    // Link callbacks are invoked on a Link-managed thread; marshal to the main thread.
    m_session.setNumPeersCallback([this](std::size_t) {
        QMetaObject::invokeMethod(this, [this]() { updatePeers(); }, Qt::QueuedConnection);
    });
    m_session.setTempoCallback([this](double bpm) {
        QMetaObject::invokeMethod(this, [this, bpm]() { onLinkTempoChanged(bpm); }, Qt::QueuedConnection);
    });
    m_session.setStartStopCallback([this](bool playing) {
        QMetaObject::invokeMethod(this, [this, playing]() { onLinkStartStopChanged(playing); }, Qt::QueuedConnection);
    });

    playbackController()->isPlayingChanged().onNotify(this, [this]() {
        onLocalPlayingChanged();
    });

    playbackController()->currentTempoChanged().onNotify(this, [this]() {
        onLocalTempoChanged();
    });

    playbackController()->currentPlaybackPositionChanged().onReceive(this, [this](muse::audio::secs_t secs, muse::midi::tick_t) {
        m_lastPositionSecs = secs;
    });

    notationConfiguration()->abletonLinkEnabledChanged().onNotify(this, [this]() {
        applyEnabledState();
    });

    notationConfiguration()->abletonLinkAudioEnabledChanged().onNotify(this, [this]() {
        applyAudioState();
    });

    notationConfiguration()->abletonLinkMuteLocalOutputChanged().onNotify(this, [this]() {
        applyAudioState();
    });

    ensureTapRegistered();
    applyEnabledState();

    // Settings defaults (registered by the notation module) may not exist yet when this
    // module initialises, so re-apply once the event loop starts to pick up the stored
    // "mute local output" preference.
    QTimer::singleShot(0, this, [this]() { applyAudioState(); });
}

void LinkController::deinit()
{
    m_session.setAudioEnabled(false);
    if (audioEngine()) {
        audioEngine()->setOutputTapEnabled(false);
        audioEngine()->setOutputTapMuteLocal(false);
    }
    m_localMonitorMuted = false;
}

std::size_t LinkController::numPeers() const
{
    return m_peers;
}

muse::async::Notification LinkController::numPeersChanged() const
{
    return m_numPeersChanged;
}

void LinkController::applyEnabledState()
{
    const bool wantEnabled = notationConfiguration()->isAbletonLinkEnabled();
    if (wantEnabled == m_session.isEnabled()) {
        return;
    }

    if (!wantEnabled) {
        m_timer->stop();
        m_session.setAudioEnabled(false);
        m_session.setEnabled(false);
        if (audioEngine()) {
            audioEngine()->setOutputTapEnabled(false);
            audioEngine()->setOutputTapMuteLocal(false);
        }
        m_localMonitorMuted = false;
        m_anchorValid = false;
        m_pendingInitialTempo = false;
        m_peers = 0;
        m_numPeersChanged.notify();
        LOGI() << "Ableton Link disabled";
        return;
    }

    m_applyingRemote = true;
    m_session.setEnabled(true);
    m_session.enableStartStopSync(true);
    m_applyingRemote = false;

    m_lastLinkTempo = m_session.tempo();
    m_lastLinkPlaying = m_session.isPlaying();
    m_wasPlaying = playbackController()->isPlaying();
    if (m_wasPlaying) {
        anchorSync();
    }

    // Defer the initial tempo decision until peer discovery has settled: with no
    // peers we publish our tempo, otherwise we adopt the session's tempo.
    m_pendingInitialTempo = true;

    m_timer->start();
    applyAudioState();
    LOGI() << "Ableton Link enabled, tempo" << m_lastLinkTempo << "playing" << m_lastLinkPlaying;
}

void LinkController::applyAudioState()
{
    ensureTapRegistered();
    const bool wantAudio = notationConfiguration()->isAbletonLinkEnabled()
                           && notationConfiguration()->isAbletonLinkAudioEnabled();
    m_session.setAudioEnabled(wantAudio);
    if (audioEngine()) {
        audioEngine()->setOutputTapEnabled(wantAudio);

        // Silencing local output is only meaningful while streaming: with no stream the
        // user would otherwise hear nothing at all.
        const bool muteLocal = wantAudio && notationConfiguration()->isAbletonLinkMuteLocalOutput();
        audioEngine()->setOutputTapMuteLocal(muteLocal);
        if (muteLocal && !m_localMonitorMuted) {
            LOGI() << "Link Audio: local monitor muted, audio goes to the session only";
        }
        m_localMonitorMuted = muteLocal;
    }
}

void LinkController::ensureTapRegistered()
{
    if (m_tapRegistered || !audioEngine()) {
        return;
    }

    audioEngine()->setOutputTap([this](const float* interleaved, size_t numFrames, size_t numChannels,
                                       uint32_t sampleRate, double secondsAtBufferBegin) -> bool {
        return m_session.writeAudio(interleaved, numFrames, numChannels, sampleRate, secondsAtBufferBegin);
    });
    m_tapRegistered = true;
    LOGI() << "Link Audio output tap registered";
}

void LinkController::onLocalPlayingChanged()
{
    const bool playing = playbackController()->isPlaying();

    if (playing && !m_wasPlaying) {
        anchorSync();
    }
    if (!playing) {
        m_anchorValid = false;
    }
    m_wasPlaying = playing;

    if (!m_session.isEnabled() || m_applyingRemote) {
        return;
    }
    if (playing == m_session.isPlaying()) {
        return;
    }

    m_session.setIsPlaying(playing);
    m_lastLinkPlaying = playing;
    LOGI() << "Link publish isPlaying" << playing;
}

void LinkController::onLocalTempoChanged()
{
    if (!m_session.isEnabled() || m_applyingRemote) {
        return;
    }

    syncTempoToLink();
}

void LinkController::syncTempoToLink()
{
    const double bpm = playbackController()->currentTempo().valueBpm;
    if (bpm <= 0.0) {
        return;
    }

    if (std::abs(bpm - m_session.tempo()) < TEMPO_EPSILON) {
        return;
    }

    m_session.setTempo(bpm);
    m_lastLinkTempo = bpm;
    LOGI() << "Link publish tempo" << bpm;
}

void LinkController::onLinkTempoChanged(double bpm)
{
    if (!m_session.isEnabled()) {
        return;
    }
    if (std::abs(bpm - m_lastLinkTempo) < TEMPO_EPSILON) {
        return;
    }
    m_lastLinkTempo = bpm;

    const double localBpm = playbackController()->currentTempo().valueBpm;
    const double currentMultiplier = playbackController()->tempoMultiplier();
    const double baseBpm = currentMultiplier > MULTIPLIER_EPSILON ? localBpm / currentMultiplier : localBpm;
    if (baseBpm <= 0.0) {
        return;
    }

    const double newMultiplier = bpm / baseBpm;
    if (std::abs(newMultiplier - currentMultiplier) < MULTIPLIER_EPSILON) {
        return;
    }

    m_applyingRemote = true;
    playbackController()->setTempoMultiplier(newMultiplier);
    m_applyingRemote = false;

    reanchorSync();
    LOGI() << "Link follow tempo" << bpm << "base" << baseBpm << "multiplier" << newMultiplier;
}

void LinkController::onLinkStartStopChanged(bool playing)
{
    if (!m_session.isEnabled()) {
        return;
    }
    if (playing == m_lastLinkPlaying) {
        return;
    }
    m_lastLinkPlaying = playing;

    if (playing == playbackController()->isPlaying()) {
        return;
    }

    m_applyingRemote = true;
    if (playing) {
        dispatcher()->dispatch("play");
    } else {
        dispatcher()->dispatch("stop");
    }
    m_applyingRemote = false;

    LOGI() << "Link follow" << (playing ? "play" : "stop");
}

void LinkController::onTimer()
{
    if (!m_session.isEnabled()) {
        return;
    }

    updatePeers();

    if (m_pendingInitialTempo) {
        m_pendingInitialTempo = false;
        if (m_peers == 0) {
            syncTempoToLink();
            const bool playing = playbackController()->isPlaying();
            if (playing != m_session.isPlaying()) {
                m_session.setIsPlaying(playing);
                m_lastLinkPlaying = playing;
                LOGI() << "Link publish isPlaying" << playing;
            }
        } else {
            m_lastLinkTempo = 0.0;
            onLinkTempoChanged(m_session.tempo());
            m_lastLinkPlaying = !m_session.isPlaying();
            onLinkStartStopChanged(m_session.isPlaying());
        }
    }

    const double linkBpm = m_session.tempo();
    if (std::abs(linkBpm - m_lastLinkTempo) >= TEMPO_EPSILON) {
        onLinkTempoChanged(linkBpm);
    }

    const bool linkPlaying = m_session.isPlaying();
    if (linkPlaying != m_lastLinkPlaying) {
        onLinkStartStopChanged(linkPlaying);
    }

    correctDrift();
}

void LinkController::updatePeers()
{
    const std::size_t peers = m_session.numPeers();
    if (peers == m_peers) {
        return;
    }

    m_peers = peers;
    m_numPeersChanged.notify();
    LOGI() << "Link peers" << peers;
}

void LinkController::anchorSync()
{
    m_anchorSecs = m_lastPositionSecs;
    m_anchorLinkBeat = m_session.beat();
    m_anchorValid = m_session.isEnabled();
}

void LinkController::reanchorSync()
{
    if (!m_session.isEnabled() || !playbackController()->isPlaying()) {
        return;
    }

    m_anchorSecs = m_lastPositionSecs;
    m_anchorLinkBeat = m_session.beat();
    m_anchorValid = true;
}

void LinkController::correctDrift()
{
    if (!FOLLOW_REMOTE_TRANSPORT) {
        return;
    }

    if (!m_anchorValid || !playbackController()->isPlaying()) {
        return;
    }

    const std::chrono::microseconds now = m_session.now();
    if (now - m_lastSeekTime < std::chrono::milliseconds(MIN_SEEK_INTERVAL_MS)) {
        return;
    }

    const double bpm = m_session.tempo();
    if (bpm <= 0.0) {
        return;
    }

    const double linkBeat = m_session.beat();
    const double expectedSecs = m_anchorSecs + (linkBeat - m_anchorLinkBeat) * 60.0 / bpm;
    const double actualSecs = m_lastPositionSecs;
    const double drift = expectedSecs - actualSecs;

    if (std::abs(drift) <= DRIFT_THRESHOLD_SECS) {
        return;
    }

    m_lastSeekTime = now;
    m_anchorSecs = expectedSecs;
    m_anchorLinkBeat = linkBeat;

    dispatcher()->dispatch("rewind", ActionData::make_arg1<muse::audio::secs_t>(expectedSecs));
    LOGI() << "Link drift seek" << drift << "expected" << expectedSecs << "actual" << actualSecs;
}
