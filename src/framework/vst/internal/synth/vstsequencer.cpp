/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-CLA-applies
 *
 * MuseScore
 * Music Composition & Notation
 *
 * Copyright (C) 2022 MuseScore Limited and others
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

#include "vstsequencer.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <string>

#include "legatooverlap.h"
#include "global/interpolation.h"
#include "mpe/internal/articulationstringutils.h"

using namespace muse;
using namespace muse::vst;

static constexpr ControlIdx MODWHEEL_IDX = static_cast<ControlIdx>(Steinberg::Vst::kCtrlModWheel);
static constexpr ControlIdx EXPRESSION_IDX = static_cast<ControlIdx>(Steinberg::Vst::kCtrlExpression);
static constexpr ControlIdx SUSTAIN_IDX = static_cast<ControlIdx>(Steinberg::Vst::kCtrlSustainOnOff);
static constexpr ControlIdx SOSTENUTO_IDX = static_cast<ControlIdx>(Steinberg::Vst::kCtrlSustenutoOnOff);
static constexpr ControlIdx PITCH_BEND_IDX = static_cast<ControlIdx>(Steinberg::Vst::kPitchBend);

//! MIDI dynamic routing (CC11 Expression + CC1 Modulation) tuning.
//! NOTE: the mpe dynamic level is a 0..10000 percentage; it is scaled linearly to the MIDI range.
//! `MODULATION_PEAK_VALUE` is the CC1 value reached at the loudest dynamic. Spitfire-class libraries
//! crossfade their dynamic *layers* on CC1, and each library wants a slightly different peak; the
//! per-library trim is a later slice, so this single constant is the only knob for now.
static constexpr int MODULATION_PEAK_VALUE = 127;
//! Sparse dynamic points closer than this are treated as an already-sampled curve (hairpins arrive
//! pre-sampled: ~24+ points per spanner), so no extra interpolation is inserted. A larger gap is
//! ramped linearly. The sequencer has no tempo context, so "one beat" is approximated as
//! 500 ms (one beat at 120 BPM) rather than derived from the score.
static constexpr mpe::timestamp_t DYNAMIC_RAMP_GAP_THRESHOLD_US = 500 * 1000;
static constexpr int DYNAMIC_RAMP_STEPS = 8;

//! UACC v2 (Spitfire Audio Universal Articulation Controller), sent as MIDI CC32.
//! NOTE: this is the built-in default map only; per-library overrides are a later slice.
//! Ordered by specificity: the first articulation found on the note wins, so an explicit
//! technique (e.g. pizzicato inside a slur) takes precedence over a generic Legato.
static const std::vector<std::pair<mpe::ArticulationType, int> > UACC_V2_ARTICULATION_VALUES {
    { mpe::ArticulationType::Pizzicato, 56 },           // pizz
    { mpe::ArticulationType::SnapPizzicato, 56 },       // pizz
    { mpe::ArticulationType::RandomPizzicato, 56 },     // pizz
    { mpe::ArticulationType::ColLegno, 58 },            // col legno
    { mpe::ArticulationType::SulPont, 18 },             // sul pont
    { mpe::ArticulationType::Mute, 7 },                 // con sord
    { mpe::ArticulationType::Tremolo8th, 11 },          // tremolo
    { mpe::ArticulationType::Tremolo16th, 11 },         // tremolo
    { mpe::ArticulationType::Tremolo32nd, 11 },         // tremolo
    { mpe::ArticulationType::Tremolo64th, 11 },         // tremolo
    { mpe::ArticulationType::TremoloBuzz, 11 },         // flutter
    { mpe::ArticulationType::TremoloBar, 11 },          // tremolo
    { mpe::ArticulationType::Staccatissimo, 42 },       // spiccato / staccatissimo
    { mpe::ArticulationType::Staccato, 44 },            // staccato
    { mpe::ArticulationType::Tenuto, 50 },              // tenuto
    { mpe::ArticulationType::Marcato, 52 },             // marcato
    { mpe::ArticulationType::Legato, 20 },              // legato
    { mpe::ArticulationType::Open, 1 },                 // arco / ord
    { mpe::ArticulationType::Standard, 1 },             // arco / ord
};

//! Same default map, for sticky text/sound-preset switches (e.g. "pizz." expressions, sound flags).
//! Tokens are matched as lowercase substrings of the normalized text.
struct UaccTextEntry {
    const char* token;
    int value;
};

static const UaccTextEntry UACC_V2_TEXT_VALUES[] = {
    { "pizz", 56 },
    { "collegno", 58 },
    { "col legno", 58 },
    { "pont", 18 },
    { "sord", 7 },
    { "mute", 7 },
    { "flutter", 11 },
    { "trem", 11 },
    { "spicc", 42 },
    { "staccatiss", 42 },
    { "stacc", 44 },
    { "tenuto", 50 },
    { "marcato", 52 },
    { "legato", 20 },
    { "arco", 1 },
    { "ordinario", 1 },
    { "ordinary", 1 },
};

static constexpr int UACC_V2_BASE_VALUE = 1; // ord/arco
//! CC32 (Bank Select LSB) is resolved through the plugin's IMidiMapping, like the other supported
//! controllers, so it is routed as a regular parameter change rather than a raw legacy MIDI event.
static constexpr ControlIdx UACC_CC_IDX = static_cast<ControlIdx>(Steinberg::Vst::kCtrlBankSelectLSB);
static constexpr mpe::timestamp_t UACC_SWITCH_LEAD_TIME = 15 * 1000; // 15 ms (mpe timestamps are microseconds)

//! Legato overlap: a following legato note extends the previous note-off past its own note-on by a
//! small amount instead of leaving a gap. Beyond this rest gap the previous event is not considered
//! contiguous, so no overlap is invented across a rest.
static constexpr mpe::timestamp_t LEGATO_MAX_REST_GAP_US = 250 * 1000; // 250 ms

//! Duration-aware articulation routing for notes without an explicit articulation: third-party
//! libraries expect a short note to pick a short-sample articulation even when the score says ord.
static constexpr mpe::timestamp_t ARTICULATION_SPICCATO_MAX_US = 140 * 1000; // < 140 ms -> spiccato (42)
static constexpr mpe::timestamp_t ARTICULATION_STACCATO_MAX_US = 320 * 1000; // < 320 ms -> staccato (44)

static int uaccValueFromText(const muse::String& raw)
{
    std::string text = raw.toStdString();
    std::transform(text.cbegin(), text.cend(), text.begin(), [](const unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    text.erase(std::remove_if(text.begin(), text.end(), [](const char c) {
        return c == '.' || c == ',' || c == '_' || c == '-';
    }), text.end());

    for (const UaccTextEntry& entry : UACC_V2_TEXT_VALUES) {
        if (text.find(entry.token) != std::string::npos) {
            return entry.value;
        }
    }

    return 0;
}


static const mpe::ArticulationTypeSet SUSTAIN_PEDAL_CC_SUPPORTED_TYPES {
    mpe::ArticulationType::Pedal,
};

static const mpe::ArticulationTypeSet SOSTENUTO_PEDAL_CC_SUPPORTED_TYPES {
    mpe::ArticulationType::LaissezVibrer,
};

static const mpe::ArticulationTypeSet BEND_SUPPORTED_TYPES {
    mpe::ArticulationType::Multibend, mpe::ArticulationType::ContinuousGlissando,
};

void VstSequencer::init(ParamsMapping&& mapping, bool useDynamicEvents)
{
    m_mapping = std::move(mapping);
    m_useDynamicEvents = useDynamicEvents;
    m_inited = true;

    updateMainStreamEvents(m_playbackData.originEvents, m_playbackData.dynamics);
}

void VstSequencer::updateOffStreamEvents(const mpe::PlaybackEventsMap& events, const mpe::DynamicLevelLayers& dynamics)
{
    addPlaybackEvents(m_offStreamEvents, events, m_activeUaccValue);

    if (m_midiDynamicRouting) {
        addMidiDynamicEvents(m_offStreamEvents, dynamics);
    } else if (m_useDynamicEvents) {
        addDynamicEvents(m_offStreamEvents, dynamics);
    }

    updateOffSequenceIterator();
}

void VstSequencer::updateMainStreamEvents(const mpe::PlaybackEventsMap& events, const mpe::DynamicLevelLayers& dynamics)
{
    if (!m_inited) {
        return;
    }

    m_mainStreamEvents.clear();

    if (m_onMainStreamFlushed) {
        m_onMainStreamFlushed();
    }

    addPlaybackEvents(m_mainStreamEvents, events, UACC_V2_BASE_VALUE);
    sortNoteOnEventsByPitch(m_mainStreamEvents);

    if (m_midiDynamicRouting) {
        addMidiDynamicEvents(m_mainStreamEvents, dynamics);
    } else if (m_useDynamicEvents) {
        addDynamicEvents(m_mainStreamEvents, dynamics);
    }

    updateMainSequenceIterator();
}

muse::audio::gain_t VstSequencer::currentGain() const
{
    if (m_midiDynamicRouting) {
        //! Dynamics are delivered to the plugin as MIDI controllers; the host gain must stay neutral
        //! to avoid attenuating a second time.
        return 1.f;
    }

    if (m_useDynamicEvents) {
        mpe::dynamic_level_t currentDynamicLevel = dynamicLevel(m_playbackPosition);
        return expressionLevel(currentDynamicLevel);
    }

    return 0.5f;
}

void VstSequencer::addPlaybackEvents(EventSequenceMap& destination, const mpe::PlaybackEventsMap& events,
                                     const int initialStickyUaccValue)
{
    SostenutoTimeAndDurations sostenutoTimeAndDurations;

    const StickySwitches stickySwitches = collectStickyArticulationSwitches(events);
    auto stickyIt = stickySwitches.cbegin();
    int stickyUaccValue = initialStickyUaccValue;

    int activeUaccValue = m_activeUaccValue;
    int emittedUaccSwitches = 0;

    PreviousNotesByVoice previousNotes;
    size_t emittedLegatoOverlaps = 0;

    for (const auto& evPair : events) {
        //! A text articulation / sound preset applies from its own timestamp, including to the notes
        //! emitted at the same timestamp
        while (stickyIt != stickySwitches.cend() && stickyIt->first <= evPair.first) {
            stickyUaccValue = stickyIt->second;
            ++stickyIt;
        }

        for (const mpe::PlaybackEvent& event : evPair.second) {
            if (std::holds_alternative<mpe::NoteEvent>(event)) {
                addNoteEvent(destination, std::get<mpe::NoteEvent>(event), sostenutoTimeAndDurations,
                             stickyUaccValue, activeUaccValue, emittedUaccSwitches,
                             previousNotes, emittedLegatoOverlaps);
            } else if (std::holds_alternative<mpe::ControllerChangeEvent>(event)) {
                addControlChangeEvent(destination, evPair.first, std::get<mpe::ControllerChangeEvent>(event));
            }
        }
    }

    m_activeUaccValue = activeUaccValue;

    if (emittedUaccSwitches > 0 && !m_uaccSummaryLogged) {
        LOGI() << "UACC: emitted " << emittedUaccSwitches << " articulation switch(es) via CC32";
        m_uaccSummaryLogged = true;
    }

    if (emittedLegatoOverlaps > 0 && !m_legatoSummaryLogged) {
        LOGI() << "LEGATO: extended " << emittedLegatoOverlaps << " previous note-off(s) to overlap the following note";
        m_legatoSummaryLogged = true;
    }

    addSostenutoEvents(destination, sostenutoTimeAndDurations);
}

void VstSequencer::addDynamicEvents(EventSequenceMap& destination, const mpe::DynamicLevelLayers& layers)
{
    for (const auto& layer : layers) {
        for (const auto& dynamic : layer.second) {
            destination[dynamic.first].emplace_back(expressionLevel(dynamic.second));
        }
    }
}

void VstSequencer::addMidiDynamicEvents(EventSequenceMap& destination, const mpe::DynamicLevelLayers& layers)
{
    size_t emittedCc11 = 0;
    int lastCc11 = -1;

    for (const auto& layer : layers) {
        const std::vector<mpe::SampledDynamicPoint> points
            = mpe::sampleDynamicLevels(layer.second, DYNAMIC_RAMP_GAP_THRESHOLD_US, DYNAMIC_RAMP_STEPS);

        for (const mpe::SampledDynamicPoint& point : points) {
            addMidiDynamicPoint(destination, point.timestamp, point.level, emittedCc11, lastCc11);
        }
    }

    if (emittedCc11 > 0 && !m_dynamicsSummaryLogged) {
        LOGI() << "DYNAMICS: emitted " << emittedCc11 << " CC11 at level " << lastCc11
               << " (CC1 peak " << MODULATION_PEAK_VALUE << ")";
        m_dynamicsSummaryLogged = true;
    }
}

void VstSequencer::addMidiDynamicPoint(EventSequenceMap& destination, const mpe::timestamp_t timestamp,
                                      const mpe::dynamic_level_t level, size_t& emittedCc11, int& lastCc11)
{
    const int cc11 = mpe::dynamicLevelToMidiValue(level, 127);
    if (m_mapping.find(EXPRESSION_IDX) != m_mapping.cend()) {
        mpe::ControllerChangeEvent event;
        event.type = mpe::ControllerChangeEvent::Expression;
        event.val = static_cast<float>(cc11) / 127.f;
        addControlChangeEvent(destination, timestamp, event);
        ++emittedCc11;
        lastCc11 = cc11;
    }

    if (m_mapping.find(MODWHEEL_IDX) != m_mapping.cend()) {
        mpe::ControllerChangeEvent event;
        event.type = mpe::ControllerChangeEvent::Modulation;
        event.val = static_cast<float>(mpe::dynamicLevelToMidiValue(level, MODULATION_PEAK_VALUE)) / 127.f;
        addControlChangeEvent(destination, timestamp, event);
    }
}

void VstSequencer::addNoteEvent(EventSequenceMap& destination, const mpe::NoteEvent& noteEvent,
                                SostenutoTimeAndDurations& sostenutoTimeAndDurations,
                                const int stickyUaccValue, int& activeUaccValue, int& emittedUaccSwitches,
                                PreviousNotesByVoice& previousNotes, size_t& emittedLegatoOverlaps)
{
    const mpe::ArrangementContext& arrangementCtx = noteEvent.arrangementCtx();
    const int32_t noteId = noteIndex(noteEvent.pitchCtx().nominalPitchLevel);
    const float velocityFraction = noteVelocityFraction(noteEvent);
    const float tuning = noteTuning(noteEvent, noteId);

    //! UACC v2 articulation switch (CC32), emitted shortly before the note-on
    mpe::ArticulationType resolvedArticulation = mpe::ArticulationType::Undefined;
    const int uaccValue = uaccValueForNote(noteEvent, stickyUaccValue, resolvedArticulation);
    mpe::timestamp_t timestampShift = 0;

    if (uaccValue != activeUaccValue) {
        const char* source = resolvedArticulation == mpe::ArticulationType::Undefined ? "sticky" : "note";
        if (addUaccSwitch(destination, arrangementCtx.actualTimestamp, uaccValue, resolvedArticulation, source)) {
            activeUaccValue = uaccValue;
            ++emittedUaccSwitches;

            //! Bar-1 clamp: the switch is placed at 0 and the note is moved 15 ms later so that the
            //! pre-roll never goes negative and the switch still precedes the note-on
            if (arrangementCtx.hasStart() && arrangementCtx.actualTimestamp < UACC_SWITCH_LEAD_TIME) {
                timestampShift = UACC_SWITCH_LEAD_TIME - arrangementCtx.actualTimestamp;
            }
        }
    }

    const mpe::timestamp_t noteOnTimestamp = arrangementCtx.actualTimestamp + timestampShift;
    const mpe::timestamp_t noteOffTimestamp = noteOnTimestamp + noteEvent.arrangementCtx().actualDuration;

    if (arrangementCtx.hasStart()) {
        destination[noteOnTimestamp].emplace_back(buildEvent(VstEvent::kNoteOnEvent, noteId, velocityFraction, tuning));
    }

    if (arrangementCtx.hasEnd()) {
        destination[noteOffTimestamp].emplace_back(buildEvent(VstEvent::kNoteOffEvent, noteId, velocityFraction, tuning));
    }

    //! Legato overlap: extend the previous note-off in the same voice past this note-on by a small,
    //! interval-scaled amount, so the two samples actually sound joined. Only for a contiguous
    //! previous note (no rest gap larger than LEGATO_MAX_REST_GAP_US) — never across a rest.
    const mpe::voice_layer_idx_t voiceIdx = arrangementCtx.voiceLayerIndex;
    PreviousNoteInfo& previous = previousNotes[voiceIdx];
    if (noteEvent.expressionCtx().articulations.find(mpe::ArticulationType::Legato)
        != noteEvent.expressionCtx().articulations.cend()
        && previous.valid && previous.hasNoteOff) {
        const mpe::timestamp_t gap = noteOnTimestamp - previous.noteOffTimestamp;
        if (gap <= LEGATO_MAX_REST_GAP_US) {
            const int intervalSemitones = std::abs(noteId - previous.noteId);
            const mpe::timestamp_t previousDuration = previous.noteOffTimestamp - previous.noteOnTimestamp;
            const mpe::timestamp_t overlap = legatoOverlapUs(intervalSemitones, previousDuration);
            //! Land the previous note-off `overlap` past this note-on (also closing any small rest gap),
            //! but never pull it earlier than it already is.
            const mpe::timestamp_t targetOff = noteOnTimestamp + overlap;
            if (overlap > 0 && targetOff > previous.noteOffTimestamp
                && moveNoteOffEvent(destination, previous.noteId, previous.noteOffTimestamp, targetOff)) {
                previous.noteOffTimestamp = targetOff;
                ++emittedLegatoOverlaps;
            }
        }
    }

    previous.valid = true;
    previous.noteId = noteId;
    previous.noteOnTimestamp = noteOnTimestamp;
    previous.noteOffTimestamp = noteOffTimestamp;
    previous.hasNoteOff = arrangementCtx.hasEnd();

    for (const auto& artPair : noteEvent.expressionCtx().articulations) {
        if (artPair.first == mpe::ArticulationType::Standard) {
            continue;
        }

        const mpe::ArticulationMeta& meta = artPair.second.meta;

        if (!noteEvent.pitchCtx().pitchCurve.empty() && muse::contains(BEND_SUPPORTED_TYPES, meta.type)) {
            addPitchCurve(destination, noteEvent, meta);
            continue;
        }

        if (muse::contains(SUSTAIN_PEDAL_CC_SUPPORTED_TYPES, meta.type)) {
            addPedalEvent(destination, meta);
            continue;
        }

        if (muse::contains(SOSTENUTO_PEDAL_CC_SUPPORTED_TYPES, meta.type)) {
            const mpe::timestamp_t timestamp = arrangementCtx.actualTimestamp + noteEvent.arrangementCtx().actualDuration * 0.1; // add offset for Sostenuto to take effect
            sostenutoTimeAndDurations.push_back(mpe::TimestampAndDuration { timestamp, meta.overallDuration });
            continue;
        }
    }
}

void VstSequencer::addPedalEvent(EventSequenceMap& destination, const mpe::ArticulationMeta& meta)
{
    if (meta.hasStart()) {
        addParamChange(destination, meta.timestamp, SUSTAIN_IDX, 1);
    }

    if (meta.hasEnd()) {
        addParamChange(destination, meta.timestamp + meta.overallDuration, SUSTAIN_IDX, 0);
    }
}

void VstSequencer::addControlChangeEvent(EventSequenceMap& destination, const mpe::timestamp_t timestamp,
                                         const mpe::ControllerChangeEvent& event)
{
    //! NOTE: UACC articulation switches (CC32) are not mpe::ControllerChangeEvent types;
    //! they are resolved per note, see addUaccSwitch
    switch (event.type) {
    case mpe::ControllerChangeEvent::Modulation:
        addParamChange(destination, timestamp, MODWHEEL_IDX, event.val);
        break;
    case mpe::ControllerChangeEvent::SustainPedalOnOff:
        addParamChange(destination, timestamp, SUSTAIN_IDX, event.val);
        break;
    case mpe::ControllerChangeEvent::PitchBend:
        addParamChange(destination, timestamp, PITCH_BEND_IDX, event.val);
        break;
    case mpe::ControllerChangeEvent::Expression:
        addParamChange(destination, timestamp, EXPRESSION_IDX, event.val);
        break;
    case mpe::ControllerChangeEvent::Undefined:
        break;
    }
}

VstSequencer::StickySwitches VstSequencer::collectStickyArticulationSwitches(const mpe::PlaybackEventsMap& events) const
{
    StickySwitches result;

    for (const auto& evPair : events) {
        for (const mpe::PlaybackEvent& event : evPair.second) {
            muse::String text;
            if (std::holds_alternative<mpe::TextArticulationEvent>(event)) {
                text = std::get<mpe::TextArticulationEvent>(event).text;
            } else if (std::holds_alternative<mpe::SoundPresetChangeEvent>(event)) {
                text = std::get<mpe::SoundPresetChangeEvent>(event).code;
            } else {
                continue;
            }

            const int value = uaccValueFromText(text);
            if (value > 0) {
                result[evPair.first] = value;
            }
        }
    }

    return result;
}

int VstSequencer::uaccValueForNote(const mpe::NoteEvent& noteEvent, const int stickyValue,
                                   mpe::ArticulationType& resolvedType) const
{
    const mpe::ArticulationMap& articulations = noteEvent.expressionCtx().articulations;

    //! An explicitly chosen technique always wins. Standard ("ord"/arco) is the renderer's always-present
    //! default marker, so it is skipped here: it must not block the duration heuristic below, nor a
    //! sticky text articulation (pizz.) from winning.
    for (const auto& uaccPair : UACC_V2_ARTICULATION_VALUES) {
        if (uaccPair.first == mpe::ArticulationType::Standard) {
            continue;
        }

        if (articulations.find(uaccPair.first) != articulations.cend()) {
            resolvedType = uaccPair.first;
            return uaccPair.second;
        }
    }

    //! A sticky text articulation (e.g. "pizz.") still wins over the duration heuristic.
    if (stickyValue != UACC_V2_BASE_VALUE) {
        return stickyValue;
    }

    //! Duration-aware routing: no explicit technique, so pick the articulation by sounding duration
    //! (actualDuration is already tempo-adjusted, in microseconds) and let a short note trigger a
    //! short-sample articulation instead of the generic ord patch.
    const mpe::timestamp_t durationUs = noteEvent.arrangementCtx().actualDuration;
    if (durationUs > 0) {
        if (durationUs < ARTICULATION_SPICCATO_MAX_US) {
            resolvedType = mpe::ArticulationType::Staccatissimo;
            return 42; // spiccato
        }
        if (durationUs < ARTICULATION_STACCATO_MAX_US) {
            resolvedType = mpe::ArticulationType::Staccato;
            return 44; // staccato
        }
    }

    return stickyValue;
}

bool VstSequencer::addUaccSwitch(EventSequenceMap& destination, const mpe::timestamp_t noteOnTimestamp, const int value,
                                 const mpe::ArticulationType resolvedArticulation, const char* source)
{
    if (m_mapping.find(UACC_CC_IDX) == m_mapping.cend()) {
        if (!m_uaccMappingMissingLogged) {
            LOGW() << "UACC: the plugin does not expose CC32 (Bank Select LSB) via IMidiMapping; "
                   << "articulation switches are skipped for this instance";
            m_uaccMappingMissingLogged = true;
        }
        return false;
    }

    const mpe::timestamp_t switchTimestamp = noteOnTimestamp > UACC_SWITCH_LEAD_TIME
                                            ? noteOnTimestamp - UACC_SWITCH_LEAD_TIME : 0;

    LOGD() << "UACC: CC32=" << value << " at " << switchTimestamp << " us"
           << ", articulation: " << mpe::articulationTypeToString(resolvedArticulation).toStdString()
           << " (" << source << ")";

    //! MIDI CC value [0..127] -> normalized parameter value [0..1], as a host does for mapped CCs
    addParamChange(destination, switchTimestamp, UACC_CC_IDX, static_cast<PluginParamValue>(value) / 127.f);

    return true;
}

void VstSequencer::addParamChange(EventSequenceMap& destination, const mpe::timestamp_t timestamp,
                                  const ControlIdx controlIdx, const PluginParamValue value)
{
    auto controlIt = m_mapping.find(controlIdx);
    if (controlIt == m_mapping.cend()) {
        return;
    }

    const PluginParamId paramId = controlIt->second;
    EventSequence& events = destination[timestamp];

    for (const EventType& e : events) {
        if (!std::holds_alternative<ParamChangeEvent>(e)) {
            continue;
        }

        const ParamChangeEvent& pce = std::get<ParamChangeEvent>(e);
        if (pce.paramId == paramId && RealIsEqual(pce.value, value)) {
            return;
        }
    }

    events.emplace_back(ParamChangeEvent { paramId, value });
}

void VstSequencer::addPitchCurve(EventSequenceMap& destination, const mpe::NoteEvent& noteEvent,
                                 const mpe::ArticulationMeta& artMeta)
{
    auto pitchBendIt = m_mapping.find(PITCH_BEND_IDX);
    if (pitchBendIt == m_mapping.cend()) {
        return;
    }

    const mpe::timestamp_t noteTimestampTo = noteEvent.arrangementCtx().actualTimestamp + noteEvent.arrangementCtx().actualDuration;
    const mpe::timestamp_t pitchBendTimestampTo = std::min(artMeta.timestamp + artMeta.overallDuration, noteTimestampTo);

    ParamChangeEvent event;
    event.paramId = pitchBendIt->second;
    event.value = 0.5f;
    destination[pitchBendTimestampTo].push_back(event);

    auto currIt = noteEvent.pitchCtx().pitchCurve.cbegin();
    auto nextIt = std::next(currIt);
    auto endIt = noteEvent.pitchCtx().pitchCurve.cend();

    float prevBendValue = -1.f;

    for (; nextIt != endIt; currIt = nextIt, nextIt = std::next(currIt)) {
        const float currValue = pitchBendLevel(currIt->second);
        const float nextValue = pitchBendLevel(nextIt->second);

        const mpe::timestamp_t currTime = artMeta.timestamp + artMeta.overallDuration * mpe::percentageToFactor(currIt->first);
        const mpe::timestamp_t nextTime = artMeta.timestamp + artMeta.overallDuration * mpe::percentageToFactor(nextIt->first);

        using namespace muse::interpolation;
        const Point currPoint { static_cast<double>(currTime), currValue };
        const Point nextPoint { static_cast<double>(nextTime), nextValue };

        //! NOTE: Increasing this number results in fewer points being interpolated
        constexpr mpe::pitch_level_t POINT_WEIGHT = mpe::PITCH_LEVEL_STEP / 25;
        size_t pointCount = std::abs(nextIt->second - currIt->second) / POINT_WEIGHT;
        pointCount = std::max(pointCount, size_t(1));

        const std::vector<Point> points = lerp(currPoint, nextPoint, pointCount);

        for (const Point& point : points) {
            const mpe::timestamp_t time = static_cast<mpe::timestamp_t>(std::round(point.x));
            const float bendValue = static_cast<float>(point.y);

            if (time < pitchBendTimestampTo && !RealIsEqual(prevBendValue, bendValue)) {
                event.value = bendValue;
                destination[time].push_back(event);
            }

            prevBendValue = bendValue;
        }
    }
}

void VstSequencer::addSostenutoEvents(EventSequenceMap& destination, const SostenutoTimeAndDurations& sostenutoTimeAndDurations)
{
    for (size_t i = 0; i < sostenutoTimeAndDurations.size(); ++i) {
        const mpe::TimestampAndDuration& currentTnD = sostenutoTimeAndDurations.at(i);
        const mpe::timestamp_t timestampTo = currentTnD.timestamp + currentTnD.duration;

        addParamChange(destination, currentTnD.timestamp, SOSTENUTO_IDX, 1);

        if (i == sostenutoTimeAndDurations.size() - 1) {
            addParamChange(destination, timestampTo, SOSTENUTO_IDX, 0);
            continue;
        }

        const mpe::TimestampAndDuration& nextTnD = sostenutoTimeAndDurations.at(i + 1);
        if (timestampTo <= nextTnD.timestamp) { // handle potential overlap
            addParamChange(destination, timestampTo, SOSTENUTO_IDX, 0);
        }
    }
}

//! Hack to make keyswitches work until we have proper UI support
//! see: https://github.com/musescore/MuseScore/issues/32150
bool VstSequencer::moveNoteOffEvent(EventSequenceMap& destination, const int32_t noteId,
                                    const mpe::timestamp_t fromTimestamp, const mpe::timestamp_t toTimestamp)
{
    if (fromTimestamp == toTimestamp) {
        return false;
    }

    auto fromIt = destination.find(fromTimestamp);
    if (fromIt == destination.end()) {
        return false;
    }

    EventSequence& events = fromIt->second;
    auto evIt = std::find_if(events.begin(), events.end(), [noteId](const EventType& e) {
        if (!std::holds_alternative<VstEvent>(e)) {
            return false;
        }
        const VstEvent& ve = std::get<VstEvent>(e);
        return ve.type == VstEvent::kNoteOffEvent && ve.noteOff.pitch == noteId;
    });
    if (evIt == events.end()) {
        return false;
    }

    const VstEvent noteOff = std::get<VstEvent>(*evIt);
    events.erase(evIt);
    destination[toTimestamp].emplace_back(noteOff);

    return true;
}

void VstSequencer::sortNoteOnEventsByPitch(EventSequenceMap& destination)
{
    for (auto& [_, seq] : destination) {
        if (seq.size() <= 1) {
            continue;
        }

        std::stable_sort(seq.begin(), seq.end(), [](const EventType& e1, const EventType& e2) {
            if (!std::holds_alternative<VstEvent>(e1) || !std::holds_alternative<VstEvent>(e2)) {
                return false;
            }

            const VstEvent& ve1 = std::get<VstEvent>(e1);
            const VstEvent& ve2 = std::get<VstEvent>(e2);

            if (ve1.type == VstEvent::kNoteOnEvent && ve2.type == VstEvent::kNoteOnEvent) {
                return ve1.noteOn.pitch < ve2.noteOn.pitch;
            }

            return false;
        });
    }
}

VstEvent VstSequencer::buildEvent(const VstEvent::EventTypes type, const int32_t noteIdx, const float velocityFraction,
                                  const float tuning) const
{
    VstEvent result;

    result.busIndex = 0;
    result.sampleOffset = 0;
    result.ppqPosition = 0;
    result.flags = VstEvent::kIsLive;
    result.type = type;

    if (type == VstEvent::kNoteOnEvent) {
        result.noteOn.noteId = -1;
        result.noteOn.channel = 0;
        result.noteOn.pitch = noteIdx;
        result.noteOn.tuning = tuning;
        result.noteOn.velocity = velocityFraction;
    } else {
        result.noteOff.noteId = -1;
        result.noteOff.channel = 0;
        result.noteOff.pitch = noteIdx;
        result.noteOff.tuning = tuning;
        result.noteOff.velocity = velocityFraction;
    }

    return result;
}

int32_t VstSequencer::noteIndex(const mpe::pitch_level_t pitchLevel) const
{
    float stepCount = mpe::ZERO_PITCH_LEVEL_MIDI_EQUIVALENT + pitchLevel / static_cast<float>(mpe::PITCH_LEVEL_STEP);

    return std::clamp(stepCount, 0.f, 127.f);
}

float VstSequencer::noteTuning(const mpe::NoteEvent& noteEvent, const int noteIdx) const
{
    int semitonesCount = noteIdx - mpe::ZERO_PITCH_LEVEL_MIDI_EQUIVALENT;

    mpe::pitch_level_t tuningPitchLevel = noteEvent.pitchCtx().nominalPitchLevel - semitonesCount * mpe::PITCH_LEVEL_STEP;

    return (tuningPitchLevel / static_cast<float>(mpe::PITCH_LEVEL_STEP)) * 100.f;
}

float VstSequencer::noteVelocityFraction(const mpe::NoteEvent& noteEvent) const
{
    const mpe::ExpressionContext& expressionCtx = noteEvent.expressionCtx();

    if (expressionCtx.velocityOverride.has_value()) {
        return std::clamp(expressionCtx.velocityOverride.value(), 0.f, 1.f);
    }

    mpe::dynamic_level_t dynamicLevel = expressionCtx.expressionCurve.maxAmplitudeLevel();
    return expressionLevel(dynamicLevel);
}

float VstSequencer::expressionLevel(const mpe::dynamic_level_t dynamicLevel) const
{
    static constexpr mpe::dynamic_level_t MIN_SUPPORTED_DYNAMIC_LEVEL = mpe::dynamicLevelFromType(mpe::DynamicType::ppp);
    static constexpr mpe::dynamic_level_t MAX_SUPPORTED_DYNAMIC_LEVEL = mpe::dynamicLevelFromType(mpe::DynamicType::fff);
    static constexpr mpe::dynamic_level_t AVAILABLE_RANGE = MAX_SUPPORTED_DYNAMIC_LEVEL - MIN_SUPPORTED_DYNAMIC_LEVEL;

    if (dynamicLevel <= MIN_SUPPORTED_DYNAMIC_LEVEL) {
        return (0.5f * mpe::ONE_PERCENT) / AVAILABLE_RANGE;
    }

    if (dynamicLevel >= MAX_SUPPORTED_DYNAMIC_LEVEL) {
        return 1.f;
    }

    return RealRound((dynamicLevel - MIN_SUPPORTED_DYNAMIC_LEVEL) / static_cast<float>(AVAILABLE_RANGE), 2);
}

float VstSequencer::pitchBendLevel(const mpe::pitch_level_t pitchLevel) const
{
    static constexpr float SEMITONE_RANGE = 2.f;
    static constexpr float PITCH_BEND_SEMITONE_STEP = 0.5f / SEMITONE_RANGE;

    float pitchLevelSteps = pitchLevel / static_cast<float>(mpe::PITCH_LEVEL_STEP);
    float offset = pitchLevelSteps * PITCH_BEND_SEMITONE_STEP;

    return std::clamp(0.5f + offset, 0.f, 1.f);
}
