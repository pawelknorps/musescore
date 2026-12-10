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

#include <QObject>

#include "modularity/ioc.h"
#include "async/asyncable.h"

#include "actions/iactionsdispatcher.h"
#include "audio/engine/iaudioengine.h"
#include "notation/inotationconfiguration.h"
#include "playback/iplaybackcontroller.h"

#include "link/ilinkcontroller.h"
#include "linksession.h"

class QTimer;

namespace mu::link {
class LinkController : public QObject, public ILinkController, public muse::Contextable, public muse::async::Asyncable
{
    Q_OBJECT

    muse::GlobalInject<notation::INotationConfiguration> notationConfiguration;
    muse::ContextInject<playback::IPlaybackController> playbackController = { this };
    muse::ContextInject<muse::actions::IActionsDispatcher> dispatcher = { this };
    muse::ContextInject<muse::audio::engine::IAudioEngine> audioEngine = { this };

public:
    explicit LinkController(const muse::modularity::ContextPtr& iocCtx);

    void init();
    void deinit();

    std::size_t numPeers() const override;
    muse::async::Notification numPeersChanged() const override;

private:
    void applyEnabledState();
    void applyAudioState();
    void ensureTapRegistered();
    void onLocalPlayingChanged();
    void onLocalTempoChanged();
    void onLinkTempoChanged(double bpm);
    void onLinkStartStopChanged(bool playing);
    void onTimer();

    void syncTempoToLink();
    void correctDrift();
    void updatePeers();
    void anchorSync();
    void reanchorSync();

    bool isRunning() const;
    double baseTempoBpm() const;

    LinkSession m_session;
    QTimer* m_timer = nullptr;

    bool m_applyingRemote = false;
    bool m_wasPlaying = false;
    bool m_anchorValid = false;
    bool m_pendingInitialTempo = false;

    double m_lastPositionSecs = 0.0;
    double m_anchorSecs = 0.0;
    double m_anchorLinkBeat = 0.0;
    double m_lastLinkTempo = 0.0;
    bool m_lastLinkPlaying = false;

    std::chrono::microseconds m_lastSeekTime{ 0 };

    std::size_t m_peers = 0;
    muse::async::Notification m_numPeersChanged;
    bool m_tapRegistered = false;
    bool m_localMonitorMuted = false;
};
}
