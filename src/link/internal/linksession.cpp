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

#include "linksession.h"

#include <cmath>
#include <string>

#include "log.h"
#include "network/api/websocketserverapi.h"

using namespace mu::link;

LinkSession::LinkSession()
{
    m_link.enableStartStopSync(true);
}

void LinkSession::setEnabled(bool enabled)
{
    if (!enabled) {
        setAudioEnabled(false);
    }
    m_link.enable(enabled);
}

bool LinkSession::isEnabled() const
{
    return m_link.isEnabled();
}

void LinkSession::enableStartStopSync(bool enabled)
{
    m_link.enableStartStopSync(enabled);
}

void LinkSession::setAudioEnabled(bool enabled)
{
    if (enabled == m_audioEnabled.load()) {
        return;
    }

    if (enabled) {
        m_link.enableLinkAudio(true);
        //! NOTE Two instances share the Link session; include the bridge port so
        //! they are distinguishable in Live's Link settings. The default port keeps
        //! the historical name.
        const int bridgePort = muse::network::api::WebSocketServerApi::lastListenPort();
        const std::string peerName = (bridgePort == 0 || bridgePort == 8766)
                                     ? std::string("MuseScore")
                                     : "MuseScore (" + std::to_string(bridgePort) + ")";
        m_sink = std::make_unique<ableton::LinkAudioSink>(m_link, peerName, 8192);
        m_audioEnabled.store(true);
        LOGI() << "Link Audio enabled";
    } else {
        m_audioEnabled.store(false);
        // Teardown order on Link 4.1.1: sink first, then disable audio.
        m_sink.reset();
        m_link.enableLinkAudio(false);
        LOGI() << "Link Audio disabled";
    }
}

bool LinkSession::isAudioEnabled() const
{
    return m_audioEnabled.load();
}

std::size_t LinkSession::numPeers() const
{
    return m_link.numPeers();
}

double LinkSession::tempo() const
{
    ableton::LinkAudio::SessionState state = m_link.captureAppSessionState();
    return state.tempo();
}

void LinkSession::setTempo(double bpm)
{
    ableton::LinkAudio::SessionState state = m_link.captureAppSessionState();
    state.setTempo(bpm, now());
    m_link.commitAppSessionState(state);
}

bool LinkSession::isPlaying() const
{
    ableton::LinkAudio::SessionState state = m_link.captureAppSessionState();
    return state.isPlaying();
}

void LinkSession::setIsPlaying(bool playing)
{
    ableton::LinkAudio::SessionState state = m_link.captureAppSessionState();
    state.setIsPlaying(playing, now());
    m_link.commitAppSessionState(state);
}

double LinkSession::beat() const
{
    ableton::LinkAudio::SessionState state = m_link.captureAppSessionState();
    return state.beatAtTime(now(), QUANTUM);
}

std::chrono::microseconds LinkSession::now() const
{
    return m_link.clock().micros();
}

bool LinkSession::writeAudio(const float* interleaved, std::size_t numFrames, std::size_t numChannels,
                             std::uint32_t sampleRate, double secondsAtBufferBegin)
{
    if (!m_audioEnabled.load(std::memory_order_relaxed) || !m_sink) {
        return false;
    }

    ableton::LinkAudioSink::BufferHandle handle(*m_sink);
    if (!handle) {
        // No peer subscribes (or no buffer available). Log at most once per 1000 buffers.
        const std::uint64_t dropped = m_droppedBuffers.fetch_add(1, std::memory_order_relaxed) + 1;
        if (dropped % 1000 == 0) {
            LOGI() << "Link Audio: no subscriber, dropped" << dropped << "buffers";
        }
        return false;
    }

    const std::size_t totalSamples = numFrames * numChannels;
    if (totalSamples > handle.maxNumSamples) {
        return false;
    }

    for (std::size_t i = 0; i < totalSamples; ++i) {
        handle.samples[i] = ableton::util::floatToInt16(interleaved[i]);
    }

    ableton::LinkAudio::SessionState state = m_link.captureAppSessionState();
    const auto nowUs = m_link.clock().micros();

    //! `secondsAtBufferBegin` is the *score* position, not a host timestamp: it cannot be
    //! subtracted from the Link clock (doing so produced absurd beats such as -504718 and made
    //! the receiver treat every buffer as a discontinuity). The only correct host-time mapping
    //! is "this buffer started one buffer-duration ago".
    const auto bufferDurationUs = std::chrono::microseconds(
        sampleRate > 0 ? static_cast<std::int64_t>(std::llround(1'000'000.0 * static_cast<double>(numFrames)
                                                                / static_cast<double>(sampleRate)))
                       : 0);
    (void)secondsAtBufferBegin;
    const auto bufferBegin = nowUs - bufferDurationUs;

    double beatsAtBufferBegin = state.beatAtTime(bufferBegin, QUANTUM);
    if (!std::isfinite(beatsAtBufferBegin)) {
        beatsAtBufferBegin = 0.0;
        if (!m_fallbackLogged.exchange(true)) {
            LOGE() << "Link Audio: invalid beat mapping, committing with beatsAtBufferBegin=0";
        }
    }

    handle.commit(state, beatsAtBufferBegin, QUANTUM, numFrames, numChannels, sampleRate);

    //! Visibility for the "peer listed but Dropouts / 0 ms buffered" case: prove whether we are
    //! committing at all, and with which geometry. One line per 500 buffers keeps logs quiet.
    const std::uint64_t committed = m_committedBuffers.fetch_add(1, std::memory_order_relaxed) + 1;
    if (committed == 1) {
        LOGI() << "Link Audio: first commit" << numFrames << "frames" << numChannels << "ch" << sampleRate
               << "Hz beat" << beatsAtBufferBegin;
    } else if (committed % 5000 == 0) {
        LOGI() << "Link Audio: committed" << committed << "buffers";
    }
    return true;
}

void LinkSession::setNumPeersCallback(std::function<void(std::size_t)> callback)
{
    m_link.setNumPeersCallback(std::move(callback));
}

void LinkSession::setTempoCallback(std::function<void(double)> callback)
{
    m_link.setTempoCallback(std::move(callback));
}

void LinkSession::setStartStopCallback(std::function<void(bool)> callback)
{
    m_link.setStartStopCallback(std::move(callback));
}
