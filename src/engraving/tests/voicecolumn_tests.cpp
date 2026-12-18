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

#include "engraving/compat/scoreaccess.h"
#include "engraving/dom/accidental.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/notedot.h"
#include "engraving/dom/part.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/slur.h"
#include "engraving/dom/stem.h"
#include "engraving/dom/tie.h"
#include "engraving/editing/editchord.h"
#include "engraving/editing/noteinput.h"
#include "engraving/editing/transaction/transaction.h"

#include "utils/scorerw.h"

using namespace mu::engraving;

class Engraving_VoiceColumnTests : public ::testing::Test
{
protected:
    static std::unique_ptr<MasterScore> createSingleStaffScore(int measureCount = 1)
    {
        std::unique_ptr<MasterScore> score(compat::ScoreAccess::createMasterScoreWithBaseStyle(nullptr));
        Part* part = new Part(score.get());
        score->appendPart(part);
        score->appendStaff(Factory::createStaff(part));
        score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Create score"), [&](Transaction&) {
            score->appendMeasures(measureCount);
        });
        score->doLayout();
        return score;
    }

    static Chord* addChord(MasterScore* score, Measure* measure, const Fraction& tick, track_idx_t track,
                           const std::vector<int>& pitches, const Fraction& duration, int dots = 0)
    {
        Chord* chord = nullptr;
        score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Add chord"), [&](Transaction& tx) {
            Segment* seg = measure->getSegment(SegmentType::ChordRest, tick);
            TDuration dur(duration);
            if (dots > 0) {
                dur.setDots(dots);
            }
            seg = score->setNoteRest(seg, track, NoteVal(pitches.front()), dur.fraction());
            EngravingItem* el = seg ? seg->element(track) : nullptr;
            if (el && el->isChord()) {
                chord = toChord(el);
                if (dots > 0) {
                    chord->setDurationType(dur);
                    chord->setTicks(dur.fraction());
                }
                for (size_t i = 1; i < pitches.size(); ++i) {
                    NoteInput::addNote(tx, score, chord, NoteVal(pitches[i]));
                }
            }
        });
        return chord;
    }

    static void setVoiceColumn(MasterScore* score, Chord* chord, int columnIndex)
    {
        score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Set voice column"), [&](Transaction&) {
            chord->undoChangeProperty(Pid::VOICE_COLUMN_INDEX, columnIndex);
        });
        score->doLayout();
    }

    static double noteSegLeft(const Note* note)
    {
        return note->chord()->pos().x() + note->pos().x();
    }

    static double noteSegRight(const Note* note)
    {
        return note->chord()->pos().x() + note->pos().x() + note->headWidth();
    }
};

TEST_F(Engraving_VoiceColumnTests, AutoPreservesDefaultSecondLayoutAndExplicitSwapsOrder)
{
    auto score = createSingleStaffScore();
    Measure* m = score->firstMeasure();
    ASSERT_NE(m, nullptr);

    // Voice 1 (up-stem): G4 (67), Voice 2 (down-stem): F4 (65) — a 2nd apart
    Chord* c1 = addChord(score.get(), m, Fraction(0, 1), 0, { 67 }, Fraction(1, 4));
    Chord* c2 = addChord(score.get(), m, Fraction(0, 1), 1, { 65 }, Fraction(1, 4));
    ASSERT_NE(c1, nullptr);
    ASSERT_NE(c2, nullptr);
    score->doLayout();

    // Auto default: voice 1 on left at x = 0, voice 2 shifted right stem-to-stem
    EXPECT_EQ(c1->voiceColumnIndex(), Chord::VOICE_COLUMN_AUTO);
    EXPECT_EQ(c2->voiceColumnIndex(), Chord::VOICE_COLUMN_AUTO);
    EXPECT_NEAR(c1->pos().x(), 0.0, 0.01);
    EXPECT_GT(c2->pos().x(), 0.0);
    EXPECT_LT(c2->pos().x(), c1->upNote()->headWidth());

    // Explicit swap to head-to-head: voice 2 in col 0, voice 1 in col 1
    setVoiceColumn(score.get(), c2, 0);
    setVoiceColumn(score.get(), c1, 1);

    EXPECT_NEAR(c2->pos().x(), 0.0, 0.01);
    EXPECT_GT(c1->pos().x(), c2->upNote()->headWidth());
    EXPECT_GT(noteSegLeft(c1->upNote()), noteSegRight(c2->upNote()));

    // Leaving voice 2 as Auto (-1) while setting voice 1 to col 1 should yield the same order
    setVoiceColumn(score.get(), c2, Chord::VOICE_COLUMN_AUTO);
    EXPECT_NEAR(c2->pos().x(), 0.0, 0.01);
    EXPECT_GT(c1->pos().x(), c2->upNote()->headWidth());
}

TEST_F(Engraving_VoiceColumnTests, SeparateUnisonAcrossExplicitColumns)
{
    auto score = createSingleStaffScore();
    Measure* m = score->firstMeasure();
    ASSERT_NE(m, nullptr);

    // Identical quarter notes on G4 (67) in voices 1 and 2
    Chord* c1 = addChord(score.get(), m, Fraction(0, 1), 0, { 67 }, Fraction(1, 4));
    Chord* c2 = addChord(score.get(), m, Fraction(0, 1), 1, { 67 }, Fraction(1, 4));
    ASSERT_NE(c1, nullptr);
    ASSERT_NE(c2, nullptr);
    score->doLayout();

    // Auto default shares notehead at x = 0
    EXPECT_NEAR(c1->pos().x(), 0.0, 0.01);
    EXPECT_NEAR(c2->pos().x(), 0.0, 0.01);

    // Explicit different columns disable cross-column shareHeads
    setVoiceColumn(score.get(), c1, 0);
    setVoiceColumn(score.get(), c2, 1);
    EXPECT_NEAR(c1->pos().x(), 0.0, 0.01);
    EXPECT_GT(noteSegLeft(c2->upNote()), noteSegRight(c1->upNote()));

    // Swap unison order
    setVoiceColumn(score.get(), c1, 1);
    setVoiceColumn(score.get(), c2, 0);
    EXPECT_NEAR(c2->pos().x(), 0.0, 0.01);
    EXPECT_GT(noteSegLeft(c1->upNote()), noteSegRight(c2->upNote()));
}

TEST_F(Engraving_VoiceColumnTests, ThreeVoicesAndSameDirectionStems)
{
    auto score = createSingleStaffScore();
    Measure* m = score->firstMeasure();
    ASSERT_NE(m, nullptr);

    // Three voices: v1 (G4 up), v2 (F4 down), v3 (A4 up)
    Chord* c1 = addChord(score.get(), m, Fraction(0, 1), 0, { 67 }, Fraction(1, 4));
    Chord* c2 = addChord(score.get(), m, Fraction(0, 1), 1, { 65 }, Fraction(1, 4));
    Chord* c3 = addChord(score.get(), m, Fraction(0, 1), 2, { 69 }, Fraction(1, 4));
    ASSERT_NE(c1, nullptr);
    ASSERT_NE(c2, nullptr);
    ASSERT_NE(c3, nullptr);

    // Place in order: v3 (col 0), v1 (col 1), v2 (col 2)
    setVoiceColumn(score.get(), c3, 0);
    setVoiceColumn(score.get(), c1, 1);
    setVoiceColumn(score.get(), c2, 2);

    EXPECT_NEAR(c3->pos().x(), 0.0, 0.01);
    EXPECT_GT(noteSegLeft(c1->upNote()), noteSegRight(c3->upNote()));
    // c1 (G4 up) and c2 (F4 down) form a stem-to-stem 2nd, so c2 aligns to c1's stem
    EXPECT_GT(c2->pos().x(), c1->pos().x());
    EXPECT_NEAR(noteSegLeft(c2->upNote()), noteSegRight(c1->upNote()) - c2->stem()->lineWidthMag(), 0.5);

    // Same-stem chords in separate columns must not mirror each other's notes
    EXPECT_FALSE(c3->upNote()->ldata()->mirror());
    EXPECT_FALSE(c1->upNote()->ldata()->mirror());
}

TEST_F(Engraving_VoiceColumnTests, LeftColumnDotsAndAccidentalsClearColumns)
{
    auto score = createSingleStaffScore();
    Measure* m = score->firstMeasure();
    ASSERT_NE(m, nullptr);

    // Dotted quarter F#4 (66) in voice 1, undotted quarter G#4 (68) in voice 2
    Chord* c1 = addChord(score.get(), m, Fraction(0, 1), 0, { 66 }, Fraction(3, 8), 1);
    Chord* c2 = addChord(score.get(), m, Fraction(0, 1), 1, { 68 }, Fraction(1, 4));
    ASSERT_NE(c1, nullptr);
    ASSERT_NE(c2, nullptr);

    // Put dotted voice 1 in col 0 and undotted voice 2 in col 1
    setVoiceColumn(score.get(), c1, 0);
    setVoiceColumn(score.get(), c2, 1);

    ASSERT_FALSE(c1->upNote()->dots().empty());
    const NoteDot* dot = c1->upNote()->dots().front();
    const double dotRight = c1->pos().x() + c1->upNote()->pos().x() + dot->pos().x() + dot->width();
    EXPECT_GT(noteSegLeft(c2->upNote()), dotRight);

    // Accidentals on both chords must sit to the left of the leftmost column notehead
    const Accidental* acc1 = c1->upNote()->accidental();
    const Accidental* acc2 = c2->upNote()->accidental();
    ASSERT_NE(acc1, nullptr);
    ASSERT_NE(acc2, nullptr);
    const double acc1Right = c1->pos().x() + c1->upNote()->pos().x() + acc1->pos().x() + acc1->width();
    const double acc2Right = c2->pos().x() + c2->upNote()->pos().x() + acc2->pos().x() + acc2->width();
    EXPECT_LE(acc1Right, noteSegLeft(c1->upNote()) + 0.01);
    EXPECT_LE(acc2Right, noteSegLeft(c1->upNote()) + 0.01);
}

TEST_F(Engraving_VoiceColumnTests, TiesAndSlursFollowSwappedVoiceColumns)
{
    auto score = createSingleStaffScore(2);
    Measure* m1 = score->firstMeasure();
    Measure* m2 = m1 ? m1->nextMeasure() : nullptr;
    ASSERT_NE(m1, nullptr);
    ASSERT_NE(m2, nullptr);

    // Beat 1 of m1: dotted chord in voice 1 (col 1, shifted right) + chord in voice 2 (col 0)
    // Beat 1 of m2: matching chord in voice 1 to tie to
    Chord* c1Start = addChord(score.get(), m1, m1->tick(), 0, { 64, 67, 71 }, Fraction(3, 8), 1);
    Chord* c2Start = addChord(score.get(), m1, m1->tick(), 1, { 62 }, Fraction(1, 4));
    Chord* c1End = addChord(score.get(), m2, m2->tick(), 0, { 64, 67, 71 }, Fraction(1, 4));
    ASSERT_NE(c1Start, nullptr);
    ASSERT_NE(c2Start, nullptr);
    ASSERT_NE(c1End, nullptr);

    // Tie the inner note (G4, pitch 67) across the barline with tieDotsPlacement = AFTER_DOTS
    Note* innerStart = nullptr;
    Note* innerEnd = nullptr;
    for (Note* n : c1Start->notes()) {
        if (n->pitch() == 67) {
            innerStart = n;
        }
    }
    for (Note* n : c1End->notes()) {
        if (n->pitch() == 67) {
            innerEnd = n;
        }
    }
    ASSERT_NE(innerStart, nullptr);
    ASSERT_NE(innerEnd, nullptr);

    Tie* tie = nullptr;
    Slur* slur = nullptr;
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Add tie and slur"), [&](Transaction&) {
        score->undoChangeStyleVal(Sid::tieDotsPlacement, TieDotsPlacement::AFTER_DOTS);
        tie = Factory::createTie(score->dummy());
        tie->setStartNote(innerStart);
        tie->setEndNote(innerEnd);
        tie->setTrack(0);
        innerStart->setTieFor(tie);
        innerEnd->setTieBack(tie);

        slur = Factory::createSlur(score->dummy());
        slur->setTrack(0);
        slur->setTrack2(0);
        slur->setTick(c1Start->tick());
        slur->setTick2(c1End->tick());
        slur->setStartElement(c1Start);
        slur->setEndElement(c1End);
        score->addElement(slur);
    });

    setVoiceColumn(score.get(), c2Start, 0);
    setVoiceColumn(score.get(), c1Start, 1);

    ASSERT_FALSE(tie->spannerSegments().empty());
    ASSERT_FALSE(innerStart->dots().empty());
    const NoteDot* dot = innerStart->dots().front();
    const double dotRightSystemX = c1Start->measure()->pos().x() + c1Start->segment()->pos().x()
                                   + c1Start->pos().x() + innerStart->pos().x() + dot->pos().x() + dot->width();
    const TieSegment* tieSeg = toTieSegment(tie->spannerSegments().front());
    const double tieStartSystemX = tieSeg->ups(Grip::START).p.x();
    EXPECT_GT(tieStartSystemX, dotRightSystemX);

    // Moving c1Start back to col 0 should shift the slur start left accordingly
    ASSERT_FALSE(slur->spannerSegments().empty());
    const double slurStartRightCol = toSlurSegment(slur->spannerSegments().front())->ups(Grip::START).p.x();
    setVoiceColumn(score.get(), c1Start, 0);
    setVoiceColumn(score.get(), c2Start, 1);
    const double slurStartLeftCol = toSlurSegment(slur->spannerSegments().front())->ups(Grip::START).p.x();
    EXPECT_LT(slurStartLeftCol, slurStartRightCol);
}

TEST_F(Engraving_VoiceColumnTests, AutoMirroredNoteheadDoesNotOverlapOtherVoice)
{
    auto score = createSingleStaffScore();
    Measure* m = score->firstMeasure();
    ASSERT_NE(m, nullptr);

    // Voice 1 (up-stem quarter): E4 (64) + F4 (65, mirrored right)
    // Voice 2 (down-stem half): E4 (64) — different head type so heads cannot share
    Chord* c1 = addChord(score.get(), m, Fraction(0, 1), 0, { 64, 65 }, Fraction(1, 4));
    Chord* c2 = addChord(score.get(), m, Fraction(0, 1), 1, { 64 }, Fraction(1, 2));
    ASSERT_NE(c1, nullptr);
    ASSERT_NE(c2, nullptr);
    score->doLayout();

    const Note* mirroredF4 = c1->upNote();
    ASSERT_TRUE(mirroredF4->ldata()->mirror());
    EXPECT_GT(noteSegLeft(c2->upNote()), noteSegRight(mirroredF4));

    // Also verify mirrored down-stem notehead (voice 2 has D4 mirrored left + E4, voice 1 has half E4)
    auto score2 = createSingleStaffScore();
    Measure* m2 = score2->firstMeasure();
    Chord* v1 = addChord(score2.get(), m2, Fraction(0, 1), 0, { 64 }, Fraction(1, 2));
    Chord* v2 = addChord(score2.get(), m2, Fraction(0, 1), 1, { 62, 64 }, Fraction(1, 4));
    ASSERT_NE(v1, nullptr);
    ASSERT_NE(v2, nullptr);
    score2->doLayout();

    const Note* mirroredD4 = v2->downNote();
    ASSERT_TRUE(mirroredD4->ldata()->mirror());
    EXPECT_GT(noteSegLeft(mirroredD4), noteSegRight(v1->upNote()));
}

TEST_F(Engraving_VoiceColumnTests, MscxRoundTripAndDefaultOmission)
{
    auto score = createSingleStaffScore();
    Measure* m = score->firstMeasure();
    ASSERT_NE(m, nullptr);

    Chord* c1 = addChord(score.get(), m, Fraction(0, 1), 0, { 67 }, Fraction(1, 4));
    Chord* c2 = addChord(score.get(), m, Fraction(0, 1), 1, { 65 }, Fraction(1, 4));
    ASSERT_NE(c1, nullptr);
    ASSERT_NE(c2, nullptr);

    // Default Auto (-1) must NOT serialize a voiceColumnIndex tag
    muse::ByteArray defaultXml = ScoreRW::writeElement(c1);
    EXPECT_EQ(std::string(defaultXml.constChar(), defaultXml.size()).find("voiceColumnIndex"), std::string::npos);

    // Non-default explicit values (including 0) MUST serialize and round-trip
    setVoiceColumn(score.get(), c1, 2);
    setVoiceColumn(score.get(), c2, 0);

    muse::ByteArray explicitXml = ScoreRW::writeElement(c1);
    EXPECT_NE(std::string(explicitXml.constChar(), explicitXml.size()).find("<voiceColumnIndex>2</voiceColumnIndex>"),
              std::string::npos);

    const muse::io::path_t tmpFile("voicecolumn-roundtrip-test.mscx");
    ASSERT_TRUE(ScoreRW::saveScore(score.get(), tmpFile));

    std::unique_ptr<MasterScore> reloaded(ScoreRW::readScore(tmpFile, true));
    ASSERT_NE(reloaded, nullptr);
    Measure* rm = reloaded->firstMeasure();
    ASSERT_NE(rm, nullptr);
    Segment* rseg = rm->first(SegmentType::ChordRest);
    ASSERT_NE(rseg, nullptr);

    const Chord* rc1 = toChord(rseg->element(0));
    const Chord* rc2 = toChord(rseg->element(1));
    ASSERT_NE(rc1, nullptr);
    ASSERT_NE(rc2, nullptr);
    EXPECT_EQ(rc1->voiceColumnIndex(), 2);
    EXPECT_EQ(rc2->voiceColumnIndex(), 0);
    EXPECT_NEAR(rc2->pos().x(), 0.0, 0.01);
    EXPECT_GT(rc1->pos().x(), rc2->pos().x());

    // Chord::reset() restores Auto (-1)
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Reset chord"), [&](Transaction&) {
        c1->reset();
    });
    EXPECT_EQ(c1->voiceColumnIndex(), Chord::VOICE_COLUMN_AUTO);
}

TEST_F(Engraving_VoiceColumnTests, SwapVoiceColumnsActionAndSingleUndo)
{
    auto score = createSingleStaffScore();
    Measure* m = score->firstMeasure();
    ASSERT_NE(m, nullptr);

    Chord* c1 = addChord(score.get(), m, m->tick(), 0, { 67 }, Fraction(1, 4));
    Chord* c2 = addChord(score.get(), m, m->tick(), 1, { 65 }, Fraction(1, 4));
    ASSERT_NE(c1, nullptr);
    ASSERT_NE(c2, nullptr);
    score->doLayout();

    // Selecting only a note in voice 1 should detect the colliding voice 2 chord on the same segment/staff
    score->select(c1->upNote());
    EXPECT_TRUE(EditChord::canSwapVoiceColumns(score->selection().elements()));

    // First swap inside a single transaction flips Auto (c1 left, c2 right) to (c2 col 0, c1 col 1)
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Swap voice columns"), [&](Transaction&) {
        EXPECT_TRUE(EditChord::swapVoiceColumns(score.get()));
    });
    score->doLayout();
    EXPECT_EQ(c2->voiceColumnIndex(), 0);
    EXPECT_EQ(c1->voiceColumnIndex(), 1);
    EXPECT_NEAR(c2->pos().x(), 0.0, 0.01);
    EXPECT_GT(c1->pos().x(), c2->pos().x());

    // Second swap toggles back to (c1 col 0, c2 col 1)
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Swap voice columns"), [&](Transaction&) {
        EXPECT_TRUE(EditChord::swapVoiceColumns(score.get()));
    });
    score->doLayout();
    EXPECT_EQ(c1->voiceColumnIndex(), 0);
    EXPECT_EQ(c2->voiceColumnIndex(), 1);

    // Single undo reverts both chords of the second swap back to (c2=0, c1=1)
    score->undoRedo(/* undo */ true, nullptr);
    score->doLayout();
    EXPECT_EQ(c2->voiceColumnIndex(), 0);
    EXPECT_EQ(c1->voiceColumnIndex(), 1);

    // Second undo reverts both chords of the first swap back to Auto (-1)
    score->undoRedo(/* undo */ true, nullptr);
    score->doLayout();
    EXPECT_EQ(c1->voiceColumnIndex(), Chord::VOICE_COLUMN_AUTO);
    EXPECT_EQ(c2->voiceColumnIndex(), Chord::VOICE_COLUMN_AUTO);
}

TEST_F(Engraving_VoiceColumnTests, GlobalStylePreferHeadToHeadVoiceCollision)
{
    auto score = createSingleStaffScore(2);
    Measure* m1 = score->firstMeasure();
    Measure* m2 = m1 ? m1->nextMeasure() : nullptr;
    ASSERT_NE(m1, nullptr);
    ASSERT_NE(m2, nullptr);

    // Measure 1: 2nd (G4 up, F4 down)
    Chord* secUp = addChord(score.get(), m1, m1->tick(), 0, { 67 }, Fraction(1, 4));
    Chord* secDown = addChord(score.get(), m1, m1->tick(), 1, { 65 }, Fraction(1, 4));
    // Measure 2: non-shareable unison (quarter G4 up, half G4 down)
    Chord* uniUp = addChord(score.get(), m2, m2->tick(), 0, { 67 }, Fraction(1, 4));
    Chord* uniDown = addChord(score.get(), m2, m2->tick(), 1, { 67 }, Fraction(1, 2));
    ASSERT_NE(secUp, nullptr);
    ASSERT_NE(secDown, nullptr);
    ASSERT_NE(uniUp, nullptr);
    ASSERT_NE(uniDown, nullptr);
    score->doLayout();

    // Default style (false): stem-to-stem / up-stem on left
    EXPECT_FALSE(score->style().styleB(Sid::preferHeadToHeadVoiceCollision));
    EXPECT_NEAR(secUp->pos().x(), 0.0, 0.01);
    EXPECT_GT(secDown->pos().x(), 0.0);
    EXPECT_NEAR(uniUp->pos().x(), 0.0, 0.01);
    EXPECT_GT(uniDown->pos().x(), 0.0);

    // Enable score-wide head-to-head style
    score->transactionManager()->transaction(muse::TranslatableString::untranslatable("Enable head-to-head"), [&](Transaction&) {
        score->undoChangeStyleVal(Sid::preferHeadToHeadVoiceCollision, true);
    });
    score->doLayout();

    EXPECT_NEAR(secDown->pos().x(), 0.0, 0.01);
    EXPECT_GT(noteSegLeft(secUp->upNote()), noteSegRight(secDown->upNote()));
    EXPECT_NEAR(uniDown->pos().x(), 0.0, 0.01);
    EXPECT_GT(noteSegLeft(uniUp->upNote()), noteSegRight(uniDown->upNote()));

    // Explicit voiceColumnIndex overrides the global style
    setVoiceColumn(score.get(), secUp, 0);
    setVoiceColumn(score.get(), secDown, 1);
    EXPECT_NEAR(secUp->pos().x(), 0.0, 0.01);
    EXPECT_GT(secDown->pos().x(), 0.0);
}
