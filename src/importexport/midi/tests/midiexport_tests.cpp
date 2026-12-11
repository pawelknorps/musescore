/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2021 MuseScore Limited and others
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

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <QFile>
#include <QString>

#include "importexport/midi/internal/midishared/midifile.h"
#include "engraving/dom/part.h"
#include "engraving/tests/utils/testutils.h"
#include "global/io/ifilesystem.h"
#include "global/io/buffer.h"
#include "global/io/path.h"

#include "engraving/compat/midi/event.h"
#include "engraving/compat/midi/compatmidirender.h"
#include "engraving/compat/midi/compatmidirenderinternal.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/note.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/staff.h"
#include "engraving/types/types.h"
#include "engraving/types/constants.h"

#include "engraving/playback/playbackeventsrenderer.h"
#include "engraving/playback/renderingcontext.h"

#include "mpe/events.h"

#include "engraving/tests/utils/scorecomp.h"
#include "engraving/tests/utils/scorerw.h"

#include "importexport/midi/internal/midiexport/exportmidi.h"

#include "utils/smfyamlserializer.h"

using namespace muse;
using namespace mu::engraving;
using namespace mu::iex::midi;

static const String MIDI_EXPORT_DATA_DIR("midiexport_data");

static const GlobalInject<io::IFileSystem> fileSystem;

static bool saveMidi(Score* score, const std::string_view name)
{
    ExportMidi em(score);
    return em.write(QString::fromUtf8(name), true, true);
}

static void serializeToYaml(const std::string_view midiPath, const std::string& yamlPath)
{
    io::Buffer yamlBuffer;
    ASSERT_TRUE(yamlBuffer.open(io::Buffer::WriteOnly));
    ASSERT_TRUE(SmfYamlSerializer::serialize(midiPath, &yamlBuffer));
    yamlBuffer.close();
    ASSERT_TRUE(fileSystem()->writeFile(yamlPath, yamlBuffer.data()));
}

static void exportAndCompareWithRef(const std::string& name)
{
    const std::string midiFileName = name + ".mid";

    {
        const std::string scoreFileName = name + ".mscx";
        std::unique_ptr<MasterScore> score(ScoreRW::readScore(MIDI_EXPORT_DATA_DIR + u'/' + String::fromUtf8(scoreFileName)));
        ASSERT_TRUE(score);
        score->doLayout();
        score->rebuildMidiMapping();

        ASSERT_PRED2(saveMidi, score.get(), midiFileName);
    }

    const std::string midiRefFileName = name + "-ref.mid";
    const String midiRefPath = ScoreRW::rootPath() + u'/' + MIDI_EXPORT_DATA_DIR + u'/' + String::fromUtf8(midiRefFileName);
    if (ScoreComp::compareFiles(midiRefPath, String::fromUtf8(midiFileName))) {
        return;
    }

    const std::string yamlFileName = name + ".yaml";
    serializeToYaml(midiFileName, yamlFileName);

    const std::string yamlRefFileName = name + "-ref.yaml";
    serializeToYaml(midiRefPath.toStdString(), yamlRefFileName);

    ScoreComp::compareFiles(String::fromUtf8(yamlRefFileName), String::fromUtf8(yamlFileName));

    FAIL() << "midi files differ";
}

class MidiExportTests : public ::testing::Test
{
protected:
    static void testTimeStretchFermata(MasterScore* score, const String& file, const String& testName)
    {
        const String writeFile = String(u"%1-%2-test-%3.mid").arg(file).arg(testName);
        const String reference(MIDI_EXPORT_DATA_DIR + file + u"-ref.mid");

        testMidiExport(score, writeFile.arg(1), reference);

        // 3rd measure, 3rd beat
        const Fraction frac1 = 2 * Fraction(4, 4) + Fraction(2, 4);
        score->doLayoutRange(frac1, frac1);
        testMidiExport(score, writeFile.arg(2), reference);

        // 7th measure
        const Fraction frac2 = 6 * Fraction(4, 4);
        score->doLayoutRange(frac2, frac2);
        testMidiExport(score, writeFile.arg(3), reference);
    }

    /// see the issue https://musescore.org/node/290997
    static void testTimeStretchFermataTempoEdit(MasterScore* score, const String& file, const String& testName)
    {
        const String writeFile = String(u"%1-%2-test-%3.mid").arg(file).arg(testName);
        const QString reference(MIDI_EXPORT_DATA_DIR + file + u"-%1-ref.mid");

        EngravingItem* tempo = score->firstSegment(SegmentType::ChordRest)->findAnnotation(ElementType::TEMPO_TEXT, 0, 3);
        ASSERT_TRUE(tempo && tempo->isTempoText());

        const int scoreTempo = 200;
        const int defaultTempo = 120;
        const double defaultTempoBps = defaultTempo / 60.0;

        testMidiExport(score, writeFile.arg(u"init"), reference.arg(scoreTempo));

        score->startCmd(TranslatableString());
        tempo->undoChangeProperty(Pid::TEMPO_FOLLOW_TEXT, false, PropertyFlags::UNSTYLED);
        tempo->undoChangeProperty(Pid::TEMPO, defaultTempoBps, PropertyFlags::UNSTYLED);
        score->endCmd();
        testMidiExport(score, writeFile.arg(u"change-tempo"), reference.arg(defaultTempo));

        // undo the last changes
        score->startCmd(TranslatableString());
        score->undoRedo(/* undo */ true, /* EditData */ nullptr);
        score->endCmd();
        testMidiExport(score, writeFile.arg(u"undo-change-tempo"), reference.arg(scoreTempo));

        score->startCmd(TranslatableString());
        score->undoRemoveElement(tempo);
        score->endCmd();
        testMidiExport(score, writeFile.arg(u"remove-tempo"), reference.arg(defaultTempo));

        // undo the last changes
        score->startCmd(TranslatableString());
        score->undoRedo(/* undo */ true, /* EditData */ nullptr);
        score->endCmd();
        testMidiExport(score, writeFile.arg(u"undo-remove-tempo"), reference.arg(scoreTempo));
    }

    static void midiExportTestRef(const String& file)
    {
        MScore::debugMode = true;
        std::unique_ptr<MasterScore> score { ScoreRW::readScore(MIDI_EXPORT_DATA_DIR + u"/" + file + u".mscx") };
        ASSERT_TRUE(score);

        score->doLayout();
        score->rebuildMidiMapping();

        testMidiExport(score.get(), file + u".mid", MIDI_EXPORT_DATA_DIR + u"/" + file + "-ref.mid");
    }

    static void testMidiExport(MasterScore* score, const String& writeFile, const String& refFile)
    {
        ASSERT_PRED2(saveMidi, score, writeFile.toStdString());
        ASSERT_PRED2(ScoreComp::compareFiles, writeFile, ScoreRW::rootPath() + u"/" + refFile);
    }
};

/// write/read midi file with timesig 4/4
TEST_F(MidiExportTests, midi01) {
    exportAndCompareWithRef("midi01");
}

/// write/read midi file with timesig 3/4
TEST_F(MidiExportTests, midi02) {
    exportAndCompareWithRef("midi02");
}

/// write/read midi file with key sig
TEST_F(MidiExportTests, midi03) {
    exportAndCompareWithRef("midi03");
}

//! FIXME: update ref
TEST_F(MidiExportTests, DISABLED_midiBendsExport1) {
    midiExportTestRef(u"testBends1");
}

//! FIXME: update ref
TEST_F(MidiExportTests, DISABLED_midiBendsExport2) {
    midiExportTestRef(u"testBends2");
}

TEST_F(MidiExportTests, midiPortExport) {
    exportAndCompareWithRef("testMidiPort");
}

TEST_F(MidiExportTests, midiArpeggio) {
    exportAndCompareWithRef("testArpeggio");
}

TEST_F(MidiExportTests, midiMutedUnison) {
    exportAndCompareWithRef("testMutedUnison");
}

TEST_F(MidiExportTests, midiUnisonOnsets) {
    // Two C4s start together on channel 0. Only channel 1 has a restrike at tick 240.
    exportAndCompareWithRef("testUnisonOnsets");
}

TEST_F(MidiExportTests, midiMeasureRepeats) {
    exportAndCompareWithRef("testMeasureRepeats");
}

TEST_F(MidiExportTests, midi184376ExportMidiInitialKeySi) {
    // tick 0 has Bb keysig.  Meas 2 has no key sig. Meas 2 repeats back to start of Meas 2.  Result should have initial Bb keysig
    exportAndCompareWithRef("testInitialKeySigThenRepeatToMeas2");
    // 5 measures, with a key sig on every measure. Meas 3-4 are repeated.
    exportAndCompareWithRef("testRepeatsWithKeySigs");
    // 5 measures, with a key sig on every measure except meas 0.  Meas 3-4 are repeated.
    exportAndCompareWithRef("testRepeatsWithKeySigsExceptFirstMeas");
}

// test changing temp in prima and seconda volta
TEST_F(MidiExportTests, testVoltaTemp) {
    exportAndCompareWithRef("testVoltaTemp");
}

// test changing Dynamic in prima and seconda volta
TEST_F(MidiExportTests, testVoltaDynamic) {
    exportAndCompareWithRef("testVoltaDynamic");
}

// test changing StaffText in prima and seconda volta
//! FIXME: playing technique annotations not honored
TEST_F(MidiExportTests, DISABLED_testVoltaStaffText) {
    exportAndCompareWithRef("testVoltaStaffText");
}

//! FIXME: update ref
TEST_F(MidiExportTests, DISABLED_midiTimeStretchFermata) {
    const String file(u"testTimeStretchFermata");
    const String readFile(MIDI_EXPORT_DATA_DIR + u"/" + file + u".mscx");

    std::unique_ptr<MasterScore> score { ScoreRW::readScore(readFile) };
    ASSERT_TRUE(score);

    testTimeStretchFermata(score.get(), file, u"page");
}

/// Checks continuous view tempo issues like https://musescore.org/node/289922.
//! FIXME: update ref
TEST_F(MidiExportTests, DISABLED_midiTimeStretchFermataContinuousView) {
    const String file(u"testTimeStretchFermata");
    const String readFile(MIDI_EXPORT_DATA_DIR + u"/" + file + u".mscx");

    std::unique_ptr<MasterScore> score { ScoreRW::readScore(readFile) };
    ASSERT_TRUE(score);

    score->setLayoutMode(LayoutMode::LINE);
    score->doLayout();

    testTimeStretchFermata(score.get(), file, u"linear");
}

//! FIXME: update ref
TEST_F(MidiExportTests, DISABLED_midiTimeStretchFermataTempoEdit) {
    const String file(u"testTimeStretchFermataTempoEdit");
    const String readFile(MIDI_EXPORT_DATA_DIR + u"/" + file + u".mscx");

    std::unique_ptr<MasterScore> score { ScoreRW::readScore(readFile) };
    ASSERT_TRUE(score);

    testTimeStretchFermataTempoEdit(score.get(), file, u"page");
}

//! FIXME: update ref
TEST_F(MidiExportTests, DISABLED_midiTimeStretchFermataTempoEditContinuousView)
{
    const String file(u"testTimeStretchFermataTempoEdit");
    const String readFile(MIDI_EXPORT_DATA_DIR + u"/" + file + u".mscx");

    std::unique_ptr<MasterScore> score { ScoreRW::readScore(readFile) };
    ASSERT_TRUE(score);

    score->setLayoutMode(LayoutMode::LINE);
    score->doLayout();

    testTimeStretchFermataTempoEdit(score.get(), file, u"linear");
}

//! FIXME: update ref
TEST_F(MidiExportTests, DISABLED_midiSingleNoteDynamics)
{
    const String file("testSingleNoteDynamics");
    String readFile(MIDI_EXPORT_DATA_DIR + u"/" + file + u".mscx");
    String writeFile(file + u"-test.mid");
    String reference(MIDI_EXPORT_DATA_DIR + u"/" + file + u"-ref.mid");

    std::unique_ptr<MasterScore> score { ScoreRW::readScore(readFile) };
    ASSERT_TRUE(score);

    score->doLayout();
    testMidiExport(score.get(), writeFile, reference);
}

// TODO: move to midirenderer_tests.cpp
class MidiExportEventsTests : public MidiExportTests, public ::testing::WithParamInterface<std::string_view>
{
};

// Place other instruments before the piano so its part-local and
// master-score staff indices differ, reproducing issue #35552.
TEST_F(MidiExportTests, partExportPreservesSustain)
{
    //! NOTE The upstream fixture for this case exists only on the MuseScore 5.0
    //! development line (version 5.00 mscx), which a 4.7.8 tree cannot load.
    //! The behaviour itself lives in compatmidirenderinternal.cpp; re-enable this
    //! test once a 4.x fixture with a pedal on a non-first part is authored.
    GTEST_SKIP() << "fixture testPartMidSustain.mscx is MuseScore 5 format";

    std::unique_ptr<MasterScore> score {
        ScoreRW::readScore(
            MIDI_EXPORT_DATA_DIR + u"/testPartMidSustain.mscx")
    };
    ASSERT_TRUE(score);

    ASSERT_EQ(score->parts().size(), 3u);

    // Fixture order: alto saxophone, baritone saxophone, piano.
    ASSERT_EQ(score->parts().at(2)->instrument()->id(), String(u"piano"));

    score->doLayout();
    score->rebuildMidiMapping();

    Score* pianoPart = TestUtils::createPart(score.get(), 2);
    ASSERT_TRUE(pianoPart);

    pianoPart->doLayout();
    score->rebuildMidiMapping();

    ASSERT_TRUE(saveMidi(pianoPart, "testPartMidSustain-part.mid"));

    QFile midiInput(QStringLiteral("testPartMidSustain-part.mid"));
    ASSERT_TRUE(midiInput.open(QIODevice::ReadOnly))
        << midiInput.errorString().toStdString();

    MidiFile exportedMidi;
    ASSERT_TRUE(exportedMidi.read(&midiInput));
    midiInput.close();

    int sustainOnCount = 0;
    int sustainOffCount = 0;
    // Verify the exported MIDI contains both pedal-down and pedal-up events.
    for (const MidiTrack& track : exportedMidi.tracks()) {
        for (const auto& [tick, event] : track.events()) {
            if (event.type() != ME_CONTROLLER
                || event.controller() != CTRL_SUSTAIN) {
                continue;
            }

            if (event.value() == 127) {
                ++sustainOnCount;
            } else if (event.value() == 0) {
                ++sustainOffCount;
            } else {
                ADD_FAILURE()
                    << "Unexpected sustain value "
                    << static_cast<int>(event.value())
                    << " at tick " << tick;
            }
        }
    }

    EXPECT_EQ(sustainOnCount, 1)
        << "The piano-part export should contain one sustain-on event.";
    EXPECT_EQ(sustainOffCount, 1)
        << "The piano-part export should contain one sustain-off event.";
}

struct NoteOn
{
    int tick = 0;
    int pitch = 0;
};

static std::vector<NoteOn> readNoteOns(const std::string& midiFile)
{
    QFile in(QString::fromUtf8(midiFile));
    EXPECT_TRUE(in.open(QIODevice::ReadOnly)) << in.errorString().toStdString();

    MidiFile midi;
    EXPECT_TRUE(midi.read(&in));

    std::vector<NoteOn> noteOns;
    for (const MidiTrack& track : midi.tracks()) {
        for (const auto& [tick, event] : track.events()) {
            if (event.type() == ME_NOTEON && event.velo() > 0) {
                noteOns.push_back({ tick, event.pitch() });
            }
        }
    }

    return noteOns;
}

static std::vector<NoteOn> exportNoteOns(Score* score, const std::string& midiFile)
{
    EXPECT_TRUE(saveMidi(score, midiFile));
    return readNoteOns(midiFile);
}

// The score is an eighth-note comping pattern with an eighth-note swing marking (70%).
// The second eighth of the beat must be exported on the same swung position that
// playback uses, for both the full score and an extracted part.
TEST_F(MidiExportTests, midiExportAppliesSwingToPart)
{
    std::unique_ptr<MasterScore> score {
        ScoreRW::readScore(MIDI_EXPORT_DATA_DIR + u"/testSwing8thSimple.mscx")
    };
    ASSERT_TRUE(score);
    score->doLayout();
    score->rebuildMidiMapping();

    const std::vector<NoteOn> fullScoreOns = exportNoteOns(score.get(), "testSwingFull.mid");

    Score* part = TestUtils::createPart(score.get(), 0);
    ASSERT_TRUE(part);
    part->doLayout();
    score->rebuildMidiMapping();

    const std::vector<NoteOn> partOns = exportNoteOns(part, "testSwingPart.mid");

    ASSERT_GE(fullScoreOns.size(), 2u);
    ASSERT_EQ(partOns.size(), fullScoreOns.size());
    for (size_t i = 0; i < fullScoreOns.size(); ++i) {
        EXPECT_EQ(partOns[i].tick, fullScoreOns[i].tick) << "part note " << i;
        EXPECT_EQ(partOns[i].pitch, fullScoreOns[i].pitch) << "part note " << i;
    }

    // 70% swing with an eighth-note swing unit: the second eighth starts at 336
    // (0.7 * 480) instead of the straight 240.
    EXPECT_EQ(fullScoreOns[0].tick, 0);
    EXPECT_EQ(fullScoreOns[1].tick, 336);

    // The exporter must agree with what the playback renderer produces for the same chord.
    score->updateSwing();
    const Chord* swungChord = score->firstMeasure()->findChord(Fraction::fromTicks(240), 0);
    ASSERT_TRUE(swungChord);

    mpe::PlaybackEventsMap playbackEvents;
    PlaybackEventsRenderer renderer;
    renderer.render(swungChord, 0, std::make_shared<mpe::ArticulationsProfile>(),
                    std::make_shared<PlaybackContext>(), playbackEvents);
    ASSERT_EQ(playbackEvents.size(), 1u);

    const mpe::NoteEvent& playbackEvent = std::get<mpe::NoteEvent>(playbackEvents.begin()->second.front());
    const double ticksPerMicrosecond = static_cast<double>(Constants::DIVISION) / 500000.0; // 120 BPM
    const int playbackTick = static_cast<int>(std::lround(playbackEvent.arrangementCtx().nominalTimestamp * ticksPerMicrosecond));
    EXPECT_EQ(playbackTick, fullScoreOns[1].tick);
}

TEST_F(MidiExportTests, midiExportWithoutSwingStaysStraight)
{
    std::unique_ptr<MasterScore> score {
        ScoreRW::readScore(MIDI_EXPORT_DATA_DIR + u"/testSwingOff.mscx")
    };
    ASSERT_TRUE(score);
    score->doLayout();
    score->rebuildMidiMapping();

    const std::vector<NoteOn> noteOns = exportNoteOns(score.get(), "testSwingOff.mid");

    ASSERT_GE(noteOns.size(), 2u);
    EXPECT_EQ(noteOns[0].tick, 0);
    EXPECT_EQ(noteOns[1].tick, 240);
}

// Notes that are not on the binary swing grid (tuplets) must keep their original ticks.
TEST_F(MidiExportTests, midiExportSwingLeavesTupletsUntouched)
{
    std::unique_ptr<MasterScore> score {
        ScoreRW::readScore(MIDI_EXPORT_DATA_DIR + u"/testSwing8thTriplets.mscx")
    };
    ASSERT_TRUE(score);
    score->doLayout();
    score->rebuildMidiMapping();

    std::vector<NoteOn> tupletNotes;
    for (Measure* measure = score->firstMeasure(); measure; measure = measure->nextMeasure()) {
        for (Segment* segment = measure->first(SegmentType::ChordRest); segment;
             segment = segment->next1(SegmentType::ChordRest)) {
            for (track_idx_t track = 0; track < measure->score()->nstaves() * VOICES; ++track) {
                const EngravingItem* item = segment->element(track);
                if (!item || !item->isChord()) {
                    continue;
                }
                const Chord* chord = toChord(item);
                if (!chord->tuplet()) {
                    continue;
                }
                for (const Note* note : chord->notes()) {
                    tupletNotes.push_back({ chord->tick().ticks(), static_cast<int>(note->pitch()) });
                }
            }
        }
    }
    ASSERT_FALSE(tupletNotes.empty());

    const std::vector<NoteOn> noteOns = exportNoteOns(score.get(), "testSwingTriplets.mid");

    // The first chord is swung, so the exporter is definitely applying swing in this score.
    ASSERT_GE(noteOns.size(), 2u);
    EXPECT_EQ(noteOns[0].tick, 0);
    EXPECT_EQ(noteOns[1].tick, 336);

    for (const NoteOn& tupletNote : tupletNotes) {
        const bool unchanged = std::any_of(noteOns.cbegin(), noteOns.cend(), [&tupletNote](const NoteOn& noteOn) {
            return noteOn.tick == tupletNote.tick && noteOn.pitch == tupletNote.pitch;
        });
        EXPECT_TRUE(unchanged) << "tuplet note at tick " << tupletNote.tick << " was moved";
    }
}

//! TODO: investigate failures
TEST_P(MidiExportEventsTests, DISABLED_eventsTest) {
    const String file = String::fromUtf8(GetParam());

    String readFile(MIDI_EXPORT_DATA_DIR + u"/" + file + ".mscx");
    String writeFile(file + "-test.txt");
    String reference(MIDI_EXPORT_DATA_DIR + u"/" + file + "-ref.txt");

    std::unique_ptr<MasterScore> score { ScoreRW::readScore(readFile) };
    ASSERT_TRUE(score);

    EventsHolder events;
    // a temporary, uninitialized synth state so we can render the midi - should fall back correctly
    SynthesizerState ss;
    CompatMidiRendererInternal::Context ctx;
    ctx.sndController = CompatMidiRender::getControllerForSnd(score.get(), ss.ccToUse());
    ctx.eachStringHasChannel = false;
    CompatMidiRender::renderScore(score.get(), events, ctx, true);

    QFile filehandler(writeFile);
    bool open = filehandler.open(QIODevice::WriteOnly | QIODevice::Text);
    ASSERT_TRUE(open);

    QTextStream out(&filehandler);

    for (std::size_t i = 0; i < events.size(); i++) {
        for (auto iter = events[i].begin(); iter != events[i].end(); ++iter) {
            if (iter->second.discard()) {
                continue;
            }
            out << qSetFieldWidth(5) << "Tick  =  ";
            out << qSetFieldWidth(5) << iter->first;
            out << qSetFieldWidth(5) << "   Type  = ";
            out << qSetFieldWidth(5) << iter->second.type();
            out << qSetFieldWidth(5) << "   Pitch  = ";
            out << qSetFieldWidth(5) << iter->second.dataA();
            out << qSetFieldWidth(5) << "   Velocity  = ";
            out << qSetFieldWidth(5) << iter->second.dataB();
            out << qSetFieldWidth(5) << "   Channel  = ";
            out << qSetFieldWidth(5) << iter->second.channel();
            out << Qt::endl;
        }
    }
    filehandler.close();

    EXPECT_TRUE(ScoreComp::compareFiles(writeFile, ScoreRW::rootPath() + u"/" + reference));
}

// empty prefix does not work in QtCreator
INSTANTIATE_TEST_SUITE_P(Midi, MidiExportEventsTests,
                         ::testing::Values(
                             "testMetronomeSimple",
                             "testMetronomeCompound",
                             "testMetronomeAnacrusis",
                             "testSwing8thSimple",
                             "testSwing8thTies",
                             "testSwing8thTriplets",
                             "testSwing8thDots",
                             "testSwing16thSimple",
                             "testSwing16thTies",
                             "testSwing16thTriplets",
                             "testSwing16thDots",
                             "testSwingOdd",
                             "testSwingPickup",
                             "testSwingStyleText",
                             //"testSwingTexts", // TODO
                             "testMordents",
                             //"testBaroqueOrnaments", // fail, at least a problem with the first note and stretch
                             "testOrnamentAccidentals",
                             //"testGraceBefore" // TODO
                             "testBeforeAfterGraceTrill",
                             "testBeforeAfterGraceTrillPlay=false",
                             "testKantataBWV140Excerpts",
                             "testTrillTransposingInstrument",
                             "testAndanteExcerpts",
                             "testTrillLines",
                             "testTrillTempos",
                             //"testTrillCrossStaff",
                             "testOrnaments",
                             "testOrnamentsTrillsOttava",
                             "testTieTrill",
                             "testGlissando",
                             "testGlissandoAcrossStaffs",
                             "testGlissando-71826",
                             //"testPedal",
                             "testMultiNoteTremolo",
                             "testMultiNoteTremoloTuplet",
                             "testPauses",
                             "testPausesRepeats",
                             "testPausesTempoTimesigChange",
                             "testGuitarTrem",
                             "testPlayArticulation",
                             "testTremoloDynamics",
                             "testRepeatsDynamics",
                             "testArticulationDynamics"
                             ));
