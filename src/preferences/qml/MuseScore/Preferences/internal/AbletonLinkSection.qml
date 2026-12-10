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
import QtQuick

import Muse.Ui
import Muse.UiComponents

BaseSection {
    id: root

    property alias abletonLinkEnabled: abletonLinkToggle.checked
    property alias abletonLinkAudioEnabled: abletonLinkAudioToggle.checked
    property alias abletonLinkMuteLocalOutput: abletonLinkMuteLocalToggle.checked
    property int peerCount: 0

    signal abletonLinkEnabledChangeRequested(bool enabled)
    signal abletonLinkAudioEnabledChangeRequested(bool enabled)
    signal abletonLinkMuteLocalOutputChangeRequested(bool mute)

    title: qsTrc("preferences", "Ableton Link")

    ToggleButton {
        id: abletonLinkToggle

        width: (parent && parent.width > 0) ? parent.width : 650

        text: qsTrc("preferences", "Sync tempo and transport with other Ableton Link apps on the network")

        navigation.name: "AbletonLinkToggle"
        navigation.panel: root.navigation

        onToggled: {
            root.abletonLinkEnabledChangeRequested(!checked)
        }
    }

    StyledTextLabel {
        width: (parent && parent.width > 0) ? parent.width : 650

        text: !root.abletonLinkEnabled
              ? qsTrc("preferences", "Ableton Link is disabled")
              : (root.peerCount === 0
                 ? qsTrc("preferences", "No peers connected")
                 : qsTrc("preferences", "Peers connected: %1").arg(root.peerCount))

        opacity: ui.theme.itemOpacityDisabled
    }

    ToggleButton {
        id: abletonLinkAudioToggle

        enabled: root.abletonLinkEnabled
        width: (parent && parent.width > 0) ? parent.width : 650

        text: qsTrc("preferences", "Share audio with Ableton Live (experimental)")

        navigation.name: "AbletonLinkAudioToggle"
        navigation.panel: root.navigation

        onToggled: {
            root.abletonLinkAudioEnabledChangeRequested(!checked)
        }
    }

    ToggleButton {
        id: abletonLinkMuteLocalToggle

        enabled: root.abletonLinkAudioEnabled
        width: (parent && parent.width > 0) ? parent.width : 650

        text: qsTrc("preferences", "Mute MuseScore output (monitor through Live)")

        navigation.name: "AbletonLinkMuteLocalOutputToggle"
        navigation.panel: root.navigation

        onToggled: {
            root.abletonLinkMuteLocalOutputChangeRequested(!checked)
        }
    }
}
