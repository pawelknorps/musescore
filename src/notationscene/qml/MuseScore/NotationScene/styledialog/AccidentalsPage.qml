/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-CLA-applies
 *
 * MuseScore
 * Music Composition & Notation
 *
 * Copyright (C) 2025 MuseScore Limited and others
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
import QtQuick
import QtQuick.Layouts

import MuseScore.NotationScene
import Muse.UiComponents

StyledFlickable {
    id: root

    contentWidth: Math.max(contentLayout.implicitWidth, root.width)
    contentHeight: contentLayout.implicitHeight

    AccidentalsPageModel {
        id: accidentalsPageModel
    }

    ColumnLayout {
        id: contentLayout
        width: parent.width
        spacing: 12

        StyledGroupBox {
            Layout.fillWidth: true
            title: qsTrc("notation/editstyle/accidentals", "Accidentals")

            StyleSpinboxWithReset {
                styleItem: accidentalsPageModel.bracketedAccidentalPadding
                label: qsTrc("notation/editstyle/accidentals", "Padding inside parentheses:")

                suffix: qsTrc("global", "sp")
                decimals: 3
                step: 0.1
                min: -10.0
                max: 10.0

                labelAreaWidth: -1
                controlAreaWidth: spinBoxWidth
            }
        }

        StyledGroupBox {
            Layout.fillWidth: true
            title: qsTrc("notation/editstyle/accidentals", "Courtesy accidentals")

            ColumnLayout {
                spacing: 12

                ToggleButton {
                    text: qsTrc("notation/editstyle/accidentals", "Show automatic courtesy accidentals")
                    checked: accidentalsPageModel.courtesyAccidentalsEnabled.value
                             && accidentalsPageModel.courtesyAccidentalMeasures.value > 0

                    onToggled: {
                        const enable = !checked
                        if (enable && accidentalsPageModel.courtesyAccidentalMeasures.value <= 0) {
                            accidentalsPageModel.courtesyAccidentalMeasures.value = 1
                        }
                        accidentalsPageModel.courtesyAccidentalsEnabled.value = enable
                    }
                }

                StyleSpinboxWithReset {
                    styleItem: accidentalsPageModel.courtesyAccidentalMeasures
                    label: qsTrc("notation/editstyle/accidentals", "Previous measures (0 disables):")
                    min: 0
                    max: 16
                    decimals: 0
                    step: 1
                    labelAreaWidth: -1
                    controlAreaWidth: spinBoxWidth
                }

                StyleToggle {
                    styleItem: accidentalsPageModel.parenthesizeCourtesyAccidentals
                    text: qsTrc("notation/editstyle/accidentals", "Put courtesy accidentals in parentheses")
                }
            }
        }

        StyledGroupBox {
            Layout.fillWidth: true
            title: qsTrc("notation/editstyle/accidentals", "MIDI spelling weights")

            ColumnLayout {
                spacing: 12

                StyleSpinboxWithReset {
                    styleItem: accidentalsPageModel.midiChordHomonymPenalty
                    label: qsTrc("notation/editstyle/accidentals", "Same-note-name penalty:")
                    min: 0
                    max: 30
                    decimals: 0
                    step: 1
                    labelAreaWidth: -1
                    controlAreaWidth: spinBoxWidth
                }

                StyleSpinboxWithReset {
                    styleItem: accidentalsPageModel.midiChordKeyInfluence
                    label: qsTrc("notation/editstyle/accidentals", "Chord key signature influence:")
                    min: 0
                    max: 2
                    decimals: 2
                    step: 0.1
                    labelAreaWidth: -1
                    controlAreaWidth: spinBoxWidth
                }

                StyleSpinboxWithReset {
                    styleItem: accidentalsPageModel.midiMelodicKeyWeight
                    label: qsTrc("notation/editstyle/accidentals", "Melodic key signature weight:")
                    min: 0
                    max: 30
                    decimals: 0
                    step: 1
                    labelAreaWidth: -1
                    controlAreaWidth: spinBoxWidth
                }

                StyleSpinboxWithReset {
                    styleItem: accidentalsPageModel.midiMelodicIntervalWeight
                    label: qsTrc("notation/editstyle/accidentals", "Melodic interval weight:")
                    min: 0
                    max: 30
                    decimals: 0
                    step: 1
                    labelAreaWidth: -1
                    controlAreaWidth: spinBoxWidth
                }
            }
        }

        StyledGroupBox {
            Layout.fillWidth: true
            title: qsTrc("notation/editstyle/accidentals", "Multiple accidentals in chords")

            ColumnLayout {
                spacing: 12

                StyleToggleWithImage {
                    id: followNoteOffset
                    styleItem: accidentalsPageModel.accidFollowNoteOffset
                    imageON: "accidentalImages/followOffset-ON.png"
                    imageOFF: "accidentalImages/followOffset-OFF.png"
                    text: qsTrc("notation", "Keep accidentals close to offset notes")
                }

                StyleToggleWithImage {
                    id: keepSecondsTogether
                    styleItem: accidentalsPageModel.keepAccidentalSecondsTogether
                    imageON: "accidentalImages/secondsAdjacent-ON.png"
                    imageOFF: "accidentalImages/secondsAdjacent-OFF.png"
                    text: qsTrc("notation", "Pair accidentals on seconds")
                }

                StyleToggleWithImage {
                    id: alignOctavesAcrossSubChords
                    styleItem: accidentalsPageModel.alignAccidentalOctavesAcrossSubChords
                    imageON: "accidentalImages/octaveSubchord-ON.png"
                    imageOFF: "accidentalImages/octaveSubchord-OFF.png"
                    text: qsTrc("notation", "Align accidentals an octave apart across subchords")
                }

                StyleToggleWithImage {
                    id: alignOffsetOctaveAccidentals
                    styleItem: accidentalsPageModel.alignOffsetOctaveAccidentals
                    imageON: "accidentalImages/octaveOffset-ON.png"
                    imageOFF: "accidentalImages/octaveOffset-OFF.png"
                    text: qsTrc("notation", "Align accidentals on offset octaves")
                }
            }
        }
    }
}
