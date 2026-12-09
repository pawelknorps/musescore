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

#include <chrono>
#include <cstddef>
#include <functional>

#include <ableton/Link.hpp>

namespace mu::link {
//! Thin owner of an ableton::Link instance.
//! All methods are application-thread methods (they capture/commit the app session state).
class LinkSession
{
public:
    LinkSession();

    void setEnabled(bool enabled);
    bool isEnabled() const;
    void enableStartStopSync(bool enabled);

    std::size_t numPeers() const;

    double tempo() const;
    void setTempo(double bpm);

    bool isPlaying() const;
    void setIsPlaying(bool playing);

    //! Current Link beat value for a 4/4 quantum.
    double beat() const;
    //! Current Link time in microseconds.
    std::chrono::microseconds now() const;

    void setNumPeersCallback(std::function<void(std::size_t)> callback);
    void setTempoCallback(std::function<void(double)> callback);
    void setStartStopCallback(std::function<void(bool)> callback);

private:
    static constexpr double QUANTUM = 4.0;

    ableton::Link m_link{ 120.0 };
};
}
