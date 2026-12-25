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

#include "io/file.h"

#include "engraving/internal/qmimedataadapter.h"

#include "engraving/dom/accidental.h"
#include "engraving/dom/arpeggio.h"
#include "engraving/dom/articulation.h"
#include "engraving/dom/beam.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/clef.h"
#include "engraving/dom/dynamic.h"
#include "engraving/dom/excerpt.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/fingering.h"
#include "engraving/dom/hook.h"
#include "engraving/dom/ledgerline.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/mcursor.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/notedot.h"
#include "engraving/dom/page.h"
#include "engraving/dom/parenthesis.h"
#include "engraving/dom/part.h"
#include "engraving/dom/rest.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/stem.h"
#include "engraving/dom/system.h"
#include "engraving/dom/tie.h"
#include "engraving/editing/editchord.h"
#include "engraving/editing/editcrossstaff.h"
#include "engraving/editing/editnote.h"
#include "engraving/editing/edittie.h"
#include "engraving/editing/flip.h"
#include "engraving/editing/noteinput.h"
#include "engraving/editing/paste.h"
#include "engraving/editing/transaction/transaction.h"

#include "utils/scorerw.h"

using namespace mu::engraving;

class Engraving_CrossStaffChordTests : public ::testing::Test
{
protected:
    static MasterScore* createMultiStaffScore(size_t numStaves)
    {
        MCursor cursor;
        cursor.setTimeSig(Fraction(4, 4));
        cursor.createScore(nullptr, u"cross_staff_chord_test");
        cursor.addPart(u"piano");

        MasterScore* score = cursor.score();
        Part* part = score->parts().front();
        for (size_t i = 1; i < numStaves; ++i) {
            Staff* staff = Factory::createStaff(part);
            score->insertStaff(staff, i);
            staff->setDefaultClefType(ClefTypeList(ClefType::F));
        }

        cursor.move(0, Fraction(0, 1));
        cursor.addKeySig(Key::C);
        cursor.addTimeSig(Fraction(4, 4));

        Measure* measure = score->firstMeasure();
        Segment* clefSeg = measure->getSegment(SegmentType::HeaderClef, Fraction(0, 1));
        for (size_t i = 0; i < numStaves; ++i) {
            Clef* clef = Factory::createClef(clefSeg);
            clef->setClefType(i == 0 ? ClefType::G : ClefType::F);
            clef->setTrack(i * VOICES);
            clefSeg->add(clef);
        }

        score->doLayout();
        return score;
    }

    static MasterScore* createPianoScore()
    {
        return createMultiStaffScore(2);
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

    static Note* findNoteByPitch(Chord* chord, int pitch)
    {
        for (Note* n : chord->notes()) {
            if (n->pitch() == pitch) {
                return n;
            }
        }
        return nullptr;
    }

    static std::string saveToXmlString(MasterScore* score, const muse::io::path_t& filePath)
    {
        if (!ScoreRW::saveScore(score, filePath)) {
            return {};
        }
        muse::ByteArray xmlBytes;
        if (!muse::io::File::readFile(filePath, xmlBytes)) {
            return {};
        }
        return std::string(reinterpret_cast<const char*>(xmlBytes.constData()), xmlBytes.size());
    }
};

TEST_F(Engraving_CrossStaffChordTests, noteVStaffIdxAndOrdering)
{
    MasterScore* score = createPianoScore();
    ASSERT_TRUE(score);

    Chord* chord = addChordWithPitches(score, 0, Fraction(0, 1), TDuration(DurationType::V_QUARTER), { 48, 67 });
    ASSERT_TRUE(chord);
    Note* noteC3 = findNoteByPitch(chord, 48);
    Note* noteG4 = findNoteByPitch(chord, 67);
    ASSERT_TRUE(noteC3 && noteG4);

    noteC3->setStaffMove(1);
    score->doLayout();

    EXPECT_EQ(chord->staffMove(), 0);
    EXPECT_EQ(chord->vStaffIdx(), 0u);
    EXPECT_TRUE(chord->hasCrossStaffNotes());
    EXPECT_EQ(noteG4->vStaffIdx(), 0u);
    EXPECT_EQ(noteC3->vStaffIdx(), 1u);
    EXPECT_EQ(noteG4->line(), 6);
    EXPECT_EQ(noteC3->line(), 5);
    EXPECT_EQ(chord->downNote(), noteC3);
    EXPECT_EQ(chord->upNote(), noteG4);

    const System* system = chord->measure()->system();
    ASSERT_TRUE(system);
    const double staff0Y = system->staffYpage(0);
    const double staff1Y = system->staffYpage(1);
    EXPECT_GT(staff1Y, staff0Y);
    EXPECT_NEAR(noteG4->pagePos().y(), staff0Y + noteG4->pos().y(), 0.01);
    EXPECT_NEAR(noteC3->pagePos().y(), staff1Y + noteC3->pos().y(), 0.01);

    const Page* page = system->page();
    ASSERT_TRUE(page);
    EXPECT_NEAR(noteC3->canvasPos().y(), page->y() + noteC3->pagePos().y(), 0.01);

    delete score;
}

TEST_F(Engraving_CrossStaffChordTests, noteByNoteFullMoveMatchesWholeChordMove)
{
    MasterScore* scoreA = createPianoScore();
    MasterScore* scoreB = createPianoScore();
    ASSERT_TRUE(scoreA && scoreB);

    Chord* chordA = addChordWithPitches(scoreA, 0, Fraction(0, 1), TDuration(DurationType::V_QUARTER), { 48, 67 });
    Chord* chordB = addChordWithPitches(scoreB, 0, Fraction(0, 1), TDuration(DurationType::V_QUARTER), { 48, 67 });
    ASSERT_TRUE(chordA && chordB);
    scoreA->doLayout();
    scoreB->doLayout();

    // Move notes one by one in scoreA
    Note* noteA1 = findNoteByPitch(chordA, 48);
    Note* noteA2 = findNoteByPitch(chordA, 67);
    scoreA->startCmd(TranslatableString::untranslatable("Move first note"));
    EditCrossStaff::moveDown(scoreA->transactionManager()->currentOrDummyTransaction(), scoreA, noteA1);
    scoreA->endCmd();
    EXPECT_TRUE(chordA->hasCrossStaffNotes());
    EXPECT_EQ(chordA->staffMove(), 0);

    scoreA->startCmd(TranslatableString::untranslatable("Move second note"));
    EditCrossStaff::moveDown(scoreA->transactionManager()->currentOrDummyTransaction(), scoreA, noteA2);
    scoreA->endCmd();

    // Move whole chord in scoreB
    scoreB->startCmd(TranslatableString::untranslatable("Move whole chord"));
    EditCrossStaff::moveDown(scoreB->transactionManager()->currentOrDummyTransaction(), scoreB, chordB);
    scoreB->endCmd();

    EXPECT_EQ(chordA->staffMove(), 1);
    EXPECT_EQ(chordB->staffMove(), 1);
    EXPECT_FALSE(chordA->hasCrossStaffNotes());
    EXPECT_FALSE(chordB->hasCrossStaffNotes());

    const std::string xmlA = saveToXmlString(scoreA, "crossstaffchord_notebynote.mscx");
    const std::string xmlB = saveToXmlString(scoreB, "crossstaffchord_wholechord.mscx");
    ASSERT_FALSE(xmlA.empty());
    ASSERT_FALSE(xmlB.empty());
    EXPECT_EQ(xmlA, xmlB);

    // Whole-chord ChangeChordStaffMove Undo from a cross-staff state restores per-note staffMove
    scoreA->undoRedo(true, nullptr); // back to {0, +1}
    EXPECT_TRUE(chordA->hasCrossStaffNotes());
    EXPECT_EQ(noteA1->staffMove(), 1);
    EXPECT_EQ(noteA2->staffMove(), 0);

    scoreA->startCmd(TranslatableString::untranslatable("Move cross-staff chord back up"));
    EditCrossStaff::moveUp(scoreA->transactionManager()->currentOrDummyTransaction(), scoreA, chordA);
    scoreA->endCmd();
    EXPECT_EQ(noteA1->staffMove(), 0);
    EXPECT_EQ(noteA2->staffMove(), 0);

    scoreA->undoRedo(true, nullptr);
    EXPECT_EQ(noteA1->staffMove(), 1);
    EXPECT_EQ(noteA2->staffMove(), 0);
    EXPECT_TRUE(chordA->hasCrossStaffNotes());

    delete scoreA;
    delete scoreB;
}

TEST_F(Engraving_CrossStaffChordTests, threeStaffCanonicalStaffMoveAndRoundTrip)
{
    MasterScore* score = createMultiStaffScore(3);
    ASSERT_TRUE(score);

    // Beat 1 on staff 0: notes moved to staff 1 (+1) and staff 2 (+2)
    Chord* chord1 = addChordWithPitches(score, 0, Fraction(0, 1), TDuration(DurationType::V_QUARTER), { 36, 48 });
    // Beat 2 on staff 1: notes moved to staff 0 (-1) and staff 2 (+1), leaving 0 notes on staff 1
    Chord* chord2 = addChordWithPitches(score, 4, Fraction(1, 4), TDuration(DurationType::V_QUARTER), { 36, 67 });
    ASSERT_TRUE(chord1 && chord2);

    findNoteByPitch(chord1, 48)->setStaffMove(1);
    findNoteByPitch(chord1, 36)->setStaffMove(2);

    findNoteByPitch(chord2, 67)->setStaffMove(-1);
    findNoteByPitch(chord2, 36)->setStaffMove(1);

    score->doLayout();

    EXPECT_EQ(chord1->staffMove(), 1);
    EXPECT_EQ(chord1->minVStaffIdx(), 1u);
    EXPECT_EQ(chord1->maxVStaffIdx(), 2u);
    EXPECT_TRUE(chord1->hasCrossStaffNotes());

    EXPECT_EQ(chord2->staffMove(), 0);
    EXPECT_EQ(chord2->minVStaffIdx(), 0u);
    EXPECT_EQ(chord2->maxVStaffIdx(), 2u);
    EXPECT_TRUE(chord2->hasCrossStaffNotes());
    ASSERT_TRUE(chord2->stem());
    EXPECT_FALSE(chord2->segment()->staffShape(0).empty());
    EXPECT_FALSE(chord2->segment()->staffShape(2).empty());

    const muse::io::path_t filePath = "crossstaffchord_threestaff.mscx";
    const std::string xml = saveToXmlString(score, filePath);
    ASSERT_FALSE(xml.empty());
    EXPECT_NE(xml.find("<staffMove>1</staffMove>"), std::string::npos);
    EXPECT_NE(xml.find("<staffMove>2</staffMove>"), std::string::npos);
    EXPECT_NE(xml.find("<staffMove>-1</staffMove>"), std::string::npos);
    EXPECT_EQ(xml.find("<staffMove>0</staffMove>"), std::string::npos);

    MasterScore* reloaded = ScoreRW::readScore(filePath, true);
    ASSERT_TRUE(reloaded);
    Measure* m = reloaded->firstMeasure();
    ASSERT_TRUE(m);
    Segment* seg1 = m->findSegment(SegmentType::ChordRest, Fraction(0, 1));
    Segment* seg2 = m->findSegment(SegmentType::ChordRest, Fraction(1, 4));
    ASSERT_TRUE(seg1 && seg2);

    Chord* r1 = toChord(seg1->element(0));
    Chord* r2 = toChord(seg2->element(4));
    ASSERT_TRUE(r1 && r2);
    EXPECT_EQ(r1->staffMove(), 1);
    EXPECT_EQ(findNoteByPitch(r1, 48)->staffMove(), 1);
    EXPECT_EQ(findNoteByPitch(r1, 36)->staffMove(), 2);

    EXPECT_EQ(r2->staffMove(), 0);
    EXPECT_EQ(findNoteByPitch(r2, 67)->staffMove(), -1);
    EXPECT_EQ(findNoteByPitch(r2, 36)->staffMove(), 1);

    delete reloaded;
    delete score;
}

TEST_F(Engraving_CrossStaffChordTests, autoStemDirectionAndAddIntervalInheritance)
{
    MasterScore* score = createPianoScore();
    ASSERT_TRUE(score);

    // Staff 0 chord moving a note down -> auto stem UP (toward source staff)
    Chord* downMoved = addChordWithPitches(score, 0, Fraction(0, 1), TDuration(DurationType::V_QUARTER), { 48, 72 });
    // Staff 1 chord moving a note up -> auto stem DOWN (toward source staff)
    Chord* upMoved = addChordWithPitches(score, 4, Fraction(1, 4), TDuration(DurationType::V_QUARTER), { 48, 67 });
    ASSERT_TRUE(downMoved && upMoved);

    Note* movedC3 = findNoteByPitch(downMoved, 48);
    movedC3->setStaffMove(1);
    findNoteByPitch(upMoved, 67)->setStaffMove(-1);
    score->doLayout();

    EXPECT_TRUE(downMoved->up());
    EXPECT_FALSE(upMoved->up());

    // Adding an interval above the moved note inherits its staffMove
    score->startCmd(TranslatableString::untranslatable("Add interval to moved note"));
    score->addInterval(3, { movedC3 });
    score->endCmd();

    ASSERT_EQ(downMoved->notes().size(), 3u);
    Note* addedE3 = findNoteByPitch(downMoved, 52);
    ASSERT_TRUE(addedE3);
    EXPECT_EQ(addedE3->staffMove(), 1);
    EXPECT_EQ(addedE3->vStaffIdx(), 1u);

    delete score;
}

TEST_F(Engraving_CrossStaffChordTests, crossStaffStemPiercingAndContinuousView)
{
    MasterScore* score = createPianoScore();
    ASSERT_TRUE(score);

    Chord* upChord = addChordWithPitches(score, 0, Fraction(0, 1), TDuration(DurationType::V_EIGHTH), { 48, 67 }, true);
    Chord* downChord = addChordWithPitches(score, 0, Fraction(1, 4), TDuration(DurationType::V_EIGHTH), { 48, 67 }, true);
    ASSERT_TRUE(upChord && downChord);

    findNoteByPitch(upChord, 48)->setStaffMove(1);
    upChord->setStemDirection(DirectionV::UP);

    findNoteByPitch(downChord, 48)->setStaffMove(1);
    downChord->setStemDirection(DirectionV::DOWN);

    score->doLayout();

    auto verifyStems = [&](const Chord* cUp, const Chord* cDown) {
        const System* system = cUp->measure()->system();
        ASSERT_TRUE(system);
        const double staffGap = system->staffYpage(1) - system->staffYpage(0);
        EXPECT_GT(staffGap, 0.0);

        const Stem* upStem = cUp->stem();
        ASSERT_TRUE(upStem);
        const double upStemP1Y = upStem->pagePos().y() + upStem->ldata()->line.p1().y();
        const double upStemP2Y = upStem->pagePos().y() + upStem->ldata()->line.p2().y();
        EXPECT_NEAR(upStemP1Y, cUp->downNote()->pagePos().y(), cUp->spatium());
        EXPECT_LT(upStemP2Y, cUp->upNote()->pagePos().y() - 1.5 * cUp->spatium());
        EXPECT_GT(upStem->length(), staffGap);

        const Hook* upHook = cUp->hook();
        ASSERT_TRUE(upHook);
        EXPECT_NEAR(upHook->pagePos().y(), upStemP2Y, cUp->spatium());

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

    verifyStems(upChord, downChord);

    const double staffGapWithCross = upChord->measure()->system()->staffYpage(1) - upChord->measure()->system()->staffYpage(0);
    EXPECT_LT(staffGapWithCross, 18.0 * upChord->spatium());

    // Destination staff outer skyline must include the downward stem tip / hook
    const System* sys = downChord->measure()->system();
    ASSERT_TRUE(sys);
    const double staff1SouthMax = sys->staff(1)->skyline().south().max();
    const double downNoteLocalY = downChord->downNote()->pos().y();
    EXPECT_GT(staff1SouthMax, downNoteLocalY + 1.5 * downChord->spatium());

    score->setLayoutMode(LayoutMode::LINE);
    score->doLayout();
    verifyStems(upChord, downChord);

    delete score;
}

TEST_F(Engraving_CrossStaffChordTests, crossStaffBeamValidGapsFlipAndDrag)
{
    // 2-staff: {0} + {0, +1} must never allow crossStaffIdx == 1 (piercing BETWEEN)
    MasterScore* score = createPianoScore();
    ASSERT_TRUE(score);

    Chord* c1 = addChordWithPitches(score, 0, Fraction(0, 1), TDuration(DurationType::V_EIGHTH), { 69 });
    Chord* c2 = addChordWithPitches(score, 0, Fraction(1, 8), TDuration(DurationType::V_EIGHTH), { 48, 67 });
    ASSERT_TRUE(c1 && c2);
    findNoteByPitch(c2, 48)->setStaffMove(1);
    score->doLayout();

    Beam* beam = c1->beam();
    ASSERT_TRUE(beam);
    EXPECT_FALSE(beam->isValidCrossStaffIdx(1));
    EXPECT_TRUE(beam->isValidCrossStaffIdx(0));
    EXPECT_TRUE(beam->isValidCrossStaffIdx(2));
    EXPECT_EQ(beam->crossStaffIdx(), 0);
    EXPECT_TRUE(c1->up());
    EXPECT_TRUE(c2->up());

    // X-key flip cycles 0 -> 2 -> 0 (skipping invalid gap 1)
    score->select(beam);
    score->startCmd(TranslatableString::untranslatable("Flip cross-staff beam"));
    Flip::flip(score->transactionManager()->currentOrDummyTransaction(), score);
    score->endCmd();
    EXPECT_EQ(beam->crossStaffIdx(), 2);
    EXPECT_FALSE(c1->up());
    EXPECT_FALSE(c2->up());
    const double staffGap = c2->measure()->system()->staffYpage(1) - c2->measure()->system()->staffYpage(0);
    EXPECT_GT(c2->stem()->length(), staffGap);

    score->startCmd(TranslatableString::untranslatable("Flip cross-staff beam back"));
    Flip::flip(score->transactionManager()->currentOrDummyTransaction(), score);
    score->endCmd();
    EXPECT_EQ(beam->crossStaffIdx(), 0);
    EXPECT_TRUE(c1->up());
    EXPECT_TRUE(c2->up());

    // Dragging the beam past the lower note flips both chords to stem-down without snapping back
    const double draggedY = staffGap + 8.0 * c2->spatium();
    ASSERT_FALSE(beam->beamFragments().empty());
    beam->setUserModified(true);
    beam->beamFragments().front()->py1[beam->directionIdx()] = draggedY;
    beam->beamFragments().front()->py2[beam->directionIdx()] = draggedY;
    score->doLayout();

    EXPECT_FALSE(c1->up());
    EXPECT_FALSE(c2->up());
    EXPECT_GT(c2->stem()->length(), staffGap);
    const double c2StemBotY = c2->stem()->pagePos().y() + c2->stem()->ldata()->line.p2().y();
    EXPECT_GT(c2StemBotY, c2->downNote()->pagePos().y() + c2->spatium());

    delete score;

    // 3-staff: {0} + {+1, +2} permits {0, 1, 3} and forbids only 2
    MasterScore* score3 = createMultiStaffScore(3);
    ASSERT_TRUE(score3);
    Chord* t1 = addChordWithPitches(score3, 0, Fraction(0, 1), TDuration(DurationType::V_EIGHTH), { 67 });
    Chord* t2 = addChordWithPitches(score3, 0, Fraction(1, 8), TDuration(DurationType::V_EIGHTH), { 36, 48 });
    ASSERT_TRUE(t1 && t2);
    findNoteByPitch(t2, 48)->setStaffMove(1);
    findNoteByPitch(t2, 36)->setStaffMove(2);
    score3->doLayout();

    Beam* beam3 = t1->beam();
    ASSERT_TRUE(beam3);
    EXPECT_TRUE(beam3->isValidCrossStaffIdx(0));
    EXPECT_TRUE(beam3->isValidCrossStaffIdx(1));
    EXPECT_FALSE(beam3->isValidCrossStaffIdx(2));
    EXPECT_TRUE(beam3->isValidCrossStaffIdx(3));
    EXPECT_EQ(beam3->crossStaffIdx(), 1); // BETWEEN staff 0 and staff 1 does not pierce t2

    score3->select(beam3);
    score3->startCmd(TranslatableString::untranslatable("Flip 3-staff beam 1"));
    Flip::flip(score3->transactionManager()->currentOrDummyTransaction(), score3);
    score3->endCmd();
    EXPECT_EQ(beam3->crossStaffIdx(), 3); // skips invalid 2

    score3->startCmd(TranslatableString::untranslatable("Flip 3-staff beam 2"));
    Flip::flip(score3->transactionManager()->currentOrDummyTransaction(), score3);
    score3->endCmd();
    EXPECT_EQ(beam3->crossStaffIdx(), 0);

    score3->startCmd(TranslatableString::untranslatable("Flip 3-staff beam 3"));
    Flip::flip(score3->transactionManager()->currentOrDummyTransaction(), score3);
    score3->endCmd();
    EXPECT_EQ(beam3->crossStaffIdx(), 1);

    delete score3;
}

TEST_F(Engraving_CrossStaffChordTests, destinationStaffMultiVoiceCollisionAvoidance)
{
    MasterScore* score = createPianoScore();
    ASSERT_TRUE(score);

    // Staff 0 cross-staff chord (stem UP) with G3 (55) moved to staff 1
    Chord* crossChord = addChordWithPitches(score, 0, Fraction(0, 1), TDuration(DurationType::V_QUARTER), { 55, 67 });
    // Staff 1 voice 1 has a colliding stem-DOWN F3 (53) at the same tick
    Chord* bassChord = addChordWithPitches(score, 4, Fraction(0, 1), TDuration(DurationType::V_QUARTER), { 53 });
    ASSERT_TRUE(crossChord && bassChord);

    Note* movedG3 = findNoteByPitch(crossChord, 55);
    Note* trebleG4 = findNoteByPitch(crossChord, 67);
    Note* bassF3 = findNoteByPitch(bassChord, 53);
    ASSERT_TRUE(movedG3 && trebleG4 && bassF3);

    movedG3->setStaffMove(1);
    bassChord->setStemDirection(DirectionV::DOWN);
    score->doLayout();

    // Notes on staff 1 must be horizontally separated to avoid collision
    EXPECT_GT(std::abs(bassF3->pagePos().x() - movedG3->pagePos().x()), 0.5 * crossChord->spatium());
    // Cross-staff chord keeps a single vertical stem with all notes aligned
    EXPECT_NEAR(movedG3->pagePos().x(), trebleG4->pagePos().x(), 0.01);

    delete score;
}

TEST_F(Engraving_CrossStaffChordTests, perStaffDotPosXWithMirroredSecond)
{
    MasterScore* score = createPianoScore();
    ASSERT_TRUE(score);

    // Dotted chord on staff 0: F4+G4 second on staff 0 (triggers mirror) + single C3 on staff 1
    TDuration dottedQuarter(DurationType::V_QUARTER);
    dottedQuarter.setDots(1);
    Chord* chord = addChordWithPitches(score, 0, Fraction(0, 1), dottedQuarter, { 48, 65, 67 });
    ASSERT_TRUE(chord);
    Note* noteC3 = findNoteByPitch(chord, 48);
    Note* noteF4 = findNoteByPitch(chord, 65);
    Note* noteG4 = findNoteByPitch(chord, 67);
    ASSERT_TRUE(noteC3 && noteF4 && noteG4);

    noteC3->setStaffMove(1);
    chord->setStemDirection(DirectionV::UP);
    score->doLayout();

    EXPECT_NE(noteF4->ldata()->mirror(), noteG4->ldata()->mirror());
    EXPECT_FALSE(noteC3->ldata()->mirror());
    EXPECT_GT(chord->dotPosX(0), chord->dotPosX(1));

    // Verify dots clear noteheads on their respective staves
    ASSERT_FALSE(noteF4->dots().empty());
    ASSERT_FALSE(noteG4->dots().empty());
    ASSERT_FALSE(noteC3->dots().empty());
    const double maxStaff0Right = std::max(noteF4->pos().x() + noteF4->bboxRightPos(),
                                           noteG4->pos().x() + noteG4->bboxRightPos());
    EXPECT_GT(noteF4->pos().x() + noteF4->dots().front()->pos().x(), maxStaff0Right);
    EXPECT_GT(noteC3->pos().x() + noteC3->dots().front()->pos().x(), noteC3->pos().x() + noteC3->bboxRightPos());

    delete score;
}

TEST_F(Engraving_CrossStaffChordTests, crossStaffNoteheadParentheses)
{
    MasterScore* score = createPianoScore();
    ASSERT_TRUE(score);

    Chord* chord = addChordWithPitches(score, 0, Fraction(0, 1), TDuration(DurationType::V_QUARTER), { 48, 67 });
    ASSERT_TRUE(chord);
    Note* noteC3 = findNoteByPitch(chord, 48);
    Note* noteG4 = findNoteByPitch(chord, 67);
    ASSERT_TRUE(noteC3 && noteG4);

    noteC3->setStaffMove(1);
    score->doLayout();

    score->startCmd(TranslatableString::untranslatable("Add parentheses to cross-staff chord"));
    EditChord::addChordParentheses(chord, { noteC3, noteG4 });
    score->endCmd();

    ASSERT_EQ(chord->noteParentheses().size(), 2u);

    const NoteParenthesisInfo* c3Info = chord->findNoteParenthesisInfo(noteC3);
    const NoteParenthesisInfo* g4Info = chord->findNoteParenthesisInfo(noteG4);
    ASSERT_TRUE(c3Info && g4Info);
    EXPECT_NE(c3Info, g4Info);

    EXPECT_EQ(c3Info->leftParen()->vStaffIdx(), 1u);
    EXPECT_EQ(c3Info->rightParen()->vStaffIdx(), 1u);
    EXPECT_EQ(g4Info->leftParen()->vStaffIdx(), 0u);
    EXPECT_EQ(g4Info->rightParen()->vStaffIdx(), 0u);

    EXPECT_NEAR(c3Info->leftParen()->pageBoundingRect().center().y(), noteC3->pageBoundingRect().center().y(), chord->spatium());
    EXPECT_NEAR(g4Info->leftParen()->pageBoundingRect().center().y(), noteG4->pageBoundingRect().center().y(), chord->spatium());

    Page* page = score->pages().at(0);
    ASSERT_TRUE(page);
    ASSERT_FALSE(c3Info->leftParen()->shape().elements().empty());
    const PointF leftParenStrokePoint = c3Info->leftParen()->shape().elements().front().center() + c3Info->leftParen()->pagePos();
    std::vector<EngravingItem*> hit = page->items(leftParenStrokePoint);
    EXPECT_TRUE(muse::contains(hit, static_cast<EngravingItem*>(c3Info->leftParen())));

    const PointF wrongStaffPoint(leftParenStrokePoint.x(), leftParenStrokePoint.y() - chord->staffYDelta(1));
    std::vector<EngravingItem*> wrongHit = page->items(wrongStaffPoint);
    EXPECT_FALSE(muse::contains(wrongHit, static_cast<EngravingItem*>(c3Info->leftParen())));

    delete score;
}

TEST_F(Engraving_CrossStaffChordTests, crossStaffTieCreationAndLayout)
{
    MasterScore* score = createPianoScore();
    ASSERT_TRUE(score);

    Chord* chord = addChordWithPitches(score, 0, Fraction(0, 1), TDuration(DurationType::V_QUARTER), { 48, 67 });
    ASSERT_TRUE(chord);
    // Fill remaining beats of the 4/4 measure with a chord so EditTie can create or tie into beat 2
    Chord* beat2 = addChordWithPitches(score, 0, Fraction(1, 4), TDuration(DurationType::V_QUARTER), { 67 });
    Chord* beat3 = addChordWithPitches(score, 0, Fraction(2, 4), TDuration(DurationType::V_HALF), { 67 });
    ASSERT_TRUE(beat2 && beat3);

    Note* noteC3 = findNoteByPitch(chord, 48);
    ASSERT_TRUE(noteC3);
    noteC3->setStaffMove(1);
    score->doLayout();

    score->select(noteC3);
    score->inputState().setDuration(DurationType::V_QUARTER);
    EditTie::cmdAddTie(score);

    Tie* tie = noteC3->tieFor();
    ASSERT_TRUE(tie);
    Note* endNote = tie->endNote();
    ASSERT_TRUE(endNote);
    EXPECT_EQ(endNote->staffMove(), 1);
    EXPECT_EQ(endNote->vStaffIdx(), 1u);

    ASSERT_FALSE(tie->spannerSegments().empty());
    TieSegment* tieSeg = tie->frontSegment();
    ASSERT_TRUE(tieSeg);
    EXPECT_NEAR(tieSeg->pageBoundingRect().center().y(), noteC3->pageBoundingRect().center().y(), 1.5 * chord->spatium());

    delete score;
}

TEST_F(Engraving_CrossStaffChordTests, crossStaffArpeggioAndArticulationsPass2)
{
    MasterScore* score = createPianoScore();
    ASSERT_TRUE(score);

    // Beat 1 on staff 1: lower-staff chord moving G4 up to staff 0, with an Arpeggio
    Chord* arpChord = addChordWithPitches(score, 4, Fraction(0, 1), TDuration(DurationType::V_QUARTER), { 48, 67 });
    ASSERT_TRUE(arpChord);
    Note* arpG4 = findNoteByPitch(arpChord, 67);
    ASSERT_TRUE(arpG4);
    arpG4->setStaffMove(-1);

    Arpeggio* arp = Factory::createArpeggio(arpChord);
    arp->setTrack(arpChord->track());
    arpChord->add(arp);

    // Beat 2 on staff 0: cross-staff chord {0, +1} with stem UP and staccato + accent below (staff 1)
    Chord* articChord = addChordWithPitches(score, 0, Fraction(1, 4), TDuration(DurationType::V_QUARTER), { 48, 67 });
    ASSERT_TRUE(articChord);
    Note* articC3 = findNoteByPitch(articChord, 48);
    articC3->setStaffMove(1);
    articChord->setStemDirection(DirectionV::UP);

    Articulation* stacc = Factory::createArticulation(articChord);
    stacc->setSymId(SymId::articStaccatoBelow);
    stacc->setTrack(articChord->track());
    articChord->add(stacc);

    Articulation* accent = Factory::createArticulation(articChord);
    accent->setSymId(SymId::articAccentBelow);
    accent->setTrack(articChord->track());
    articChord->add(accent);

    score->doLayout();

    // Arpeggio starts near upNote on staff 0 and spans down to downNote on staff 1
    EXPECT_TRUE(arp->crossStaff());
    const double staffGap = arpChord->measure()->system()->staffYpage(1) - arpChord->measure()->system()->staffYpage(0);
    EXPECT_NEAR(arp->pagePos().y(), arpG4->pagePos().y() - arpG4->headHeight() * 0.5, arpChord->spatium());
    EXPECT_GT(arp->height(), staffGap);

    // Articulations sit below downNote on staff 1 and register on staff 1's south skyline
    EXPECT_FALSE(stacc->up());
    EXPECT_FALSE(accent->up());
    EXPECT_GT(stacc->pagePos().y(), articC3->pagePos().y());
    EXPECT_GT(accent->pagePos().y(), stacc->pagePos().y());

    const System* sys = articChord->measure()->system();
    ASSERT_TRUE(sys);
    EXPECT_LT(sys->staff(0)->skyline().south().max(), staffGap * 0.6);
    EXPECT_GT(sys->staff(1)->skyline().south().max(), articC3->pos().y() + articChord->spatium());

    delete score;
}

TEST_F(Engraving_CrossStaffChordTests, ledgerLinesAccidentalsAndHitTesting)
{
    MasterScore* score = createPianoScore();
    ASSERT_TRUE(score);

    Chord* chord1 = addChordWithPitches(score, 0, Fraction(0, 1), TDuration(DurationType::V_QUARTER), { 40, 42, 61 });
    Chord* chord2 = addChordWithPitches(score, 4, Fraction(1, 4), TDuration(DurationType::V_QUARTER), { 42 });
    ASSERT_TRUE(chord1 && chord2);

    Note* noteE2 = findNoteByPitch(chord1, 40);
    Note* noteFs2 = findNoteByPitch(chord1, 42);
    Note* noteCs4 = findNoteByPitch(chord1, 61);
    Note* secondFs2 = findNoteByPitch(chord2, 42);

    noteE2->setStaffMove(1);
    noteFs2->setStaffMove(1);
    score->doLayout();

    int staff0Ledgers = 0;
    int staff1Ledgers = 0;
    const System* system = chord1->measure()->system();
    ASSERT_TRUE(system);
    for (const LedgerLine* ll : chord1->ledgerLines()) {
        if (ll->vStaffIdx() == 0) {
            ++staff0Ledgers;
            EXPECT_NEAR(ll->pagePos().y(), system->staffYpage(0) + ll->pos().y(), 0.01);
        } else if (ll->vStaffIdx() == 1) {
            ++staff1Ledgers;
            EXPECT_NEAR(ll->pagePos().y(), system->staffYpage(1) + ll->pos().y(), 0.01);
        }
    }
    EXPECT_GE(staff0Ledgers, 1);
    EXPECT_GE(staff1Ledgers, 1);

    ASSERT_TRUE(noteCs4->accidental());
    ASSERT_TRUE(noteFs2->accidental());
    EXPECT_EQ(secondFs2->accidental(), nullptr);
    EXPECT_NEAR(noteFs2->accidental()->pagePos().y(), noteFs2->pagePos().y(), 0.01);

    Page* page = score->pages().at(0);
    ASSERT_TRUE(page);
    const PointF fs2Center = noteFs2->pageBoundingRect().center();
    std::vector<EngravingItem*> hitAtFs2 = page->items(fs2Center);
    EXPECT_TRUE(muse::contains(hitAtFs2, static_cast<EngravingItem*>(noteFs2)));
    EXPECT_FALSE(muse::contains(hitAtFs2, static_cast<EngravingItem*>(noteCs4)));

    const PointF wrongStaffPoint(fs2Center.x(), chord1->pagePos().y() + noteFs2->pos().y());
    std::vector<EngravingItem*> hitAtWrongStaff = page->items(wrongStaffPoint);
    EXPECT_FALSE(muse::contains(hitAtWrongStaff, static_cast<EngravingItem*>(noteFs2)));

    delete score;
}

TEST_F(Engraving_CrossStaffChordTests, singleStaffExcerptAndPasteSafety)
{
    MasterScore* srcScore = createPianoScore();
    ASSERT_TRUE(srcScore);

    Chord* chord = addChordWithPitches(srcScore, 0, Fraction(0, 1), TDuration(DurationType::V_WHOLE), { 48, 67 });
    ASSERT_TRUE(chord);
    findNoteByPitch(chord, 48)->setStaffMove(1);
    srcScore->doLayout();

    // 1. Copy cross-staff chord from 2-staff score and paste into 1-staff score
    Measure* srcMeasure = srcScore->firstMeasure();
    srcScore->select(srcMeasure, SelectType::RANGE, 0);
    ASSERT_TRUE(srcScore->selection().canCopy());
    String mimeType = srcScore->selection().mimeType();
    QMimeData mimeData;
    mimeData.setData(mimeType, srcScore->selection().mimeData().toQByteArray());

    MasterScore* singleStaffScore = createMultiStaffScore(1);
    ASSERT_TRUE(singleStaffScore);
    Chord* dstPlaceholder = addChordWithPitches(singleStaffScore, 0, Fraction(0, 1), TDuration(DurationType::V_WHOLE), { 60 });
    ASSERT_TRUE(dstPlaceholder);
    singleStaffScore->doLayout();

    Measure* dstMeasure = singleStaffScore->firstMeasure();
    ASSERT_TRUE(dstMeasure->first(SegmentType::ChordRest));
    ASSERT_TRUE(dstMeasure->first(SegmentType::ChordRest)->element(0));
    singleStaffScore->select(dstMeasure->first(SegmentType::ChordRest)->element(0));

    singleStaffScore->startCmd(TranslatableString::untranslatable("Paste cross-staff chord into single staff"));
    QMimeDataAdapter ma(&mimeData);
    Paste::paste(singleStaffScore->transactionManager()->currentOrDummyTransaction(), singleStaffScore, &ma, 0);
    singleStaffScore->endCmd();

    Chord* pastedChord = toChord(dstMeasure->first(SegmentType::ChordRest)->element(0));
    ASSERT_TRUE(pastedChord);
    for (const Note* n : pastedChord->notes()) {
        EXPECT_EQ(n->staffMove(), 0);
        EXPECT_EQ(n->storedStaffMove(), 0);
        EXPECT_EQ(n->vStaffIdx(), 0u);
    }

    // 2. Single-staff excerpt must clamp cross-staff note safely to staff 0
    Score* excerptScore = srcScore->createScore();
    ASSERT_TRUE(excerptScore);
    Excerpt* ex = new Excerpt(srcScore);
    ex->setExcerptScore(excerptScore);
    excerptScore->setExcerpt(ex);
    srcScore->excerpts().push_back(ex);
    ex->setName(u"Right Hand");
    ex->setParts({ srcScore->parts().front() });
    Excerpt::createExcerpt(ex);
    ASSERT_EQ(excerptScore->nstaves(), 2u);
    excerptScore->staff(1)->setVisible(false);
    excerptScore->doLayout();

    Chord* exChord = toChord(excerptScore->firstMeasure()->first(SegmentType::ChordRest)->element(0));
    ASSERT_TRUE(exChord);
    Note* exC3 = findNoteByPitch(exChord, 48);
    ASSERT_TRUE(exC3);
    EXPECT_EQ(exC3->vStaffIdx(), 0u);
    EXPECT_EQ(exC3->staffMove(), 0);
    EXPECT_EQ(exC3->storedStaffMove(), 1);

    delete singleStaffScore;
    delete srcScore;
}

TEST_F(Engraving_CrossStaffChordTests, threeStaffCrossChordBeamDirectionAndNonPiercing)
{
    // 3-staff score (Treble, Treble, Bass), middle staff has C4 + {G5(-1), G3(+1)} beamed.
    // Beam direction must agree with chord stem direction and never pierce between G5 and G3.
    MasterScore* score = createMultiStaffScore(3);
    ASSERT_TRUE(score);

    Measure* m = score->firstMeasure();
    Segment* clefSeg = m->findSegment(SegmentType::HeaderClef, Fraction(0, 1));
    ASSERT_TRUE(clefSeg);
    if (EngravingItem* clefEl = clefSeg->element(4)) {
        toClef(clefEl)->setClefType(ClefType::G);
    }
    score->staff(1)->setDefaultClefType(ClefTypeList(ClefType::G));

    Chord* c1 = addChordWithPitches(score, 4, Fraction(0, 1), TDuration(DurationType::V_EIGHTH), { 60 });
    Chord* c2 = addChordWithPitches(score, 4, Fraction(1, 8), TDuration(DurationType::V_EIGHTH), { 55, 79 });
    ASSERT_TRUE(c1 && c2);
    c1->setBeamMode(BeamMode::BEGIN);
    c2->setBeamMode(BeamMode::MID);

    Note* nG5 = findNoteByPitch(c2, 79);
    Note* nG3 = findNoteByPitch(c2, 55);
    ASSERT_TRUE(nG5 && nG3);
    nG5->setStaffMove(-1);
    nG3->setStaffMove(1);
    score->doLayout();

    Beam* beam = c1->beam();
    ASSERT_TRUE(beam);
    EXPECT_EQ(beam, c2->beam());
    EXPECT_EQ(beam->up(), c1->up());
    EXPECT_EQ(beam->up(), c2->up());
    EXPECT_TRUE(beam->isValidCrossStaffIdx(beam->crossStaffIdx()));
    EXPECT_NE(beam->crossStaffIdx(), 0);
    EXPECT_NE(beam->crossStaffIdx(), 1);

    ASSERT_FALSE(beam->beamSegments().empty());
    const double beamPageY = beam->pagePos().y() + beam->beamSegments().front()->line.p1().y();
    const double g5PageY = nG5->pagePos().y();
    const double g3PageY = nG3->pagePos().y();
    if (beam->up()) {
        EXPECT_LT(beamPageY, g5PageY);
    } else {
        EXPECT_GT(beamPageY, g3PageY);
    }

    delete score;
}

TEST_F(Engraving_CrossStaffChordTests, destinationStaffSkylineRegistersCrossChordAndBeam)
{
    // Destination staff skyline must contain cross-staff chord notes, outer stem, and BELOW beam.
    MasterScore* score = createPianoScore();
    ASSERT_TRUE(score);

    Chord* c1 = addChordWithPitches(score, 0, Fraction(0, 1), TDuration(DurationType::V_EIGHTH), { 43, 67 });
    Chord* c2 = addChordWithPitches(score, 0, Fraction(1, 8), TDuration(DurationType::V_EIGHTH), { 41, 69 });
    ASSERT_TRUE(c1 && c2);
    c1->setBeamMode(BeamMode::BEGIN);
    c2->setBeamMode(BeamMode::MID);
    Note* nG2 = findNoteByPitch(c1, 43);
    Note* nF2 = findNoteByPitch(c2, 41);
    ASSERT_TRUE(nG2 && nF2);
    nG2->setStaffMove(1);
    nF2->setStaffMove(1);

    // Force beam BELOW staff 1 so both notes and beam protrude below staff 1
    score->doLayout();
    Beam* beam = c1->beam();
    ASSERT_TRUE(beam);
    score->deselectAll();
    score->select(beam);
    score->startCmd(TranslatableString::untranslatable("Flip beam below"));
    Flip::flip(score->transactionManager()->currentOrDummyTransaction(), score);
    score->endCmd();
    score->doLayout();

    System* system = c1->measure()->system();
    ASSERT_TRUE(system);
    ASSERT_GE(system->staves().size(), 2u);
    const Skyline& staff1Sky = system->staff(1)->skyline();
    ASSERT_FALSE(staff1Sky.south().elements().empty());

    // Add a dynamic below staff 1 at beat 0; autoplace must clear the cross-staff note/stem/beam
    Segment* seg = c1->segment();
    Dynamic* dyn = Factory::createDynamic(seg);
    dyn->setDynamicType(DynamicType::F);
    dyn->setTrack(4); // staff 1
    dyn->setPlacement(PlacementV::BELOW);
    seg->add(dyn);
    score->doLayout();

    system = c1->measure()->system();
    ASSERT_TRUE(system);
    const double g2BottomPageY = nG2->pageBoundingRect().bottom();
    EXPECT_GT(dyn->pageBoundingRect().top(), g2BottomPageY - 0.5);

    // Also verify staff 1 south skyline contains an entry below G2's staff-local Y
    double maxSouthY = -1e9;
    for (const ShapeElement& el : system->staff(1)->skyline().south().elements()) {
        maxSouthY = std::max(maxSouthY, el.bottom());
    }
    EXPECT_GT(maxSouthY, nG2->pos().y());

    delete score;
}

TEST_F(Engraving_CrossStaffChordTests, crossStaffTiesResolveCollisionsPerStaff)
{
    // Ties on different staves of a cross-staff chord must not collide with each other,
    // while ties on the same staff stay cleanly on that staff.
    MasterScore* baselineScore = createPianoScore();
    ASSERT_TRUE(baselineScore);
    Chord* b1 = addChordWithPitches(baselineScore, 0, Fraction(0, 1), TDuration(DurationType::V_QUARTER), { 67 });
    Chord* b2 = addChordWithPitches(baselineScore, 0, Fraction(1, 4), TDuration(DurationType::V_QUARTER), { 67 });
    ASSERT_TRUE(b1 && b2);
    Tie* baseTie = Factory::createTie(b1->notes().front());
    baseTie->setStartNote(b1->notes().front());
    baseTie->setEndNote(b2->notes().front());
    baseTie->setTrack(0);
    b1->notes().front()->setTieFor(baseTie);
    b2->notes().front()->setTieBack(baseTie);
    baselineScore->doLayout();

    MasterScore* crossScore = createPianoScore();
    ASSERT_TRUE(crossScore);
    // G4 (staff 0 line 6) and B2 (staff 1 line 6 — identical local line on different staves)
    Chord* c1 = addChordWithPitches(crossScore, 0, Fraction(0, 1), TDuration(DurationType::V_QUARTER), { 47, 67 });
    Chord* c2 = addChordWithPitches(crossScore, 0, Fraction(1, 4), TDuration(DurationType::V_QUARTER), { 47, 67 });
    ASSERT_TRUE(c1 && c2);
    Note* c1B2 = findNoteByPitch(c1, 47);
    Note* c2B2 = findNoteByPitch(c2, 47);
    Note* c1G4 = findNoteByPitch(c1, 67);
    Note* c2G4 = findNoteByPitch(c2, 67);
    ASSERT_TRUE(c1B2 && c2B2 && c1G4 && c2G4);
    c1B2->setStaffMove(1);
    c2B2->setStaffMove(1);

    Tie* tieG4 = Factory::createTie(c1G4);
    tieG4->setStartNote(c1G4);
    tieG4->setEndNote(c2G4);
    tieG4->setTrack(0);
    c1G4->setTieFor(tieG4);
    c2G4->setTieBack(tieG4);

    Tie* tieB2 = Factory::createTie(c1B2);
    tieB2->setStartNote(c1B2);
    tieB2->setEndNote(c2B2);
    tieB2->setTrack(0);
    c1B2->setTieFor(tieB2);
    c2B2->setTieBack(tieB2);

    crossScore->doLayout();

    ASSERT_FALSE(baseTie->segmentsEmpty());
    ASSERT_FALSE(tieG4->segmentsEmpty());
    ASSERT_FALSE(tieB2->segmentsEmpty());

    // Staff 0 tie must not be pushed away by the staff 1 tie
    const double baseTieTop = toTieSegment(baseTie->frontSegment())->ldata()->bbox().top();
    const double crossTieG4Top = toTieSegment(tieG4->frontSegment())->ldata()->bbox().top();
    EXPECT_NEAR(crossTieG4Top, baseTieTop, 0.5);

    // Staff 1 tie must remain near B2 on staff 1
    const double tieB2PageY = tieB2->frontSegment()->pageBoundingRect().center().y();
    EXPECT_NEAR(tieB2PageY, c1B2->pagePos().y(), 2.5 * crossScore->style().spatium());

    delete baselineScore;
    delete crossScore;
}

TEST_F(Engraving_CrossStaffChordTests, barlineSplitAndRepeatPreserveNoteStaffMove)
{
    // Barline split via changeCRlen (Score::addChord), NoteInput::repeatChord, and Paste::repeatListSelection
    MasterScore* score = createPianoScore();
    ASSERT_TRUE(score);
    score->appendMeasures(2);
    score->doLayout();

    // Place a quarter cross-staff chord at beat 3 (tick 3/4) of measure 1, then lengthen to half note across barline
    Chord* cBeat3 = addChordWithPitches(score, 0, Fraction(3, 4), TDuration(DurationType::V_QUARTER), { 48, 67 });
    ASSERT_TRUE(cBeat3);
    findNoteByPitch(cBeat3, 48)->setStaffMove(1);
    score->doLayout();

    score->startCmd(TranslatableString::untranslatable("Lengthen across barline"));
    score->changeCRlen(cBeat3, DurationType::V_HALF);
    score->endCmd();
    score->doLayout();

    Measure* m2 = score->firstMeasure()->nextMeasure();
    ASSERT_TRUE(m2);
    Chord* splitChord = m2->findChord(Fraction(4, 4), 0);
    ASSERT_TRUE(splitChord);
    Note* splitC3 = findNoteByPitch(splitChord, 48);
    Note* splitG4 = findNoteByPitch(splitChord, 67);
    ASSERT_TRUE(splitC3 && splitG4);
    EXPECT_EQ(splitC3->staffMove(), 1);
    EXPECT_EQ(splitG4->staffMove(), 0);

    // NoteInput::repeatChord at tick 5/4 in measure 2
    score->inputState().setTrack(0);
    score->inputState().setDuration(TDuration(DurationType::V_QUARTER));
    score->inputState().setSegment(m2->getSegment(SegmentType::ChordRest, Fraction(5, 4)));
    score->startCmd(TranslatableString::untranslatable("Repeat chord in note input"));
    NoteInput::repeatChord(score->transactionManager()->currentOrDummyTransaction(), score, splitChord);
    score->endCmd();
    score->doLayout();

    Chord* repeatedChord1 = m2->findChord(Fraction(5, 4), 0);
    ASSERT_TRUE(repeatedChord1);
    ASSERT_TRUE(findNoteByPitch(repeatedChord1, 48));
    ASSERT_TRUE(findNoteByPitch(repeatedChord1, 67));
    EXPECT_EQ(findNoteByPitch(repeatedChord1, 48)->staffMove(), 1);
    EXPECT_EQ(findNoteByPitch(repeatedChord1, 67)->staffMove(), 0);

    // Paste::repeatListSelection in normal mode
    score->deselectAll();
    score->select(findNoteByPitch(repeatedChord1, 48), SelectType::ADD);
    score->select(findNoteByPitch(repeatedChord1, 67), SelectType::ADD);
    score->startCmd(TranslatableString::untranslatable("Repeat selection in normal mode"));
    Paste::repeatListSelection(score->transactionManager()->currentOrDummyTransaction(), score);
    score->endCmd();
    score->doLayout();

    Chord* repeatedChord2 = m2->findChord(Fraction(6, 4), 0);
    ASSERT_TRUE(repeatedChord2);
    ASSERT_TRUE(findNoteByPitch(repeatedChord2, 48));
    ASSERT_TRUE(findNoteByPitch(repeatedChord2, 67));
    EXPECT_EQ(findNoteByPitch(repeatedChord2, 48)->staffMove(), 1);
    EXPECT_EQ(findNoteByPitch(repeatedChord2, 67)->staffMove(), 0);

    delete score;
}

TEST_F(Engraving_CrossStaffChordTests, voiceCrossingWholeMoveUndoAndThreeStaffShift)
{
    // Voice-crossing chord (C4 on staff 0, G4 on staff 1) whole-move + Undo must not swap notes
    MasterScore* score2 = createPianoScore();
    ASSERT_TRUE(score2);

    Chord* vcChord = addChordWithPitches(score2, 0, Fraction(0, 1), TDuration(DurationType::V_QUARTER), { 60, 67 });
    ASSERT_TRUE(vcChord);
    Note* nC4 = findNoteByPitch(vcChord, 60);
    Note* nG4 = findNoteByPitch(vcChord, 67);
    ASSERT_TRUE(nC4 && nG4);
    nG4->setStaffMove(1);
    score2->doLayout();

    score2->startCmd(TranslatableString::untranslatable("Whole move down voice-crossing chord"));
    EditCrossStaff::moveDown(score2->transactionManager()->currentOrDummyTransaction(), score2, toChordRest(vcChord));
    score2->endCmd();
    score2->doLayout();

    EXPECT_EQ(nC4->staffMove(), 1);
    EXPECT_EQ(nG4->staffMove(), 1);

    score2->undoRedo(true, nullptr);
    score2->doLayout();

    EXPECT_EQ(nC4->staffMove(), 0);
    EXPECT_EQ(nG4->staffMove(), 1);

    delete score2;

    // 3-staff middle staff {0, +1} whole-move up must shift individually to {-1, 0}
    MasterScore* score3 = createMultiStaffScore(3);
    ASSERT_TRUE(score3);

    Chord* ch3 = addChordWithPitches(score3, 4, Fraction(0, 1), TDuration(DurationType::V_QUARTER), { 43, 60 });
    ASSERT_TRUE(ch3);
    Note* nG2 = findNoteByPitch(ch3, 43);
    Note* nC4Mid = findNoteByPitch(ch3, 60);
    ASSERT_TRUE(nG2 && nC4Mid);
    nG2->setStaffMove(1);
    score3->doLayout();

    score3->startCmd(TranslatableString::untranslatable("Move 3-staff mixed chord up"));
    EditCrossStaff::moveUp(score3->transactionManager()->currentOrDummyTransaction(), score3, toChordRest(ch3));
    score3->endCmd();
    score3->doLayout();

    EXPECT_EQ(nC4Mid->staffMove(), -1);
    EXPECT_EQ(nG2->staffMove(), 0);

    score3->undoRedo(true, nullptr);
    score3->doLayout();

    EXPECT_EQ(nC4Mid->staffMove(), 0);
    EXPECT_EQ(nG2->staffMove(), 1);

    delete score3;
}

TEST_F(Engraving_CrossStaffChordTests, cmdAddTieAcrossBarlineConnectsMovedNotes)
{
    // EditTie::cmdAddTie splitting across a barline must move intermediate notes before searchTieNote
    MasterScore* score = createPianoScore();
    ASSERT_TRUE(score);
    score->appendMeasures(1);
    score->doLayout();

    Chord* c = addChordWithPitches(score, 0, Fraction(3, 4), TDuration(DurationType::V_QUARTER), { 48, 67 });
    ASSERT_TRUE(c);
    Note* nC3 = findNoteByPitch(c, 48);
    Note* nG4 = findNoteByPitch(c, 67);
    ASSERT_TRUE(nC3 && nG4);
    nC3->setStaffMove(1);
    score->doLayout();

    score->deselectAll();
    score->select(nC3, SelectType::ADD);
    score->select(nG4, SelectType::ADD);
    score->inputState().setNoteEntryMode(false);
    score->inputState().setDuration(TDuration(DurationType::V_HALF));

    score->startCmd(TranslatableString::untranslatable("Add tie across barline"));
    EditTie::cmdAddTie(score);
    score->endCmd();
    score->doLayout();

    ASSERT_TRUE(nC3->tieFor());
    ASSERT_TRUE(nC3->tieFor()->endNote());
    EXPECT_EQ(nC3->tieFor()->endNote()->staffMove(), 1);
    EXPECT_EQ(nC3->tieFor()->endNote()->vStaffIdx(), 1u);

    ASSERT_TRUE(nG4->tieFor());
    ASSERT_TRUE(nG4->tieFor()->endNote());
    EXPECT_EQ(nG4->tieFor()->endNote()->staffMove(), 0);

    delete score;
}

TEST_F(Engraving_CrossStaffChordTests, pass1CrossStaffStemNoNorthSpikeAndDotClearsHook)
{
    // {C4(0), G3(+1)} dotted eighth with hook and up-stem must not create a phantom north skyline spike
    // on staff 0, and C4's dot must clear the hook.
    MasterScore* score = createPianoScore();
    ASSERT_TRUE(score);

    TDuration dottedEighth(DurationType::V_EIGHTH);
    dottedEighth.setDots(1);
    Chord* c = addChordWithPitches(score, 0, Fraction(0, 1), dottedEighth, { 55, 60 }, /* createHook */ true);
    ASSERT_TRUE(c);
    Note* nG3 = findNoteByPitch(c, 55);
    Note* nC4 = findNoteByPitch(c, 60);
    ASSERT_TRUE(nG3 && nC4);
    nG3->setStaffMove(1);
    score->doLayout();

    ASSERT_TRUE(c->up());
    ASSERT_TRUE(c->hook());
    System* system = c->measure()->system();
    ASSERT_TRUE(system);

    double minNorthY = 1e9;
    for (const ShapeElement& el : system->staff(0)->skyline().north().elements()) {
        minNorthY = std::min(minNorthY, el.top());
    }
    const double sp = score->style().spatium();
    // Pass 1 stem must stay anchored on C4 rather than spiking far above staff 0.
    EXPECT_GT(minNorthY, -2.0 * sp);

    ASSERT_FALSE(nC4->dots().empty());
    const RectF dotRect = nC4->dots().front()->pageBoundingRect();
    const RectF hookRect = c->hook()->pageBoundingRect();
    EXPECT_FALSE(dotRect.intersects(hookRect));

    delete score;
}

TEST_F(Engraving_CrossStaffChordTests, multiVoiceShiftOnSecondStaffKeepsFirstStaffDotPosX)
{
    // Dotted cross-staff chord shifted right by a voice-2 collision on staff 1 must keep its staff-0 dot
    // to the right of the staff-0 notehead.
    MasterScore* score = createPianoScore();
    ASSERT_TRUE(score);

    TDuration dottedQuarter(DurationType::V_QUARTER);
    dottedQuarter.setDots(1);
    Chord* crossChord = addChordWithPitches(score, 0, Fraction(0, 1), dottedQuarter, { 48, 67 });
    // Staff 1 voice 1 (track 5) at tick 0 with colliding pitch on staff 1
    Chord* voice2Chord = addChordWithPitches(score, 5, Fraction(0, 1), TDuration(DurationType::V_QUARTER), { 50 });
    ASSERT_TRUE(crossChord && voice2Chord);
    Note* nC3 = findNoteByPitch(crossChord, 48);
    Note* nG4 = findNoteByPitch(crossChord, 67);
    ASSERT_TRUE(nC3 && nG4);
    nC3->setStaffMove(1);
    crossChord->setStemDirection(DirectionV::UP);
    voice2Chord->setStemDirection(DirectionV::DOWN);
    score->doLayout();

    ASSERT_FALSE(nG4->dots().empty());
    const double g4Right = nG4->pageBoundingRect().right();
    const double dotLeft = nG4->dots().front()->pageBoundingRect().left();
    EXPECT_GT(dotLeft, g4Right);

    delete score;
}

TEST_F(Engraving_CrossStaffChordTests, crossStaffGraceChordClearsFollowingNoteOnDestinationStaff)
{
    // Cross-staff grace chord {G4(0), G2(+1)} before a chord with a staff-1 note must clear
    // the following note horizontally on staff 1 without overlapping.
    MasterScore* score = createPianoScore();
    ASSERT_TRUE(score);

    Chord* mainChord = addChordWithPitches(score, 0, Fraction(0, 1), TDuration(DurationType::V_QUARTER), { 72 });
    Chord* staff1Main = addChordWithPitches(score, 4, Fraction(0, 1), TDuration(DurationType::V_QUARTER), { 52 });
    ASSERT_TRUE(mainChord && staff1Main);

    Chord* grace = Factory::createChord(mainChord);
    grace->setTrack(0);
    grace->setNoteType(NoteType::ACCIACCATURA);
    grace->setDurationType(DurationType::V_EIGHTH);
    grace->setTicks(Fraction(1, 8));
    grace->setSmall(true);
    grace->setShowStemSlash(true);
    Note* gG4 = Factory::createNote(grace);
    gG4->setTrack(0);
    gG4->setPitch(67);
    gG4->setTpcFromPitch();
    grace->add(gG4);
    Note* gG2 = Factory::createNote(grace);
    gG2->setTrack(0);
    gG2->setPitch(43);
    gG2->setTpcFromPitch();
    gG2->setStaffMove(1);
    grace->add(gG2);
    mainChord->add(grace);

    score->doLayout();

    Note* mainE3 = findNoteByPitch(staff1Main, 52);
    ASSERT_TRUE(mainE3);
    EXPECT_LT(gG2->pageBoundingRect().right(), mainE3->pageBoundingRect().left());

    // Repeated layouts must converge grace chord X instead of pushing it further left on each pass
    const double x1 = grace->pos().x();
    score->setLayoutAll();
    score->doLayout();
    const double x2 = grace->pos().x();
    score->setLayoutAll();
    score->doLayout();
    const double x3 = grace->pos().x();
    EXPECT_NEAR(x2, x1, 0.1);
    EXPECT_NEAR(x3, x1, 0.1);

    // Rebuilding staff 0's shape must not append duplicate grace shapes to staff 1
    Segment* seg = mainChord->segment();
    ASSERT_TRUE(seg);
    seg->createShape(1);
    const size_t staff1ShapeCount = seg->staffShape(1).elements().size();
    seg->createShape(0);
    seg->createShape(0);
    EXPECT_EQ(seg->staffShape(1).elements().size(), staff1ShapeCount);

    delete score;
}

TEST_F(Engraving_CrossStaffChordTests, fingeringOnMovedNoteClearsDestinationStaffElements)
{
    // Fingering attached to a moved note must lay out on note->vStaffIdx() and avoid destination-staff elements.
    MasterScore* score = createPianoScore();
    ASSERT_TRUE(score);

    Chord* c = addChordWithPitches(score, 0, Fraction(0, 1), TDuration(DurationType::V_QUARTER), { 43, 67 });
    ASSERT_TRUE(c);
    Note* nG2 = findNoteByPitch(c, 43);
    ASSERT_TRUE(nG2);
    nG2->setStaffMove(1);

    Articulation* stacc = Factory::createArticulation(c);
    stacc->setSymId(SymId::articStaccatoBelow);
    stacc->setTrack(0);
    c->add(stacc);

    Fingering* fing = Factory::createFingering(nG2);
    fing->setPlainText(u"5");
    fing->setTrack(0);
    fing->setPlacement(PlacementV::BELOW);
    fing->setPropertyFlags(Pid::PLACEMENT, PropertyFlags::UNSTYLED);
    nG2->add(fing);

    score->doLayout();

    System* system = c->measure()->system();
    ASSERT_TRUE(system);
    EXPECT_EQ(fing->vStaffIdx(), nG2->vStaffIdx());
    // Fingering must sit below G2 on staff 1, not on staff 0
    EXPECT_GT(fing->pageBoundingRect().top(), nG2->pageBoundingRect().bottom() - 0.5);
    EXPECT_GT(fing->pageBoundingRect().top(), stacc->pageBoundingRect().bottom() - 1.0);

    bool foundInStaff1Skyline = false;
    for (const ShapeElement& el : system->staff(1)->skyline().south().elements()) {
        if (el.item() == fing) {
            foundInStaff1Skyline = true;
            break;
        }
    }
    EXPECT_TRUE(foundInStaff1Skyline);

    // Non-close articulation (accent) + fingering on beat 2 must not push the accent below Pass 1's fingering
    Chord* c2 = addChordWithPitches(score, 0, Fraction(1, 4), TDuration(DurationType::V_QUARTER), { 57, 72 });
    ASSERT_TRUE(c2);
    Note* nA3 = findNoteByPitch(c2, 57);
    ASSERT_TRUE(nA3);
    nA3->setStaffMove(1);
    Articulation* accent = Factory::createArticulation(c2);
    accent->setSymId(SymId::articAccentBelow);
    accent->setTrack(0);
    c2->add(accent);
    Fingering* fing2 = Factory::createFingering(nA3);
    fing2->setPlainText(u"1");
    fing2->setTrack(0);
    fing2->setPlacement(PlacementV::BELOW);
    fing2->setPropertyFlags(Pid::PLACEMENT, PropertyFlags::UNSTYLED);
    nA3->add(fing2);
    score->doLayout();

    System* sys2 = c2->measure()->system();
    ASSERT_TRUE(sys2);
    const double sp = score->style().spatium();
    const double staff1BottomPageY = sys2->pagePos().y() + sys2->staff(1)->y() + 4.0 * sp;
    EXPECT_LT(accent->pageBoundingRect().top() - staff1BottomPageY, 1.5 * sp);
    EXPECT_GT(fing2->pageBoundingRect().top(), accent->pageBoundingRect().bottom() - 0.5);

    // Default fingering placement follows chord->staff() (hand ownership), not note->vStaffIdx()
    Fingering* rhDefaultFing = Factory::createFingering(nA3);
    rhDefaultFing->setPlainText(u"1");
    rhDefaultFing->setTrack(0);
    nA3->add(rhDefaultFing);
    EXPECT_EQ(rhDefaultFing->calculateDefaultPlacement(), PlacementV::ABOVE);

    Chord* lhChord = addChordWithPitches(score, 4, Fraction(2, 4), TDuration(DurationType::V_QUARTER), { 48, 72 });
    ASSERT_TRUE(lhChord);
    Note* lhC5 = findNoteByPitch(lhChord, 72);
    ASSERT_TRUE(lhC5);
    lhC5->setStaffMove(-1);
    Fingering* lhDefaultFing = Factory::createFingering(lhC5);
    lhDefaultFing->setPlainText(u"1");
    lhDefaultFing->setTrack(4);
    lhC5->add(lhDefaultFing);
    EXPECT_EQ(lhDefaultFing->calculateDefaultPlacement(), PlacementV::BELOW);

    delete score;
}

TEST_F(Engraving_CrossStaffChordTests, crossStaffTieClearsPiercingStem)
{
    auto tieNotes = [](Note* startNote, Note* endNote, track_idx_t track) -> Tie* {
        Tie* tie = Factory::createTie(startNote);
        tie->setStartNote(startNote);
        tie->setEndNote(endNote);
        tie->setTrack(track);
        startNote->setTieFor(tie);
        endNote->setTieBack(tie);
        return tie;
    };

    // Part A: Up-stem {E3(+1), G3(+1), C5(0), E5(0)} tied to same chord.
    // Beat 1's piercing up-stem sits on the right side of the noteheads, so C5's downward tie
    // and G3's upward tie must both start strictly to the right of the stem, while E3's downward
    // tie has no stem below it and stays left of the stem.
    {
        MasterScore* score = createPianoScore();
        ASSERT_TRUE(score);

        Chord* c1 = addChordWithPitches(score, 0, Fraction(0, 1), TDuration(DurationType::V_QUARTER), { 52, 55, 72, 76 });
        Chord* c2 = addChordWithPitches(score, 0, Fraction(1, 4), TDuration(DurationType::V_HALF), { 52, 55, 72, 76 });
        ASSERT_TRUE(c1 && c2);
        for (int p : { 52, 55 }) {
            findNoteByPitch(c1, p)->setStaffMove(1);
            findNoteByPitch(c2, p)->setStaffMove(1);
        }

        Tie* tieE3 = tieNotes(findNoteByPitch(c1, 52), findNoteByPitch(c2, 52), 0);
        Tie* tieG3 = tieNotes(findNoteByPitch(c1, 55), findNoteByPitch(c2, 55), 0);
        Tie* tieC5 = tieNotes(findNoteByPitch(c1, 72), findNoteByPitch(c2, 72), 0);
        Tie* tieE5 = tieNotes(findNoteByPitch(c1, 76), findNoteByPitch(c2, 76), 0);

        score->doLayout();

        ASSERT_TRUE(c1->up() && c1->stem());
        ASSERT_FALSE(tieE3->segmentsEmpty() || tieG3->segmentsEmpty() || tieC5->segmentsEmpty() || tieE5->segmentsEmpty());
        const double stemPageRight = c1->stem()->pagePos().x() + c1->stem()->ldata()->bbox().right();

        auto tieStartPageX = [](const Tie* tie) {
            const TieSegment* seg = toTieSegment(tie->frontSegment());
            return seg->pagePos().x() + seg->ups(Grip::START).pos().x();
        };

        EXPECT_GT(tieStartPageX(tieC5), stemPageRight);
        EXPECT_GT(tieStartPageX(tieG3), stemPageRight);
        EXPECT_GT(tieStartPageX(tieE5), stemPageRight);
        EXPECT_LT(tieStartPageX(tieE3), stemPageRight);

        delete score;
    }

    // Part B: Down-stem {E3(+1), G3(+1), C5(0), E5(0)} as the end chord.
    // Beat 2's piercing down-stem sits on the left side of the noteheads, so C5's downward tie
    // and G3's upward tie must both end strictly to the left of the stem, while E5's upward
    // tie has no stem above it and stays right of the stem.
    {
        MasterScore* score = createPianoScore();
        ASSERT_TRUE(score);

        Chord* c1 = addChordWithPitches(score, 0, Fraction(0, 1), TDuration(DurationType::V_QUARTER), { 52, 55, 72, 76 });
        Chord* c2 = addChordWithPitches(score, 0, Fraction(1, 4), TDuration(DurationType::V_HALF), { 52, 55, 72, 76 });
        ASSERT_TRUE(c1 && c2);
        c1->setStemDirection(DirectionV::DOWN);
        c2->setStemDirection(DirectionV::DOWN);
        for (int p : { 52, 55 }) {
            findNoteByPitch(c1, p)->setStaffMove(1);
            findNoteByPitch(c2, p)->setStaffMove(1);
        }

        Tie* tieE3 = tieNotes(findNoteByPitch(c1, 52), findNoteByPitch(c2, 52), 0);
        Tie* tieG3 = tieNotes(findNoteByPitch(c1, 55), findNoteByPitch(c2, 55), 0);
        Tie* tieC5 = tieNotes(findNoteByPitch(c1, 72), findNoteByPitch(c2, 72), 0);
        Tie* tieE5 = tieNotes(findNoteByPitch(c1, 76), findNoteByPitch(c2, 76), 0);

        score->doLayout();

        ASSERT_TRUE(!c2->up() && c2->stem());
        ASSERT_FALSE(tieE3->segmentsEmpty() || tieG3->segmentsEmpty() || tieC5->segmentsEmpty() || tieE5->segmentsEmpty());
        const double stemPageLeft = c2->stem()->pagePos().x() + c2->stem()->ldata()->bbox().left();

        auto tieEndPageX = [](const Tie* tie) {
            const TieSegment* seg = toTieSegment(tie->frontSegment());
            return seg->pagePos().x() + seg->ups(Grip::END).pos().x();
        };

        EXPECT_LT(tieEndPageX(tieC5), stemPageLeft);
        EXPECT_LT(tieEndPageX(tieG3), stemPageLeft);
        EXPECT_LT(tieEndPageX(tieE3), stemPageLeft);
        EXPECT_GT(tieEndPageX(tieE5), stemPageLeft);

        delete score;
    }
}

TEST_F(Engraving_CrossStaffChordTests, mscxReadPreservesExplicitZeroNoteStaffMoveBeforeChordStaffMove)
{
    // In MSCX 4.80 XML, an explicit <Note><staffMove>0</staffMove> appearing before <Chord><staffMove>1</staffMove>
    // must not be overwritten by the chord's default staffMove.
    MasterScore* score = createPianoScore();
    ASSERT_TRUE(score);

    Chord* c = addChordWithPitches(score, 0, Fraction(0, 1), TDuration(DurationType::V_WHOLE), { 48, 67 });
    ASSERT_TRUE(c);
    findNoteByPitch(c, 48)->setStaffMove(1);
    findNoteByPitch(c, 67)->setStaffMove(1);
    score->doLayout();

    const muse::io::path_t tmpPath = "crossstaff_l2_test.mscx";
    std::string xml = saveToXmlString(score, tmpPath);
    ASSERT_FALSE(xml.empty());

    // Rewrite <Chord> so that the first <Note> has explicit <staffMove>0</staffMove> BEFORE <Chord>'s <staffMove>1</staffMove>
    const std::string chordStaffMoveTag = "<staffMove>1</staffMove>";
    const size_t chordMovePos = xml.find(chordStaffMoveTag);
    ASSERT_NE(chordMovePos, std::string::npos);
    xml.erase(chordMovePos, chordStaffMoveTag.size());

    const size_t firstNoteEnd = xml.find("</Note>", chordMovePos);
    ASSERT_NE(firstNoteEnd, std::string::npos);
    xml.insert(firstNoteEnd, "<staffMove>0</staffMove>");

    const size_t chordEnd = xml.find("</Chord>", firstNoteEnd);
    ASSERT_NE(chordEnd, std::string::npos);
    xml.insert(chordEnd, chordStaffMoveTag);

    const muse::ByteArray modifiedBytes(xml.data(), xml.size());
    ASSERT_TRUE(muse::io::File::writeFile(tmpPath, modifiedBytes));

    MasterScore* reloaded = ScoreRW::readScore(tmpPath, true);
    ASSERT_TRUE(reloaded);
    Chord* reloadedChord = reloaded->firstMeasure()->findChord(Fraction(0, 1), 0);
    ASSERT_TRUE(reloadedChord);
    Note* rC3 = findNoteByPitch(reloadedChord, 48);
    Note* rG4 = findNoteByPitch(reloadedChord, 67);
    ASSERT_TRUE(rC3 && rG4);
    // First note (pitch 48) had explicit <staffMove>0</staffMove>; second note (pitch 67) inherits <Chord><staffMove>1</staffMove>
    EXPECT_EQ(rC3->staffMove(), 0);
    EXPECT_EQ(rG4->staffMove(), 1);

    muse::io::File::remove(tmpPath);
    delete reloaded;
    delete score;
}

TEST_F(Engraving_CrossStaffChordTests, unbeamedUpStemNorthSkylineIndependentOfLowerNotePitchEdit)
{
    // Moving the lower (staff 1) note of an unbeamed up-stem {0, +1} chord via incremental edit
    // must not shift staff 0's north skyline along with the lower note's Y position.
    MasterScore* score = createPianoScore();
    ASSERT_TRUE(score);

    // Place chord in Measure 2 (after SystemLayout::layoutSystem has zeroed staff(1)->y() during Pass 1):
    // C4 on staff 0 has real up-stem tip inside staff 0 (+1.5sp), so staff 0's north skyline must stay at
    // staff top line (~0.0) and never move with the lower note's pitch on staff 1.
    score->appendMeasures(1);
    score->doLayout();

    Chord* c = addChordWithPitches(score, 0, Fraction(4, 4), TDuration(DurationType::V_QUARTER), { 60, 64 });
    ASSERT_TRUE(c);
    Note* nUpper = findNoteByPitch(c, 60); // C4 on staff 0 (line 10, y = +5.0sp, stem tip = +1.5sp)
    Note* nLower = findNoteByPitch(c, 64); // E4 on staff 1 (line -4, y = -2.0sp on bass clef)
    ASSERT_TRUE(nLower && nUpper);
    nLower->setStaffMove(1);
    score->doLayout();
    ASSERT_TRUE(c->up());

    auto northMinAtStem = [](Chord* chord) {
        System* sys = chord->measure()->system();
        const double stemX = chord->segment()->pos().x() + chord->measure()->pos().x() + chord->pos().x()
                             + chord->stem()->pos().x();
        double minY = 1e9;
        for (const ShapeElement& el : sys->staff(0)->skyline().north().elements()) {
            if (el.right() >= stemX - 1.0 && el.left() <= stemX + 1.0) {
                minY = std::min(minY, el.top());
            }
        }
        return minY;
    };

    const double sp = score->style().spatium();
    // Real stem tip is at +1.5sp (inside staff 0), so north skyline at stemX must sit at staff top line (within 0.2sp of 0.0)
    const double initialNorth = northMinAtStem(c);
    EXPECT_GT(initialNorth, -0.2 * sp);

    // Move lower note down 2 octaves to E2 and re-layout
    score->deselectAll();
    score->select(nLower);
    score->startCmd(TranslatableString::untranslatable("Move lower note down two octaves"));
    EditNote::upDown(score, false, UpDownMode::OCTAVE);
    EditNote::upDown(score, false, UpDownMode::OCTAVE);
    score->endCmd();
    const double northAfterDown = northMinAtStem(c);
    EXPECT_GT(northAfterDown, -0.2 * sp);

    // Move lower note back up 2 octaves to E4 and re-layout
    score->startCmd(TranslatableString::untranslatable("Move lower note up two octaves"));
    EditNote::upDown(score, true, UpDownMode::OCTAVE);
    EditNote::upDown(score, true, UpDownMode::OCTAVE);
    score->endCmd();
    const double northAfterUp = northMinAtStem(c);
    EXPECT_GT(northAfterUp, -0.2 * sp);

    delete score;
}

TEST_F(Engraving_CrossStaffChordTests, belowCrossBeamHasNoPhantomSouthSkylineOnRelayout)
{
    // Treble x 2 with {G5(0), C5(+1)} + {G4(0)} flipped BELOW must not inject a phantom
    // staffYDelta-sized spike into staff 1's south skyline on re-layout.
    MasterScore* score = createPianoScore();
    ASSERT_TRUE(score);
    // Change staff 1 clef to treble so both staves are treble
    score->staff(1)->setDefaultClefType(ClefTypeList(ClefType::G, ClefType::G));
    Measure* m = score->firstMeasure();
    ASSERT_TRUE(m);
    if (Segment* clefSeg = m->findSegment(SegmentType::HeaderClef, Fraction(0, 1))) {
        if (Clef* clef = toClef(clefSeg->element(4))) {
            clef->setClefType(ClefType::G);
        }
    }

    Chord* c1 = addChordWithPitches(score, 0, Fraction(0, 1), TDuration(DurationType::V_EIGHTH), { 72, 79 });
    Chord* c2 = addChordWithPitches(score, 0, Fraction(1, 8), TDuration(DurationType::V_EIGHTH), { 67 });
    ASSERT_TRUE(c1 && c2);
    c1->setBeamMode(BeamMode::BEGIN);
    c2->setBeamMode(BeamMode::MID);
    Note* nC5 = findNoteByPitch(c1, 72);
    ASSERT_TRUE(nC5);
    nC5->setStaffMove(1);

    score->doLayout();
    Beam* beam = c1->beam();
    ASSERT_TRUE(beam);

    score->deselectAll();
    score->select(beam);
    score->startCmd(TranslatableString::untranslatable("Flip beam below"));
    Flip::flip(score->transactionManager()->currentOrDummyTransaction(), score);
    score->endCmd();
    score->doLayout();

    // Trigger another full re-layout to exercise oldSystem / newSystem transition
    score->setLayoutAll();
    score->doLayout();

    ASSERT_FALSE(beam->up());
    ASSERT_FALSE(beam->beamSegments().empty());
    System* system = c1->measure()->system();
    ASSERT_TRUE(system);
    ASSERT_GE(system->staves().size(), 2u);

    const double sp = score->style().spatium();
    const BeamSegment* bs = beam->beamSegments().front();
    const double beamBottomPageY = beam->pagePos().y() + std::max(bs->line.p1().y(), bs->line.p2().y()) + 0.5 * beam->beamWidth();
    const double beamBottomStaff1Y = beamBottomPageY - system->staffYpage(1);

    const double chordX = c1->segment()->pos().x() + c1->measure()->pos().x() + c1->pos().x();
    double maxSouthY = -1e9;
    for (const ShapeElement& el : system->staff(1)->skyline().south().elements()) {
        if (el.right() >= chordX - sp && el.left() <= chordX + 4.0 * sp) {
            maxSouthY = std::max(maxSouthY, el.bottom());
        }
    }

    EXPECT_GT(maxSouthY, beamBottomStaff1Y - sp);
    EXPECT_LT(maxSouthY, beamBottomStaff1Y + 2.0 * sp);

    delete score;
}

TEST_F(Engraving_CrossStaffChordTests, graceChordSkylinesMatchNoteStavesWithoutOriginPhantoms)
{
    auto skylineContainsItem = [](const Skyline& sky, const EngravingItem* target) {
        for (const ShapeElement& el : sky.north().elements()) {
            if (el.item() == target) {
                return true;
            }
        }
        for (const ShapeElement& el : sky.south().elements()) {
            if (el.item() == target) {
                return true;
            }
        }
        return false;
    };

    // Part A: A grace chord whose notes are all moved to staff 1 must not leave phantom entries
    // in staff 0's skyline or staffShape.
    {
        MasterScore* score = createPianoScore();
        ASSERT_TRUE(score);

        Chord* mainChord = addChordWithPitches(score, 0, Fraction(0, 1), TDuration(DurationType::V_QUARTER), { 72 });
        ASSERT_TRUE(mainChord);

        Chord* grace = Factory::createChord(mainChord);
        grace->setTrack(0);
        grace->setNoteType(NoteType::APPOGGIATURA);
        grace->setDurationType(DurationType::V_EIGHTH);
        grace->setTicks(Fraction(1, 8));
        grace->setSmall(true);
        Note* gC2 = Factory::createNote(grace);
        gC2->setTrack(0);
        gC2->setPitch(36);
        gC2->setTpcFromPitch();
        gC2->setStaffMove(1);
        grace->add(gC2);
        mainChord->add(grace);

        score->doLayout();

        System* system = mainChord->measure()->system();
        ASSERT_TRUE(system);
        EXPECT_FALSE(skylineContainsItem(system->staff(0)->skyline(), gC2));
        EXPECT_TRUE(skylineContainsItem(system->staff(1)->skyline(), gC2));

        delete score;
    }

    // Part B: A fully-moved parent chord (vStaffIdx == 1) with a {0, +1} cross-staff grace chord
    // must register each grace note only on its own staff's skyline.
    {
        MasterScore* score = createPianoScore();
        ASSERT_TRUE(score);

        Chord* mainChord = addChordWithPitches(score, 0, Fraction(0, 1), TDuration(DurationType::V_QUARTER), { 48 });
        ASSERT_TRUE(mainChord);
        mainChord->setStaffMove(1);

        Chord* grace = Factory::createChord(mainChord);
        grace->setTrack(0);
        grace->setNoteType(NoteType::APPOGGIATURA);
        grace->setDurationType(DurationType::V_EIGHTH);
        grace->setTicks(Fraction(1, 8));
        grace->setSmall(true);
        Note* gA5 = Factory::createNote(grace);
        gA5->setTrack(0);
        gA5->setPitch(81);
        gA5->setTpcFromPitch();
        grace->add(gA5);
        Note* gG2 = Factory::createNote(grace);
        gG2->setTrack(0);
        gG2->setPitch(43);
        gG2->setTpcFromPitch();
        gG2->setStaffMove(1);
        grace->add(gG2);
        mainChord->add(grace);

        score->doLayout();

        System* system = mainChord->measure()->system();
        ASSERT_TRUE(system);
        EXPECT_TRUE(skylineContainsItem(system->staff(0)->skyline(), gA5));
        EXPECT_FALSE(skylineContainsItem(system->staff(1)->skyline(), gA5));
        EXPECT_FALSE(skylineContainsItem(system->staff(0)->skyline(), gG2));
        EXPECT_TRUE(skylineContainsItem(system->staff(1)->skyline(), gG2));

        delete score;
    }
}

TEST_F(Engraving_CrossStaffChordTests, piercingStemStripCoversIntermediateAndOriginStartStaves)
{
    // Part A: 3-staff {0, +2} chord pierces intermediate staff 1. Staff 1's segment shape must
    // contain the in-staff piercing stem strip without bloating staff 1's vertical skyline, and
    // a following accidental on staff 1 must clear the piercing stem horizontally.
    {
        MasterScore* score = createMultiStaffScore(3);
        ASSERT_TRUE(score);

        Chord* crossChord = addChordWithPitches(score, 0, Fraction(0, 1), TDuration(DurationType::V_QUARTER), { 72, 48 });
        ASSERT_TRUE(crossChord);
        Note* nC3 = findNoteByPitch(crossChord, 48);
        ASSERT_TRUE(nC3);
        nC3->setStaffMove(2);

        Chord* midNext = addChordWithPitches(score, 4, Fraction(1, 4), TDuration(DurationType::V_QUARTER), { 54 }); // F#3 on staff 1
        ASSERT_TRUE(midNext);

        score->doLayout();

        ASSERT_TRUE(crossChord->stem());
        const double sp = score->style().spatium();
        const double staffHeight = 4.0 * sp;

        bool foundStemStripOnMid = false;
        for (const ShapeElement& el : crossChord->segment()->staffShape(1).elements()) {
            if (el.item() == crossChord->stem()) {
                EXPECT_GE(el.top(), -0.1);
                EXPECT_LE(el.bottom(), staffHeight + 0.1);
                EXPECT_GT(el.height(), 3.5 * sp);
                foundStemStripOnMid = true;
            }
        }
        EXPECT_TRUE(foundStemStripOnMid);

        System* system = crossChord->measure()->system();
        ASSERT_TRUE(system);
        const double stemSysX = crossChord->segment()->pos().x() + crossChord->measure()->pos().x()
                                + crossChord->pos().x() + crossChord->stem()->pos().x();
        double midSkyNorth = 1e9;
        for (const ShapeElement& el : system->staff(1)->skyline().north().elements()) {
            if (el.right() >= stemSysX - 1.0 && el.left() <= stemSysX + 1.0) {
                midSkyNorth = std::min(midSkyNorth, el.top());
            }
        }
        EXPECT_GE(midSkyNorth, -0.2 * sp);

        const Note* midNote = midNext->upNote();
        ASSERT_TRUE(midNote && midNote->accidental());
        const double stemPageRight = crossChord->stem()->pagePos().x() + crossChord->stem()->ldata()->bbox().right();
        const double accPageLeft = midNote->accidental()->pagePos().x() + midNote->accidental()->ldata()->bbox().left();
        EXPECT_GT(accPageLeft, stemPageRight);

        delete score;
    }

    // Part B: 2-staff {0, +1} down-stem chord (origin staff 0 is startNote side). Pass 1 horizontal
    // spacing on staff 0 must clear the piercing stem below the origin notehead.
    {
        MasterScore* score = createPianoScore();
        ASSERT_TRUE(score);

        Chord* crossChord = addChordWithPitches(score, 0, Fraction(0, 1), TDuration(DurationType::V_QUARTER), { 76, 48 }); // E5(0) + C3(+1)
        ASSERT_TRUE(crossChord);
        crossChord->setStemDirection(DirectionV::DOWN);
        Note* nC3 = findNoteByPitch(crossChord, 48);
        ASSERT_TRUE(nC3);
        nC3->setStaffMove(1);

        Chord* nextChord = addChordWithPitches(score, 0, Fraction(1, 4), TDuration(DurationType::V_QUARTER), { 66 }); // F#4 on staff 0, below E5
        ASSERT_TRUE(nextChord);

        score->doLayout();

        ASSERT_TRUE(crossChord->stem());
        const Note* nextNote = nextChord->upNote();
        ASSERT_TRUE(nextNote && nextNote->accidental());
        const double stemPageRight = crossChord->stem()->pagePos().x() + crossChord->stem()->ldata()->bbox().right();
        const double accPageLeft = nextNote->accidental()->pagePos().x() + nextNote->accidental()->ldata()->bbox().left();
        EXPECT_GT(accPageLeft, stemPageRight);

        delete score;
    }
}

TEST_F(Engraving_CrossStaffChordTests, multiStaffMoveBeyondOneStaffForNotesChordsAndRests)
{
    // Part A: 3-staff part allows ±2 staff moves via EditCrossStaff for notes, whole chords, and rests,
    // clamps cleanly at part boundaries, supports Undo, and round-trips through MSCX.
    {
        MasterScore* score = createMultiStaffScore(3);
        ASSERT_TRUE(score);
        auto& tx = score->transactionManager()->currentOrDummyTransaction();

        Chord* chord = addChordWithPitches(score, 0, Fraction(0, 1), TDuration(DurationType::V_QUARTER), { 72, 48 });
        ASSERT_TRUE(chord);
        Note* nC3 = findNoteByPitch(chord, 48);
        ASSERT_TRUE(nC3);
        score->doLayout();

        // Single note: 0 -> +1 -> +2 -> (clamped at +2) -> +1 -> 0 -> (clamped at 0)
        score->startCmd(TranslatableString::untranslatable("Note down 1"));
        EditCrossStaff::moveDown(tx, score, nC3);
        score->endCmd();
        EXPECT_EQ(nC3->staffMove(), 1);

        score->startCmd(TranslatableString::untranslatable("Note down 2"));
        EditCrossStaff::moveDown(tx, score, nC3);
        score->endCmd();
        EXPECT_EQ(nC3->staffMove(), 2);
        EXPECT_EQ(nC3->vStaffIdx(), static_cast<staff_idx_t>(2));

        score->startCmd(TranslatableString::untranslatable("Note down 3 clamped"));
        EditCrossStaff::moveDown(tx, score, nC3);
        score->endCmd();
        EXPECT_EQ(nC3->staffMove(), 2);

        score->undoRedo(true, nullptr); // undo down 2 (down 3 was a no-op)
        EXPECT_EQ(nC3->staffMove(), 1);
        score->undoRedo(false, nullptr); // redo down 2
        EXPECT_EQ(nC3->staffMove(), 2);

        // Whole chord: {0, +2} moved down twice -> {+1, +2} -> {+2, +2}
        score->startCmd(TranslatableString::untranslatable("Chord down 1"));
        EditCrossStaff::moveDown(tx, score, toChordRest(chord));
        score->endCmd();
        EXPECT_EQ(chord->staffMove(), 1);

        score->startCmd(TranslatableString::untranslatable("Chord down 2"));
        EditCrossStaff::moveDown(tx, score, toChordRest(chord));
        score->endCmd();
        EXPECT_EQ(chord->staffMove(), 2);
        EXPECT_FALSE(chord->hasCrossStaffNotes());

        const std::string xml = saveToXmlString(score, "cross_staff_move_plus2.mscx");
        EXPECT_NE(xml.find("<staffMove>2</staffMove>"), std::string::npos);

        // Whole chord back up twice -> {0, 0}
        score->startCmd(TranslatableString::untranslatable("Chord up 1"));
        EditCrossStaff::moveUp(tx, score, toChordRest(chord));
        score->endCmd();
        EXPECT_EQ(chord->staffMove(), 1);

        score->startCmd(TranslatableString::untranslatable("Chord up 2"));
        EditCrossStaff::moveUp(tx, score, toChordRest(chord));
        score->endCmd();
        EXPECT_EQ(chord->staffMove(), 0);

        // Rest on beat 2 of staff 0: 0 -> +1 -> +2 -> clamped at +2 -> back up to 0
        Measure* m = score->firstMeasure();
        ASSERT_TRUE(m);
        Segment* restSeg = m->getSegment(SegmentType::ChordRest, Fraction(1, 4));
        Rest* rest = Factory::createRest(restSeg, TDuration(DurationType::V_QUARTER));
        rest->setTrack(0);
        rest->setTicks(Fraction(1, 4));
        restSeg->add(rest);
        score->doLayout();

        score->startCmd(TranslatableString::untranslatable("Rest down 1"));
        EditCrossStaff::moveDown(tx, score, rest);
        score->endCmd();
        score->startCmd(TranslatableString::untranslatable("Rest down 2"));
        EditCrossStaff::moveDown(tx, score, rest);
        score->endCmd();
        EXPECT_EQ(rest->staffMove(), 2);
        EXPECT_EQ(rest->vStaffIdx(), static_cast<staff_idx_t>(2));

        score->startCmd(TranslatableString::untranslatable("Rest down 3 clamped"));
        EditCrossStaff::moveDown(tx, score, rest);
        score->endCmd();
        EXPECT_EQ(rest->staffMove(), 2);

        delete score;
    }

    // Part B: ChordRest::checkStaffMoveValidity must invalidate out-of-bounds staffMove = -2
    // on staff 1 of a 2-staff part instead of relying on clamped vStaffIdx().
    {
        MasterScore* score = createPianoScore();
        ASSERT_TRUE(score);
        Measure* m = score->firstMeasure();
        ASSERT_TRUE(m);
        Segment* seg = m->getSegment(SegmentType::ChordRest, Fraction(0, 1));
        Rest* rest = Factory::createRest(seg, TDuration(DurationType::V_QUARTER));
        rest->setTrack(4); // staff 1
        rest->setTicks(Fraction(1, 4));
        seg->add(rest);
        rest->setStaffMove(-2);
        rest->checkStaffMoveValidity();
        EXPECT_EQ(rest->staffMove(), 0);
        delete score;
    }

    // Part C: getNoteListForDots detects notes moved up by -2 from staff 2 to staff 0
    // and separates colliding dots vertically.
    {
        MasterScore* score = createMultiStaffScore(3);
        ASSERT_TRUE(score);
        // Make staff 2 treble clef too so both notes sit on the same staff line
        Measure* m = score->firstMeasure();
        Segment* clefSeg = m->findSegment(SegmentType::HeaderClef, Fraction(0, 1));
        ASSERT_TRUE(clefSeg);
        if (Clef* c2 = toClef(clefSeg->element(8))) {
            c2->setClefType(ClefType::G);
        }

        TDuration dottedQuarter(DurationType::V_QUARTER);
        dottedQuarter.setDots(1);

        Chord* topChord = addChordWithPitches(score, 0, Fraction(0, 1), dottedQuarter, { 67 }); // G4 on line 6
        Chord* botChord = addChordWithPitches(score, 8, Fraction(0, 1), dottedQuarter, { 67 }); // G4 on staff 2 -> moved -2 to staff 0
        ASSERT_TRUE(topChord && botChord);
        botChord->setStaffMove(-2);

        score->doLayout();

        const Note* nTop = topChord->upNote();
        const Note* nBot = botChord->upNote();
        ASSERT_TRUE(nTop && nBot && !nTop->dots().empty() && !nBot->dots().empty());
        const double topDotY = nTop->pos().y() + nTop->dots().front()->pos().y();
        const double botDotY = nBot->pos().y() + nBot->dots().front()->pos().y();
        EXPECT_GT(std::abs(topDotY - botDotY), 0.5 * score->style().spatium());

        delete score;
    }
}
