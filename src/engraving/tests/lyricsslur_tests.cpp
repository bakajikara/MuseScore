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

#include <gtest/gtest.h>

#include <QMimeData>

#include "engraving/internal/qmimedataadapter.h"

#include "engraving/dom/chord.h"
#include "engraving/dom/chordrest.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/layoutbreak.h"
#include "engraving/dom/lyrics.h"
#include "engraving/dom/lyricsslur.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/slur.h"
#include "engraving/dom/system.h"

#include "engraving/editing/editdata.h"
#include "engraving/editing/editslur.h"
#include "engraving/editing/flip.h"
#include "engraving/editing/paste.h"
#include "engraving/editing/transaction/transaction.h"
#include "engraving/editing/transaction/undostack.h"

#include "utils/scorerw.h"

using namespace mu::engraving;

static const muse::io::path_t SLUR_DATA_DIR("slur_data/");

class Engraving_LyricsSlurTests : public ::testing::Test
{
};

static Measure* measureAt(Score* score, size_t index)
{
    Measure* m = score->firstMeasure();
    for (size_t i = 0; m && i < index; ++i) {
        m = m->nextMeasure();
    }
    return m;
}

static ChordRest* chordRestAt(Measure* measure, size_t index)
{
    size_t i = 0;
    for (Segment* s = measure->first(SegmentType::ChordRest); s; s = s->next(SegmentType::ChordRest)) {
        if (i++ == index) {
            return toChordRest(s->element(0));
        }
    }
    return nullptr;
}

static Lyrics* addLyricsTo(Score* score, ChordRest* cr, const String& text, int verse = 0, PlacementV placement = PlacementV::BELOW)
{
    Lyrics* lyr = nullptr;
    score->transactionManager()->transaction(TranslatableString::untranslatable("LyricsSlur tests"), [&](Transaction&) {
        lyr = Factory::createLyrics(cr);
        lyr->setTrack(cr->track());
        lyr->setVerse(verse);
        lyr->setPlacement(placement);
        lyr->setPlainText(text);
        score->undoAddElement(lyr);
    });
    return lyr;
}

static std::vector<LyricsSlur*> lyricsSlurs(Score* score)
{
    std::vector<LyricsSlur*> result;
    for (const auto& it : score->spanner()) {
        if (it.second->isLyricsSlur()) {
            result.push_back(toLyricsSlur(it.second));
        }
    }
    return result;
}

static std::vector<Slur*> noteSlurs(Score* score)
{
    std::vector<Slur*> result;
    for (const auto& it : score->spanner()) {
        if (it.second->isSlur()) {
            result.push_back(toSlur(it.second));
        }
    }
    return result;
}

static std::vector<EditSlur::AddedSlur> addSlurs(Score* score, const Slur* slurTemplate = nullptr)
{
    std::vector<EditSlur::AddedSlur> added;
    score->transactionManager()->transaction(TranslatableString::untranslatable("LyricsSlur tests"), [&](Transaction& tx) {
        added = EditSlur::addSlurs(tx, score, slurTemplate);
    });
    return added;
}

TEST_F(Engraving_LyricsSlurTests, typePredicatesAndIsolation)
{
    MasterScore* score = ScoreRW::readScore(SLUR_DATA_DIR + "addSlurs.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = measureAt(score, 0);
    Lyrics* l1 = addLyricsTo(score, chordRestAt(m1, 0), u"あい");

    score->select(l1, SelectType::SINGLE);
    const std::vector<EditSlur::AddedSlur> added = addSlurs(score);
    ASSERT_EQ(added.size(), 1);
    ASSERT_EQ(added[0].slur, nullptr);
    ASSERT_NE(added[0].lyricsSlur, nullptr);

    LyricsSlur* ls = added[0].lyricsSlur;
    EXPECT_TRUE(ls->isLyricsSlur());
    EXPECT_TRUE(ls->isSlurTie());
    EXPECT_TRUE(ls->isSpanner());
    EXPECT_FALSE(ls->isSlur());
    EXPECT_FALSE(ls->isTie());
    EXPECT_EQ(ls->anchor(), Spanner::Anchor::LYRICS);
    EXPECT_TRUE(noteSlurs(score).empty());

    ASSERT_FALSE(ls->segmentsEmpty());
    LyricsSlurSegment* seg = ls->frontSegment();
    EXPECT_TRUE(seg->isLyricsSlurSegment());
    EXPECT_TRUE(seg->isSlurTieSegment());
    EXPECT_TRUE(seg->isSpannerSegment());
    EXPECT_FALSE(seg->isSlurSegment());
    EXPECT_FALSE(seg->isTieSegment());
    EXPECT_FALSE(seg->masksOverSignatures());
    EXPECT_FALSE(seg->masksOverMeasureNumbers());

    delete score;
}

TEST_F(Engraving_LyricsSlurTests, addSingleSyllableSlur)
{
    MasterScore* score = ScoreRW::readScore(SLUR_DATA_DIR + "addSlurs.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = measureAt(score, 0);
    Lyrics* l1 = addLyricsTo(score, chordRestAt(m1, 0), u"さくら");
    score->doLayout();

    score->select(l1, SelectType::SINGLE);
    const std::vector<EditSlur::AddedSlur> added = addSlurs(score);
    ASSERT_EQ(added.size(), 1);
    LyricsSlur* ls = added[0].lyricsSlur;
    ASSERT_NE(ls, nullptr);

    EXPECT_EQ(ls->startElement(), l1);
    EXPECT_EQ(ls->endElement(), l1);
    EXPECT_EQ(ls->tick(), l1->tick());
    EXPECT_EQ(ls->ticks(), Fraction(0, 1));
    EXPECT_EQ(lyricsSlurs(score).size(), 1);

    score->doLayout();
    ASSERT_EQ(ls->nsegments(), 1);
    LyricsSlurSegment* seg = ls->frontSegment();
    ASSERT_NE(seg->system(), nullptr);
    EXPECT_FALSE(seg->ldata()->isSkipDraw());
    EXPECT_FALSE(ls->up());

    const PointF p1 = seg->ups(Grip::START).pos();
    const PointF p2 = seg->ups(Grip::END).pos();
    const PointF b1 = seg->ups(Grip::BEZIER1).pos();
    EXPECT_GT(p2.x(), p1.x());
    EXPECT_DOUBLE_EQ(p1.y(), p2.y());
    // Downward curve places bezier control points below the endpoints.
    EXPECT_GT(b1.y(), p1.y());
    EXPECT_FALSE(seg->ldata()->path().isEmpty());
    EXPECT_FALSE(seg->shape().empty());

    // Calling addSlurs again returns the existing slur without adding a duplicate.
    const std::vector<EditSlur::AddedSlur> again = addSlurs(score);
    ASSERT_EQ(again.size(), 1);
    EXPECT_EQ(again[0].lyricsSlur, ls);
    EXPECT_EQ(lyricsSlurs(score).size(), 1);

    // Undo removes the lyrics slur cleanly.
    score->undoRedo(true, nullptr);
    EXPECT_TRUE(lyricsSlurs(score).empty());

    delete score;
}

TEST_F(Engraving_LyricsSlurTests, addMultiSyllableSlur)
{
    MasterScore* score = ScoreRW::readScore(SLUR_DATA_DIR + "addSlurs.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = measureAt(score, 0);
    Lyrics* l1 = addLyricsTo(score, chordRestAt(m1, 0), u"は");
    Lyrics* l2 = addLyricsTo(score, chordRestAt(m1, 1), u"な");
    Lyrics* l3 = addLyricsTo(score, chordRestAt(m1, 2), u"び");
    score->doLayout();

    score->select(l1, SelectType::SINGLE);
    score->select(l3, SelectType::ADD);
    const std::vector<EditSlur::AddedSlur> added = addSlurs(score);
    ASSERT_EQ(added.size(), 1);
    LyricsSlur* ls = added[0].lyricsSlur;
    ASSERT_NE(ls, nullptr);

    EXPECT_EQ(ls->startElement(), l1);
    EXPECT_EQ(ls->endElement(), l3);
    EXPECT_EQ(ls->tick(), l1->tick());
    EXPECT_EQ(ls->tick2(), l3->tick());
    EXPECT_GT(ls->ticks(), Fraction(0, 1));
    EXPECT_NE(l2, nullptr);

    score->doLayout();
    ASSERT_EQ(ls->nsegments(), 1);
    LyricsSlurSegment* seg = ls->frontSegment();
    EXPECT_GT(seg->ups(Grip::END).pos().x(), seg->ups(Grip::START).pos().x());
    EXPECT_DOUBLE_EQ(seg->ups(Grip::START).pos().y(), seg->ups(Grip::END).pos().y());

    // Range selection across chords must still create a standard note slur.
    score->select(chordRestAt(m1, 0), SelectType::RANGE);
    score->select(chordRestAt(m1, 2), SelectType::RANGE);
    const std::vector<EditSlur::AddedSlur> rangeAdded = addSlurs(score);
    ASSERT_EQ(rangeAdded.size(), 1);
    EXPECT_NE(rangeAdded[0].slur, nullptr);
    EXPECT_EQ(rangeAdded[0].lyricsSlur, nullptr);
    EXPECT_EQ(noteSlurs(score).size(), 1);
    EXPECT_EQ(lyricsSlurs(score).size(), 1);

    delete score;
}

TEST_F(Engraving_LyricsSlurTests, flipDirection)
{
    MasterScore* score = ScoreRW::readScore(SLUR_DATA_DIR + "addSlurs.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = measureAt(score, 0);
    Lyrics* l1 = addLyricsTo(score, chordRestAt(m1, 0), u"そら");
    score->select(l1, SelectType::SINGLE);
    LyricsSlur* ls = addSlurs(score)[0].lyricsSlur;
    ASSERT_NE(ls, nullptr);
    score->doLayout();

    LyricsSlurSegment* seg = ls->frontSegment();
    EXPECT_FALSE(ls->up());
    const double downBezierY = seg->ups(Grip::BEZIER1).pos().y();
    const double downEndY = seg->ups(Grip::START).pos().y();
    EXPECT_GT(downBezierY, downEndY);

    // Flip to UP.
    score->select(seg, SelectType::SINGLE);
    score->transactionManager()->transaction(TranslatableString::untranslatable("Flip lyrics slur"), [&](Transaction& tx) {
        Flip::flip(tx, score);
    });
    score->doLayout();

    EXPECT_EQ(ls->slurDirection(), DirectionV::UP);
    EXPECT_TRUE(ls->up());
    EXPECT_LT(seg->ups(Grip::BEZIER1).pos().y(), seg->ups(Grip::START).pos().y());

    // Flip back to DOWN.
    score->transactionManager()->transaction(TranslatableString::untranslatable("Flip lyrics slur"), [&](Transaction& tx) {
        Flip::flip(tx, score);
    });
    score->doLayout();

    EXPECT_EQ(ls->slurDirection(), DirectionV::DOWN);
    EXPECT_FALSE(ls->up());
    EXPECT_GT(seg->ups(Grip::BEZIER1).pos().y(), seg->ups(Grip::START).pos().y());

    delete score;
}

TEST_F(Engraving_LyricsSlurTests, sixGripDragAndReset)
{
    MasterScore* score = ScoreRW::readScore(SLUR_DATA_DIR + "addSlurs.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = measureAt(score, 0);
    Lyrics* l1 = addLyricsTo(score, chordRestAt(m1, 0), u"あ");
    Lyrics* l2 = addLyricsTo(score, chordRestAt(m1, 1), u"い");
    score->select(l1, SelectType::SINGLE);
    score->select(l2, SelectType::ADD);
    LyricsSlur* ls = addSlurs(score)[0].lyricsSlur;
    ASSERT_NE(ls, nullptr);
    score->doLayout();

    LyricsSlurSegment* seg = ls->frontSegment();
    EXPECT_EQ(seg->gripsCount(), int(Grip::GRIPS));
    EXPECT_EQ(seg->gripsPositions().size(), static_cast<size_t>(Grip::GRIPS));

    const PointF origBezier1Off = seg->ups(Grip::BEZIER1).off;
    EditData ed;
    ed.curGrip = Grip::BEZIER1;
    ed.delta = PointF(4.0, 6.0);
    seg->dragGrip(ed);
    EXPECT_EQ(seg->ups(Grip::BEZIER1).off, origBezier1Off + PointF(4.0, 6.0));

    ed.curGrip = Grip::SHOULDER;
    ed.delta = PointF(0.0, 5.0);
    seg->dragGrip(ed);
    EXPECT_TRUE(seg->ups(Grip::SHOULDER).off.isNull());
    EXPECT_GT(seg->ups(Grip::BEZIER1).off.y(), 6.0);

    ed.curGrip = Grip::DRAG;
    ed.delta = PointF(2.0, 3.0);
    seg->dragGrip(ed);
    EXPECT_EQ(seg->offset(), PointF(2.0, 3.0));

    // Reset clears grip and segment offsets.
    score->transactionManager()->transaction(TranslatableString::untranslatable("Reset lyrics slur"), [&](Transaction&) {
        seg->reset();
    });
    EXPECT_TRUE(seg->ups(Grip::BEZIER1).off.isNull());
    EXPECT_TRUE(seg->ups(Grip::BEZIER2).off.isNull());
    EXPECT_TRUE(seg->offset().isNull());

    delete score;
}

TEST_F(Engraving_LyricsSlurTests, shiftLeftRightAnchorMovement)
{
    MasterScore* score = ScoreRW::readScore(SLUR_DATA_DIR + "addSlurs.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = measureAt(score, 0);
    Lyrics* l1 = addLyricsTo(score, chordRestAt(m1, 0), u"か");
    Lyrics* l2 = addLyricsTo(score, chordRestAt(m1, 1), u"ぜ");
    Lyrics* l3 = addLyricsTo(score, chordRestAt(m1, 2), u"に");
    score->doLayout();

    score->select(l1, SelectType::SINGLE);
    LyricsSlur* ls = addSlurs(score)[0].lyricsSlur;
    ASSERT_NE(ls, nullptr);
    score->doLayout();
    LyricsSlurSegment* seg = ls->frontSegment();

    // Shift+Right on END grip expands single-syllable slur to l2.
    EditData ed;
    ed.curGrip = Grip::END;
    ed.modifiers = ShiftModifier;
    ed.key = Key_Right;
    ASSERT_TRUE(seg->isEditAllowed(ed));
    score->transactionManager()->transaction(TranslatableString::untranslatable("Extend lyrics slur"), [&](Transaction&) {
        EXPECT_TRUE(seg->edit(ed));
    });
    EXPECT_EQ(ls->startElement(), l1);
    EXPECT_EQ(ls->endElement(), l2);

    // Extend again to l3.
    score->transactionManager()->transaction(TranslatableString::untranslatable("Extend lyrics slur"), [&](Transaction&) {
        EXPECT_TRUE(seg->edit(ed));
    });
    EXPECT_EQ(ls->endElement(), l3);

    // Move START grip right to l2.
    ed.curGrip = Grip::START;
    ed.key = Key_Right;
    score->transactionManager()->transaction(TranslatableString::untranslatable("Move start right"), [&](Transaction&) {
        EXPECT_TRUE(seg->edit(ed));
    });
    EXPECT_EQ(ls->startElement(), l2);
    EXPECT_EQ(ls->endElement(), l3);

    // Move END grip left to shrink to single-syllable slur on l2.
    ed.curGrip = Grip::END;
    ed.key = Key_Left;
    score->transactionManager()->transaction(TranslatableString::untranslatable("Shrink to single"), [&](Transaction&) {
        EXPECT_TRUE(seg->edit(ed));
    });
    EXPECT_EQ(ls->startElement(), l2);
    EXPECT_EQ(ls->endElement(), l2);

    // Attempting to move END before START is ignored.
    score->transactionManager()->transaction(TranslatableString::untranslatable("Reject invert"), [&](Transaction&) {
        EXPECT_TRUE(seg->edit(ed));
    });
    EXPECT_EQ(ls->startElement(), l2);
    EXPECT_EQ(ls->endElement(), l2);

    // Undo restores previous anchor cleanly.
    score->undoRedo(true, nullptr);
    EXPECT_EQ(ls->startElement(), l2);
    EXPECT_EQ(ls->endElement(), l3);

    delete score;
}

TEST_F(Engraving_LyricsSlurTests, crossSystemSplit)
{
    MasterScore* score = ScoreRW::readScore(SLUR_DATA_DIR + "addSlurs.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = measureAt(score, 0);
    Measure* m2 = measureAt(score, 1);
    Measure* m3 = measureAt(score, 2);
    ASSERT_TRUE(m1 && m2 && m3);

    // Force line breaks after m1 and m2 to create 3 systems.
    score->transactionManager()->transaction(TranslatableString::untranslatable("Add line breaks"), [&](Transaction&) {
        LayoutBreak* lb1 = Factory::createLayoutBreak(m1);
        lb1->setLayoutBreakType(LayoutBreakType::LINE);
        score->undoAddElement(lb1);

        LayoutBreak* lb2 = Factory::createLayoutBreak(m2);
        lb2->setLayoutBreakType(LayoutBreakType::LINE);
        score->undoAddElement(lb2);
    });

    Lyrics* l1 = addLyricsTo(score, chordRestAt(m1, 0), u"う");
    Lyrics* l2 = addLyricsTo(score, chordRestAt(m2, 0), u"み");
    Lyrics* l3 = addLyricsTo(score, chordRestAt(m3, 0), u"へ");
    ASSERT_NE(l2, nullptr);

    score->select(l1, SelectType::SINGLE);
    score->select(l3, SelectType::ADD);
    LyricsSlur* ls = addSlurs(score)[0].lyricsSlur;
    ASSERT_NE(ls, nullptr);

    score->doLayout();

    ASSERT_EQ(ls->nsegments(), 3);
    EXPECT_EQ(ls->segmentAt(0)->spannerSegmentType(), SpannerSegmentType::BEGIN);
    EXPECT_EQ(ls->segmentAt(1)->spannerSegmentType(), SpannerSegmentType::MIDDLE);
    EXPECT_EQ(ls->segmentAt(2)->spannerSegmentType(), SpannerSegmentType::END);
    EXPECT_NE(ls->segmentAt(0)->system(), ls->segmentAt(1)->system());
    EXPECT_NE(ls->segmentAt(1)->system(), ls->segmentAt(2)->system());

    delete score;
}

TEST_F(Engraving_LyricsSlurTests, interVerseCollisionAvoidance)
{
    MasterScore* score = ScoreRW::readScore(SLUR_DATA_DIR + "addSlurs.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = measureAt(score, 0);
    Lyrics* v0a = addLyricsTo(score, chordRestAt(m1, 0), u"あ", 0);
    Lyrics* v0b = addLyricsTo(score, chordRestAt(m1, 2), u"い", 0);
    Lyrics* v1a = addLyricsTo(score, chordRestAt(m1, 0), u"う", 1);
    Lyrics* v1b = addLyricsTo(score, chordRestAt(m1, 1), u"え", 1);
    Lyrics* v1c = addLyricsTo(score, chordRestAt(m1, 2), u"お", 1);
    ASSERT_TRUE(v1a && v1b && v1c);
    score->doLayout();

    const double verse1YBefore = v1b->yRelativeToStaff();

    // Add a wide downward slur on verse 0 that protrudes below verse 0's text.
    score->select(v0a, SelectType::SINGLE);
    score->select(v0b, SelectType::ADD);
    LyricsSlur* ls = addSlurs(score)[0].lyricsSlur;
    ASSERT_NE(ls, nullptr);
    score->doLayout();

    LyricsSlurSegment* seg = ls->frontSegment();
    const double slurBottomY = seg->pos().y() + seg->shape().bottom();
    const double verse1TopY = v1b->yRelativeToStaff() + v1b->ldata()->bbox().top();

    // Verse 1 should stay cleanly below the verse 0 lyrics slur without overlap.
    EXPECT_GE(v1b->yRelativeToStaff(), verse1YBefore);
    EXPECT_GT(verse1TopY, slurBottomY);

    delete score;
}

TEST_F(Engraving_LyricsSlurTests, removeLyricsCleansUpSlur)
{
    MasterScore* score = ScoreRW::readScore(SLUR_DATA_DIR + "addSlurs.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = measureAt(score, 0);
    Lyrics* l1 = addLyricsTo(score, chordRestAt(m1, 0), u"あ");
    Lyrics* l2 = addLyricsTo(score, chordRestAt(m1, 1), u"い");

    score->select(l1, SelectType::SINGLE);
    score->select(l2, SelectType::ADD);
    LyricsSlur* ls = addSlurs(score)[0].lyricsSlur;
    ASSERT_NE(ls, nullptr);
    ASSERT_EQ(lyricsSlurs(score).size(), 1);

    // Deleting the end lyric also removes the attached lyrics slur.
    score->transactionManager()->transaction(TranslatableString::untranslatable("Delete lyric"), [&](Transaction&) {
        score->undoRemoveElement(l2);
    });
    EXPECT_TRUE(lyricsSlurs(score).empty());

    // Undo restores both the lyric and its lyrics slur.
    score->undoRedo(true, nullptr);
    ASSERT_EQ(lyricsSlurs(score).size(), 1);
    EXPECT_EQ(lyricsSlurs(score)[0]->startElement(), l1);
    EXPECT_EQ(lyricsSlurs(score)[0]->endElement(), l2);

    delete score;
}

TEST_F(Engraving_LyricsSlurTests, saveAndReloadRoundTrip)
{
    MasterScore* score = ScoreRW::readScore(SLUR_DATA_DIR + "addSlurs.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = measureAt(score, 0);
    Lyrics* l1 = addLyricsTo(score, chordRestAt(m1, 0), u"あ");
    Lyrics* l2 = addLyricsTo(score, chordRestAt(m1, 1), u"い");
    Lyrics* l3 = addLyricsTo(score, chordRestAt(m1, 2), u"うえ");
    score->doLayout();

    score->select(l1, SelectType::SINGLE);
    score->select(l2, SelectType::ADD);
    LyricsSlur* multiSlur = addSlurs(score)[0].lyricsSlur;
    ASSERT_NE(multiSlur, nullptr);

    score->select(l3, SelectType::SINGLE);
    LyricsSlur* singleSlur = addSlurs(score)[0].lyricsSlur;
    ASSERT_NE(singleSlur, nullptr);

    score->transactionManager()->transaction(TranslatableString::untranslatable("Configure lyrics slurs"), [&](Transaction&) {
        multiSlur->undoChangeProperty(Pid::SLUR_DIRECTION, PropertyValue::fromValue<DirectionV>(DirectionV::UP));
        multiSlur->undoChangeProperty(Pid::SLUR_STYLE_TYPE, SlurStyleType::Dashed);
        singleSlur->frontSegment()->undoChangeProperty(Pid::BEZIER_OFFSET2, PointF(1.0, 2.0), PropertyFlags::UNSTYLED);
    });
    score->doLayout();

    const muse::io::path_t outPath("lyricsslur-roundtrip-test.mscx");
    ASSERT_TRUE(ScoreRW::saveScore(score, outPath));

    MasterScore* reloaded = ScoreRW::readScore(outPath, true);
    ASSERT_TRUE(reloaded);

    const std::vector<LyricsSlur*> loadedSlurs = lyricsSlurs(reloaded);
    ASSERT_EQ(loadedSlurs.size(), 2);

    LyricsSlur* loadedMulti = nullptr;
    LyricsSlur* loadedSingle = nullptr;
    for (LyricsSlur* ls : loadedSlurs) {
        if (ls->startElement() == ls->endElement()) {
            loadedSingle = ls;
        } else {
            loadedMulti = ls;
        }
    }

    ASSERT_NE(loadedMulti, nullptr);
    ASSERT_NE(loadedSingle, nullptr);

    EXPECT_EQ(loadedMulti->startLyrics()->plainText(), u"あ");
    EXPECT_EQ(loadedMulti->endLyrics()->plainText(), u"い");
    EXPECT_EQ(loadedMulti->slurDirection(), DirectionV::UP);
    EXPECT_EQ(loadedMulti->styleType(), SlurStyleType::Dashed);
    EXPECT_TRUE(loadedMulti->up());

    EXPECT_EQ(loadedSingle->startLyrics()->plainText(), u"うえ");
    EXPECT_EQ(loadedSingle->endLyrics(), loadedSingle->startLyrics());
    EXPECT_EQ(loadedSingle->ticks(), Fraction(0, 1));
    ASSERT_FALSE(loadedSingle->segmentsEmpty());
    EXPECT_NEAR(loadedSingle->frontSegment()->ups(Grip::BEZIER1).off.x(), 1.0, 0.05);
    EXPECT_NEAR(loadedSingle->frontSegment()->ups(Grip::BEZIER1).off.y(), 2.0, 0.05);

    delete reloaded;
    delete score;
}

TEST_F(Engraving_LyricsSlurTests, copyPasteRoundTrip)
{
    MasterScore* score = ScoreRW::readScore(SLUR_DATA_DIR + "addSlurs.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = measureAt(score, 0);
    Measure* m4 = measureAt(score, 3);
    ASSERT_TRUE(m1 && m4);

    Lyrics* l1 = addLyricsTo(score, chordRestAt(m1, 0), u"さ");
    Lyrics* l2 = addLyricsTo(score, chordRestAt(m1, 1), u"く");
    score->select(l1, SelectType::SINGLE);
    score->select(l2, SelectType::ADD);
    ASSERT_EQ(addSlurs(score).size(), 1);
    score->doLayout();

    // Select measure 1 range and copy to clipboard.
    score->select(m1, SelectType::RANGE, 0);
    QMimeData mimeData;
    mimeData.setData(score->selection().mimeType(), score->selection().mimeData().toQByteArray());

    // Paste into measure 4.
    score->select(chordRestAt(m4, 0), SelectType::SINGLE);
    score->startCmd(TranslatableString::untranslatable("Paste lyrics slur"));
    QMimeDataAdapter ma(&mimeData);
    Paste::paste(score->transactionManager()->currentOrDummyTransaction(), score, &ma, nullptr);
    score->endCmd();
    score->doLayout();

    const std::vector<LyricsSlur*> allSlurs = lyricsSlurs(score);
    ASSERT_EQ(allSlurs.size(), 2);

    LyricsSlur* pastedSlur = nullptr;
    for (LyricsSlur* ls : allSlurs) {
        if (ls->tick() >= m4->tick()) {
            pastedSlur = ls;
        }
    }
    ASSERT_NE(pastedSlur, nullptr);
    ASSERT_NE(pastedSlur->startLyrics(), nullptr);
    ASSERT_NE(pastedSlur->endLyrics(), nullptr);
    EXPECT_NE(pastedSlur->startLyrics(), l1);
    EXPECT_NE(pastedSlur->endLyrics(), l2);
    EXPECT_EQ(pastedSlur->startLyrics()->measure(), m4);
    EXPECT_EQ(pastedSlur->endLyrics()->measure(), m4);
    EXPECT_EQ(pastedSlur->startLyrics()->plainText(), u"さ");
    EXPECT_EQ(pastedSlur->endLyrics()->plainText(), u"く");

    delete score;
}
