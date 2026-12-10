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

#include <QStringList>

#include "engraving/dom/score.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/note.h"
#include "engraving/dom/part.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/tempo.h"
#include "engraving/dom/articulation.h"
#include "engraving/dom/accidental.h"
#include "engraving/dom/dynamic.h"
#include "engraving/dom/hairpin.h"
#include "engraving/dom/slur.h"
#include "engraving/dom/spanner.h"
#include "engraving/dom/playtechannotation.h"
#include "engraving/dom/soundflag.h"
#include "engraving/dom/instrument.h"
#include "engraving/dom/stringdata.h"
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

static QString accidentalTag(AccidentalType t)
{
    switch (t) {
    case AccidentalType::NONE: return "none";
    case AccidentalType::FLAT: return "flat";
    case AccidentalType::NATURAL: return "natural";
    case AccidentalType::SHARP: return "sharp";
    case AccidentalType::SHARP2: return "sharp2";
    case AccidentalType::FLAT2: return "flat2";
    case AccidentalType::SHARP3: return "sharp3";
    case AccidentalType::FLAT3: return "flat3";
    case AccidentalType::NATURAL_FLAT: return "naturalFlat";
    case AccidentalType::NATURAL_SHARP: return "naturalSharp";
    case AccidentalType::SHARP_SHARP: return "sharpSharp";
    default: return "other";
    }
}

static QString dynamicTag(DynamicType t)
{
    static const char* const names[] = {
        "other", "pppppp", "ppppp", "pppp", "ppp", "pp", "p", "mp", "mf", "f",
        "ff", "fff", "ffff", "fffff", "ffffff", "fp", "pf", "sf", "sfz", "sff",
        "sffz", "sfff", "sfffz", "sfp", "sfpp", "rfz", "rf", "fz", "m", "r",
        "s", "z", "n",
    };
    const int index = static_cast<int>(t);
    if (index < 0 || index >= static_cast<int>(sizeof(names) / sizeof(names[0]))) {
        return QStringLiteral("other");
    }
    return QString::fromLatin1(names[index]);
}

static QJsonValue levelOfVelocity(int velocity)
{
    if (velocity <= 0) {
        return QJsonValue(QJsonValue::Null);
    }
    return QJsonValue(std::clamp(velocity, 0, 127) / 127.0);
}

static void appendTag(QStringList& tags, const QString& tag)
{
    if (!tag.isEmpty() && !tags.contains(tag)) {
        tags.append(tag);
    }
}

static void appendArticulationName(QStringList& tags, const QString& name)
{
    if (name.isEmpty()) {
        return;
    }
    if (name.startsWith(QStringLiteral("staccatissimo"))) {
        appendTag(tags, QStringLiteral("staccatissimo"));
    } else if (name.contains(QStringLiteral("staccato"))) {
        appendTag(tags, QStringLiteral("staccato"));
    } else if (name.startsWith(QStringLiteral("portato"))) {
        appendTag(tags, QStringLiteral("tenuto"));
        appendTag(tags, QStringLiteral("staccato"));
    } else if (name.startsWith(QStringLiteral("tenuto"))) {
        appendTag(tags, QStringLiteral("tenuto"));
    } else if (name.startsWith(QStringLiteral("marcato"))) {
        appendTag(tags, QStringLiteral("marcato"));
    } else if (name.startsWith(QStringLiteral("accent"))) {
        appendTag(tags, QStringLiteral("accent"));
    } else if (name == QStringLiteral("harmonic")) {
        appendTag(tags, QStringLiteral("harmonic"));
    }
}

static QString techniqueTag(PlayingTechniqueType t)
{
    switch (t) {
    case PlayingTechniqueType::Pizzicato: return "pizz";
    case PlayingTechniqueType::Mute: return "conSord";
    case PlayingTechniqueType::SulPonticello: return "sulPont";
    case PlayingTechniqueType::Tremolo: return "tremolo";
    case PlayingTechniqueType::Harmonics: return "harmonic";
    case PlayingTechniqueType::Natural:
    case PlayingTechniqueType::Open: return "arco";
    default: return {};
    }
}

static QString soundFlagTag(const String& technique)
{
    const QString code = technique.toQString().toLower();
    if (code.contains(QStringLiteral("pizz"))) {
        return QStringLiteral("pizz");
    }
    if (code.contains(QStringLiteral("sord"))) {
        return QStringLiteral("conSord");
    }
    if (code.contains(QStringLiteral("pont"))) {
        return QStringLiteral("sulPont");
    }
    if (code.contains(QStringLiteral("arco"))) {
        return QStringLiteral("arco");
    }
    if (code.contains(QStringLiteral("harm"))) {
        return QStringLiteral("harmonic");
    }
    if (code.contains(QStringLiteral("trem"))) {
        return QStringLiteral("tremolo");
    }
    return {};
}

//! NOTE Annotations are stateful: a technique applies from its tick until the next one on
//! the same track. Collect the change points once (O(annotations)) and advance a cursor
//! while walking notes, which keeps the note pass O(notes).
struct TechniqueEvent {
    int tick = 0;
    QStringList tags;
};

static void collectTechniqueEvents(const Score* score,
                                   std::vector<std::vector<TechniqueEvent> >& perStaff)
{
    perStaff.assign(score->nstaves(), {});

    for (const Measure* m = score->firstMeasure(); m; m = m->nextMeasure()) {
        for (const Segment* s = m->first(); s; s = s->next1()) {
            if (s->tick() < m->tick()) {
                continue;
            }
            if (s->tick() >= m->endTick()) {
                break;
            }

            for (const EngravingItem* e : s->annotations()) {
                QStringList tags;
                if (e->isPlayTechAnnotation()) {
                    appendTag(tags, techniqueTag(toPlayTechAnnotation(e)->techniqueType()));
                } else if (e->isSoundFlag()) {
                    appendTag(tags, soundFlagTag(toSoundFlag(e)->playingTechnique()));
                }
                if (tags.isEmpty()) {
                    continue;
                }

                //! NOTE Playing technique is a staff property, not a voice one.
                const staff_idx_t staff = e->staffIdx();
                if (staff < perStaff.size()) {
                    perStaff[staff].push_back({ s->tick().ticks(), std::move(tags) });
                }
            }
        }
    }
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
        const Fraction timesig = m->timesig();
        out.append(QJsonObject {
            { "index", static_cast<int>(out.size()) },
            { "startTick", m->tick().ticks() },
            { "durationTicks", m->ticks().ticks() },
            { "timeSignature", QJsonObject {
                  { "numerator", timesig.numerator() },
                  { "denominator", timesig.denominator() },
              } },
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

        QJsonObject track {
            { "trackId", static_cast<qint64>(part->id().toUint64()) },
            { "name", part->partName().toQString() },
            { "staffs", staffs },
        };

        const Instrument* instrument = part->instrument();
        if (instrument && instrument->hasStrings()) {
            const StringData* stringData = instrument->stringData();
            QJsonArray openPitches;
            for (const instrString& s : stringData->stringList()) {
                openPitches.append(s.pitch);
            }
            track.insert("stringData", QJsonObject {
                { "count", static_cast<int>(stringData->strings()) },
                { "fretCount", stringData->frets() },
                { "openPitches", openPitches },
            });
        }

        out.append(track);
    }
}

static void writeDynamics(const Score* score, QJsonArray& out)
{
    for (const Measure* m = score->firstMeasure(); m; m = m->nextMeasure()) {
        for (const Segment* s = m->first(); s; s = s->next1()) {
            if (s->tick() < m->tick()) {
                continue;
            }
            if (s->tick() >= m->endTick()) {
                break;
            }
            for (const EngravingItem* e : s->annotations()) {
                if (!e->isDynamic()) {
                    continue;
                }
                const Dynamic* d = toDynamic(e);
                out.append(QJsonObject {
                    { "tick", s->tick().ticks() },
                    { "velocity", std::clamp(d->velocity(), 0, 127) },
                    { "dynamicType", dynamicTag(d->dynamicType()) },
                });
            }
        }
    }
}

static void writeHairpins(const Score* score, QJsonArray& out)
{
    const auto resolveLevel = [](const Dynamic* snapped, DynamicType type) -> QJsonValue {
        int velocity = -1;
        if (snapped) {
            velocity = snapped->velocity();
        } else if (type != DynamicType::OTHER) {
            velocity = Dynamic::dynamicVelocity(type);
        }
        return levelOfVelocity(velocity);
    };

    for (const auto& entry : score->spannerMap().map()) {
        const Spanner* spanner = entry.second;
        if (spanner->type() != ElementType::HAIRPIN) {
            continue;
        }
        const Hairpin* hairpin = toHairpin(spanner);

        out.append(QJsonObject {
            { "startTick", hairpin->tick().ticks() },
            { "endTick", hairpin->tick2().ticks() },
            { "kind", hairpin->isCrescendo() ? "cresc" : "dim" },
            { "startLevel", resolveLevel(hairpin->dynamicSnappedBefore(), hairpin->dynamicTypeFrom()) },
            { "endLevel", resolveLevel(hairpin->dynamicSnappedAfter(), hairpin->dynamicTypeTo()) },
        });
    }
}

static void writeSlurs(const Score* score, QJsonArray& out)
{
    for (const auto& entry : score->spannerMap().map()) {
        const Spanner* spanner = entry.second;
        if (spanner->type() != ElementType::SLUR) {
            continue;
        }
        const track_idx_t track = spanner->track();
        out.append(QJsonObject {
            { "startTick", spanner->tick().ticks() },
            { "endTick", spanner->tick2().ticks() },
            { "voice", static_cast<int>(track % VOICES) },
            { "staff", static_cast<int>(track / VOICES) },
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
    writeDynamics(score, dump.dynamics);
    writeHairpins(score, dump.hairpins);
    writeSlurs(score, dump.slurs);

    std::vector<std::vector<TechniqueEvent> > techniqueEvents;
    collectTechniqueEvents(score, techniqueEvents);
    std::vector<size_t> techniqueCursor(score->nstaves(), 0);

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

                QStringList chordTags;
                for (const Articulation* a : chord->articulations()) {
                    appendArticulationName(chordTags, a->articulationName().toQString());
                }
                if (chord->tremoloType() != TremoloType::INVALID_TREMOLO) {
                    appendTag(chordTags, QStringLiteral("tremolo"));
                }

                QStringList techniqueTags;
                if (chord->staffIdx() < techniqueEvents.size()) {
                    const std::vector<TechniqueEvent>& events = techniqueEvents[chord->staffIdx()];
                    size_t& cursor = techniqueCursor[chord->staffIdx()];
                    while (cursor < events.size() && events[cursor].tick <= startTick) {
                        techniqueTags = events[cursor].tags;
                        ++cursor;
                    }
                }

                for (const Note* note : chord->notes()) {
                    QStringList tags = chordTags;
                    for (const QString& tag : techniqueTags) {
                        appendTag(tags, tag);
                    }
                    if (note->harmonic()) {
                        appendTag(tags, QStringLiteral("harmonic"));
                    }

                    QJsonArray articulations;
                    for (const QString& tag : tags) {
                        articulations.append(tag);
                    }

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
                        { "articulations", articulations },
                        { "accidentalType", accidentalTag(note->accidentalType()) },
                        { "tuning", note->tuning() },
                    };

                    if (note->string() >= 0) {
                        json.insert("string", note->string());
                    }
                    if (note->fret() >= 0) {
                        json.insert("fret", note->fret());
                    }

                    dump.notes.push_back(json);
                }
            }
        }
    }

    return dump;
}
