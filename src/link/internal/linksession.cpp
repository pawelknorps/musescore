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

using namespace mu::link;

LinkSession::LinkSession()
{
    m_link.enableStartStopSync(true);
}

void LinkSession::setEnabled(bool enabled)
{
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

std::size_t LinkSession::numPeers() const
{
    return m_link.numPeers();
}

double LinkSession::tempo() const
{
    ableton::Link::SessionState state = m_link.captureAppSessionState();
    return state.tempo();
}

void LinkSession::setTempo(double bpm)
{
    ableton::Link::SessionState state = m_link.captureAppSessionState();
    state.setTempo(bpm, now());
    m_link.commitAppSessionState(state);
}

bool LinkSession::isPlaying() const
{
    ableton::Link::SessionState state = m_link.captureAppSessionState();
    return state.isPlaying();
}

void LinkSession::setIsPlaying(bool playing)
{
    ableton::Link::SessionState state = m_link.captureAppSessionState();
    state.setIsPlaying(playing, now());
    m_link.commitAppSessionState(state);
}

double LinkSession::beat() const
{
    ableton::Link::SessionState state = m_link.captureAppSessionState();
    return state.beatAtTime(now(), QUANTUM);
}

std::chrono::microseconds LinkSession::now() const
{
    return m_link.clock().micros();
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
