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

#pragma once

#include "audio/engine/internal/abstracteventsequencer.h"

#include "vsttypes.h"

namespace muse::vst {
class VstSequencer : public audio::engine::AbstractEventSequencer<VstEvent, ParamChangeEvent, muse::audio::gain_t>
{
public:
    void init(ParamsMapping&& mapping, bool useDynamicEvents);

    muse::audio::gain_t currentGain() const;

    //! When enabled, dynamics are routed to the plugin as MIDI controllers (CC11 Expression and
    //! CC1 Modulation) instead of being applied as a host gain. ON by default for VST: third-party
    //! libraries (Spitfire-class) crossfade their dynamic layers on CC1 and ignore a host gain.
    bool isMidiDynamicRoutingEnabled() const { return m_midiDynamicRouting; }

private:
    void updateOffStreamEvents(const mpe::PlaybackEventsMap& events, const mpe::DynamicLevelLayers& dynamics) override;
    void updateMainStreamEvents(const mpe::PlaybackEventsMap& events, const mpe::DynamicLevelLayers& dynamics) override;

    using SostenutoTimeAndDurations = std::vector<mpe::TimestampAndDuration>;

    //! The articulation/technique switches (UACC v2, CC32) that are in effect from a given timestamp,
    //! derived from mpe::TextArticulationEvent / mpe::SoundPresetChangeEvent
    using StickySwitches = std::map<mpe::timestamp_t, int>;

    void addPlaybackEvents(EventSequenceMap& destination, const mpe::PlaybackEventsMap& events, int initialStickyUaccValue);
    void addDynamicEvents(EventSequenceMap& destination, const mpe::DynamicLevelLayers& layers);
    void addMidiDynamicEvents(EventSequenceMap& destination, const mpe::DynamicLevelLayers& layers);
    void addMidiDynamicPoint(EventSequenceMap& destination, mpe::timestamp_t timestamp, mpe::dynamic_level_t level,
                             size_t& emittedCc11, int& lastCc11);
    //! The last note emitted in a given voice: its note-off may be pushed later to create a legato
    //! overlap with the following note. Tracked per voice so stacked voices do not cross-extend.
    struct PreviousNoteInfo {
        bool valid = false;
        int32_t noteId = -1;
        mpe::timestamp_t noteOnTimestamp = 0;
        mpe::timestamp_t noteOffTimestamp = 0;
        bool hasNoteOff = false;
    };
    using PreviousNotesByVoice = std::map<mpe::voice_layer_idx_t, PreviousNoteInfo>;

    void addNoteEvent(EventSequenceMap& destination, const mpe::NoteEvent& noteEvent, SostenutoTimeAndDurations& sostenutoTimeAndDurations,
                      int stickyUaccValue, int& activeUaccValue, int& emittedUaccSwitches,
                      PreviousNotesByVoice& previousNotes, size_t& emittedLegatoOverlaps);
    bool moveNoteOffEvent(EventSequenceMap& destination, int32_t noteId, mpe::timestamp_t fromTimestamp,
                          mpe::timestamp_t toTimestamp);
    void addPedalEvent(EventSequenceMap& destination, const mpe::ArticulationMeta& meta);
    void addControlChangeEvent(EventSequenceMap& destination, const mpe::timestamp_t timestamp, const mpe::ControllerChangeEvent& event);
    void addParamChange(EventSequenceMap& destination, const mpe::timestamp_t timestamp, const ControlIdx controlIdx,
                        const PluginParamValue value);
    void addPitchCurve(EventSequenceMap& destination, const mpe::NoteEvent& noteEvent, const mpe::ArticulationMeta& artMeta);
    void addSostenutoEvents(EventSequenceMap& destination, const SostenutoTimeAndDurations& sostenutoTimeAndDurations);

    void sortNoteOnEventsByPitch(EventSequenceMap& destination);

    StickySwitches collectStickyArticulationSwitches(const mpe::PlaybackEventsMap& events) const;
    int uaccValueForNote(const mpe::NoteEvent& noteEvent, int stickyValue, mpe::ArticulationType& resolvedType) const;
    bool addUaccSwitch(EventSequenceMap& destination, mpe::timestamp_t noteOnTimestamp, int value,
                       mpe::ArticulationType resolvedArticulation, const char* source);

    VstEvent buildEvent(const Steinberg::Vst::Event::EventTypes type, const int32_t noteIdx, const float velocityFraction,
                        const float tuning) const;

    int32_t noteIndex(const mpe::pitch_level_t pitchLevel) const;
    float noteTuning(const mpe::NoteEvent& noteEvent, const int noteIdx) const;
    float noteVelocityFraction(const mpe::NoteEvent& noteEvent) const;
    float expressionLevel(const mpe::dynamic_level_t dynamicLevel) const;
    float pitchBendLevel(const mpe::pitch_level_t pitchLevel) const;

    bool m_inited = false;
    bool m_useDynamicEvents = false;
    //! See isMidiDynamicRoutingEnabled(). Per-track/library toggle is a later slice.
    bool m_midiDynamicRouting = true;
    ParamsMapping m_mapping;

    //! Last UACC v2 switch (CC32) value that was sent to the plugin; 1 = ord/arco (UACC v2 base value)
    int m_activeUaccValue = 1;
    bool m_uaccSummaryLogged = false;
    bool m_uaccMappingMissingLogged = false;
    bool m_dynamicsSummaryLogged = false;
    bool m_legatoSummaryLogged = false;
};
}
