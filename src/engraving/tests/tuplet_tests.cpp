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

#include <algorithm>
#include <set>
#include <vector>

#include "engraving/dom/chord.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/mcursor.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/rest.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/tie.h"
#include "engraving/dom/timesig.h"
#include "engraving/dom/tuplet.h"

#include "engraving/editing/undo.h"

#include "utils/scorerw.h"
#include "utils/scorecomp.h"

using namespace mu::engraving;

static const String TUPLET_DATA_DIR(u"tuplet_data/");

class Engraving_TupletTests : public ::testing::Test
{
public:
    bool createTuplet(int n, ChordRest* cr);
    void tuplet(const char16_t* p1, const char16_t* p2);
    void split(const char16_t* p1, const char16_t* p2);
};

bool Engraving_TupletTests::createTuplet(int n, ChordRest* cr)
{
    if (cr->durationType() < TDuration(DurationType::V_128TH)) {
        return false;
    }

    Fraction f(cr->ticks());
    Fraction tick = cr->tick();
    Tuplet* ot    = cr->tuplet();

    f.reduce();         //measure duration might not be reduced
    Fraction ratio(n, f.numerator());
    Fraction fr(1, f.denominator());
    while (ratio.numerator() >= ratio.denominator() * 2) {
        ratio *= Fraction(1, 2);
        fr    *= Fraction(1, 2);
    }

    Tuplet* tuplet = Factory::createTuplet(cr->score()->dummy()->measure());
    tuplet->setRatio(ratio);

    //
    // "fr" is the fraction value of one tuple element
    //
    // "tuplet time" is "normal time" / tuplet->ratio()
    //    Example: an 1/8 has 240 midi ticks, in an 1/8 triplet the note
    //             has a tick duration of 240 / (3/2) = 160 ticks
    //             (assume tpq = 480)
    //

    tuplet->setTicks(f);
    TDuration baseLen(fr);
    tuplet->setBaseLen(baseLen);

    tuplet->setTrack(cr->track());
    tuplet->setTick(tick);
    Measure* measure = cr->measure();
    tuplet->setParent(measure);

    if (ot) {
        tuplet->setTuplet(ot);
    }
    cr->score()->startCmd(TranslatableString::untranslatable("Engraving tuplet tests"));
    cr->score()->cmdCreateTuplet(cr, tuplet);
    cr->score()->endCmd();
    return true;
}

void Engraving_TupletTests::tuplet(const char16_t* p1, const char16_t* p2)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + p1);
    Measure* m1 = score->firstMeasure();
    Measure* m2 = m1->nextMeasure();

    EXPECT_TRUE(m1 != 0);
    EXPECT_TRUE(m2 != 0);
    EXPECT_TRUE(m1 != m2);

    Segment* s = m2->first(SegmentType::ChordRest);
    EXPECT_TRUE(s != 0);
    Chord* c = toChord(s->element(0));
    EXPECT_TRUE(c != 0);

    EXPECT_TRUE(createTuplet(3, c));

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, p1, TUPLET_DATA_DIR + p2));
    delete score;
}

TEST_F(Engraving_TupletTests, join1)
{
    tuplet(u"tuplet1.mscx", u"tuplet1-ref.mscx");
}

void Engraving_TupletTests::split(const char16_t* p1, const char16_t* p2)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + p1);
    Measure* m         = score->firstMeasure();
    TimeSig* ts        = Factory::createTimeSig(score->dummy()->segment());
    ts->setSig(Fraction(3, 4), TimeSigType::NORMAL);

    score->startCmd(TranslatableString::untranslatable("Engraving tuplet tests"));
    EditData dd(0);
    dd.dropElement = ts;
    dd.modifiers = {};
    dd.dragOffset = QPointF();
    dd.track = 0;
    m->drop(dd);
    score->endCmd();

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, p1, TUPLET_DATA_DIR + p2));
    delete score;
}

TEST_F(Engraving_TupletTests, split1)
{
    split(u"split1.mscx",   u"split1-ref.mscx");
}

TEST_F(Engraving_TupletTests, split2)
{
    split(u"split2.mscx",   u"split2-ref.mscx");
}

TEST_F(Engraving_TupletTests, split3)
{
    split(u"split3.mscx",   u"split3-ref.mscx");
}

TEST_F(Engraving_TupletTests, split4)
{
    split(u"split4.mscx",   u"split4-ref.mscx");
}

//---------------------------------------------------------
//   addStaff
//    Checks that after adding a staff the resulting
//    score is equal to the reference score
//---------------------------------------------------------

TEST_F(Engraving_TupletTests, addStaff)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "nestedTuplets_addStaff.mscx");
    EXPECT_TRUE(score);

    // add a staff to the existing staff
    // (copied and adapted from void MuseScore::editInstrList() in mscore/instrdialog.cpp)
    Staff* oldStaff   = score->staff(0);
    Staff* newStaff   = Factory::createStaff(oldStaff->part());
    newStaff->setPart(oldStaff->part());
    newStaff->initFromStaffType(oldStaff->staffType(Fraction(0, 1)));
    newStaff->setDefaultClefType(ClefTypeList(ClefType::F));
    KeySigEvent ke = oldStaff->keySigEvent(Fraction(0, 1));
    newStaff->setKey(Fraction(0, 1), ke);
    score->undoInsertStaff(newStaff, 0, true);

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, u"nestedTuplets_addStaff.mscx", TUPLET_DATA_DIR + u"nestedTuplets_addStaff-ref.mscx"));
    delete score;
}

//-----------------------------------------
//    saveLoad
//     checks that properties persist after loading and saving
//-----------------------------------------
TEST_F(Engraving_TupletTests, saveLoad)
{
    MasterScore* score = ScoreRW::readScore(TUPLET_DATA_DIR + "save-load.mscx");
    EXPECT_TRUE(score);
    //simply load and save
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, u"save-load.mscx", TUPLET_DATA_DIR + u"save-load.mscx"));
    delete score;
}

//---------------------------------------------------------
//   Helpers for the cross-barline tuplet command
//---------------------------------------------------------

static MasterScore* createQuarterScore(int quarters, int pitch = 60)
{
    MCursor c;
    c.setTimeSig(Fraction(4, 4));
    c.createScore(nullptr, u"test");
    c.addPart(u"flute");
    c.move(0, Fraction(0, 1));
    c.addTimeSig(Fraction(4, 4));
    for (int i = 0; i < quarters; ++i) {
        c.addChord(pitch, TDuration(DurationType::V_QUARTER));
    }
    MasterScore* score = c.score();
    score->doLayout();
    return score;
}

static std::vector<Tuplet*> scoreTuplets(Score* score)
{
    std::set<Tuplet*> unique;
    for (Measure* m = score->firstMeasure(); m; m = m->nextMeasure()) {
        for (Segment* seg = m->first(SegmentType::ChordRest); seg; seg = seg->next1(SegmentType::ChordRest)) {
            for (track_idx_t track = 0; track < score->nstaves() * VOICES; ++track) {
                EngravingItem* e = seg->element(track);
                if (e && e->isChordRest() && toChordRest(e)->tuplet()) {
                    Tuplet* t = toChordRest(e)->tuplet();
                    while (t->tuplet()) {
                        t = t->tuplet();
                    }
                    unique.insert(t);
                }
            }
        }
    }
    std::vector<Tuplet*> tuplets(unique.begin(), unique.end());
    std::sort(tuplets.begin(), tuplets.end(), [](const Tuplet* a, const Tuplet* b) {
        return a->tick() < b->tick();
    });
    return tuplets;
}

static int countChords(Score* score)
{
    int count = 0;
    for (Measure* m = score->firstMeasure(); m; m = m->nextMeasure()) {
        for (const Segment& seg : m->segments()) {
            if (seg.segmentType() != SegmentType::ChordRest) {
                continue;
            }
            for (track_idx_t track = 0; track < score->nstaves() * VOICES; ++track) {
                EngravingItem* e = seg.element(track);
                if (e && e->isChord()) {
                    ++count;
                }
            }
        }
    }
    return count;
}

static void selectWholeScore(Score* score, const Fraction& endTick)
{
    Segment* start = score->firstMeasure()->first(SegmentType::ChordRest);
    Segment* end = score->tick2segment(endTick, true, SegmentType::ChordRest);
    score->selection().setRange(start, end, 0, 1);
}

TEST_F(Engraving_TupletTests, acrossBarlineQuintuplet)
{
    MasterScore* score = createQuarterScore(8);
    ASSERT_TRUE(score);

    selectWholeScore(score, Fraction(2, 1));
    const MsError err = score->cmdTupletAcrossBarline(Fraction(5, 4));
    EXPECT_EQ(err, MsError::MS_NO_ERROR);

    std::vector<Tuplet*> tuplets = scoreTuplets(score);
    ASSERT_EQ(tuplets.size(), 2u);
    EXPECT_EQ(tuplets[0]->ratio(), Fraction(5, 4));
    EXPECT_EQ(tuplets[1]->ratio(), Fraction(5, 4));
    EXPECT_EQ(tuplets[0]->ticks(), Fraction(1, 1));
    EXPECT_EQ(tuplets[1]->ticks(), Fraction(1, 1));

    EXPECT_EQ(tuplets[0]->numberType(), TupletNumberType::SHOW_NUMBER);
    EXPECT_EQ(tuplets[1]->numberType(), TupletNumberType::NO_TEXT);
    EXPECT_EQ(tuplets[0]->bracketType(), TupletBracketType::SHOW_NO_BRACKET);
    EXPECT_EQ(tuplets[1]->bracketType(), TupletBracketType::SHOW_NO_BRACKET);

    ASSERT_EQ(tuplets[0]->elements().size(), 5u);
    ASSERT_EQ(tuplets[1]->elements().size(), 5u);

    ASSERT_TRUE(tuplets[0]->elements().back()->isChord());
    const Chord* last = toChord(tuplets[0]->elements().back());
    ASSERT_FALSE(last->notes().empty());
    EXPECT_TRUE(last->notes().front()->tieFor() != nullptr);

    delete score;
}

TEST_F(Engraving_TupletTests, acrossBarlineSeptupletThreeFragments)
{
    MasterScore* score = createQuarterScore(12);
    ASSERT_TRUE(score);

    selectWholeScore(score, Fraction(3, 1));
    const MsError err = score->cmdTupletAcrossBarline(Fraction(7, 4));
    EXPECT_EQ(err, MsError::MS_NO_ERROR);

    std::vector<Tuplet*> tuplets = scoreTuplets(score);
    ASSERT_EQ(tuplets.size(), 3u);
    for (size_t i = 0; i < tuplets.size(); ++i) {
        EXPECT_EQ(tuplets[i]->ratio(), Fraction(7, 4));
        EXPECT_EQ(tuplets[i]->ticks(), Fraction(1, 1));
        EXPECT_EQ(tuplets[i]->elements().size(), 7u);
        EXPECT_EQ(tuplets[i]->numberType(), i == 0 ? TupletNumberType::SHOW_NUMBER : TupletNumberType::NO_TEXT);
        EXPECT_EQ(tuplets[i]->bracketType(), TupletBracketType::SHOW_NO_BRACKET);
    }

    delete score;
}

TEST_F(Engraving_TupletTests, acrossBarlineRestsOnly)
{
    MasterScore* score = ScoreRW::readScore(u"note_data/empty.mscx");
    ASSERT_TRUE(score);

    selectWholeScore(score, Fraction(2, 1));
    const MsError err = score->cmdTupletAcrossBarline(Fraction(3, 2));
    EXPECT_EQ(err, MsError::MS_NO_ERROR);

    std::vector<Tuplet*> tuplets = scoreTuplets(score);
    ASSERT_EQ(tuplets.size(), 2u);
    EXPECT_EQ(countChords(score), 0);

    for (Tuplet* t : tuplets) {
        for (DurationElement* de : t->elements()) {
            EXPECT_TRUE(de->isRest());
        }
        EXPECT_EQ(t->elements().size(), 3u);
    }

    delete score;
}

TEST_F(Engraving_TupletTests, acrossBarlineInsideOneBarRejected)
{
    MasterScore* score = createQuarterScore(8);
    ASSERT_TRUE(score);

    Segment* s1 = score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest);
    Segment* s2 = score->tick2segment(Fraction(1, 4), false, SegmentType::ChordRest);
    ASSERT_TRUE(s1 && s2);
    score->select(s1->element(0), SelectType::SINGLE, 0);
    score->select(s2->element(0), SelectType::ADD, 0);

    const MsError err = score->cmdTupletAcrossBarline(Fraction(5, 4));
    EXPECT_EQ(err, MsError::NO_BARLINES_CROSSED);
    EXPECT_TRUE(scoreTuplets(score).empty());
    EXPECT_EQ(countChords(score), 8);

    delete score;
}

TEST_F(Engraving_TupletTests, acrossBarlineUndoIsOneStep)
{
    MasterScore* score = createQuarterScore(8);
    ASSERT_TRUE(score);

    selectWholeScore(score, Fraction(2, 1));
    ASSERT_EQ(score->cmdTupletAcrossBarline(Fraction(5, 4)), MsError::MS_NO_ERROR);
    ASSERT_EQ(scoreTuplets(score).size(), 2u);
    ASSERT_EQ(countChords(score), 8);

    score->undoStack()->undo(nullptr);

    EXPECT_TRUE(scoreTuplets(score).empty());
    EXPECT_EQ(countChords(score), 8);

    delete score;
}

TEST_F(Engraving_TupletTests, acrossBarlineDurationTicksMatchOriginalSpan)
{
    MasterScore* score = createQuarterScore(8);
    ASSERT_TRUE(score);

    const Fraction span(2, 1);     // eight quarters = two whole notes
    selectWholeScore(score, span);
    ASSERT_EQ(score->cmdTupletAcrossBarline(Fraction(5, 4)), MsError::MS_NO_ERROR);

    Fraction tupletSpan;
    Fraction durationTicks;
    for (Tuplet* t : scoreTuplets(score)) {
        tupletSpan += t->ticks();
        for (DurationElement* de : t->elements()) {
            durationTicks += toChordRest(de)->actualTicks();
        }
    }
    // The written tuplets occupy exactly the original timeline span, so
    // tick-based playback/export sees the same duration as before.
    EXPECT_EQ(tupletSpan, span);
    EXPECT_EQ(durationTicks, span);

    delete score;
}
