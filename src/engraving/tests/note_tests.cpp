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

#include <gtest/gtest.h>
#include <QTemporaryDir>

#include <QMimeData>

#include <memory>

#include "engraving/compat/scoreaccess.h"
#include "engraving/dom/accidental.h"
#include "engraving/dom/articulation.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/chordrest.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/key.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/mscore.h"
#include "engraving/dom/note.h"
#include "engraving/dom/pitchspelling.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/tie.h"
#include "engraving/dom/tremolosinglechord.h"
#include "engraving/dom/tuplet.h"
#include "engraving/internal/qmimedataadapter.h"

#include "utils/scorerw.h"
#include "utils/scorecomp.h"

using namespace mu::engraving;

static const String NOTE_DATA_DIR("note_data/");

class Engraving_NoteTests : public ::testing::Test
{
};

//---------------------------------------------------------
///   note
///   read/write test of note
//---------------------------------------------------------

TEST_F(Engraving_NoteTests, note)
{
    MasterScore* score = compat::ScoreAccess::createMasterScore(nullptr);
    Chord* chord = Factory::createChord(score->dummy()->segment());
    Note* note = Factory::createNote(chord);
    chord->add(note);

    // pitch
    note->setPitch(33);
    note->setTpcFromPitch();
    Note* n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->pitch(), 33);
    delete n;

    // tpc
    note->setTpc1(22);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->tpc1(), 22);
    delete n;

    note->setTpc1(23);
    note->setTpc2(23);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->tpc2(), 23);
    delete n;

    // small
    note->setSmall(true);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_TRUE(n->isSmall());
    delete n;

    // mirror
    note->setUserMirror(DirectionH::LEFT);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->userMirror(), DirectionH::LEFT);
    delete n;

    note->setUserMirror(DirectionH::RIGHT);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->userMirror(), DirectionH::RIGHT);
    delete n;

    note->setUserMirror(DirectionH::AUTO);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->userMirror(), DirectionH::AUTO);
    delete n;

    // dot position
    note->setUserDotPosition(DirectionV::UP);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(int(n->userDotPosition()), int(DirectionV::UP));
    delete n;

    note->setUserDotPosition(DirectionV::DOWN);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(int(n->userDotPosition()), int(DirectionV::DOWN));
    delete n;

    note->setUserDotPosition(DirectionV::AUTO);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(int(n->userDotPosition()), int(DirectionV::AUTO));
    delete n;
    // headGroup
    for (int i = 0; i < int(NoteHeadGroup::HEAD_GROUPS); ++i) {
        note->setHeadGroup(NoteHeadGroup(i));
        n = toNote(ScoreRW::writeReadElement(note));
        EXPECT_EQ(int(n->headGroup()), i);
        delete n;
    }

    // headType
    for (int i = 0; i < int(NoteHeadType::HEAD_TYPES); ++i) {
        note->setHeadType(NoteHeadType(i));
        n = toNote(ScoreRW::writeReadElement(note));
        EXPECT_EQ(int(n->headType()), i);
        delete n;
    }

    // user velocity
    note->setUserVelocity(71);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->userVelocity(), 71);
    delete n;

    // tuning
    note->setTuning(1.3);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->tuning(), 1.3);
    delete n;

    // fret
    note->setFret(9);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->fret(), 9);
    delete n;

    // string
    note->setString(3);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->string(), 3);
    delete n;

    // ghost
    note->setGhost(true);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_TRUE(n->ghost());
    delete n;

    //================================================
    //   test setProperty(int, QVariant)
    //================================================

    // pitch
    note->setProperty(Pid::PITCH, 32);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->pitch(), 32);
    delete n;

    // tpc
    note->setProperty(Pid::TPC1, 21);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->tpc1(), 21);
    delete n;

    note->setProperty(Pid::TPC1, 22);
    note->setProperty(Pid::TPC2, 22);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->tpc2(), 22);
    delete n;

    // small
    note->setProperty(Pid::SMALL, false);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_TRUE(!n->isSmall());
    delete n;

    note->setProperty(Pid::SMALL, true);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_TRUE(n->isSmall());
    delete n;

    // mirror
    note->setProperty(Pid::MIRROR_HEAD, DirectionH::LEFT);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->userMirror(), DirectionH::LEFT);
    delete n;

    note->setProperty(Pid::MIRROR_HEAD, DirectionH::RIGHT);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->userMirror(), DirectionH::RIGHT);
    delete n;

    note->setProperty(Pid::MIRROR_HEAD, DirectionH::AUTO);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->userMirror(), DirectionH::AUTO);
    delete n;

    // dot position
    note->setProperty(Pid::DOT_POSITION, PropertyValue::fromValue(DirectionV::UP));
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->userDotPosition(), DirectionV::UP);
    delete n;

    note->setProperty(Pid::DOT_POSITION, PropertyValue::fromValue(DirectionV::DOWN));
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->userDotPosition(), DirectionV::DOWN);
    delete n;

    note->setProperty(Pid::DOT_POSITION, PropertyValue::fromValue(DirectionV::AUTO));
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->userDotPosition(), DirectionV::AUTO);
    delete n;

    // headGroup
    for (int i = 0; i < int(NoteHeadGroup::HEAD_GROUPS); ++i) {
        note->setProperty(Pid::HEAD_GROUP, static_cast<NoteHeadGroup>(i));
        n = toNote(ScoreRW::writeReadElement(note));
        EXPECT_EQ(int(n->headGroup()), i);
        delete n;
    }

    // headType
    for (int i = 0; i < int(NoteHeadType::HEAD_TYPES); ++i) {
        note->setProperty(Pid::HEAD_TYPE, static_cast<NoteHeadType>(i));
        n = toNote(ScoreRW::writeReadElement(note));
        EXPECT_EQ(int(n->headType()), i);
        delete n;
    }

    // user velocity
    note->setProperty(Pid::USER_VELOCITY, 38);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->userVelocity(), 38);
    delete n;

    // tuning
    note->setProperty(Pid::TUNING, 2.4);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->tuning(), 2.4);
    delete n;

    // fret
    note->setProperty(Pid::FRET, 7);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->fret(), 7);
    delete n;

    // string
    note->setProperty(Pid::STRING, 4);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_EQ(n->string(), 4);
    delete n;

    // ghost
    note->setProperty(Pid::GHOST, false);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_TRUE(!n->ghost());
    delete n;

    note->setProperty(Pid::GHOST, true);
    n = toNote(ScoreRW::writeReadElement(note));
    EXPECT_TRUE(n->ghost());
    delete n;

    delete chord;

    delete score;
}

//---------------------------------------------------------
///   grace
///   read/write test of grace notes
//---------------------------------------------------------

TEST_F(Engraving_NoteTests, grace)
{
    MasterScore* score = ScoreRW::readScore(NOTE_DATA_DIR + u"grace.mscx");
    score->doLayout();
    Chord* chord = score->firstMeasure()->findChord(Fraction(0, 1), 0);
    Note* note = chord->upNote();

    // create
    score->setGraceNote(chord, note->pitch(), NoteType::APPOGGIATURA, Constants::DIVISION / 2);
    Chord* gc = chord->graceNotes().front();
    Note* gn = gc->notes().front();
//      Note* n = toNote(ScoreRW::writeReadElement(gn));
//      QCOMPARE(n->noteType(), NoteType::APPOGGIATURA);
//      delete n;

    // tie
    score->select(gn);
    score->cmdAddTie();
//      n = toNote(ScoreRW::writeReadElement(gn));
//      QVERIFY(n->tieFor() != 0);
//      delete n;

    // tremolo
    score->startCmd(TranslatableString::untranslatable("Engraving note tests"));
    TremoloSingleChord* tr = Factory::createTremoloSingleChord(gc);
    tr->setTremoloType(TremoloType::R16);
    tr->setParent(gc);
    tr->setTrack(gc->track());
    score->undoAddElement(tr);
    score->endCmd();
//      Chord* c = toChord(ScoreRW::writeReadElement(gc));
//      QVERIFY(c->tremolo() != 0);
//      delete c;

    // articulation
    score->startCmd(TranslatableString::untranslatable("Engraving note tests"));
    Articulation* ar = Factory::createArticulation(gc);
    ar->setSymId(SymId::articAccentAbove);
    ar->setParent(gc);
    ar->setTrack(gc->track());
    score->undoAddElement(ar);
    score->endCmd();
//      c = toChord(ScoreRW::writeReadElement(gc));
//      QVERIFY(c->articulations().size() == 1);
//      delete c;

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, u"grace-test.mscx", NOTE_DATA_DIR + u"grace-ref.mscx"));
}

//---------------------------------------------------------
///   graceSlashSave
///   read/write test of grace notes
//---------------------------------------------------------

TEST_F(Engraving_NoteTests, graceAfterSlashSave)
{
    MasterScore* score = ScoreRW::readScore(NOTE_DATA_DIR + u"grace.mscx");
    score->doLayout();
    Chord* chord = score->firstMeasure()->findChord(Fraction(0, 1), 0);
    Note* note = chord->upNote();

    // create
    score->setGraceNote(chord, note->pitch(), NoteType::GRACE8_AFTER, Constants::DIVISION / 2);
    Chord* gc = chord->graceNotes().front();
    gc->undoChangeProperty(Pid::SHOW_STEM_SLASH, true);

    EXPECT_TRUE(gc->showStemSlash());

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, u"graceAfterSlashSave-test.mscx", NOTE_DATA_DIR + u"graceAfterSlashSave-ref.mscx"));
}

//---------------------------------------------------------
///   tpc
///   test of note tpc values
//---------------------------------------------------------

TEST_F(Engraving_NoteTests, tpc)
{
    MasterScore* score = ScoreRW::readScore(NOTE_DATA_DIR + u"tpc.mscx");

    score->inputState().setTrack(0);
    score->inputState().setSegment(score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    score->inputState().setDuration(DurationType::V_QUARTER);
    score->inputState().setNoteEntryMode(true);
    int octave = 5 * 7;
    score->cmdAddPitch(octave + 1, false, false);
    score->cmdAddPitch(octave + 2, false, false);
    score->cmdAddPitch(octave + 3, false, false);
    score->cmdAddPitch(octave + 4, false, false);
    score->cmdAddPitch(octave + 5, false, false);
    score->cmdAddPitch(octave + 6, false, false);
    score->cmdAddPitch(octave + 7, false, false);
    score->cmdAddPitch(octave + 8, false, false);

    score->cmdConcertPitchChanged(true);

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, u"tpc-test.mscx", NOTE_DATA_DIR + u"tpc-ref.mscx"));
}

//---------------------------------------------------------
///   tpcTranspose
///   test of note tpc values & transposition
//---------------------------------------------------------

TEST_F(Engraving_NoteTests, tpcTranspose)
{
    MasterScore* score = ScoreRW::readScore(NOTE_DATA_DIR + u"tpc-transpose.mscx");

    score->startCmd(TranslatableString::untranslatable("Engraving note tests"));
    Measure* m = score->firstMeasure();
    score->select(m, SelectType::SINGLE, 0);
    score->changeAccidental(AccidentalType::FLAT);
    score->endCmd();

    score->startCmd(TranslatableString::untranslatable("Engraving note tests"));
    m = m->nextMeasure();
    score->select(m, SelectType::SINGLE, 0);
    score->upDown(false, UpDownMode::CHROMATIC);
    score->endCmd();

    score->startCmd(TranslatableString::untranslatable("Engraving note tests"));
    score->cmdConcertPitchChanged(true);
    score->endCmd();

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, u"tpc-transpose-test.mscx", NOTE_DATA_DIR + u"tpc-transpose-ref.mscx"));
}

TEST_F(Engraving_NoteTests, midiSpellingUsesEachPitchMode)
{
    for (bool concertPitch : { true, false }) {
        SCOPED_TRACE(concertPitch);
        std::unique_ptr<MasterScore> score(ScoreRW::readScore(NOTE_DATA_DIR + u"tpc-transpose.mscx"));
        ASSERT_TRUE(score);

        score->startCmd(TranslatableString::untranslatable("MIDI spelling in both pitch modes"));
        score->cmdConcertPitchChanged(concertPitch);
        KeySigEvent key;
        key.setConcertKey(Key::B_B);
        score->undoChangeKeySig(score->staff(0), Fraction(0, 1), key);

        Chord* neighborChord = score->firstMeasure()->findChord(Fraction(1, 2), 0);
        ASSERT_TRUE(neighborChord);
        score->undoChangePitch(neighborChord->downNote(), 65, Tpc::TPC_E_S, Tpc::TPC_G);

        InputState& input = score->inputState();
        input.setTrack(0);
        input.setSegment(score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
        input.setDuration(DurationType::V_HALF);
        input.setNoteEntryMode(true);
        Note* melody = score->addMidiPitch(61, false, false, true);
        ASSERT_TRUE(melody);
        EXPECT_EQ(melody->pitch(), 61);
        EXPECT_EQ(melody->tpc1(), Tpc::TPC_C_S);
        EXPECT_EQ(melody->tpc2(), Tpc::TPC_E_B);

        auto* chordSegment = score->tick2segment(Fraction(1, 1), false, SegmentType::ChordRest);
        ASSERT_TRUE(chordSegment);
        input.setSegment(chordSegment);
        score->style().set(Sid::midiMelodicIntervalWeight, 0);
        Note* root = score->addMidiPitch(64, false, false, true);
        ASSERT_TRUE(root);
        input.setLastSegment(chordSegment);
        Note* third = score->addMidiPitch(68, true, false, true);
        ASSERT_TRUE(third);
        input.setLastSegment(chordSegment);
        Note* fifth = score->addMidiPitch(71, true, false, true);
        ASSERT_TRUE(fifth);
        score->endCmd();

        // E major in concert pitch and G-flat major in written pitch.
        EXPECT_EQ(root->pitch(), 64);
        EXPECT_EQ(third->pitch(), 68);
        EXPECT_EQ(fifth->pitch(), 71);
        EXPECT_EQ(root->tpc1(), Tpc::TPC_E);
        EXPECT_EQ(third->tpc1(), Tpc::TPC_G_S);
        EXPECT_EQ(fifth->tpc1(), Tpc::TPC_B);
        EXPECT_EQ(root->tpc2(), Tpc::TPC_G_B);
        EXPECT_EQ(third->tpc2(), Tpc::TPC_B_B);
        EXPECT_EQ(fifth->tpc2(), Tpc::TPC_D_B);
    }
}

TEST_F(Engraving_NoteTests, courtesyAccidentalStyleAndNoteOverride)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(NOTE_DATA_DIR + u"tpc-transpose.mscx"));
    ASSERT_TRUE(score);

    Chord* before = score->firstMeasure()->findChord(Fraction(1, 2), 0);
    Chord* after = score->firstMeasure()->nextMeasure()->findChord(Fraction(3, 2), 0);
    ASSERT_TRUE(before);
    ASSERT_TRUE(after);
    Note* nextNote = after->downNote();

    score->startCmd(TranslatableString::untranslatable("Prepare courtesy accidental"));
    score->cmdConcertPitchChanged(true);
    KeySigEvent key;
    key.setConcertKey(Key::C);
    score->undoChangeKeySig(score->staff(0), Fraction(0, 1), key);
    score->undoChangePitch(before->downNote(), 66, Tpc::TPC_F_S, Tpc::TPC_G_S);
    score->undoChangePitch(nextNote, 65, Tpc::TPC_F, Tpc::TPC_G);
    score->endCmd();
    score->doLayout();
    EXPECT_FALSE(nextNote->accidental());

    score->style().set(Sid::courtesyAccidentalMeasures, 1);
    score->style().set(Sid::parenthesizeCourtesyAccidentals, true);
    score->doLayout();
    ASSERT_TRUE(nextNote->accidental());
    EXPECT_TRUE(nextNote->accidental()->isAutomaticCourtesy());
    EXPECT_EQ(nextNote->accidental()->accidentalType(), AccidentalType::NATURAL);
    EXPECT_EQ(nextNote->accidental()->bracket(), AccidentalBracket::PARENTHESIS);

    score->undoChangeStyleVal(Sid::courtesyAccidentalsEnabled, false);
    score->update();
    EXPECT_FALSE(nextNote->accidental());
    EXPECT_EQ(score->style().styleI(Sid::courtesyAccidentalMeasures), 1);

    score->undoChangeStyleVal(Sid::courtesyAccidentalsEnabled, true);
    score->update();
    ASSERT_TRUE(nextNote->accidental());

    score->select(nextNote->accidental());
    score->startCmd(TranslatableString::untranslatable("Delete courtesy accidental"));
    score->cmdDeleteSelection();
    score->endCmd();
    EXPECT_TRUE(nextNote->getProperty(Pid::HIDE_COURTESY_ACCIDENTAL).toBool());
    EXPECT_FALSE(nextNote->accidental());
    EXPECT_EQ(nextNote->pitch(), 65);

    score->undoRedo(true, nullptr);
    EXPECT_FALSE(nextNote->getProperty(Pid::HIDE_COURTESY_ACCIDENTAL).toBool());
    ASSERT_TRUE(nextNote->accidental());
    EXPECT_TRUE(nextNote->accidental()->isAutomaticCourtesy());

    score->undoRedo(false, nullptr);
    EXPECT_TRUE(nextNote->getProperty(Pid::HIDE_COURTESY_ACCIDENTAL).toBool());
    EXPECT_FALSE(nextNote->accidental());

    score->undoChangeStyleVal(Sid::courtesyAccidentalsEnabled, false);
    score->update();

    QTemporaryDir directory;
    ASSERT_TRUE(directory.isValid());
    const String savedScorePath(directory.filePath("courtesy-accidentals.mscx"));
    ASSERT_TRUE(ScoreRW::saveScore(score.get(), savedScorePath));
    score.reset(ScoreRW::readScore(savedScorePath, true));
    ASSERT_TRUE(score);
    EXPECT_FALSE(score->style().styleB(Sid::courtesyAccidentalsEnabled));
    EXPECT_EQ(score->style().styleI(Sid::courtesyAccidentalMeasures), 1);

    Measure* secondMeasure = score->firstMeasure()->nextMeasure();
    ASSERT_TRUE(secondMeasure);
    Chord* restoredChord = secondMeasure->findChord(Fraction(3, 2), 0);
    ASSERT_TRUE(restoredChord);
    nextNote = restoredChord->downNote();
    EXPECT_TRUE(nextNote->getProperty(Pid::HIDE_COURTESY_ACCIDENTAL).toBool());

    score->undoChangeStyleVal(Sid::courtesyAccidentalsEnabled, true);
    score->update();
    EXPECT_FALSE(nextNote->accidental());

    score->startCmd(TranslatableString::untranslatable("Reset courtesy accidental"));
    nextNote->undoResetProperty(Pid::HIDE_COURTESY_ACCIDENTAL);
    score->endCmd();
    ASSERT_TRUE(nextNote->accidental());
    EXPECT_TRUE(nextNote->accidental()->isAutomaticCourtesy());

    Chord* earlierChord = secondMeasure->findChord(Fraction(1, 1), 0);
    ASSERT_TRUE(earlierChord);
    score->startCmd(TranslatableString::untranslatable("Make natural necessary"));
    nextNote->undoChangeProperty(Pid::HIDE_COURTESY_ACCIDENTAL, true);
    score->undoChangePitch(earlierChord->downNote(), 66, Tpc::TPC_F_S, Tpc::TPC_G_S);
    score->endCmd();
    ASSERT_TRUE(nextNote->accidental());
    EXPECT_EQ(nextNote->accidental()->accidentalType(), AccidentalType::NATURAL);
    EXPECT_FALSE(nextNote->accidental()->isAutomaticCourtesy());
}

//---------------------------------------------------------
///   tpcTranspose2
///   more tests of note tpc values & transposition
//---------------------------------------------------------

TEST_F(Engraving_NoteTests, tpcTranspose2)
{
    MasterScore* score = ScoreRW::readScore(NOTE_DATA_DIR + u"tpc-transpose2.mscx");

    score->inputState().setTrack(0);
    score->inputState().setSegment(score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    score->inputState().setDuration(DurationType::V_QUARTER);
    score->inputState().setNoteEntryMode(true);
    int octave = 5 * 7;
    score->cmdAddPitch(octave + 3, false, false);

    score->startCmd(TranslatableString::untranslatable("Engraving note tests"));
    score->cmdConcertPitchChanged(true);
    score->endCmd();

    printf("================\n");

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, u"tpc-transpose2-test.mscx", NOTE_DATA_DIR + u"tpc-transpose2-ref.mscx"));
}

//---------------------------------------------------------
///   noteLimits
//---------------------------------------------------------

TEST_F(Engraving_NoteTests, noteLimits)
{
    MasterScore* score = ScoreRW::readScore(NOTE_DATA_DIR + u"empty.mscx");

    score->inputState().setTrack(0);
    score->inputState().setSegment(score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    score->inputState().setDuration(DurationType::V_QUARTER);
    score->inputState().setNoteEntryMode(true);

    // over 127 shouldn't crash
    score->cmdAddPitch(140, false, false);
    // below 0 shouldn't crash
    score->cmdAddPitch(-40, false, false);

    // stack chords
    score->cmdAddPitch(42, false, false);
    for (int i = 1; i < 20; i++) {
        score->cmdAddPitch(42 + i * 7, true, false);
    }

    // interval below
    score->cmdAddPitch(42, false, false);
    for (int i = 0; i < 20; i++) {
        std::vector<Note*> nl = score->selection().noteList();
        score->startCmd(TranslatableString::untranslatable("Engraving note tests"));
        score->addInterval(-8, nl);
        score->endCmd();
    }

    // interval above
    score->cmdAddPitch(42, false, false);
    for (int i = 0; i < 20; i++) {
        std::vector<Note*> nl = score->selection().noteList();
        score->startCmd(TranslatableString::untranslatable("Engraving note tests"));
        score->addInterval(8, nl);
        score->endCmd();
    }
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, u"notelimits-test.mscx", NOTE_DATA_DIR + u"notelimits-ref.mscx"));
}

TEST_F(Engraving_NoteTests, keyboardChordInputSelectsAllNotes)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(NOTE_DATA_DIR + u"empty.mscx"));
    ASSERT_TRUE(score);

    InputState& input = score->inputState();
    input.setTrack(0);
    input.setSegment(score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    input.setDuration(DurationType::V_QUARTER);
    input.setNoteEntryMode(true);

    score->startCmd(TranslatableString::untranslatable("Enter chord"));
    const auto enterNote = [&](int letter, bool addToChord) {
        NoteInputParams params;
        ASSERT_TRUE(score->resolveNoteInputParams(letter, addToChord, params));
        score->cmdAddPitch(params, addToChord, false);
    };
    enterNote(0, false);
    enterNote(4, true);
    enterNote(0, true);
    score->endCmd();

    const Selection& selection = score->selection();
    const std::vector<Note*> selectedNotes = selection.noteList();
    ASSERT_EQ(selectedNotes.size(), 3);
    Chord* chord = selectedNotes.front()->chord();
    EXPECT_EQ(chord->tick(), Fraction(0, 1));
    EXPECT_EQ(chord->notes(), selectedNotes);
    EXPECT_EQ(chord->upNote(), selection.chordAnchorNote());
    EXPECT_EQ(chord->upNote()->pitch() - chord->downNote()->pitch(), 12);
    EXPECT_EQ(input.tick(), Fraction(1, 4));
}

TEST_F(Engraving_NoteTests, midiChordSelectionSupportsRespellingAndDeletion)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(NOTE_DATA_DIR + u"empty.mscx"));
    ASSERT_TRUE(score);

    InputState& input = score->inputState();
    input.setTrack(0);
    input.setSegment(score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    input.setDuration(DurationType::V_QUARTER);
    input.setNoteEntryMode(true);

    score->startCmd(TranslatableString::untranslatable("Enter MIDI chord"));
    score->addMidiPitch(61, false, false);
    score->addMidiPitch(70, true, false);
    Note* lastNote = score->addMidiPitch(66, true, false);
    score->spellWithSharpsOrFlats(Prefer::SHARPS);
    score->endCmd();

    const Selection& selection = score->selection();
    const std::vector<Note*> notes = selection.noteList();
    ASSERT_EQ(notes.size(), 3);
    ASSERT_EQ(selection.chordAnchorNote(), lastNote);
    ASSERT_TRUE(selection.canCopy());
    QMimeData mimeData;
    mimeData.setData(selection.mimeType(), selection.mimeData().toQByteArray());

    for (bool both : { true, false }) {
        const std::vector<int> originalTpcs { notes[0]->tpc(), notes[1]->tpc(), notes[2]->tpc() };
        const std::vector<int> originalPitches { notes[0]->pitch(), notes[1]->pitch(), notes[2]->pitch() };
        score->startCmd(TranslatableString::untranslatable("Change enharmonic spelling"));
        score->cycleEnharmonicSpelling(both, true);
        score->endCmd();
        for (size_t i = 0; i < notes.size(); ++i) {
            EXPECT_NE(notes[i]->tpc(), originalTpcs[i]);
            EXPECT_EQ(notes[i]->pitch(), originalPitches[i]);
        }
        EXPECT_EQ(selection.noteList(), notes);
        EXPECT_EQ(input.tick(), Fraction(1, 4));
    }

    score->select(notes.front());
    const int firstTpc = notes.front()->tpc();
    const int lastTpc = notes.back()->tpc();
    score->startCmd(TranslatableString::untranslatable("Change enharmonic spelling of one note"));
    score->cycleEnharmonicSpelling(true, true);
    score->endCmd();
    EXPECT_NE(notes.front()->tpc(), firstTpc);
    EXPECT_EQ(notes.back()->tpc(), lastTpc);

    score->selectChordNotes(lastNote);
    score->startCmd(TranslatableString::untranslatable("Delete chord"));
    score->cmdDeleteSelection();
    score->endCmd();
    ChordRest* rest = score->findCR(Fraction(0, 1), 0);
    ASSERT_TRUE(rest && rest->isRest());
    EXPECT_EQ(selection.element(), rest);
    EXPECT_EQ(input.tick(), Fraction(0, 1));

    score->startCmd(TranslatableString::untranslatable("Paste chord"));
    QMimeDataAdapter adapter(&mimeData);
    const bool pasted = score->cmdPaste(&adapter, nullptr);
    score->endCmd();
    ASSERT_TRUE(pasted);
    ChordRest* pastedChord = score->findCR(Fraction(0, 1), 0);
    ASSERT_TRUE(pastedChord && pastedChord->isChord());
    const std::vector<Note*>& pastedNotes = toChord(pastedChord)->notes();
    ASSERT_EQ(pastedNotes.size(), 3);
    EXPECT_EQ(pastedNotes[0]->pitch(), 61);
    EXPECT_EQ(pastedNotes[1]->pitch(), 66);
    EXPECT_EQ(pastedNotes[2]->pitch(), 70);
}

TEST_F(Engraving_NoteTests, stepTimeTieIntoFirstTripletRest)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(NOTE_DATA_DIR + u"empty.mscx"));
    ASSERT_TRUE(score);

    InputState& input = score->inputState();
    input.setSegment(score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    input.setDuration(DurationType::V_QUARTER);
    input.setNoteEntryMode(true);

    score->startCmd(TranslatableString::untranslatable("Enter source chord"));
    Note* lower = score->addMidiPitch(61, false, false);
    Note* upper = score->addMidiPitch(66, true, false);
    if (upper) {
        upper->undoChangeProperty(Pid::TUNING, 15.0);
    }
    score->endCmd();
    ASSERT_TRUE(lower && upper);

    const Fraction tripletStart(1, 4);
    ChordRest* rest = score->findCR(tripletStart, 0);
    ASSERT_TRUE(rest && rest->isRest());
    score->startCmd(TranslatableString::untranslatable("Enter triplet"));
    score->changeCRlen(rest, DurationType::V_QUARTER);
    Tuplet* triplet = score->addTuplet(score->findCR(tripletStart, 0), Fraction(3, 2), TupletNumberType::SHOW_NUMBER,
                                      TupletBracketType::AUTO_BRACKET);
    score->endCmd();
    ASSERT_TRUE(triplet);
    ASSERT_EQ(triplet->elements().size(), 3);
    ASSERT_TRUE(triplet->elements().front()->isRest());
    ASSERT_EQ(score->selection().element(), triplet->elements().front());
    const DurationElement* secondRest = triplet->elements()[1];
    const DurationElement* thirdRest = triplet->elements()[2];

    // The chosen input duration differs from the rest's written value.
    input.setDuration(DurationType::V_16TH);
    score->cmdAddTie();

    for (bool afterRedo : { false, true }) {
        if (afterRedo) {
            score->undoRedo(true, nullptr);
            ASSERT_TRUE(triplet->elements().front()->isRest());
            EXPECT_FALSE(lower->tieFor());
            EXPECT_FALSE(upper->tieFor());
            score->undoRedo(false, nullptr);
        }

        ASSERT_EQ(triplet->elements().size(), 3);
        ASSERT_TRUE(triplet->elements().front()->isChord());
        const Chord* continuation = toChord(triplet->elements().front());
        EXPECT_EQ(continuation->tick(), tripletStart);
        EXPECT_EQ(continuation->durationType(), TDuration(DurationType::V_EIGHTH));
        EXPECT_EQ(continuation->actualTicks(), Fraction(1, 12));
        EXPECT_EQ(triplet->elements()[1], secondRest);
        EXPECT_EQ(triplet->elements()[2], thirdRest);
        ASSERT_EQ(continuation->notes().size(), 2);
        for (const Note* source : { lower, upper }) {
            ASSERT_TRUE(source->tieFor());
            const Note* target = source->tieFor()->endNote();
            ASSERT_TRUE(target);
            EXPECT_EQ(target->chord(), continuation);
            EXPECT_EQ(target->pitch(), source->pitch());
            EXPECT_EQ(target->tpc1(), source->tpc1());
            EXPECT_EQ(target->tpc2(), source->tpc2());
            EXPECT_DOUBLE_EQ(target->tuning(), source->tuning());
            EXPECT_EQ(target->tieBack(), source->tieFor());
        }
        EXPECT_EQ(score->selection().noteList(), continuation->notes());
        EXPECT_EQ(input.tick(), secondRest->tick());
        EXPECT_EQ(input.duration(), TDuration(DurationType::V_16TH));
        EXPECT_TRUE(input.noteEntryMode());
    }
}

TEST_F(Engraving_NoteTests, stepTimeForwardTieUsesInputDuration)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(NOTE_DATA_DIR + u"empty.mscx"));
    ASSERT_TRUE(score);
    InputState& input = score->inputState();
    input.setSegment(score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    input.setDuration(DurationType::V_QUARTER);
    input.setNoteEntryMode(true);

    score->startCmd(TranslatableString::untranslatable("Enter source note"));
    Note* source = score->addMidiPitch(60, false, false);
    score->endCmd();
    ASSERT_TRUE(source);
    ASSERT_EQ(score->selection().element(), source);
    ASSERT_TRUE(input.cr() && input.cr()->isRest());

    input.setDuration(DurationType::V_EIGHTH);
    score->cmdAddTie();

    ASSERT_TRUE(source->tieFor() && source->tieFor()->endNote());
    const Chord* continuation = source->tieFor()->endNote()->chord();
    EXPECT_EQ(continuation->tick(), Fraction(1, 4));
    EXPECT_EQ(continuation->durationType(), TDuration(DurationType::V_EIGHTH));
}

TEST_F(Engraving_NoteTests, stepTimeTieIntoMeasureRestRequiresAdjacentChord)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(NOTE_DATA_DIR + u"empty.mscx"));
    ASSERT_TRUE(score);
    InputState& input = score->inputState();
    input.setNoteEntryMode(true);
    input.setDuration(DurationType::V_WHOLE);
    ChordRest* firstRest = score->findCR(Fraction(0, 1), 0);
    ASSERT_TRUE(firstRest && firstRest->isRest());
    score->select(firstRest);
    score->cmdAddTie();
    ASSERT_EQ(input.cr(), firstRest);

    score->startCmd(TranslatableString::untranslatable("Enter source note"));
    Note* source = score->addMidiPitch(60, false, false);
    score->endCmd();
    ASSERT_TRUE(source);

    ChordRest* thirdRest = score->findCR(Fraction(2, 1), 0);
    ASSERT_TRUE(thirdRest && thirdRest->isRest());
    score->select(thirdRest);
    score->cmdAddTie();
    ASSERT_EQ(input.cr(), thirdRest);
    ASSERT_FALSE(source->tieFor());

    ChordRest* secondRest = score->findCR(Fraction(1, 1), 0);
    ASSERT_TRUE(secondRest && secondRest->isRest());
    score->select(secondRest);
    input.setDuration(DurationType::V_QUARTER);
    score->cmdAddTie();

    ASSERT_TRUE(source->tieFor() && source->tieFor()->endNote());
    const Chord* continuation = source->tieFor()->endNote()->chord();
    EXPECT_EQ(continuation->tick(), Fraction(1, 1));
    EXPECT_EQ(continuation->durationType(), TDuration(DurationType::V_WHOLE));
    EXPECT_EQ(input.cr(), thirdRest);
}

TEST_F(Engraving_NoteTests, tpcDegrees)
{
    EXPECT_EQ(tpc2degree(Tpc::TPC_C,   Key::C),   0);
    //QCOMPARE(tpc2degree(Tpc::TPC_E_S, Key::C),   3);
    EXPECT_EQ(tpc2degree(Tpc::TPC_B,   Key::C),   6);
    EXPECT_EQ(tpc2degree(Tpc::TPC_F_S, Key::C_S), 3);
    EXPECT_EQ(tpc2degree(Tpc::TPC_B,   Key::C_S), 6);
    EXPECT_EQ(tpc2degree(Tpc::TPC_B_B, Key::C_S), 6);
    //QCOMPARE(tpc2degree(Tpc::TPC_B_S, Key::C_S), 7);
}

TEST_F(Engraving_NoteTests, alteredUnison)
{
    MasterScore* score = ScoreRW::readScore(NOTE_DATA_DIR + u"altered-unison.mscx");
    Measure* m = score->firstMeasure();
    Chord* c = m->findChord(Fraction(0, 1), 0);
    EXPECT_TRUE(c->downNote()->accidental() && c->downNote()->accidental()->accidentalType() == AccidentalType::FLAT);
    EXPECT_TRUE(c->upNote()->accidental() && c->upNote()->accidental()->accidentalType() == AccidentalType::NATURAL);
    c = m->findChord(Fraction(1, 4), 0);
    EXPECT_TRUE(c->downNote()->accidental() && c->downNote()->accidental()->accidentalType() == AccidentalType::NATURAL);
    EXPECT_TRUE(c->upNote()->accidental() && c->upNote()->accidental()->accidentalType() == AccidentalType::SHARP);
}

//---------------------------------------------------------
///   LongNoteAfterShort_183746
///    Put a small 128th rest
///    Then put a long Breve note
///    This breve will get spread out across multiple measures
///    Verifies that the resulting notes are tied over at least 3 times (to span 3 measures) and have total duration the same as a breve,
///    regardless of how the breve was divided up.
//---------------------------------------------------------

TEST_F(Engraving_NoteTests, LongNoteAfterShort_183746)
{
    Score* score = ScoreRW::readScore(NOTE_DATA_DIR + "empty.mscx");
    score->doLayout();

    score->inputState().setTrack(0);
    score->inputState().setSegment(score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest));
    score->inputState().setDuration(DurationType::V_128TH);
    score->inputState().setNoteEntryMode(true);

    score->cmdEnterRest(DurationType::V_128TH);

    score->inputState().setDuration(DurationType::V_BREVE);
    score->cmdAddPitch(47, 0, 0);

    Segment* s = score->tick2segment(TDuration(DurationType::V_128TH).ticks());
    EXPECT_TRUE(s && s->segmentType() == SegmentType::ChordRest);
    EXPECT_TRUE(s->tick() == Fraction(1, 128));

    EngravingItem* e = s->firstElementForNavigation(0);
    EXPECT_TRUE(e && e->isNote());

    std::vector<Note*> nl = toNote(e)->tiedNotes();
    EXPECT_TRUE(nl.size() >= 3);   // the breve must be divided across at least 3 measures
    Fraction totalTicks = Fraction(0, 1);
    for (Note* n : nl) {
        totalTicks += n->chord()->durationTypeTicks();
    }
    Fraction breveTicks = TDuration(DurationType::V_BREVE).ticks();
    EXPECT_TRUE(totalTicks == breveTicks);   // total duration same as a breve
}
