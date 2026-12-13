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

#include "engraving/dom/chord.h"
#include "engraving/dom/excerpt.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/glissando.h"
#include "engraving/dom/layoutbreak.h"
#include "engraving/dom/line.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/mcursor.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/part.h"
#include "engraving/dom/pedal.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/system.h"
#include "engraving/editing/editexcerpt.h"

#include "engraving/compat/scoreaccess.h"

#include "engraving/api/v1/score.h"
#include "engraving/api/v1/elements.h"

#include "utils/scorerw.h"
#include "utils/scorecomp.h"

using namespace mu::engraving;

static const String SPANNERS_DATA_DIR("spanners_data/");

class Engraving_SpannersTests : public ::testing::Test
{
};

//---------------------------------------------------------
//   Adds glissandi in several contexts.
//---------------------------------------------------------

TEST_F(Engraving_SpannersTests, spanners01)
{
    EditData dropData(0);
    Glissando* gliss;

    MasterScore* score = ScoreRW::readScore(SPANNERS_DATA_DIR + "glissando01.mscx");
    EXPECT_TRUE(score);

    // SIMPLE CASE: GLISSANDO FROM A NOTE TO THE FOLLOWING
    // go to top note of first chord
    Measure* msr   = score->firstMeasure();
    EXPECT_TRUE(msr);
    Segment* seg   = msr->findSegment(SegmentType::ChordRest, Fraction(0, 1));
    EXPECT_TRUE(seg);
    Chord* chord = toChord(seg->element(0));
    EXPECT_TRUE(chord);
    EXPECT_EQ(chord->type(), ElementType::CHORD);
    Note* note  = chord->upNote();
    EXPECT_TRUE(note);
    // drop a glissando on note
    gliss             = new Glissando(score->dummy());   // create a new element each time, as drop() will eventually delete it
    dropData.pos      = note->pagePos();
    dropData.dropElement  = gliss;
    note->drop(dropData);

    // GLISSANDO FROM TOP STAFF TO BOTTOM STAFF
    // go to top note of first chord of next measure
    msr   = msr->nextMeasure();
    EXPECT_TRUE(msr);
    seg   = msr->first();
    EXPECT_TRUE(seg);
    chord = toChord(seg->element(0));     // voice 0 of staff 0
    EXPECT_TRUE(chord);
    EXPECT_EQ(chord->type(), ElementType::CHORD);
    note  = chord->upNote();
    EXPECT_TRUE(note);
    // drop a glissando on note
    gliss             = new Glissando(score->dummy());
    dropData.pos      = note->pagePos();
    dropData.dropElement  = gliss;
    note->drop(dropData);

    // GLISSANDO FROM BOTTOM STAFF TO TOP STAFF
    // go to bottom note of first chord of next measure
    msr   = msr->nextMeasure();
    EXPECT_TRUE(msr);
    seg   = msr->first();
    EXPECT_TRUE(seg);
    chord = toChord(seg->element(4));     // voice 0 of staff 1
    EXPECT_TRUE(chord);
    EXPECT_EQ(chord->type(), ElementType::CHORD);
    note  = chord->upNote();
    EXPECT_TRUE(note);
    // drop a glissando on note
    gliss             = new Glissando(score->dummy());
    dropData.pos      = note->pagePos();
    dropData.dropElement  = gliss;
    note->drop(dropData);

    // GLISSANDO OVER INTERVENING NOTES IN ANOTHER VOICE
    // go to top note of first chord of next measure
    msr   = msr->nextMeasure();
    EXPECT_TRUE(msr);
    seg   = msr->first();
    EXPECT_TRUE(seg);
    chord = toChord(seg->element(0));     // voice 0 of staff 0
    EXPECT_TRUE(chord);
    EXPECT_EQ(chord->type(), ElementType::CHORD);
    note  = chord->upNote();
    EXPECT_TRUE(note);
    // drop a glissando on note
    gliss             = new Glissando(score->dummy());
    dropData.pos      = note->pagePos();
    dropData.dropElement  = gliss;
    note->drop(dropData);

    // GLISSANDO OVER INTERVENING NOTES IN ANOTHER STAFF
    // go to top note of first chord of next measure
    msr   = msr->nextMeasure()->nextMeasure();
    EXPECT_TRUE(msr);
    seg   = msr->first();
    EXPECT_TRUE(seg);
    chord = toChord(seg->element(0));     // voice 0 of staff 0
    EXPECT_TRUE(chord);
    EXPECT_EQ(chord->type(), ElementType::CHORD);
    note  = chord->upNote();
    EXPECT_TRUE(note);
    // drop a glissando on note
    gliss             = new Glissando(score->dummy());
    dropData.pos      = note->pagePos();
    dropData.dropElement  = gliss;
    note->drop(dropData);

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, u"glissando01.mscx", SPANNERS_DATA_DIR + u"glissando01-ref.mscx"));
    delete score;
}

//---------------------------------------------------------
//   Check loading of score with a glissando from a lower to a higher staff:
//    A score with:
//          grand staff,
//          glissando from a bass staff note to a treble staff note
//    is loaded and laid out and saved: should be round-trip safe.
//---------------------------------------------------------
TEST_F(Engraving_SpannersTests, spanners02)
{
    MasterScore* score = ScoreRW::readScore(SPANNERS_DATA_DIR + u"glissando-crossstaff01.mscx");
    EXPECT_TRUE(score);

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, u"glissando-crossstaff01.mscx", SPANNERS_DATA_DIR + u"glissando-crossstaff01-ref.mscx"));
    delete score;
}

//---------------------------------------------------------
//   Loads a score with before- and after-grace notes and adds several glissandi from/to them.
//---------------------------------------------------------
TEST_F(Engraving_SpannersTests, spanners03)
{
    EditData dropData(0);
    Glissando* gliss;

    MasterScore* score = ScoreRW::readScore(SPANNERS_DATA_DIR + u"glissando-graces01.mscx");
    EXPECT_TRUE(score);

    // GLISSANDO FROM MAIN NOTE TO AFTER-GRACE
    // go to top note of first chord
    Measure* msr   = score->firstMeasure();
    EXPECT_TRUE(msr);
    Segment* seg   = msr->findSegment(SegmentType::ChordRest, Fraction(0, 1));
    EXPECT_TRUE(seg);
    Chord* chord = toChord(seg->element(0));
    EXPECT_TRUE(chord);
    EXPECT_EQ(chord->type(), ElementType::CHORD);
    Note* note  = chord->upNote();
    EXPECT_TRUE(note);
    // drop a glissando on note
    gliss             = new Glissando(score->dummy());   // create a new element each time, as drop() will eventually delete it
    dropData.pos      = note->pagePos();
    dropData.dropElement  = gliss;
    note->drop(dropData);

    // GLISSANDO FROM AFTER-GRACE TO BEFORE-GRACE OF NEXT CHORD
    // go to last after-grace of chord and drop a glissando on it
    Chord* grace = chord->graceNotesAfter().back();
    EXPECT_TRUE(grace);
    EXPECT_EQ(grace->type(), ElementType::CHORD);
    note              = grace->upNote();
    EXPECT_TRUE(note);
    gliss             = new Glissando(score->dummy());
    dropData.pos      = note->pagePos();
    dropData.dropElement  = gliss;
    note->drop(dropData);

    // GLISSANDO FROM MAIN NOTE TO BEFORE-GRACE OF NEXT CHORD
    // go to next chord
    seg               = seg->nextCR(0);
    EXPECT_TRUE(seg);
    chord             = toChord(seg->element(0));
    EXPECT_TRUE(chord);
    EXPECT_EQ(chord->type(), ElementType::CHORD);
    note              = chord->upNote();
    EXPECT_TRUE(note);
    gliss             = new Glissando(score->dummy());
    dropData.pos      = note->pagePos();
    dropData.dropElement  = gliss;
    note->drop(dropData);

    // GLISSANDO FROM BEFORE-GRACE TO MAIN NOTE
    // go to next chord
    seg               = seg->nextCR(0);
    EXPECT_TRUE(seg);
    chord             = toChord(seg->element(0));
    EXPECT_TRUE(chord && chord->isChord());
    // go to its last before-grace note
    grace             = chord->graceNotesBefore().back();
    EXPECT_TRUE(grace && grace->isChord());
    note              = grace->upNote();
    EXPECT_TRUE(note);
    gliss             = new Glissando(score->dummy());
    dropData.pos      = note->pagePos();
    dropData.dropElement  = gliss;
    note->drop(dropData);

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, u"glissando-graces01.mscx", SPANNERS_DATA_DIR + u"glissando-graces01-ref.mscx"));
    delete score;
}

//---------------------------------------------------------
//   Linking a staff to an existing staff containing a glissando
//---------------------------------------------------------

TEST_F(Engraving_SpannersTests, spanners04)
{
    MasterScore* score = ScoreRW::readScore(SPANNERS_DATA_DIR + u"glissando-cloning01.mscx");
    EXPECT_TRUE(score);

    // add a linked staff to the existing staff
    // (copied and adapted from void MuseScore::editInstrList() in mscore/instrdialog.cpp)
    Staff* oldStaff   = score->staff(0);
    Staff* newStaff   = Factory::createStaff(oldStaff->part());
    newStaff->setPart(oldStaff->part());
    newStaff->initFromStaffType(oldStaff->staffType(Fraction(0, 1)));
    newStaff->setDefaultClefType(ClefTypeList(ClefType::G));

    KeySigEvent ke;
    ke.setConcertKey(Key::C);
    newStaff->setKey(Fraction(0, 1), ke);

    score->undoInsertStaff(newStaff, 1, false);
    Excerpt::cloneStaff(oldStaff, newStaff);

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, u"glissando-cloning01.mscx", SPANNERS_DATA_DIR + u"glissando-cloning01-ref.mscx"));
    delete score;
}

//---------------------------------------------------------
///  spanners05
///   Creating part from an existing staff containing a glissando
//---------------------------------------------------------

TEST_F(Engraving_SpannersTests, DISABLED_spanners05)
{
    MasterScore* score = ScoreRW::readScore(SPANNERS_DATA_DIR + u"glissando-cloning02.mscx");
    EXPECT_TRUE(score);

    // create parts
    // (copied and adapted from void TestParts::createParts() in mtest/libmscore/parts/tst_parts.cpp)
    std::vector<Part*> parts;
    parts.push_back(score->parts().at(0));

    Excerpt* ex = new Excerpt(score);
    score->initAndAddExcerpt(ex, false);
    ex->setName(parts.front()->longName());
    ex->setParts(parts);

//      nscore->setName(parts.front()->partName());

    score->Score::undo(new AddExcerpt(ex));

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, u"glissando-cloning02.mscx", SPANNERS_DATA_DIR + u"glissando-cloning02-ref.mscx"));
    delete score;
}

//---------------------------------------------------------
///  spanners06
///   Drop a glissando on a staff with a linked staff
//---------------------------------------------------------

TEST_F(Engraving_SpannersTests, spanners06)
{
    EditData dropData(0);
    Glissando* gliss;

    MasterScore* score = ScoreRW::readScore(SPANNERS_DATA_DIR + "glissando-cloning03.mscx");
    EXPECT_TRUE(score);

    // DROP A GLISSANDO ON FIRST NOTE
    Measure* msr   = score->firstMeasure();
    EXPECT_TRUE(msr);
    Segment* seg   = msr->findSegment(SegmentType::ChordRest, Fraction(0, 1));
    EXPECT_TRUE(seg);
    Chord* chord = toChord(seg->element(0));
    EXPECT_TRUE(chord && chord->isChord());
    Note* note  = chord->upNote();
    EXPECT_TRUE(note);
    // drop a glissando on note
    gliss             = new Glissando(score->dummy());
    dropData.pos      = note->pagePos();
    dropData.dropElement  = gliss;
    note->drop(dropData);

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, u"glissando-cloning03.mscx", SPANNERS_DATA_DIR + u"glissando-cloning03-ref.mscx"));
    delete score;
}

//---------------------------------------------------------
///  spanners07
///   Drop a glissando on a staff with an excerpt
//---------------------------------------------------------

TEST_F(Engraving_SpannersTests, spanners07)
{
    EditData dropData(0);
    Glissando* gliss;

    MasterScore* score = ScoreRW::readScore(SPANNERS_DATA_DIR + u"glissando-cloning04.mscx");
    EXPECT_TRUE(score);

    // DROP A GLISSANDO ON FIRST NOTE
    Measure* msr   = score->firstMeasure();
    EXPECT_TRUE(msr);
    Segment* seg   = msr->findSegment(SegmentType::ChordRest, Fraction(0, 1));
    EXPECT_TRUE(seg);
    Chord* chord = toChord(seg->element(0));
    EXPECT_TRUE(chord && chord->isChord());
    Note* note  = chord->upNote();
    EXPECT_TRUE(note);
    // drop a glissando on note
    gliss             = new Glissando(score->dummy());
    dropData.pos      = note->pagePos();
    dropData.dropElement  = gliss;
    note->drop(dropData);

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, u"glissando-cloning04.mscx", SPANNERS_DATA_DIR + u"glissando-cloning04-ref.mscx"));
    delete score;
}

//---------------------------------------------------------
///  spanners09
///   Remove a measure containing the end point of a LyricsLine and undo
//
//  +---spanner---+
//         +---remove----+
//
//---------------------------------------------------------

TEST_F(Engraving_SpannersTests, spanners09)
{
    MasterScore* score = ScoreRW::readScore(SPANNERS_DATA_DIR + u"lyricsline02.mscx");
    EXPECT_TRUE(score);

    // DELETE SECOND MEASURE AND VERIFY
    Measure* msr   = score->firstMeasure();
    EXPECT_TRUE(msr);
    msr = msr->nextMeasure();
    EXPECT_TRUE(msr);
    score->startCmd(TranslatableString::untranslatable("Engraving spanners tests"));
    score->select(msr);
    score->cmdTimeDelete();
    score->endCmd();
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, u"lyricsline02.mscx", SPANNERS_DATA_DIR + u"lyricsline02-ref.mscx"));

    // UNDO AND VERIFY
    EditData ed;
    score->undoStack()->undo(&ed);
    score->doLayout();   // measure needs to be renumbered
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, u"lyricsline02.mscx", SPANNERS_DATA_DIR + u"lyricsline02.mscx"));
    delete score;
}

//---------------------------------------------------------
///  spanners10
///   Remove a measure containing the start point of a LyricsLine and undo
//
//         +---spanner---+
//  +---remove----+
//
//---------------------------------------------------------

TEST_F(Engraving_SpannersTests, spanners10)
{
    MasterScore* score = ScoreRW::readScore(SPANNERS_DATA_DIR + u"lyricsline03.mscx");
    EXPECT_TRUE(score);

    // DELETE SECOND MEASURE AND VERIFY
    Measure* msr   = score->firstMeasure();
    EXPECT_TRUE(msr);
    msr = msr->nextMeasure();
    EXPECT_TRUE(msr);
    score->startCmd(TranslatableString::untranslatable("Engraving spanners tests"));
    score->select(msr);
    score->cmdTimeDelete();
    score->endCmd();
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, u"lyricsline03.mscx", SPANNERS_DATA_DIR + u"lyricsline03-ref.mscx"));

    // UNDO AND VERIFY
    EditData ed;
    score->undoStack()->undo(&ed);
    score->doLayout();   // measure needs to be renumbered
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, u"lyricsline03.mscx", SPANNERS_DATA_DIR + u"lyricsline03.mscx"));
    delete score;
}

//---------------------------------------------------------
///  spanners11
///   Remove a measure entirely containing a LyricsLine and undo
//
//         +---spanner---+
//  +-----------remove------------+
//
//---------------------------------------------------------

TEST_F(Engraving_SpannersTests, spanners11)
{
    MasterScore* score = ScoreRW::readScore(SPANNERS_DATA_DIR + u"lyricsline04.mscx");
    EXPECT_TRUE(score);

    // DELETE SECOND MEASURE AND VERIFY
    Measure* msr   = score->firstMeasure();
    EXPECT_TRUE(msr);
    msr = msr->nextMeasure();
    EXPECT_TRUE(msr);
    score->startCmd(TranslatableString::untranslatable("Engraving spanners tests"));
    score->select(msr);
    score->cmdTimeDelete();
    score->endCmd();
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, u"lyricsline04.mscx", SPANNERS_DATA_DIR + u"lyricsline04-ref.mscx"));

    // UNDO AND VERIFY
    EditData ed;
    score->undoStack()->undo(&ed);
    score->doLayout();   // measure needs to be renumbered
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, u"lyricsline04.mscx", SPANNERS_DATA_DIR + u"lyricsline04.mscx"));
    delete score;
}

//---------------------------------------------------------
///  spanners12
///   Remove a measure containing the middle portion of a LyricsLine and undo
//
//  +-----------spanner-----------+
//          +---remove----+
//
//---------------------------------------------------------

TEST_F(Engraving_SpannersTests, spanners12)
{
    MasterScore* score = ScoreRW::readScore(SPANNERS_DATA_DIR + u"lyricsline05.mscx");
    EXPECT_TRUE(score);

    // DELETE SECOND MEASURE AND VERIFY
    Measure* msr   = score->firstMeasure();
    EXPECT_TRUE(msr);
    msr = msr->nextMeasure();
    EXPECT_TRUE(msr);
    score->startCmd(TranslatableString::untranslatable("Engraving spanners tests"));
    score->select(msr);
    score->cmdTimeDelete();
    score->endCmd();
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, u"lyricsline05.mscx", SPANNERS_DATA_DIR + u"lyricsline05-ref.mscx"));

    // UNDO AND VERIFY
    EditData ed;
    score->undoStack()->undo(&ed);
    score->doLayout();   // measure needs to be renumbered
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, u"lyricsline05.mscx", SPANNERS_DATA_DIR + u"lyricsline05.mscx"));
    delete score;
}

//---------------------------------------------------------
///  spanners13
///   Drop a line break at a bar line in the middle of a LyricsLine and check LyricsLineSegments are correct
//
//---------------------------------------------------------

TEST_F(Engraving_SpannersTests, DISABLED_spanners13)
{
    EditData dropData(0);
    LayoutBreak* brk;

    MasterScore* score = ScoreRW::readScore(SPANNERS_DATA_DIR + u"lyricsline06.mscx");
    EXPECT_TRUE(score);

    // DROP A BREAK AT FIRST MEASURE AND VERIFY
    Measure* msr   = score->firstMeasure();
    EXPECT_TRUE(msr);
    brk = Factory::createLayoutBreak(score->dummy()->measure());
    brk->setLayoutBreakType(LayoutBreakType::LINE);
    dropData.pos      = msr->pagePos();
    dropData.dropElement  = brk;
    score->startCmd(TranslatableString::untranslatable("Engraving spanners tests"));
    msr->drop(dropData);
    score->endCmd();
    // VERIFY SEGMENTS IN SYSTEMS AND THEN SCORE
    for (System* sys : score->systems()) {
        EXPECT_TRUE(sys->spannerSegments().size() == 1);
    }
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, u"lyricsline06.mscx", SPANNERS_DATA_DIR + u"lyricsline06-ref.mscx"));

    // UNDO AND VERIFY
    EditData ed;
    score->undoStack()->undo(&ed);
    score->doLayout();        // systems need to be re-computed
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, u"lyricsline06.mscx", SPANNERS_DATA_DIR + u"lyricsline06.mscx"));
    delete score;
}

//---------------------------------------------------------
///  spanners14
///   creating part from an existing grand staff containing a cross staff glissando
//---------------------------------------------------------

TEST_F(Engraving_SpannersTests, DISABLED_spanners14)
{
    MasterScore* score = ScoreRW::readScore(SPANNERS_DATA_DIR + u"glissando-cloning05.mscx");
    EXPECT_TRUE(score);

    // create parts
    // (copied and adapted from void TestParts::createParts() in mtest/libmscore/parts/tst_parts.cpp)
    std::vector<Part*> parts;
    parts.push_back(score->parts().at(0));

    Excerpt* ex = new Excerpt(score);
    score->initAndAddExcerpt(ex, false);

    ex->setName(parts.front()->longName());
    ex->setParts(parts);

//      nscore->setName(parts.front()->partName());

    score->Score::undo(new AddExcerpt(ex));
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, u"glissando-cloning05.mscx", SPANNERS_DATA_DIR + u"glissando-cloning05-ref.mscx"));
    delete score;
}

//---------------------------------------------------------
///  spanners15
///   set the color of a spanner and save
//---------------------------------------------------------

TEST_F(Engraving_SpannersTests, spanners15)
{
    MasterScore* score = ScoreRW::readScore(SPANNERS_DATA_DIR + u"linecolor01.mscx");
    EXPECT_TRUE(score);

    for (auto it = score->spanner().cbegin(); it != score->spanner().cend(); ++it) {
        Spanner* spanner = (*it).second;
        SLine* sl = static_cast<SLine*>(spanner);
        sl->setProperty(Pid::COLOR, Color(255, 0, 0, 255));
        for (auto ss : sl->spannerSegments()) {
            ss->setProperty(Pid::MIN_DISTANCE, 0.0_sp);
            ss->setPropertyFlags(Pid::MIN_DISTANCE, PropertyFlags::UNSTYLED);
        }
    }

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, u"linecolor01.mscx", SPANNERS_DATA_DIR + u"linecolor01-ref.mscx"));
    delete score;
}

//---------------------------------------------------------
///  spanners16
///   read manually adjusted lines on a small staff and save
//---------------------------------------------------------

TEST_F(Engraving_SpannersTests, spanners16)
{
    MasterScore* score = ScoreRW::readScore(SPANNERS_DATA_DIR + u"smallstaff01.mscx");
    EXPECT_TRUE(score);

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, u"smallstaff01.mscx", SPANNERS_DATA_DIR + u"smallstaff01-ref.mscx"));
    delete score;
}

//---------------------------------------------------------
///  spanners17
///   Test Plugin API score.spanners property
///   Verify that score.spanners exposes all spanners in the score
//---------------------------------------------------------

TEST_F(Engraving_SpannersTests, spanners17_pluginAPI_scoreSpanners)
{
    // Load a score file
    MasterScore* score = ScoreRW::readScore(SPANNERS_DATA_DIR + u"glissando01.mscx");
    EXPECT_TRUE(score);

    // Create Plugin API wrapper for the score
    apiv1::Score apiScore(score);

    // Get spanners using Plugin API
    QQmlListProperty<apiv1::Spanner> scoreSpanners = apiScore.spanners();

    // Basic sanity checks: the property should return a valid list
    EXPECT_NE(scoreSpanners.count, nullptr);
    EXPECT_NE(scoreSpanners.at, nullptr);

    int spannerCount = scoreSpanners.count(&scoreSpanners);
    EXPECT_GE(spannerCount, 0) << "Count should be non-negative";

    // Get spanners directly from the score for comparison
    auto domSpanners = score->spannerList();

    // The Plugin API should expose the same number of spanners
    EXPECT_EQ(spannerCount, (int)domSpanners.size())
        << "Plugin API should expose all spanners from the score";

    // Verify each spanner can be accessed and has valid properties
    for (int i = 0; i < spannerCount; i++) {
        auto* item = scoreSpanners.at(&scoreSpanners, i);
        apiv1::Spanner* apiItem = qobject_cast<apiv1::Spanner*>(item);
        EXPECT_TRUE(apiItem != nullptr) << "Spanner " << i << " should be a valid Spanner";

        if (apiItem && apiItem->spanner()) {
            // Verify we can access the track property (spanners have tracks)
            track_idx_t track = apiItem->spanner()->track();
            EXPECT_GE(track, 0) << "Spanner " << i << " should have a valid track";
        }
    }

    delete score;
}

//---------------------------------------------------------
// A styled property the user has overriden must survive a write/read
// round trip. See PR #34917
//---------------------------------------------------------

TEST_F(Engraving_SpannersTests, spanners18_pedalOverriddenStyledProperties)
{
    MasterScore* score = compat::ScoreAccess::createMasterScore(nullptr);
    Pedal* pedal = Factory::createPedal(score->dummy());

    // a new pedal follows the style
    for (Pid pid : { Pid::PLACEMENT, Pid::OFFSET, Pid::TEXT_SIZE_SPATIUM_DEPENDENT }) {
        EXPECT_EQ(pedal->propertyFlags(pid), PropertyFlags::STYLED);
        EXPECT_EQ(pedal->getProperty(pid), pedal->propertyDefault(pid));
    }
    EXPECT_EQ(pedal->placement(), PlacementV::BELOW);

    // overriding a styled property (e.g. Score::cmdFlip) makes it UNSTYLED; STYLED
    // values are regenerated from the style on load and so are not written
    const PointF offset(1.5, -2.5);
    pedal->setProperty(Pid::PLACEMENT, PlacementV::ABOVE);
    pedal->setPropertyFlags(Pid::PLACEMENT, PropertyFlags::UNSTYLED);
    pedal->setProperty(Pid::OFFSET, offset);
    pedal->setPropertyFlags(Pid::OFFSET, PropertyFlags::UNSTYLED);
    pedal->setProperty(Pid::TEXT_SIZE_SPATIUM_DEPENDENT, false);
    pedal->setPropertyFlags(Pid::TEXT_SIZE_SPATIUM_DEPENDENT, PropertyFlags::UNSTYLED);

    Pedal* readPedal = toPedal(ScoreRW::writeReadElement(pedal));

    // the read pedal must itself still be UNSTYLED too, otherwise
    // saving it a second time would forget the override again
    for (Pid pid : { Pid::PLACEMENT, Pid::OFFSET, Pid::TEXT_SIZE_SPATIUM_DEPENDENT }) {
        EXPECT_EQ(readPedal->propertyFlags(pid), PropertyFlags::UNSTYLED);
    }

    EXPECT_EQ(readPedal->placement(), PlacementV::ABOVE);
    EXPECT_NEAR(readPedal->offset().x(), offset.x(), 0.0001);
    EXPECT_NEAR(readPedal->offset().y(), offset.y(), 0.0001);
    EXPECT_FALSE(readPedal->getProperty(Pid::TEXT_SIZE_SPATIUM_DEPENDENT).toBool());

    delete readPedal;
    delete pedal;
    delete score;
}

namespace {
static Measure* appendMeasure(MasterScore* score, const Fraction& timeSig)
{
    Measure* prev = score->lastMeasure();
    const Fraction tick = prev ? prev->endTick() : Fraction(0, 1);
    Measure* measure = Factory::createMeasure(score->dummy()->system());
    measure->setTick(tick);
    measure->setTimesig(timeSig);
    measure->setTicks(timeSig);
    score->measures()->append(measure);
    return measure;
}

static Rest* addRestAt(Score* score, const Fraction& tick, track_idx_t track, DurationType durType, const Fraction& ticks)
{
    Measure* measure = score->tick2measure(tick);
    Segment* seg = measure->getSegment(SegmentType::ChordRest, tick);
    Rest* rest = Factory::createRest(seg, TDuration(durType));
    rest->setTrack(track);
    rest->setTicks(ticks);
    seg->add(rest);
    return rest;
}

static Pedal* createRosettePedal(Score* score, const Fraction& tick, const Fraction& tick2, track_idx_t track = 0,
                                 bool lineVisible = false, HookType endHookType = HookType::ROSETTE)
{
    Pedal* pedal = Factory::createPedal(score->dummy());
    pedal->setLineVisible(lineVisible);
    pedal->setEndHookType(endHookType);
    pedal->setBeginText(Pedal::PEDAL_SYMBOL);
    pedal->setContinueText(pedal->propertyDefault(Pid::CONTINUE_TEXT).value<String>());
    pedal->setEndText(Pedal::STAR_SYMBOL);
    pedal->setTick(tick);
    pedal->setTicks(tick2 - tick);
    pedal->setTrack(track);
    pedal->setTrack2(track);
    return pedal;
}

static void addLineBreak(Measure* measure)
{
    LayoutBreak* lb = Factory::createLayoutBreak(measure);
    lb->setLayoutBreakType(LayoutBreakType::LINE);
    lb->setTrack(0);
    measure->add(lb);
}

static double chordCenterXInSystem(const Chord* chord)
{
    const Note* note = chord->up() ? chord->downNote() : chord->upNote();
    const Segment* seg = chord->segment();
    return seg->measure()->x() + seg->x() + chord->x() + note->x() + note->noteheadCenterX();
}

static double restCenterXInSystem(const Rest* rest)
{
    const Segment* seg = rest->segment();
    return seg->measure()->x() + seg->x() + rest->x() + rest->centerX();
}

static double endTextCenterXInSystem(const PedalSegment* seg)
{
    return seg->x() + seg->endText()->x() + seg->endText()->ldata()->bbox().center().x();
}

static double endTextLeftXInSystem(const PedalSegment* seg)
{
    return seg->x() + seg->endText()->x() + seg->endText()->ldata()->bbox().left();
}

static double endTextRightXInSystem(const PedalSegment* seg)
{
    return seg->x() + seg->endText()->x() + seg->endText()->ldata()->bbox().right();
}
} // namespace

TEST_F(Engraving_SpannersTests, spanners19_pedalEndTextWithHooksAndPrinting)
{
    MCursor c;
    c.setTimeSig(Fraction(4, 4));
    c.createScore(nullptr, u"test");
    c.addPart(u"piano");
    c.move(0, Fraction(0, 1));
    c.addTimeSig(Fraction(4, 4));
    for (int i = 0; i < 4; ++i) {
        c.addChord(60 + i * 2, TDuration(DurationType::V_QUARTER));
    }

    MasterScore* score = c.score();

    // End hooks with endText must not bend backwards and must stop GAP_BETWEEN_TEXT_AND_LINE before endText
    for (HookType endHook : { HookType::HOOK_90, HookType::HOOK_45 }) {
        Pedal* pedal = Factory::createPedal(score->dummy());
        pedal->setLineVisible(true);
        pedal->setEndHookType(endHook);
        pedal->setBeginText(Pedal::PEDAL_SYMBOL);
        pedal->setEndText(u"end");
        pedal->setTick(Fraction(0, 4));
        pedal->setTicks(Fraction(3, 4));
        pedal->setTrack(0);
        pedal->setTrack2(0);
        score->addSpanner(pedal);
        score->doLayout();

        const PedalSegment* seg = toPedalSegment(pedal->frontSegment());
        ASSERT_TRUE(seg);
        EXPECT_NEAR(endTextRightXInSystem(seg), seg->x() + seg->pos2().x(), 0.01);
        ASSERT_EQ(seg->ldata()->npoints, 3);

        const double lineTextGap = pedal->gapBetweenTextAndLine().toMM(pedal->spatium());
        const double expectedTipX = endTextLeftXInSystem(seg) - seg->x() - lineTextGap;
        const PointF& hookTip = seg->ldata()->points.at(2);
        const PointF& hookCorner = seg->ldata()->points.at(1);
        EXPECT_NEAR(hookTip.x(), expectedTipX, 0.01);
        if (endHook == HookType::HOOK_90) {
            EXPECT_NEAR(hookCorner.x(), expectedTipX, 0.01);
        } else {
            EXPECT_GT(hookTip.x() - hookCorner.x(), 0.0);
        }

        score->removeSpanner(pedal);
        delete pedal;
    }

    // Filled arrow with endText stops GAP_BETWEEN_TEXT_AND_LINE before endText without overlapping it
    {
        Pedal* pedal = Factory::createPedal(score->dummy());
        pedal->setLineVisible(true);
        pedal->setEndHookType(HookType::ARROW_FILLED);
        pedal->setBeginText(Pedal::PEDAL_SYMBOL);
        pedal->setEndText(u"end");
        pedal->setTick(Fraction(0, 4));
        pedal->setTicks(Fraction(3, 4));
        pedal->setTrack(0);
        pedal->setTrack2(0);
        score->addSpanner(pedal);
        score->doLayout();

        const PedalSegment* seg = toPedalSegment(pedal->frontSegment());
        ASSERT_TRUE(seg);
        ASSERT_EQ(seg->ldata()->npoints, 2);
        const double lineTextGap = pedal->gapBetweenTextAndLine().toMM(pedal->spatium());
        const double expectedTipX = endTextLeftXInSystem(seg) - seg->x() - lineTextGap;
        EXPECT_NEAR(seg->ldata()->endArrow.boundingRect().right(), expectedTipX, 0.01);
        EXPECT_LE(seg->ldata()->endArrow.boundingRect().left(), seg->ldata()->points.at(1).x() + 1.0);

        score->removeSpanner(pedal);
        delete pedal;
    }

    // Printing mode with lineVisible=false keeps the exact same endText position as editor mode
    {
        Pedal* pedal = Factory::createPedal(score->dummy());
        pedal->setLineVisible(false);
        pedal->setEndHookType(HookType::ROSETTE);
        pedal->setBeginText(Pedal::PEDAL_SYMBOL);
        pedal->setEndText(Pedal::STAR_SYMBOL);
        pedal->setTick(Fraction(0, 4));
        pedal->setTicks(Fraction(3, 4));
        pedal->setTrack(0);
        pedal->setTrack2(0);
        score->addSpanner(pedal);

        score->setPrinting(false);
        score->doLayout();
        const double editorCenterX = endTextCenterXInSystem(toPedalSegment(pedal->frontSegment()));

        score->setPrinting(true);
        score->doLayout();
        const double printingCenterX = endTextCenterXInSystem(toPedalSegment(pedal->frontSegment()));
        EXPECT_NEAR(printingCenterX, editorCenterX, 0.01);

        score->setPrinting(false);
        score->removeSpanner(pedal);
        delete pedal;
    }

    delete score;
}

TEST_F(Engraving_SpannersTests, spanners20_pedalRosetteMidMeasure)
{
    MCursor c;
    c.setTimeSig(Fraction(4, 4));
    c.createScore(nullptr, u"test");
    c.addPart(u"piano");
    c.move(0, Fraction(0, 1));
    c.addTimeSig(Fraction(4, 4));
    c.addChord(60, TDuration(DurationType::V_QUARTER));
    c.addChord(62, TDuration(DurationType::V_QUARTER));
    Chord* beat3Chord = c.addChord(64, TDuration(DurationType::V_QUARTER));
    c.addChord(65, TDuration(DurationType::V_QUARTER));

    MasterScore* score = c.score();
    Pedal* pedal = createRosettePedal(score, Fraction(0, 4), Fraction(2, 4), 0, false);
    score->addSpanner(pedal);
    score->doLayout();

    ASSERT_EQ(pedal->spannerSegments().size(), 1);
    const PedalSegment* seg = toPedalSegment(pedal->frontSegment());
    const double expectedCenterX = chordCenterXInSystem(beat3Chord);
    EXPECT_TRUE(pedal->alignRosetteToEndSegment());
    EXPECT_NEAR(endTextCenterXInSystem(seg), expectedCenterX, 0.01);

    // Visible line ends GAP_BETWEEN_TEXT_AND_LINE before the centered asterisk
    pedal->setLineVisible(true);
    score->doLayout();
    seg = toPedalSegment(pedal->frontSegment());
    EXPECT_NEAR(endTextCenterXInSystem(seg), expectedCenterX, 0.01);
    ASSERT_GE(seg->ldata()->npoints, 2);
    const double lineEndX = seg->x() + seg->ldata()->points.at(seg->ldata()->npoints - 1).x();
    const double lineTextGap = pedal->gapBetweenTextAndLine().toMM(pedal->spatium());
    EXPECT_NEAR(lineEndX, endTextLeftXInSystem(seg) - lineTextGap, 0.01);

    // Printing mode with lineVisible=false matches chord center
    pedal->setLineVisible(false);
    score->setPrinting(true);
    score->doLayout();
    EXPECT_NEAR(endTextCenterXInSystem(toPedalSegment(pedal->frontSegment())), expectedCenterX, 0.01);

    delete score;
}

TEST_F(Engraving_SpannersTests, spanners21_pedalRosetteRestAndTimeTick)
{
    MCursor c;
    c.setTimeSig(Fraction(4, 4));
    c.createScore(nullptr, u"test");
    c.addPart(u"piano");
    MasterScore* score = c.score();
    score->parts().front()->setStaves(2);
    c.move(0, Fraction(0, 1));
    c.addTimeSig(Fraction(4, 4));

    // Measure 1: RH 4 quarters, LH whole note (TimeTick at 2/4 aligns with RH beat 3)
    c.move(0, Fraction(0, 4));
    c.addChord(72, TDuration(DurationType::V_QUARTER));
    c.addChord(74, TDuration(DurationType::V_QUARTER));
    Chord* rhBeat3 = c.addChord(76, TDuration(DurationType::V_QUARTER));
    c.addChord(77, TDuration(DurationType::V_QUARTER));
    c.move(4, Fraction(0, 4));
    c.addChord(48, TDuration(DurationType::V_WHOLE));

    // Measure 2: 4 quarter rests on both staves
    Measure* m2 = appendMeasure(score, Fraction(4, 4));
    Rest* lhM2Beat3Rest = nullptr;
    for (int i = 0; i < 4; ++i) {
        const Fraction t = m2->tick() + Fraction(i, 4);
        addRestAt(score, t, 0, DurationType::V_QUARTER, Fraction(1, 4));
        Rest* r = addRestAt(score, t, 4, DurationType::V_QUARTER, Fraction(1, 4));
        if (i == 2) {
            lhM2Beat3Rest = r;
        }
    }

    // Measure 3: Full-measure rests on both staves (pure mid-air TimeTick at beat 3)
    Measure* m3 = appendMeasure(score, Fraction(4, 4));
    addRestAt(score, m3->tick(), 0, DurationType::V_MEASURE, m3->ticks());
    addRestAt(score, m3->tick(), 4, DurationType::V_MEASURE, m3->ticks());

    Pedal* timeTickWithRhChord = createRosettePedal(score, Fraction(0, 4), Fraction(2, 4), 4);
    Pedal* quarterRestPedal = createRosettePedal(score, Fraction(4, 4), Fraction(6, 4), 4);
    Pedal* pureTimeTickPedal = createRosettePedal(score, Fraction(8, 4), Fraction(10, 4), 4);
    score->addSpanner(timeTickWithRhChord);
    score->addSpanner(quarterRestPedal);
    score->addSpanner(pureTimeTickPedal);
    score->doLayout();

    EXPECT_NEAR(endTextCenterXInSystem(toPedalSegment(timeTickWithRhChord->frontSegment())),
                chordCenterXInSystem(rhBeat3), 0.01);
    EXPECT_NEAR(endTextCenterXInSystem(toPedalSegment(quarterRestPedal->frontSegment())),
                restCenterXInSystem(lhM2Beat3Rest), 0.01);

    const Segment* ttSeg = pureTimeTickPedal->endSegment();
    ASSERT_TRUE(ttSeg && ttSeg->isTimeTickType());
    EXPECT_NEAR(endTextCenterXInSystem(toPedalSegment(pureTimeTickPedal->frontSegment())),
                ttSeg->measure()->x() + ttSeg->x() + 0.5 * pureTimeTickPedal->symWidth(SymId::noteheadBlack), 0.01);

    delete score;
}

TEST_F(Engraving_SpannersTests, spanners22_pedalRosetteBarlineSystemBreakAndFullMeasureRest)
{
    MCursor c;
    c.setTimeSig(Fraction(4, 4));
    c.createScore(nullptr, u"test");
    c.addPart(u"piano");
    MasterScore* score = c.score();
    score->parts().front()->setStaves(2);
    c.move(0, Fraction(0, 1));
    c.addTimeSig(Fraction(4, 4));

    Chord* rhM3Beat1 = nullptr;
    for (int m = 0; m < 3; ++m) {
        c.move(0, Fraction(m * 4, 4));
        for (int b = 0; b < 4; ++b) {
            Chord* ch = c.addChord(72, TDuration(DurationType::V_QUARTER));
            if (m == 2 && b == 0) {
                rhM3Beat1 = ch;
            }
        }
    }

    Chord* lhM2Beat1 = nullptr;
    for (int m = 0; m < 2; ++m) {
        c.move(4, Fraction(m * 4, 4));
        for (int b = 0; b < 4; ++b) {
            Chord* ch = c.addChord(48, TDuration(DurationType::V_QUARTER));
            if (m == 1 && b == 0) {
                lhM2Beat1 = ch;
            }
        }
    }
    Measure* m1 = score->firstMeasure();
    Measure* m2 = m1->nextMeasure();
    Measure* m3 = m2->nextMeasure();
    addRestAt(score, m3->tick(), 4, DurationType::V_MEASURE, m3->ticks());
    addLineBreak(m1);

    Pedal* acrossBreak = createRosettePedal(score, Fraction(0, 4), Fraction(4, 4), 4);
    Pedal* ontoFullMeasureRest = createRosettePedal(score, Fraction(5, 4), Fraction(8, 4), 4);
    score->addSpanner(acrossBreak);
    score->addSpanner(ontoFullMeasureRest);
    score->doLayout();

    // System break crossing: 2 segments, no (Ped.) continue text on system 2, * centered under LH M2 beat 1
    ASSERT_EQ(acrossBreak->spannerSegments().size(), 2);
    const PedalSegment* beginSeg = toPedalSegment(acrossBreak->frontSegment());
    const PedalSegment* endSeg = toPedalSegment(acrossBreak->backSegment());
    EXPECT_NE(beginSeg->system(), endSeg->system());
    EXPECT_TRUE(endSeg->text()->empty());
    EXPECT_NEAR(endTextCenterXInSystem(endSeg), chordCenterXInSystem(lhM2Beat1), 0.01);

    // Barline crossing onto LH full-measure rest aligns under RH M3 beat 1
    ASSERT_EQ(ontoFullMeasureRest->spannerSegments().size(), 1);
    EXPECT_NEAR(endTextCenterXInSystem(toPedalSegment(ontoFullMeasureRest->frontSegment())),
                chordCenterXInSystem(rhM3Beat1), 0.01);

    delete score;
}

TEST_F(Engraving_SpannersTests, spanners23_pedalRosetteAdjacentFallbackAndManualStar)
{
    MCursor c;
    c.setTimeSig(Fraction(4, 4));
    c.createScore(nullptr, u"test");
    c.addPart(u"piano");
    MasterScore* score = c.score();
    c.move(0, Fraction(0, 1));
    c.addTimeSig(Fraction(4, 4));

    Chord* m2Beat1Chord = nullptr;
    for (int m = 0; m < 2; ++m) {
        c.move(0, Fraction(m * 4, 4));
        for (int b = 0; b < 4; ++b) {
            Chord* ch = c.addChord(60, TDuration(DurationType::V_QUARTER));
            if (m == 1 && b == 0) {
                m2Beat1Chord = ch;
            }
        }
    }
    Measure* m1 = score->firstMeasure();
    Measure* m2 = m1->nextMeasure();
    Measure* m3 = appendMeasure(score, Fraction(4, 4));
    Measure* m4 = appendMeasure(score, Fraction(4, 4));
    addRestAt(score, m3->tick(), 0, DurationType::V_MEASURE, m3->ticks());
    addRestAt(score, m4->tick(), 0, DurationType::V_MEASURE, m4->ticks());
    Measure* m5 = appendMeasure(score, Fraction(4, 4));
    c.move(0, m5->tick());
    c.addChord(60, TDuration(DurationType::V_QUARTER));
    c.addChord(62, TDuration(DurationType::V_QUARTER));
    Chord* m5Beat3Chord = c.addChord(64, TDuration(DurationType::V_QUARTER));
    c.addChord(65, TDuration(DurationType::V_QUARTER));

    addLineBreak(m1);

    // Mid-measure adjacent Ped. vs HOOK_90
    Pedal* p1 = createRosettePedal(score, Fraction(0, 4), Fraction(2, 4));
    Pedal* p2 = createRosettePedal(score, Fraction(2, 4), Fraction(4, 4));
    score->addSpanner(p1);
    score->addSpanner(p2);

    // NONE + STAR_SYMBOL mid-measure and end-of-score pullback
    Pedal* xmlPedal = createRosettePedal(score, Fraction(16, 4), Fraction(18, 4), 0, false, HookType::NONE);
    Pedal* endScorePedal = createRosettePedal(score, Fraction(19, 4), Fraction(20, 4));
    score->addSpanner(xmlPedal);
    score->addSpanner(endScorePedal);
    score->doLayout();

    const double sp = score->style().spatium();
    const Segment* m1Beat3Seg = m1->findSegment(SegmentType::ChordRest, Fraction(2, 4));
    const double m1Beat3X = m1->x() + m1Beat3Seg->x();

    EXPECT_FALSE(p1->alignRosetteToEndSegment());
    EXPECT_NEAR(endTextRightXInSystem(toPedalSegment(p1->frontSegment())), m1Beat3X - 1.25 * sp, 0.01);

    p2->setBeginHookType(HookType::HOOK_90);
    p2->setBeginText(String());
    score->doLayout();
    const double hookStartX = m1Beat3X + 0.5 * p2->absoluteFromSpatium(p2->lineWidth());
    EXPECT_NEAR(endTextRightXInSystem(toPedalSegment(p1->frontSegment())), hookStartX - 0.75 * sp, 0.01);

    EXPECT_TRUE(xmlPedal->alignRosetteToEndSegment());
    EXPECT_NEAR(endTextCenterXInSystem(toPedalSegment(xmlPedal->frontSegment())),
                chordCenterXInSystem(m5Beat3Chord), 0.01);

    const Segment* m5EndBl = m5->findSegment(SegmentType::EndBarLine, m5->endTick());
    ASSERT_TRUE(m5EndBl);
    EXPECT_FALSE(endScorePedal->alignRosetteToEndSegment());
    EXPECT_NEAR(endTextRightXInSystem(toPedalSegment(endScorePedal->frontSegment())),
                m5->x() + m5EndBl->x() - 0.75 * sp, 0.01);

    // Adjacent across system break & incremental layout invalidation
    score->startCmd(TranslatableString::untranslatable("Setup system-break adjacent pedals"));
    score->undoRemoveElement(p1);
    score->undoRemoveElement(p2);
    Pedal* sys1Pedal = createRosettePedal(score, Fraction(0, 4), Fraction(4, 4));
    Pedal* sys2Pedal = createRosettePedal(score, Fraction(4, 4), Fraction(8, 4));
    score->undoAddElement(sys1Pedal);
    score->undoAddElement(sys2Pedal);
    score->endCmd();

    ASSERT_EQ(sys1Pedal->spannerSegments().size(), 1);
    const Segment* m1EndBl = m1->findSegment(SegmentType::EndBarLine, m1->endTick());
    ASSERT_TRUE(m1EndBl);
    EXPECT_NEAR(endTextRightXInSystem(toPedalSegment(sys1Pedal->frontSegment())),
                m1->x() + m1EndBl->x() - 0.75 * sp, 0.01);

    score->startCmd(TranslatableString::untranslatable("Remove next pedal on system 2"));
    score->undoRemoveElement(sys2Pedal);
    score->endCmd();
    ASSERT_EQ(sys1Pedal->spannerSegments().size(), 2);
    EXPECT_NEAR(endTextCenterXInSystem(toPedalSegment(sys1Pedal->backSegment())),
                chordCenterXInSystem(m2Beat1Chord), 0.01);

    Pedal* sys2PedalNew = createRosettePedal(score, Fraction(4, 4), Fraction(8, 4));
    score->startCmd(TranslatableString::untranslatable("Re-add next pedal on system 2"));
    score->undoAddElement(sys2PedalNew);
    score->endCmd();
    ASSERT_EQ(sys1Pedal->spannerSegments().size(), 1);

    // MMRest pullback before EndBarLine
    score->style().set(Sid::createMultiMeasureRests, true);
    score->doLayout();
    ASSERT_TRUE(m3->hasMMRest());
    EXPECT_FALSE(sys2PedalNew->alignRosetteToEndSegment());
    const Segment* m2EndBl = m2->findSegment(SegmentType::EndBarLine, m2->endTick());
    ASSERT_TRUE(m2EndBl);
    EXPECT_NEAR(endTextRightXInSystem(toPedalSegment(sys2PedalNew->frontSegment())),
                m2->x() + m2EndBl->x() - 0.75 * sp, 0.01);

    // Manual STAR_SYMBOL entered on hooked pedals preserves endHookType + unbent hook and matches ROSETTE placement
    score->style().set(Sid::createMultiMeasureRests, false);
    score->removeSpanner(sys1Pedal);
    score->removeSpanner(sys2PedalNew);
    delete sys1Pedal;
    delete sys2PedalNew;

    for (HookType hook : { HookType::HOOK_90, HookType::HOOK_45 }) {
        Pedal* manualHookStar = createRosettePedal(score, Fraction(16, 4), Fraction(18, 4), 0, true, hook);
        score->addSpanner(manualHookStar);
        score->doLayout();

        EXPECT_EQ(manualHookStar->endHookType(), hook);
        EXPECT_TRUE(manualHookStar->hasRosetteEnd());
        const PedalSegment* seg = toPedalSegment(manualHookStar->frontSegment());
        ASSERT_TRUE(seg && seg->ldata()->npoints == 3);
        EXPECT_NEAR(endTextCenterXInSystem(seg), chordCenterXInSystem(m5Beat3Chord), 0.01);

        const double gap = manualHookStar->gapBetweenTextAndLine().toMM(manualHookStar->spatium());
        const double expectedTipX = endTextLeftXInSystem(seg) - seg->x() - gap;
        EXPECT_NEAR(seg->ldata()->points.at(2).x(), expectedTipX, 0.01);
        if (hook == HookType::HOOK_90) {
            EXPECT_NEAR(seg->ldata()->points.at(1).x(), expectedTipX, 0.01);
        } else {
            EXPECT_GT(seg->ldata()->points.at(2).x() - seg->ldata()->points.at(1).x(), 0.0);
        }

        score->removeSpanner(manualHookStar);
        delete manualHookStar;
    }

    // Adjacent HOOK_45 + STAR_SYMBOL follows ROSETTE pullback instead of 45-hook connection across system break
    Pedal* nextHook45 = Factory::createPedal(score->dummy());
    nextHook45->setBeginHookType(HookType::HOOK_45);
    nextHook45->setEndHookType(HookType::HOOK_45);
    nextHook45->setTick(Fraction(4, 4));
    nextHook45->setTicks(Fraction(4, 4));
    nextHook45->setTrack(0);
    nextHook45->setTrack2(0);

    Pedal* hook45StarSys = createRosettePedal(score, Fraction(0, 4), Fraction(4, 4), 0, true, HookType::HOOK_45);
    score->addSpanner(hook45StarSys);
    score->addSpanner(nextHook45);
    score->doLayout();

    EXPECT_EQ(hook45StarSys->endHookType(), HookType::HOOK_45);
    EXPECT_FALSE(hook45StarSys->connect45HookToNext());
    ASSERT_EQ(hook45StarSys->spannerSegments().size(), 1);
    m1EndBl = m1->findSegment(SegmentType::EndBarLine, m1->endTick());
    EXPECT_NEAR(endTextRightXInSystem(toPedalSegment(hook45StarSys->frontSegment())),
                m1->x() + m1EndBl->x() - 0.75 * sp, 0.01);

    delete score;
}
