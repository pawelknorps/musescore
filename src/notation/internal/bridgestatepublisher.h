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

#include <functional>

#include <QElapsedTimer>
#include <QJsonObject>

#include "modularity/ioc.h"
#include "async/asyncable.h"
#include "context/iglobalcontext.h"
#include "playback/iplaybackcontroller.h"

namespace mu::notation {
//! NOTE Publishes position (~30 Hz) and transport changes. One instance per bridge server:
//! it subscribes once, the server fans the events out to its clients.
class BridgeStatePublisher : public muse::Contextable, public muse::async::Asyncable
{
    muse::ContextInject<mu::context::IGlobalContext> globalContext = { this };
    muse::ContextInject<mu::playback::IPlaybackController> playbackController = { this };

public:
    using EventCallback = std::function<void(const QJsonObject&)>;

    BridgeStatePublisher(const muse::modularity::ContextPtr& iocCtx, EventCallback onEvent);

    void start();

    QJsonObject positionJson(muse::audio::secs_t secs, muse::midi::tick_t tick) const;
    QJsonObject transportJson() const;
    //! NOTE Minimal snapshot for clients to advance locally between anchors.
    QJsonObject anchorJson(muse::midi::tick_t tick) const;

    muse::audio::secs_t lastSecs() const { return m_lastSecs; }
    muse::midi::tick_t lastTick() const { return m_lastTick; }

private:
    EventCallback m_onEvent;

    QElapsedTimer m_throttle;
    muse::audio::secs_t m_lastSecs = 0;
    muse::midi::tick_t m_lastTick = 0;
};
}
