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

#pragma once

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>

#include <ableton/LinkAudio.hpp>
#include <ableton/util/FloatIntConversion.hpp>

namespace mu::link {
//! Thin owner of an ableton::LinkAudio instance plus the Link Audio sink.
//! All control methods are application-thread methods; writeAudio() is called
//! from the audio thread and must stay allocation-free.
class LinkSession
{
public:
    LinkSession();

    void setEnabled(bool enabled);
    bool isEnabled() const;
    void enableStartStopSync(bool enabled);

    //! Create/destroy the Link Audio sink. Requires Link itself to be enabled.
    void setAudioEnabled(bool enabled);
    bool isAudioEnabled() const;

    std::size_t numPeers() const;

    double tempo() const;
    void setTempo(double bpm);

    bool isPlaying() const;
    void setIsPlaying(bool playing);

    //! Current Link beat value for a 4/4 quantum.
    double beat() const;
    //! Current Link time in microseconds.
    std::chrono::microseconds now() const;

    //! Called from the audio thread with the final interleaved output block.
    //! Returns true when the block was committed to a subscriber.
    bool writeAudio(const float* interleaved, std::size_t numFrames, std::size_t numChannels,
                    std::uint32_t sampleRate, double secondsAtBufferBegin);

    void setNumPeersCallback(std::function<void(std::size_t)> callback);
    void setTempoCallback(std::function<void(double)> callback);
    void setStartStopCallback(std::function<void(bool)> callback);

private:
    static constexpr double QUANTUM = 4.0;

    ableton::LinkAudio m_link{ 120.0, "MuseScore" };
    std::unique_ptr<ableton::LinkAudioSink> m_sink;
    std::atomic<bool> m_audioEnabled{ false };
    std::atomic<std::uint64_t> m_droppedBuffers{ 0 };
    std::atomic<std::uint64_t> m_committedBuffers{ 0 };
    std::atomic<bool> m_fallbackLogged{ false };
};
}
