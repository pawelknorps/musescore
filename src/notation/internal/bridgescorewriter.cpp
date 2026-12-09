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
#include "bridgescorewriter.h"

#include <algorithm>

#include "engraving/dom/score.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/note.h"
#include "engraving/dom/part.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/tempo.h"
#include "engraving/types/constants.h"

using namespace mu::notation;
using namespace mu::engraving;

static constexpr int DEFAULT_VELOCITY = 80;

static int velocityOf(const Note* note)
{
    const int v = note->userVelocity();
    return (v >= 1 && v <= 127) ? v : DEFAULT_VELOCITY;
}

static QString handOf(const Note* note)
{
    const Part* part = note->part();
    if (!part || part->nstaves() < 2) {
        return {};
    }

    //! NOTE Piano-like instruments: staff 0 is the right hand, staff 1 the left.
    //! Anything else (organ, harp, a single staff) has no hand split.
    if (part->instrumentId().toStdString().find("piano") == std::string::npos) {
        return {};
    }

    const staff_idx_t staffIdx = note->staffIdx();
    if (staffIdx >= part->nstaves()) {
        return {};
    }
    return staffIdx == 0 ? "right" : "left";
}

static void writeTempoMap(const Score* score, QJsonArray& out)
{
    const engraving::TempoMap* tempoMap = score->tempomap();
    if (!tempoMap || tempoMap->empty()) {
        const BeatsPerSecond bps = tempoMap ? tempoMap->tempo(0) : BeatsPerSecond();
        out.append(QJsonObject { { "startTick", 0 }, { "bpm", bps.toBPM().val } });
        return;
    }

    if (tempoMap->find(0) == tempoMap->end()) {
        out.append(QJsonObject { { "startTick", 0 }, { "bpm", tempoMap->tempo(0).toBPM().val } });
    }
    for (const auto& pair : *tempoMap) {
        out.append(QJsonObject { { "startTick", pair.first }, { "bpm", pair.second.tempo.toBPM().val } });
    }
}

static void writeMeasures(const Score* score, QJsonArray& out)
{
    for (const Measure* m = score->firstMeasure(); m; m = m->nextMeasure()) {
        out.append(QJsonObject {
            { "index", static_cast<int>(out.size()) },
            { "startTick", m->tick().ticks() },
            { "durationTicks", m->ticks().ticks() },
        });
    }
}

static void writeTracks(const Score* score, QJsonArray& out)
{
    for (const Part* part : score->parts()) {
        QJsonArray staffs;
        const size_t firstStaff = part->startTrack() / VOICES;
        for (size_t i = 0; i < part->nstaves(); ++i) {
            staffs.append(static_cast<int>(firstStaff + i));
        }
        out.append(QJsonObject {
            { "trackId", static_cast<qint64>(part->id().toUint64()) },
            { "name", part->partName().toQString() },
            { "staffs", staffs },
        });
    }
}

BridgeScoreWriter::Dump BridgeScoreWriter::write(const INotationPtr& notation)
{
    Dump dump;
    dump.division = Constants::DIVISION;

    if (!notation || !notation->elements()) {
        return dump;
    }

    Score* score = notation->elements()->msScore();
    if (!score) {
        return dump;
    }

    writeTempoMap(score, dump.tempoMap);
    writeMeasures(score, dump.measures);
    writeTracks(score, dump.tracks);

    const engraving::TempoMap* tempoMap = score->tempomap();
    const auto msAt = [tempoMap](int tick) -> double {
        return tempoMap ? tempoMap->tick2time(tick) * 1000.0 : 0.0;
    };

    int noteId = 0;
    for (Measure* m = score->firstMeasure(); m; m = m->nextMeasure()) {
        for (Segment* s = m->first(SegmentType::ChordRest); s; s = s->next1(SegmentType::ChordRest)) {
            if (s->tick() < m->tick()) {
                continue;
            }
            if (s->tick() >= m->endTick()) {
                break;
            }

            for (track_idx_t track = 0; track < score->ntracks(); ++track) {
                EngravingItem* item = s->element(track);
                if (!item || !item->isChord()) {
                    continue;
                }

                const Chord* chord = toChord(item);
                const int startTick = s->tick().ticks();
                const int durationTicks = chord->ticks().ticks();
                const double startMs = msAt(startTick);
                const double durationMs = msAt(startTick + durationTicks) - startMs;

                for (const Note* note : chord->notes()) {
                    const QString hand = handOf(note);
                    QJsonObject json {
                        { "id", QString("n%1").arg(noteId++) },
                        { "pitch", note->pitch() },
                        { "startTick", startTick },
                        { "durationTicks", durationTicks },
                        { "startMs", startMs },
                        { "durationMs", durationMs },
                        { "voice", static_cast<int>(note->voice()) },
                        { "staff", static_cast<int>(note->staffIdx()) },
                        { "trackId", static_cast<qint64>(note->part() ? note->part()->id().toUint64() : 0) },
                        { "hand", hand.isEmpty() ? QJsonValue(QJsonValue::Null) : QJsonValue(hand) },
                        { "velocity", velocityOf(note) },
                    };
                    dump.notes.push_back(json);
                }
            }
        }
    }

    return dump;
}
