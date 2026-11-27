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

#include "midirecorder.h"

#include <cmath>

#include "types/translatablestring.h"

#include "engraving/dom/chord.h"
#include "engraving/dom/engravingobject.h"
#include "engraving/dom/note.h"
#include "engraving/dom/noteval.h"
#include "engraving/dom/score.h"
#include "engraving/dom/segment.h"
#include "engraving/editing/noteinput.h"
#include "engraving/editing/transaction/transaction.h"

using namespace mu::engraving;

std::vector<QuantizedChord> MidiRecorder::analyzeAndQuantize(
    const std::vector<RecordedNote>& rawNotes,
    int gridTicks)
{
    std::vector<QuantizedChord> result;
    if (rawNotes.empty() || gridTicks <= 0) {
        return result;
    }

    struct QuantizedSingleNote {
        int pitch;
        int startTick;
        int durationTicks;
    };

    // Pre-cluster raw onset times within chord tolerance (45 ticks ~ 23 ms at 120 BPM)
    std::vector<RecordedNote> clusteredNotes = rawNotes;
    std::sort(clusteredNotes.begin(), clusteredNotes.end(), [](const RecordedNote& a, const RecordedNote& b) {
        return a.startTick < b.startTick;
    });

    const int chordToleranceTicks = 45;
    for (size_t i = 1; i < clusteredNotes.size(); ++i) {
        if (clusteredNotes[i].startTick - clusteredNotes[i - 1].startTick <= chordToleranceTicks) {
            clusteredNotes[i].startTick = clusteredNotes[i - 1].startTick;
        }
    }

    std::vector<QuantizedSingleNote> qNotes;
    qNotes.reserve(clusteredNotes.size());

    // Clean durations: avoid double/triple-dotted values (e.g. 1800 ticks = half note with 3 dots)
    // while preserving 1/16 grid precision (120 ticks)
    auto cleanDuration = [](int ticks) -> int {
        // Snap only when a tiny trailing 1/16 rest (120 ticks) would remain at the end of a long note,
        // while keeping dotted quarter (720) and dotted eighth (360) intact!
        if (ticks >= 1800 && ticks < 1920) return 1920; // whole note minus 1/16 -> whole note
        if (ticks >= 840 && ticks < 960) return 960;    // half note minus 1/16 -> half note (preserves 720 dotted quarter)
        return ticks;
    };

    for (const auto& rn : clusteredNotes) {
        int qStart = std::max(0, static_cast<int>(std::round(static_cast<double>(rn.startTick) / gridTicks)) * gridTicks);
        int qDur = std::max(gridTicks, static_cast<int>(std::round(static_cast<double>(rn.durationTicks) / gridTicks)) * gridTicks);
        qDur = cleanDuration(qDur);
        qNotes.push_back({ rn.pitch, qStart, qDur });
    }

    // Sort quantized notes by startTick, then durationTicks descending, then pitch
    std::sort(qNotes.begin(), qNotes.end(), [](const QuantizedSingleNote& a, const QuantizedSingleNote& b) {
        if (a.startTick != b.startTick) {
            return a.startTick < b.startTick;
        }
        if (a.durationTicks != b.durationTicks) {
            return a.durationTicks > b.durationTicks;
        }
        return a.pitch < b.pitch;
    });

    // 1. Smart chord grouping:
    // Notes starting at the same quantized tick in the same staff belong to ONE chord
    // UNLESS another note starts at least an 8th note (240 ticks) later while the longer note is still ringing.
    std::vector<QuantizedChord> groupedChords;
    for (size_t idx = 0; idx < qNotes.size(); ) {
        size_t endIdx = idx + 1;
        int onset = qNotes[idx].startTick;
        int maxDurAtOnset = qNotes[idx].durationTicks;
        while (endIdx < qNotes.size() && qNotes[endIdx].startTick == onset) {
            maxDurAtOnset = std::max(maxDurAtOnset, qNotes[endIdx].durationTicks);
            ++endIdx;
        }

        bool hasInnerMovingVoice = false;
        for (size_t check = endIdx; check < qNotes.size(); ++check) {
            if (qNotes[check].startTick >= onset + 240 && qNotes[check].startTick < onset + maxDurAtOnset) {
                hasInnerMovingVoice = true;
                break;
            }
        }

        if (!hasInnerMovingVoice) {
            QuantizedChord ch;
            ch.startTick = onset;
            ch.durationTicks = maxDurAtOnset;
            for (size_t k = idx; k < endIdx; ++k) {
                if (std::find(ch.pitches.begin(), ch.pitches.end(), qNotes[k].pitch) == ch.pitches.end()) {
                    ch.pitches.push_back(qNotes[k].pitch);
                }
            }
            groupedChords.push_back(ch);
        } else {
            for (size_t k = idx; k < endIdx; ++k) {
                if (!groupedChords.empty()
                    && groupedChords.back().startTick == onset
                    && std::abs(groupedChords.back().durationTicks - qNotes[k].durationTicks) <= gridTicks) {
                    if (std::find(groupedChords.back().pitches.begin(), groupedChords.back().pitches.end(), qNotes[k].pitch)
                        == groupedChords.back().pitches.end()) {
                        groupedChords.back().pitches.push_back(qNotes[k].pitch);
                    }
                } else {
                    QuantizedChord ch;
                    ch.startTick = onset;
                    ch.durationTicks = qNotes[k].durationTicks;
                    ch.pitches.push_back(qNotes[k].pitch);
                    groupedChords.push_back(ch);
                }
            }
        }

        idx = endIdx;
    }

    // Sort pitches inside each chord ascending
    for (auto& ch : groupedChords) {
        std::sort(ch.pitches.begin(), ch.pitches.end());
    }

    // 2. Allocate voices (0..3) for overlapping notes with different start/duration
    // Sorted by startTick ascending, then duration descending
    std::sort(groupedChords.begin(), groupedChords.end(), [](const QuantizedChord& a, const QuantizedChord& b) {
        if (a.startTick != b.startTick) {
            return a.startTick < b.startTick;
        }
        return a.durationTicks > b.durationTicks;
    });

    int voiceEndTick[VOICES] = { 0, 0, 0, 0 };

    for (auto& ch : groupedChords) {
        int bestVoice = -1;
        for (int v = 0; v < static_cast<int>(VOICES); ++v) {
            if (voiceEndTick[v] <= ch.startTick) {
                bestVoice = v;
                break;
            }
        }

        if (bestVoice != -1) {
            ch.voice = bestVoice;
            voiceEndTick[bestVoice] = ch.endTick();
        } else {
            // All voices busy at ch.startTick; fallback to voice that frees up earliest
            int earliestVoice = 0;
            for (int v = 1; v < static_cast<int>(VOICES); ++v) {
                if (voiceEndTick[v] < voiceEndTick[earliestVoice]) {
                    earliestVoice = v;
                }
            }
            ch.voice = earliestVoice;
            voiceEndTick[earliestVoice] = ch.endTick();
        }
    }

    // 3. Auto-Legato / Fill small gaps (<= 240 ticks = 1/8 note) within each voice
    // Prevents unwanted 1/16 rests when lifting fingers between chord changes
    const int maxGapFillTicks = 240;
    for (int v = 0; v < static_cast<int>(VOICES); ++v) {
        std::vector<size_t> indices;
        for (size_t i = 0; i < groupedChords.size(); ++i) {
            if (groupedChords[i].voice == v) {
                indices.push_back(i);
            }
        }
        std::sort(indices.begin(), indices.end(), [&](size_t a, size_t b) {
            return groupedChords[a].startTick < groupedChords[b].startTick;
        });
        for (size_t k = 0; k + 1 < indices.size(); ++k) {
            QuantizedChord& curr = groupedChords[indices[k]];
            const QuantizedChord& next = groupedChords[indices[k + 1]];
            int gap = next.startTick - curr.endTick();
            if (gap > 0 && gap <= maxGapFillTicks) {
                int newDur = next.startTick - curr.startTick;
                if (newDur >= 1800 && newDur < 1920) newDur = 1920;
                else if (newDur >= 840 && newDur < 960) newDur = 960;
                curr.durationTicks = newDur;
            }
        }
    }

    return groupedChords;
}

void MidiRecorder::writeToScore(
    Score* score,
    staff_idx_t staffIdx,
    int recordingStartTick,
    const std::vector<QuantizedChord>& chords)
{
    if (!score || chords.empty()) {
        return;
    }

    std::vector<QuantizedChord> voiceChords[VOICES];
    for (const auto& ch : chords) {
        if (ch.voice >= 0 && ch.voice < static_cast<int>(VOICES)) {
            voiceChords[ch.voice].push_back(ch);
        }
    }

    score->startCmd(muse::TranslatableString::untranslatable("Real-time MIDI recording"));

    for (int v = 0; v < static_cast<int>(VOICES); ++v) {
        if (voiceChords[v].empty()) {
            continue;
        }

        // Sort chords in this voice by startTick
        std::sort(voiceChords[v].begin(), voiceChords[v].end(), [](const QuantizedChord& a, const QuantizedChord& b) {
            return a.startTick < b.startTick;
        });

        track_idx_t track = staffIdx * VOICES + v;
        int currentTick = recordingStartTick;
        if (v > 0 && !voiceChords[v].empty()) {
            Measure* firstVoiceMeasure = score->tick2measure(Fraction::fromTicks(voiceChords[v].front().startTick));
            if (firstVoiceMeasure) {
                currentTick = std::max(recordingStartTick, firstVoiceMeasure->tick().ticks());
            }
        }

        for (const auto& ch : voiceChords[v]) {
            if (ch.pitches.empty()) {
                continue;
            }

            // Fill gap before chord with rests if necessary
            if (ch.startTick > currentTick) {
                int gapTicks = ch.startTick - currentTick;
                Segment* gapSeg = score->tick2leftSegment(Fraction::fromTicks(currentTick), false, SegmentType::ChordRest);
                if (gapSeg) {
                    score->setNoteRest(gapSeg, track, NoteVal() /*rest*/, Fraction::fromTicks(gapTicks), DirectionV::AUTO);
                }
            }

            // Insert note/chord at ch.startTick
            Segment* seg = score->tick2leftSegment(Fraction::fromTicks(ch.startTick), false, SegmentType::ChordRest);
            if (!seg) {
                currentTick = ch.endTick();
                continue;
            }

            NoteVal nv0 = NoteInput::noteVal(score, ch.pitches[0], staffIdx, true);
            score->setNoteRest(seg, track, nv0, Fraction::fromTicks(ch.durationTicks), DirectionV::AUTO);

            // If chord has multiple notes, add remaining pitches to the created Chord element
            if (ch.pitches.size() > 1) {
                Segment* chordSeg = score->tick2segment(Fraction::fromTicks(ch.startTick), false, SegmentType::ChordRest);
                if (chordSeg) {
                    EngravingItem* item = chordSeg->element(track);
                    if (item && item->isChord()) {
                        Chord* chord = toChord(item);
                        for (size_t i = 1; i < ch.pitches.size(); ++i) {
                            NoteVal nv = NoteInput::noteVal(score, ch.pitches[i], staffIdx, true);
                            NoteInput::addPitchToChord(
                                score->transactionManager()->currentOrDummyTransaction(),
                                score, nv, chord);
                        }
                    }
                }
            }

            currentTick = ch.endTick();
        }
    }

    score->endCmd();
}
