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

#include "io/file.h"

#include "engraving/dom/accidental.h"
#include "engraving/dom/beam.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/clef.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/hook.h"
#include "engraving/dom/ledgerline.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/mcursor.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/page.h"
#include "engraving/dom/part.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/stem.h"
#include "engraving/dom/system.h"
#include "engraving/editing/editcrossstaff.h"
#include "engraving/editing/transaction/transaction.h"

#include "utils/scorerw.h"

using namespace mu::engraving;

class Engraving_CrossStaffChordTests : public ::testing::Test
{
protected:
    static MasterScore* createPianoScore()
    {
        MCursor cursor;
        cursor.setTimeSig(Fraction(4, 4));
        cursor.createScore(nullptr, u"cross_staff_chord_test");
        cursor.addPart(u"piano");

        MasterScore* score = cursor.score();
        Part* part = score->parts().front();
        Staff* bassStaff = Factory::createStaff(part);
        score->insertStaff(bassStaff, 1);
        bassStaff->setDefaultClefType(ClefTypeList(ClefType::F));

        cursor.move(0, Fraction(0, 1));
        cursor.addKeySig(Key::C);
        cursor.addTimeSig(Fraction(4, 4));

        // Add initial treble and bass clefs so note line numbers use treble (staff 0) and bass (staff 1)
        Measure* measure = score->firstMeasure();
        Segment* clefSeg = measure->getSegment(SegmentType::HeaderClef, Fraction(0, 1));
        Clef* trebleClef = Factory::createClef(clefSeg);
        trebleClef->setClefType(ClefType::G);
        trebleClef->setTrack(0);
        clefSeg->add(trebleClef);

        Clef* bassClef = Factory::createClef(clefSeg);
        bassClef->setClefType(ClefType::F);
        bassClef->setTrack(4);
        clefSeg->add(bassClef);

        score->doLayout();
        return score;
    }

    static Chord* addChordWithPitches(MasterScore* score, track_idx_t track, const Fraction& tick,
                                      const TDuration& duration, const std::vector<int>& pitches,
                                      bool createHook = false)
    {
        Measure* measure = score->tick2measure(tick);
        if (!measure) {
            return nullptr;
        }
        Segment* seg = measure->getSegment(SegmentType::ChordRest, tick);
        if (EngravingItem* existing = seg->element(track)) {
            seg->remove(existing);
            delete existing;
        }

        Chord* chord = Factory::createChord(seg);
        chord->setTrack(track);
        chord->setDurationType(duration);
        chord->setTicks(duration.fraction());
        if (createHook) {
            chord->setBeamMode(BeamMode::NONE);
            chord->createHook();
        }
        seg->add(chord);

        for (int pitch : pitches) {
            Note* note = Factory::createNote(chord);
            note->setTrack(track);
            note->setPitch(pitch);
            note->setTpcFromPitch();
            chord->add(note);
        }

        return chord;
    }

    static Note* findNoteByPitch(const Chord* chord, int pitch)
    {
        for (Note* note : chord->notes()) {
            if (note->pitch() == pitch) {
                return note;
            }
        }
        return nullptr;
    }
};

TEST_F(Engraving_CrossStaffChordTests, layoutAndCoordinates)
{
    MasterScore* score = createPianoScore();
    ASSERT_TRUE(score);
    ASSERT_EQ(score->nstaves(), 2u);

    // Beat 1 on staff 0 (treble): C3 (48) + G4 (67), move C3 down to staff 1 (bass)
    Chord* upperChord = addChordWithPitches(score, 0, Fraction(0, 1), TDuration(DurationType::V_QUARTER), { 48, 67 });
    ASSERT_TRUE(upperChord);
    Note* noteC3 = findNoteByPitch(upperChord, 48);
    Note* noteG4 = findNoteByPitch(upperChord, 67);
    ASSERT_TRUE(noteC3);
    ASSERT_TRUE(noteG4);

    noteC3->setStaffMove(1);

    // Beat 2 on staff 1 (bass): C3 (48) + G4 (67), move G4 up to staff 0 (treble)
    Chord* lowerChord = addChordWithPitches(score, 4, Fraction(1, 4), TDuration(DurationType::V_QUARTER), { 48, 67 });
    ASSERT_TRUE(lowerChord);
    Note* lowerC3 = findNoteByPitch(lowerChord, 48);
    Note* lowerG4 = findNoteByPitch(lowerChord, 67);
    ASSERT_TRUE(lowerC3);
    ASSERT_TRUE(lowerG4);

    lowerG4->setStaffMove(-1);

    score->doLayout();

    // Verify vStaffIdx, clef-dependent line numbers, and noteIsBefore ordering
    EXPECT_EQ(noteC3->vStaffIdx(), 1u);
    EXPECT_EQ(noteG4->vStaffIdx(), 0u);
    EXPECT_EQ(noteC3->line(), 5);
    EXPECT_EQ(noteG4->line(), 6);
    EXPECT_EQ(upperChord->downNote(), noteC3);
    EXPECT_EQ(upperChord->upNote(), noteG4);

    EXPECT_EQ(lowerC3->vStaffIdx(), 1u);
    EXPECT_EQ(lowerG4->vStaffIdx(), 0u);
    EXPECT_EQ(lowerC3->line(), 5);
    EXPECT_EQ(lowerG4->line(), 6);
    EXPECT_EQ(lowerChord->downNote(), lowerC3);
    EXPECT_EQ(lowerChord->upNote(), lowerG4);

    // Verify pagePos and canvasPos reflect each note's own staff
    const System* system = upperChord->measure()->system();
    ASSERT_TRUE(system);
    const double staff0Y = system->staffYpage(0);
    const double staff1Y = system->staffYpage(1);
    EXPECT_GT(staff1Y, staff0Y);

    EXPECT_NEAR(noteG4->pagePos().y(), staff0Y + noteG4->pos().y(), 0.01);
    EXPECT_NEAR(noteC3->pagePos().y(), staff1Y + noteC3->pos().y(), 0.01);
    EXPECT_GT(noteC3->pagePos().y(), noteG4->pagePos().y());

    EXPECT_NEAR(lowerG4->pagePos().y(), staff0Y + lowerG4->pos().y(), 0.01);
    EXPECT_NEAR(lowerC3->pagePos().y(), staff1Y + lowerC3->pos().y(), 0.01);

    const Page* page = system->page();
    ASSERT_TRUE(page);
    EXPECT_NEAR(noteC3->canvasPos().y(), page->y() + noteC3->pagePos().y(), 0.01);
    EXPECT_NEAR(lowerG4->canvasPos().y(), page->y() + lowerG4->pagePos().y(), 0.01);

    delete score;
}

TEST_F(Engraving_CrossStaffChordTests, crossStaffStemPiercingAndContinuousView)
{
    MasterScore* score = createPianoScore();
    ASSERT_TRUE(score);

    // Beat 1: stem UP, chord on staff 0 with note moved to staff 1
    Chord* upChord = addChordWithPitches(score, 0, Fraction(0, 1), TDuration(DurationType::V_EIGHTH), { 48, 67 }, true);
    ASSERT_TRUE(upChord);
    findNoteByPitch(upChord, 48)->setStaffMove(1);
    upChord->setStemDirection(DirectionV::UP);

    // Beat 2: stem DOWN, chord on staff 0 with note moved to staff 1
    Chord* downChord = addChordWithPitches(score, 0, Fraction(1, 4), TDuration(DurationType::V_EIGHTH), { 48, 67 }, true);
    ASSERT_TRUE(downChord);
    findNoteByPitch(downChord, 48)->setStaffMove(1);
    downChord->setStemDirection(DirectionV::DOWN);

    // Verify skyline does not inflate staff distance excessively
    score->doLayout();

    auto verifyStems = [&](const Chord* cUp, const Chord* cDown) {
        const System* system = cUp->measure()->system();
        ASSERT_TRUE(system);
        const double staffGap = system->staffYpage(1) - system->staffYpage(0);
        EXPECT_GT(staffGap, 0.0);

        // Stem UP: starts at downNote (staff 1) and extends above upNote (staff 0)
        const Stem* upStem = cUp->stem();
        ASSERT_TRUE(upStem);
        const double upStemP1Y = upStem->pagePos().y() + upStem->ldata()->line.p1().y();
        const double upStemP2Y = upStem->pagePos().y() + upStem->ldata()->line.p2().y();
        EXPECT_NEAR(upStemP1Y, cUp->downNote()->pagePos().y(), cUp->spatium());
        EXPECT_LT(upStemP2Y, cUp->upNote()->pagePos().y() - 1.5 * cUp->spatium());
        EXPECT_GT(upStem->length(), staffGap);

        // Hook sits near the upper tip of the stem
        const Hook* upHook = cUp->hook();
        ASSERT_TRUE(upHook);
        EXPECT_NEAR(upHook->pagePos().y(), upStemP2Y, cUp->spatium());

        // Stem DOWN: starts at upNote (staff 0) and extends below downNote (staff 1)
        const Stem* downStem = cDown->stem();
        ASSERT_TRUE(downStem);
        const double downStemP1Y = downStem->pagePos().y() + downStem->ldata()->line.p1().y();
        const double downStemP2Y = downStem->pagePos().y() + downStem->ldata()->line.p2().y();
        EXPECT_NEAR(downStemP1Y, cDown->upNote()->pagePos().y(), cDown->spatium());
        EXPECT_GT(downStemP2Y, cDown->downNote()->pagePos().y() + 1.5 * cDown->spatium());
        EXPECT_GT(downStem->length(), staffGap);

        const Hook* downHook = cDown->hook();
        ASSERT_TRUE(downHook);
        EXPECT_NEAR(downHook->pagePos().y(), downStemP2Y, cDown->spatium());
    };

    // Check Page view layout
    verifyStems(upChord, downChord);

    // Check skyline exclusion: staff gap with cross-staff stem should stay close to default grand staff spacing
    const double staffGapWithCross = upChord->measure()->system()->staffYpage(1) - upChord->measure()->system()->staffYpage(0);
    EXPECT_LT(staffGapWithCross, 18.0 * upChord->spatium());

    // Check Continuous (Linear) view layout
    score->setLayoutMode(LayoutMode::LINE);
    score->doLayout();
    verifyStems(upChord, downChord);

    delete score;
}

TEST_F(Engraving_CrossStaffChordTests, basicBeamingWithCrossStaffChord)
{
    MasterScore* score = createPianoScore();
    ASSERT_TRUE(score);

    Chord* c1 = addChordWithPitches(score, 0, Fraction(0, 1), TDuration(DurationType::V_EIGHTH), { 48, 67 });
    Chord* c2 = addChordWithPitches(score, 0, Fraction(1, 8), TDuration(DurationType::V_EIGHTH), { 69 });
    ASSERT_TRUE(c1);
    ASSERT_TRUE(c2);

    findNoteByPitch(c1, 48)->setStaffMove(1);
    score->doLayout();

    Beam* beam = c1->beam();
    ASSERT_TRUE(beam);
    EXPECT_EQ(beam, c2->beam());
    ASSERT_TRUE(c1->stem());
    ASSERT_TRUE(c2->stem());

    const double staffGap = c1->measure()->system()->staffYpage(1) - c1->measure()->system()->staffYpage(0);
    EXPECT_GT(c1->stem()->length(), staffGap);

    const double c1StemTopY = c1->stem()->pagePos().y() + std::min(c1->stem()->ldata()->line.p1().y(), c1->stem()->ldata()->line.p2().y());
    const double c1StemBotY = c1->stem()->pagePos().y() + std::max(c1->stem()->ldata()->line.p1().y(), c1->stem()->ldata()->line.p2().y());
    EXPECT_LE(c1StemTopY, c1->upNote()->pagePos().y());
    EXPECT_GE(c1StemBotY, c1->downNote()->pagePos().y() - c1->spatium());

    delete score;
}

TEST_F(Engraving_CrossStaffChordTests, ledgerLinesAccidentalsAndShapes)
{
    MasterScore* score = createPianoScore();
    ASSERT_TRUE(score);

    // Beat 1 on staff 0: C#4 (61, ledger line below treble) + F#2 (42, staff 1) + E2 (40, ledger line below bass)
    Chord* chord1 = addChordWithPitches(score, 0, Fraction(0, 1), TDuration(DurationType::V_QUARTER), { 40, 42, 61 });
    ASSERT_TRUE(chord1);
    Note* noteE2 = findNoteByPitch(chord1, 40);
    Note* noteFs2 = findNoteByPitch(chord1, 42);
    Note* noteCs4 = findNoteByPitch(chord1, 61);
    ASSERT_TRUE(noteE2);
    ASSERT_TRUE(noteFs2);
    ASSERT_TRUE(noteCs4);

    noteE2->setStaffMove(1);
    noteFs2->setStaffMove(1);

    // Beat 2 on staff 1: another F#2 (42) in the same measure should inherit the accidental from staff 1
    Chord* chord2 = addChordWithPitches(score, 4, Fraction(1, 4), TDuration(DurationType::V_QUARTER), { 42 });
    ASSERT_TRUE(chord2);
    Note* secondFs2 = findNoteByPitch(chord2, 42);
    ASSERT_TRUE(secondFs2);

    score->doLayout();

    // Verify independent ledger lines on both staff 0 and staff 1
    int staff0Ledgers = 0;
    int staff1Ledgers = 0;
    const System* system = chord1->measure()->system();
    ASSERT_TRUE(system);
    const double staff0Y = system->staffYpage(0);
    const double staff1Y = system->staffYpage(1);

    for (const LedgerLine* ll : chord1->ledgerLines()) {
        if (ll->vStaffIdx() == 0) {
            ++staff0Ledgers;
            EXPECT_NEAR(ll->pagePos().y(), staff0Y + ll->pos().y(), 0.01);
        } else if (ll->vStaffIdx() == 1) {
            ++staff1Ledgers;
            EXPECT_NEAR(ll->pagePos().y(), staff1Y + ll->pos().y(), 0.01);
        }
    }
    EXPECT_GE(staff0Ledgers, 1);
    EXPECT_GE(staff1Ledgers, 1);

    // Verify accidentals were generated per staff and propagated to subsequent staff-1 note
    ASSERT_TRUE(noteCs4->accidental());
    ASSERT_TRUE(noteFs2->accidental());
    EXPECT_EQ(noteCs4->accidental()->accidentalType(), AccidentalType::SHARP);
    EXPECT_EQ(noteFs2->accidental()->accidentalType(), AccidentalType::SHARP);
    EXPECT_EQ(secondFs2->accidental(), nullptr);

    // Verify accidental pagePos sits on its own note's staff
    EXPECT_NEAR(noteCs4->accidental()->pagePos().y(), noteCs4->pagePos().y(), 0.01);
    EXPECT_NEAR(noteFs2->accidental()->pagePos().y(), noteFs2->pagePos().y(), 0.01);

    // Verify Segment creates non-empty shapes on BOTH staff 0 and staff 1
    const Segment* seg = chord1->segment();
    ASSERT_TRUE(seg);
    EXPECT_FALSE(seg->staffShape(0).empty());
    EXPECT_FALSE(seg->staffShape(1).empty());

    delete score;
}

TEST_F(Engraving_CrossStaffChordTests, hitTestingViaPageBspTree)
{
    MasterScore* score = createPianoScore();
    ASSERT_TRUE(score);

    Chord* chord = addChordWithPitches(score, 0, Fraction(0, 1), TDuration(DurationType::V_QUARTER), { 48, 67 });
    ASSERT_TRUE(chord);
    Note* noteC3 = findNoteByPitch(chord, 48);
    Note* noteG4 = findNoteByPitch(chord, 67);
    ASSERT_TRUE(noteC3);
    ASSERT_TRUE(noteG4);

    noteC3->setStaffMove(1);
    score->doLayout();

    Page* page = score->pages().at(0);
    ASSERT_TRUE(page);

    const PointF c3Center = noteC3->pageBoundingRect().center();
    const PointF g4Center = noteG4->pageBoundingRect().center();

    std::vector<EngravingItem*> hitAtC3 = page->items(c3Center);
    std::vector<EngravingItem*> hitAtG4 = page->items(g4Center);

    EXPECT_TRUE(muse::contains(hitAtC3, static_cast<EngravingItem*>(noteC3)));
    EXPECT_FALSE(muse::contains(hitAtC3, static_cast<EngravingItem*>(noteG4)));
    EXPECT_TRUE(muse::contains(hitAtG4, static_cast<EngravingItem*>(noteG4)));
    EXPECT_FALSE(muse::contains(hitAtG4, static_cast<EngravingItem*>(noteC3)));

    // Querying at the old unshifted staff-0 Y for C3 must not hit C3
    const PointF wrongStaffPoint(c3Center.x(), chord->pagePos().y() + noteC3->pos().y());
    std::vector<EngravingItem*> hitAtWrongStaff = page->items(wrongStaffPoint);
    EXPECT_FALSE(muse::contains(hitAtWrongStaff, static_cast<EngravingItem*>(noteC3)));

    delete score;
}

TEST_F(Engraving_CrossStaffChordTests, saveLoadRoundTrip)
{
    MasterScore* score = createPianoScore();
    ASSERT_TRUE(score);

    Chord* chord = addChordWithPitches(score, 0, Fraction(0, 1), TDuration(DurationType::V_QUARTER), { 48, 67 });
    ASSERT_TRUE(chord);
    Note* noteC3 = findNoteByPitch(chord, 48);
    Note* noteG4 = findNoteByPitch(chord, 67);
    ASSERT_TRUE(noteC3);
    ASSERT_TRUE(noteG4);

    noteC3->setStaffMove(1);
    score->doLayout();

    const muse::io::path_t filePath = "crossstaffchord_roundtrip.mscx";
    ASSERT_TRUE(ScoreRW::saveScore(score, filePath));

    // Verify XML writes <staffMove> only for the moved note and omits it for staffMove == 0
    muse::ByteArray xmlBytes;
    ASSERT_TRUE(muse::io::File::readFile(filePath, xmlBytes));
    const std::string xml(reinterpret_cast<const char*>(xmlBytes.constData()), xmlBytes.size());
    const size_t firstStaffMove = xml.find("<staffMove>1</staffMove>");
    EXPECT_NE(firstStaffMove, std::string::npos);
    EXPECT_EQ(xml.find("<staffMove>0</staffMove>"), std::string::npos);

    MasterScore* reloaded = ScoreRW::readScore(filePath, true);
    ASSERT_TRUE(reloaded);

    Measure* m = reloaded->firstMeasure();
    ASSERT_TRUE(m);
    Segment* seg = m->first(SegmentType::ChordRest);
    ASSERT_TRUE(seg);
    Chord* reloadedChord = toChord(seg->element(0));
    ASSERT_TRUE(reloadedChord);
    ASSERT_EQ(reloadedChord->notes().size(), 2u);

    Note* reloadedC3 = findNoteByPitch(reloadedChord, 48);
    Note* reloadedG4 = findNoteByPitch(reloadedChord, 67);
    ASSERT_TRUE(reloadedC3);
    ASSERT_TRUE(reloadedG4);

    EXPECT_EQ(reloadedC3->staffMove(), 1);
    EXPECT_EQ(reloadedC3->vStaffIdx(), 1u);
    EXPECT_EQ(reloadedC3->line(), 5);
    EXPECT_EQ(reloadedG4->staffMove(), 0);
    EXPECT_EQ(reloadedG4->vStaffIdx(), 0u);
    EXPECT_EQ(reloadedG4->line(), 6);
    EXPECT_EQ(reloadedChord->downNote(), reloadedC3);
    EXPECT_EQ(reloadedChord->upNote(), reloadedG4);

    const double staffGap = reloadedChord->measure()->system()->staffYpage(1) - reloadedChord->measure()->system()->staffYpage(0);
    ASSERT_TRUE(reloadedChord->stem());
    EXPECT_GT(reloadedChord->stem()->length(), staffGap);

    delete reloaded;
    delete score;
}

TEST_F(Engraving_CrossStaffChordTests, undoRedoNoteStaffMove)
{
    MasterScore* score = createPianoScore();
    ASSERT_TRUE(score);

    Chord* chord = addChordWithPitches(score, 0, Fraction(0, 1), TDuration(DurationType::V_QUARTER), { 48, 67 });
    ASSERT_TRUE(chord);
    Note* noteC3 = findNoteByPitch(chord, 48);
    Note* noteG4 = findNoteByPitch(chord, 67);
    ASSERT_TRUE(noteC3);
    ASSERT_TRUE(noteG4);
    score->doLayout();

    const double originalStemLength = chord->stem()->length();

    // Move C3 down via EditCrossStaff::moveDown(Note*) inside an undoable command
    score->startCmd(TranslatableString::untranslatable("Move note to lower staff"));
    EditCrossStaff::moveDown(score->transactionManager()->currentOrDummyTransaction(), score, noteC3);
    score->endCmd();

    EXPECT_EQ(noteC3->staffMove(), 1);
    EXPECT_EQ(noteC3->vStaffIdx(), 1u);
    EXPECT_EQ(noteG4->staffMove(), 0);
    EXPECT_TRUE(chord->hasCrossStaffNotes());
    EXPECT_GT(chord->stem()->length(), originalStemLength);

    // Undo restores note back to staff 0
    score->undoRedo(true, nullptr);
    EXPECT_EQ(noteC3->staffMove(), 0);
    EXPECT_EQ(noteC3->vStaffIdx(), 0u);
    EXPECT_FALSE(chord->hasCrossStaffNotes());
    EXPECT_NEAR(chord->stem()->length(), originalStemLength, 0.01);

    // Redo re-applies cross-staff move
    score->undoRedo(false, nullptr);
    EXPECT_EQ(noteC3->staffMove(), 1);
    EXPECT_EQ(noteC3->vStaffIdx(), 1u);
    EXPECT_TRUE(chord->hasCrossStaffNotes());
    EXPECT_GT(chord->stem()->length(), originalStemLength);

    // Moving back up returns to staff 0
    score->startCmd(TranslatableString::untranslatable("Move note back to upper staff"));
    EditCrossStaff::moveUp(score->transactionManager()->currentOrDummyTransaction(), score, noteC3);
    score->endCmd();
    EXPECT_EQ(noteC3->staffMove(), 0);
    EXPECT_EQ(noteC3->vStaffIdx(), 0u);
    EXPECT_FALSE(chord->hasCrossStaffNotes());

    delete score;
}

TEST_F(Engraving_CrossStaffChordTests, upwardCrossChordAndPerStaffSecondMirroring)
{
    MasterScore* score = createPianoScore();
    ASSERT_TRUE(score);

    // Chord on staff 1 (bass): C3+D3 (48, 50) on bass, F4+G4 (65, 67) moved up to treble
    Chord* chord = addChordWithPitches(score, 4, Fraction(0, 1), TDuration(DurationType::V_QUARTER), { 48, 50, 65, 67 });
    ASSERT_TRUE(chord);
    Note* noteC3 = findNoteByPitch(chord, 48);
    Note* noteD3 = findNoteByPitch(chord, 50);
    Note* noteF4 = findNoteByPitch(chord, 65);
    Note* noteG4 = findNoteByPitch(chord, 67);
    ASSERT_TRUE(noteC3 && noteD3 && noteF4 && noteG4);

    noteF4->setStaffMove(-1);
    noteG4->setStaffMove(-1);

    for (DirectionV dir : { DirectionV::UP, DirectionV::DOWN }) {
        chord->setStemDirection(dir);
        score->doLayout();

        // Each staff has a second interval, so exactly one note on each staff should be mirrored
        EXPECT_NE(noteC3->ldata()->mirror(), noteD3->ldata()->mirror());
        EXPECT_NE(noteF4->ldata()->mirror(), noteG4->ldata()->mirror());

        const System* system = chord->measure()->system();
        ASSERT_TRUE(system);
        const double staffGap = system->staffYpage(1) - system->staffYpage(0);
        ASSERT_TRUE(chord->stem());
        EXPECT_GT(chord->stem()->length(), staffGap);

        const double stemTopY = chord->stem()->pagePos().y()
                                + std::min(chord->stem()->ldata()->line.p1().y(), chord->stem()->ldata()->line.p2().y());
        const double stemBotY = chord->stem()->pagePos().y()
                                + std::max(chord->stem()->ldata()->line.p1().y(), chord->stem()->ldata()->line.p2().y());
        EXPECT_LE(stemTopY, noteG4->pagePos().y() + chord->spatium());
        EXPECT_GE(stemBotY, noteC3->pagePos().y() - chord->spatium());
    }

    delete score;
}

TEST_F(Engraving_CrossStaffChordTests, beamedCrossStaffChordStemDown)
{
    MasterScore* score = createPianoScore();
    ASSERT_TRUE(score);

    Chord* c1 = addChordWithPitches(score, 0, Fraction(0, 1), TDuration(DurationType::V_EIGHTH), { 48, 67 });
    Chord* c2 = addChordWithPitches(score, 0, Fraction(1, 8), TDuration(DurationType::V_EIGHTH), { 48, 69 });
    ASSERT_TRUE(c1 && c2);

    findNoteByPitch(c1, 48)->setStaffMove(1);
    findNoteByPitch(c2, 48)->setStaffMove(1);
    score->doLayout();

    Beam* beam = c1->beam();
    ASSERT_TRUE(beam);
    beam->setDirection(DirectionV::DOWN);
    score->doLayout();

    EXPECT_FALSE(c1->up());
    EXPECT_FALSE(c2->up());
    const double staffGap = c1->measure()->system()->staffYpage(1) - c1->measure()->system()->staffYpage(0);
    ASSERT_TRUE(c1->stem());
    ASSERT_TRUE(c2->stem());
    EXPECT_GT(c1->stem()->length(), staffGap);
    EXPECT_GT(c2->stem()->length(), staffGap);

    const double c1StemBotY = c1->stem()->pagePos().y() + c1->stem()->ldata()->line.p2().y();
    EXPECT_GT(c1StemBotY, c1->downNote()->pagePos().y() + c1->spatium());

    delete score;
}
