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
#include "bridgestatepublisher.h"

#include <chrono>
#include <cmath>

#include "notation/inotation.h"
#include "notation/imasternotation.h"
#include "notation/inotationplayback.h"
#include "notation/inotationelements.h"

#include "engraving/dom/score.h"
#include "engraving/types/fraction.h"

using namespace mu::notation;

static constexpr int POSITION_INTERVAL_MS = 33; // ~30 Hz

static uint64_t steadyMicros()
{
    using namespace std::chrono;
    return static_cast<uint64_t>(duration_cast<microseconds>(steady_clock::now().time_since_epoch()).count());
}

BridgeStatePublisher::BridgeStatePublisher(const muse::modularity::ContextPtr& iocCtx, EventCallback onEvent)
    : muse::Contextable(iocCtx), m_onEvent(std::move(onEvent))
{
}

void BridgeStatePublisher::start()
{
    playbackController()->currentPlaybackPositionChanged().onReceive(this,
                                                                     [this](muse::audio::secs_t secs, muse::midi::tick_t tick) {
        m_lastSecs = secs;
        m_lastTick = tick;

        if (m_throttle.isValid() && m_throttle.elapsed() < POSITION_INTERVAL_MS) {
            return;
        }
        m_throttle.restart();

        m_onEvent(positionJson(secs, tick));
    });

    playbackController()->isPlayingChanged().onNotify(this, [this]() {
        m_onEvent(transportJson());
        m_onEvent(positionJson(m_lastSecs, m_lastTick));
        m_onEvent(anchorJson(m_lastTick));
    });
}

QJsonObject BridgeStatePublisher::positionJson(muse::audio::secs_t secs, muse::midi::tick_t tick) const
{
    int bar = 1;
    int beat = 1;

    const INotationPtr notation = globalContext()->currentNotation();
    if (notation && notation->masterNotation()->playback()) {
        const MeasureBeat mb = notation->masterNotation()->playback()->beat(tick);
        bar = mb.measureIndex + 1;
        beat = std::max(1, static_cast<int>(std::floor(mb.beat)));
    }

    return QJsonObject {
        { "type", "position" },
        { "ms", static_cast<qint64>(std::llround(secs * 1000.0)) },
        { "tick", static_cast<qint64>(tick) },
        { "bar", bar },
        { "beat", beat },
        { "playing", playbackController()->isPlaying() },
    };
}

QJsonObject BridgeStatePublisher::anchorJson(muse::midi::tick_t tick) const
{
    double bpm = 0.0;

    const INotationPtr notation = globalContext()->currentNotation();
    if (notation && notation->elements()) {
        if (Score* score = notation->elements()->msScore()) {
            bpm = score->tempo(Fraction::fromTicks(tick)).val * 60.0;
        }
    }
    if (notation && notation->masterNotation()->playback()) {
        bpm *= notation->masterNotation()->playback()->tempoMultiplier();
    }

    return QJsonObject {
        { "type", "transport.anchor" },
        { "host_ts_us", static_cast<qint64>(steadyMicros()) },
        { "tick", static_cast<qint64>(tick) },
        { "bpm", bpm },
        { "playing", playbackController()->isPlaying() },
    };
}
QJsonObject BridgeStatePublisher::transportJson() const
{    QJsonValue loopFrom = QJsonValue::Null;
    QJsonValue loopTo = QJsonValue::Null;
    double speed = 1.0;

    const INotationPtr notation = globalContext()->currentNotation();
    if (notation && notation->masterNotation()->playback()) {
        const INotationPlaybackPtr playback = notation->masterNotation()->playback();
        const LoopBoundaries& loop = playback->loopBoundaries();
        if (loop.enabled && !loop.isNull()) {
            loopFrom = static_cast<qint64>(std::llround(playback->playedTickToSec(loop.loopInTick.ticks()) * 1000.0));
            loopTo = static_cast<qint64>(std::llround(playback->playedTickToSec(loop.loopOutTick.ticks()) * 1000.0));
        }
        speed = playback->tempoMultiplier();
    }

    return QJsonObject {
        { "type", "transport" },
        { "playing", playbackController()->isPlaying() },
        { "loopFromMs", loopFrom },
        { "loopToMs", loopTo },
        { "speed", speed },
    };
}
