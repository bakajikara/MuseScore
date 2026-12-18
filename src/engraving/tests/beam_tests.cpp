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
#include <cmath>
#include <fstream>
#include <memory>

#include "engraving/dom/beam.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/chordrest.h"
#include "engraving/dom/hook.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/page.h"
#include "engraving/dom/stem.h"
#include "engraving/dom/system.h"
#include "engraving/dom/tremolotwochord.h"

#include "engraving/editing/editbeam.h"
#include "engraving/editing/editdata.h"
#include "engraving/editing/flip.h"
#include "engraving/editing/navigation.h"
#include "engraving/editing/transaction/transaction.h"

#include "utils/scorecomp.h"
#include "utils/scorerw.h"

using namespace mu::engraving;

static const muse::io::path_t BEAM_DATA_DIR("beam_data/");

//---------------------------------------------------------
//   TestBeam
//---------------------------------------------------------

class Engraving_BeamTests : public ::testing::Test
{
public:
    void beam(const muse::io::path_t& fileName);
};

//---------------------------------------------------------
//   beam
//---------------------------------------------------------
void Engraving_BeamTests::beam(const muse::io::path_t& fileName)
{
    MasterScore* score = ScoreRW::readScore(BEAM_DATA_DIR + fileName);
    ASSERT_TRUE(score);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, fileName, BEAM_DATA_DIR + fileName));
    delete score;
}

TEST_F(Engraving_BeamTests, historicalTabGridModes)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(BEAM_DATA_DIR + "historical-tab-grid.mscx"));
    ASSERT_TRUE(score);
    ChordRest* first = score->firstMeasure()->firstChordRest(0);
    ASSERT_TRUE(first);
    ChordRest* second = Navigation::nextChordRest(first);
    ASSERT_TRUE(second);
    ASSERT_EQ(first->durationType().type(), DurationType::V_QUARTER);
    ASSERT_EQ(second->durationType().type(), DurationType::V_QUARTER);

    auto setMode = [&](ChordRest* cr, BeamMode mode) {
        score->select(cr, SelectType::SINGLE);
        score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving beam tests"), [&](Transaction& tx) {
            EditBeam::setBeamMode(tx, score.get(), mode);
        });
    };
    setMode(first, BeamMode::BEGIN);
    ASSERT_EQ(first->beamMode(), BeamMode::BEGIN);
    setMode(second, BeamMode::MID);
    ASSERT_EQ(second->beamMode(), BeamMode::MID);

    EditData ed;
    score->undoRedo(true, &ed);
    EXPECT_EQ(second->beamMode(), BeamMode::AUTO);
    score->undoRedo(true, &ed);
    EXPECT_EQ(first->beamMode(), BeamMode::AUTO);
    score->undoRedo(false, &ed);
    score->undoRedo(false, &ed);
    EXPECT_EQ(first->beamMode(), BeamMode::BEGIN);
    EXPECT_EQ(second->beamMode(), BeamMode::MID);

    ASSERT_TRUE(ScoreRW::saveScore(score.get(), "historicalTabGridModes.mscx"));
    std::unique_ptr<MasterScore> reopened(ScoreRW::readScore("historicalTabGridModes.mscx", true));
    ASSERT_TRUE(reopened);
    ChordRest* restored = Navigation::nextChordRest(reopened->firstMeasure()->firstChordRest(0));
    ASSERT_TRUE(restored);
    EXPECT_EQ(restored->beamMode(), BeamMode::MID);

    // These modes subdivide modern beams and still require actual hooks.
    setMode(second, BeamMode::BEGIN16);
    EXPECT_EQ(second->beamMode(), BeamMode::MID);
    setMode(second, BeamMode::BEGIN32);
    EXPECT_EQ(second->beamMode(), BeamMode::MID);

    score->deselectAll();
    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving beam tests"), [&](Transaction& tx) {
        EditBeam::resetBeamMode(tx, score.get());
    });
    EXPECT_EQ(first->beamMode(), BeamMode::AUTO);
    EXPECT_EQ(second->beamMode(), BeamMode::AUTO);
    score->undoRedo(true, &ed);
    EXPECT_EQ(first->beamMode(), BeamMode::BEGIN);
    EXPECT_EQ(second->beamMode(), BeamMode::MID);
    score->undoRedo(false, &ed);
    EXPECT_EQ(first->beamMode(), BeamMode::AUTO);
    EXPECT_EQ(second->beamMode(), BeamMode::AUTO);

    score.reset(ScoreRW::readScore("selectionfilter_data/selectionfilter1.mscx"));
    ASSERT_TRUE(score);
    ChordRest* quarter = score->firstMeasure()->firstChordRest(0);
    ASSERT_TRUE(quarter);
    ASSERT_EQ(quarter->durationType().type(), DurationType::V_QUARTER);
    setMode(quarter, BeamMode::BEGIN);
    EXPECT_EQ(quarter->beamMode(), BeamMode::AUTO);
}

TEST_F(Engraving_BeamTests, beamA)
{
    beam("Beam-A.mscx");
}

TEST_F(Engraving_BeamTests, beamB)
{
    beam("Beam-B.mscx");
}

TEST_F(Engraving_BeamTests, beamC)
{
    beam("Beam-C.mscx");
}

TEST_F(Engraving_BeamTests, beamD)
{
    beam("Beam-D.mscx");
}

TEST_F(Engraving_BeamTests, beamE)
{
    beam("Beam-E.mscx");
}

TEST_F(Engraving_BeamTests, beamF)
{
    beam("Beam-F.mscx");
}

TEST_F(Engraving_BeamTests, beamG)
{
    beam("Beam-G.mscx");
}

// make sure the beam end positions are correct for 2+ beams
TEST_F(Engraving_BeamTests, beamPositions)
{
    beam("beamPositions.mscx");
}

// if the beamNoSlope style parameter is true, all beams are flat
TEST_F(Engraving_BeamTests, beamNoSlope)
{
    beam("beamNoSlope.mscx");
}

TEST_F(Engraving_BeamTests, flippedDirection)
{
    beam("flippedDirection.mscx");
}

TEST_F(Engraving_BeamTests, wideBeams)
{
    beam("wideBeams.mscx");
}

TEST_F(Engraving_BeamTests, jianpuBeam)
{
    beam("jianpuBeam.mscx");
}

TEST_F(Engraving_BeamTests, jianpuDraggedBeamKeepsDurationLineStyle)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(BEAM_DATA_DIR + "jianpuBeam.mscx"));
    ASSERT_TRUE(score);
    ChordRest* first = score->firstMeasure()->firstChordRest(0);
    ASSERT_TRUE(first);
    Beam* beam = first->beam();
    ASSERT_TRUE(beam);
    ASSERT_TRUE(beam->onJianpuStaff());
    ASSERT_FALSE(beam->beamFragments().empty());
    const double width = beam->beamWidth();
    const double distance = beam->beamDist();
    beam->setProperty(Pid::BEAM_NO_SLOPE, false);
    beam->setPropertyFlags(Pid::BEAM_NO_SLOPE, PropertyFlags::UNSTYLED);
    const PairF position = beam->beamPos();
    beam->setBeamPos(PairF(position.first, position.second + 1.0));

    score->doLayout();

    EXPECT_FALSE(beam->getProperty(Pid::BEAM_NO_SLOPE).toBool());
    EXPECT_TRUE(beam->userModified());
    EXPECT_DOUBLE_EQ(beam->beamWidth(), width);
    EXPECT_DOUBLE_EQ(beam->beamDist(), distance);
    EXPECT_NE(beam->slope(), 0.0);

    beam->resetProperty(Pid::BEAM_NO_SLOPE);
    score->doLayout();

    EXPECT_TRUE(beam->getProperty(Pid::BEAM_NO_SLOPE).toBool());
    EXPECT_DOUBLE_EQ(beam->slope(), 0.0);
}

TEST_F(Engraving_BeamTests, jianpuBeamDefaultsToForceHorizontal)
{
    std::unique_ptr<MasterScore> score(ScoreRW::readScore(BEAM_DATA_DIR + "jianpuBeam.mscx"));
    ASSERT_TRUE(score);
    ChordRest* first = score->firstMeasure()->firstChordRest(0);
    ASSERT_TRUE(first);
    Beam* beam = first->beam();
    ASSERT_TRUE(beam);
    EXPECT_TRUE(beam->getProperty(Pid::BEAM_NO_SLOPE).toBool());

    const PairF position = beam->beamPos();
    beam->setBeamPos(PairF(position.first + 1.0, position.second + 2.0));
    score->doLayout();

    EXPECT_TRUE(beam->userModified());
    EXPECT_DOUBLE_EQ(beam->beamPos().first, beam->beamPos().second);
    EXPECT_DOUBLE_EQ(beam->slope(), 0.0);
}

TEST_F(Engraving_BeamTests, singleGraceNoteBeam)
{
    for (bool jianpu : { false, true }) {
        for (int duration : { Constants::DIVISION / 2, Constants::DIVISION / 4 }) {
            std::unique_ptr<MasterScore> score(ScoreRW::readScore(jianpu
                                                                  ? BEAM_DATA_DIR + "jianpuBeam.mscx"
                                                                  : "note_data/grace.mscx"));
            ASSERT_TRUE(score);
            Chord* chord = score->firstMeasure()->findChord(Fraction(0, 1), 0);
            ASSERT_TRUE(chord);
            score->setGraceNote(chord, chord->upNote()->pitch(), NoteType::APPOGGIATURA, duration);
            ASSERT_EQ(chord->graceNotes().size(), 1);
            Chord* grace = chord->graceNotes().front();
            score->doLayout();
            if (!jianpu) {
                EXPECT_EQ(grace->beam(), nullptr);
                continue;
            }
            Beam* beam = grace->beam();
            ASSERT_TRUE(beam);
            EXPECT_TRUE(beam->isGrace());
            ASSERT_EQ(beam->elements().size(), 1);
            EXPECT_EQ(beam->elements().front(), grace);
            ASSERT_EQ(beam->beamLineSegments().size(), duration == Constants::DIVISION / 2 ? 1 : 2);
            for (const BeamLineSegment* segment : beam->beamLineSegments()) {
                EXPECT_NEAR(segment->line.x2() - segment->line.x1(), grace->ldata()->bbox().width(), 0.001);
            }
            score->doLayout();
            EXPECT_EQ(grace->beam(), beam);
            grace->setBeamMode(BeamMode::NONE);
            score->doLayout();
            EXPECT_EQ(grace->beam(), nullptr);
        }
    }
}

TEST_F(Engraving_BeamTests, flatBeams)
{
    MasterScore* score = ScoreRW::readScore(BEAM_DATA_DIR + "flatBeams.mscx");
    ASSERT_TRUE(score);
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "flatBeams.mscx", BEAM_DATA_DIR + "flatBeams-ref.mscx"));
    delete score;
}

// cross staff beaming is not yet supported
// in the new beams code
TEST_F(Engraving_BeamTests, DISABLED_beamCrossMeasure2)
{
    beam("Beam-CrossM2.mscx");
}

TEST_F(Engraving_BeamTests, DISABLED_beamCrossMeasure3)
{
    beam("Beam-CrossM3.mscx");
}

TEST_F(Engraving_BeamTests, DISABLED_beamCrossMeasure4)
{
    beam("Beam-CrossM4.mscx");
}

//---------------------------------------------------------
//   beamCrossMeasure1
//   This method simulates following operations:
//   - Update the score
//   - Check if the beam has been recreated. If yes, this is wrong behaviour
//---------------------------------------------------------

// cross measure beams are not yet supported
// in the refactored beams code
TEST_F(Engraving_BeamTests, DISABLED_beamCrossMeasure1)
{
    MasterScore* score = ScoreRW::readScore(BEAM_DATA_DIR + "Beam-CrossM1.mscx");
    ASSERT_TRUE(score);

    Measure* first_measure = score->firstMeasure();
    ASSERT_TRUE(first_measure);

    // find the first segment that has a chord
    Segment* s = first_measure->first(SegmentType::ChordRest);
    while (s && !s->element(0)->isChord()) {
        s = s->next(SegmentType::ChordRest);
    }
    ASSERT_TRUE(s);

    // locate the first beam
    ChordRest* first_note = toChordRest(s->element(0));
    ASSERT_TRUE(first_note);

    Beam* b = first_note->beam();
    score->update();
    // locate the beam again, and check if it is still b
    Beam* new_b = first_note->beam();

    EXPECT_EQ(new_b, b);

    delete score;
}

//---------------------------------------------------------
//   beamStemDir
//   This method tests if a beam's stem direction will be set to
//   all its chords and will not affect other beams in score
//---------------------------------------------------------

TEST_F(Engraving_BeamTests, beamStemDir)
{
    MasterScore* score = ScoreRW::readScore(BEAM_DATA_DIR + "beamStemDir.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    ChordRest* cr = toChordRest(m1->findSegment(SegmentType::ChordRest, m1->tick())->element(0));

    cr->beam()->setDirection(DirectionV::UP);

    score->update();
    score->doLayout();

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "beamStemDir-01.mscx", BEAM_DATA_DIR + "beamStemDir-01-ref.mscx"));

    delete score;
}

//---------------------------------------------------------
//   flipBeamStemDir
//   This method tests if a beam's stem direction will be set to
//   all its chords and will not affect other beams in score
//   after using the flip command
//---------------------------------------------------------

TEST_F(Engraving_BeamTests, flipBeamStemDir)
{
    MasterScore* score = ScoreRW::readScore(BEAM_DATA_DIR + "flipBeamStemDir.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    ChordRest* cr = toChordRest(m1->findSegment(SegmentType::ChordRest, m1->tick())->element(0));
    Chord* c2 = toChord(cr->beam()->elements()[1]);

    score->select(c2);
    score->startCmd(TranslatableString::untranslatable("Engraving beam tests"));
    Flip::flip(score->transactionManager()->currentOrDummyTransaction(), score);
    score->endCmd();
    cr->beam()->setDirection(DirectionV::DOWN);

    score->update();
    score->doLayout();

    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "flipBeamStemDir-01.mscx", BEAM_DATA_DIR + "flipBeamStemDir-01-ref.mscx"));

    delete score;
}

//---------------------------------------------------------
//   flipTremoloStemDir
//   This method tests if a tremolo's stem direction will be set to
//   all its chords and will not affect other tremolos in score
//   after using the flip command
//---------------------------------------------------------

TEST_F(Engraving_BeamTests, flipTremoloStemDir)
{
    MasterScore* score = ScoreRW::readScore(BEAM_DATA_DIR + "flipTremoloStemDir.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    ChordRest* cr = toChordRest(m1->findSegment(SegmentType::ChordRest, m1->tick())->element(0));
    TremoloTwoChord* t = toChord(cr)->tremoloTwoChord();
    Chord* c1 = t->chord1();
    Chord* c2 = t->chord2();
    EXPECT_TRUE(t->up() && c1->up() && c2->up());

    score->select(c1->upNote());
    score->startCmd(TranslatableString::untranslatable("Engraving beam tests"));
    Flip::flip(score->transactionManager()->currentOrDummyTransaction(), score);
    score->endCmd();

    score->update();
    score->doLayout();
    EXPECT_FALSE(t->up() || c1->up() || c2->up());

    delete score;
}

TEST_F(Engraving_BeamTests, deleteBeamStemDirection)
{
    MasterScore* score = ScoreRW::readScore(BEAM_DATA_DIR + "deleteBeamStemDirection.mscx");
    ASSERT_TRUE(score);

    Measure* m1 = score->firstMeasure();
    ChordRest* cr1 = toChordRest(m1->findSegment(SegmentType::ChordRest, Fraction(0, 8))->element(0));
    ASSERT_TRUE(cr1);
    ChordRest* cr2 = toChordRest(m1->findSegment(SegmentType::ChordRest, Fraction(1, 8))->element(0));
    ASSERT_TRUE(cr2);
    ChordRest* cr3 = toChordRest(m1->findSegment(SegmentType::ChordRest, Fraction(2, 8))->element(0));
    ASSERT_TRUE(cr3);
    ChordRest* cr4 = toChordRest(m1->findSegment(SegmentType::ChordRest, Fraction(3, 8))->element(0));
    ASSERT_TRUE(cr4);

    for (ChordRest* cr : { cr1, cr2, cr3, cr4 }) {
        EXPECT_TRUE(cr->ldata()->up);
    }

    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving beam tests"), [&](Transaction& tx) {
        score->select({ cr2, cr3, cr4 }, SelectType::RANGE);
        score->cmdDeleteSelection(tx);
    });
    score->setLayoutAll();
    score->doLayout();

    EXPECT_FALSE(cr1->ldata()->up);

    score->undoRedo(true, nullptr);

    toChord(cr1)->setStemDirection(DirectionV::UP);

    score->transactionManager()->transaction(TranslatableString::untranslatable("Engraving beam tests"), [&](Transaction& tx) {
        score->select({ cr2, cr3, cr4 }, SelectType::RANGE);
        score->cmdDeleteSelection(tx);
    });
    score->setLayoutAll();
    score->doLayout();

    EXPECT_TRUE(cr1->ldata()->up);
}

TEST_F(Engraving_BeamTests, drumKitBeam)
{
    MasterScore* score = ScoreRW::readScore(BEAM_DATA_DIR + "drumKitBeam.mscx");
    ASSERT_TRUE(score);
    score->setLayoutAll();
    score->doLayout();
    Measure* m = score->firstMeasure();
    Chord* cr1 = toChord(m->findSegment(SegmentType::ChordRest, Fraction(0, 1))->element(0));
    ASSERT_TRUE(cr1);
    EXPECT_TRUE(cr1->up() && cr1->stemDirection() == DirectionV::UP);
    Chord* cr2 = toChord(m->findSegment(SegmentType::ChordRest, Fraction(2, 8))->element(0));
    ASSERT_TRUE(cr2);
    EXPECT_TRUE(cr2->up() && cr2->stemDirection() == DirectionV::UP);
    Chord* cr3 = toChord(m->findSegment(SegmentType::ChordRest, Fraction(3, 8))->element(0));
    ASSERT_TRUE(cr3);
    EXPECT_TRUE(cr3->up() && cr3->stemDirection() == DirectionV::UP);

    score->startCmd(TranslatableString::untranslatable("Engraving beam tests"));
    score->select({ cr1, cr2, cr3 }, SelectType::RANGE);
    Flip::flip(score->transactionManager()->currentOrDummyTransaction(), score);
    score->setLayoutAll();
    score->doLayout();
    score->endCmd();

    EXPECT_TRUE(!cr1->up() && cr1->stemDirection() == DirectionV::DOWN);
    EXPECT_TRUE(!cr2->up() && cr2->stemDirection() == DirectionV::DOWN);
    EXPECT_TRUE(!cr3->up() && cr3->stemDirection() == DirectionV::DOWN);

    score->undoRedo(true, nullptr);

    EXPECT_TRUE(cr1->up() && cr1->stemDirection() == DirectionV::UP);
    // These chords inherit their direction from the beam
    EXPECT_TRUE(cr2->up() && cr2->stemDirection() == DirectionV::AUTO);
    EXPECT_TRUE(cr3->up() && cr3->stemDirection() == DirectionV::AUTO);
}

namespace {
static std::unique_ptr<MasterScore> readInlineScore(const std::string& fileName, const std::string& staffBody,
                                                    const std::string& extraParts = "", const std::string& extraStaves = "")
{
    std::string xml = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                      "<museScore version=\"4.70\">\n"
                      "  <Score>\n"
                      "    <Division>480</Division>\n"
                      "    <Style><Spatium>1.764</Spatium></Style>\n"
                      "    <Part>\n"
                      "      <Staff id=\"1\"><StaffType group=\"pitched\"><name>stdNormal</name></StaffType></Staff>\n"
                      + extraParts
                      + "      <trackName>Piano</trackName>\n"
                        "      <Instrument id=\"piano\"><trackName>Piano</trackName></Instrument>\n"
                        "    </Part>\n"
                        "    <Staff id=\"1\">\n"
                      + staffBody
                      + "    </Staff>\n"
                      + extraStaves
                      + "  </Score>\n"
                        "</museScore>\n";

    std::ofstream out(fileName, std::ios::binary | std::ios::trunc);
    out.write(xml.data(), static_cast<std::streamsize>(xml.size()));
    out.close();

    return std::unique_ptr<MasterScore>(ScoreRW::readScore(muse::io::path_t(fileName), true));
}

static std::vector<ChordRest*> collectAllChordRests(MasterScore* score, track_idx_t track = 0)
{
    std::vector<ChordRest*> result;
    for (Measure* m = score->firstMeasure(); m; m = m->nextMeasure()) {
        for (Segment* s = m->first(SegmentType::ChordRest); s; s = s->next(SegmentType::ChordRest)) {
            if (ChordRest* cr = s->cr(track)) {
                result.push_back(cr);
            }
        }
    }
    return result;
}
} // namespace

TEST_F(Engraving_BeamTests, crossSystemBeamSlopeAndHeightContinuity)
{
    // Ascending [C4, D4] | lineBreak | [E4, F4]: exit Y == entry Y and slopes match
    {
        auto score = readInlineScore("cross_sys_ascending.mscx",
                                     "<Measure><LayoutBreak><subtype>line</subtype></LayoutBreak><voice>"
                                     "<TimeSig><sigN>2</sigN><sigD>4</sigD></TimeSig>"
                                     "<Rest><durationType>quarter</durationType></Rest>"
                                     "<Chord><durationType>eighth</durationType><Note><pitch>60</pitch><tpc>14</tpc></Note></Chord>"
                                     "<Chord><durationType>eighth</durationType><Note><pitch>62</pitch><tpc>16</tpc></Note></Chord>"
                                     "</voice></Measure>"
                                     "<Measure><voice>"
                                     "<Chord><BeamMode>mid</BeamMode><durationType>eighth</durationType><Note><pitch>64</pitch><tpc>18</tpc></Note></Chord>"
                                     "<Chord><durationType>eighth</durationType><Note><pitch>65</pitch><tpc>13</tpc></Note></Chord>"
                                     "<Rest><durationType>quarter</durationType></Rest>"
                                     "</voice></Measure>");
        ASSERT_TRUE(score);
        ASSERT_EQ(score->systems().size(), 2u);

        auto crs = collectAllChordRests(score.get());
        ASSERT_EQ(crs.size(), 6u);
        Beam* beam = crs[1]->beam();
        ASSERT_TRUE(beam);
        EXPECT_EQ(beam->elements().size(), 4u);
        EXPECT_EQ(crs[2]->beam(), beam);
        EXPECT_EQ(crs[3]->beam(), beam);
        EXPECT_EQ(crs[4]->beam(), beam);
        EXPECT_TRUE(beam->isCrossSystem());
        ASSERT_EQ(beam->activeBeamSegmentCount(), 2u);

        BeamSegment* seg0 = beam->beamSegments()[0];
        BeamSegment* seg1 = beam->beamSegments()[1];
        EXPECT_EQ(seg0->segmentType(), SpannerSegmentType::BEGIN);
        EXPECT_EQ(seg1->segmentType(), SpannerSegmentType::END);
        EXPECT_EQ(seg0->system(), score->systems()[0]);
        EXPECT_EQ(seg1->system(), score->systems()[1]);
        ASSERT_FALSE(seg0->beamLineSegments().empty());
        ASSERT_FALSE(seg1->beamLineSegments().empty());

        const LineF line0 = seg0->beamLineSegments().front()->line;
        const LineF line1 = seg1->beamLineSegments().front()->line;
        EXPECT_GT(line0.x2(), line0.x1());
        EXPECT_GT(line1.x2(), line1.x1());
        EXPECT_NEAR(line0.y2(), line1.y1(), 1e-4);
        EXPECT_NEAR(seg0->slope(), seg1->slope(), 1e-5);
        EXPECT_LT(seg0->slope(), 0.0);
    }

    // Mountain shape [C4, D4] | lineBreak | [F4, E4]: must stay flat like an unbroken beam
    {
        auto score = readInlineScore("cross_sys_mountain.mscx",
                                     "<Measure><LayoutBreak><subtype>line</subtype></LayoutBreak><voice>"
                                     "<TimeSig><sigN>2</sigN><sigD>4</sigD></TimeSig>"
                                     "<Rest><durationType>quarter</durationType></Rest>"
                                     "<Chord><durationType>eighth</durationType><Note><pitch>60</pitch><tpc>14</tpc></Note></Chord>"
                                     "<Chord><durationType>eighth</durationType><Note><pitch>62</pitch><tpc>16</tpc></Note></Chord>"
                                     "</voice></Measure>"
                                     "<Measure><voice>"
                                     "<Chord><BeamMode>mid</BeamMode><durationType>eighth</durationType><Note><pitch>65</pitch><tpc>13</tpc></Note></Chord>"
                                     "<Chord><durationType>eighth</durationType><Note><pitch>64</pitch><tpc>18</tpc></Note></Chord>"
                                     "<Rest><durationType>quarter</durationType></Rest>"
                                     "</voice></Measure>");
        ASSERT_TRUE(score);
        ASSERT_EQ(score->systems().size(), 2u);

        auto crs = collectAllChordRests(score.get());
        Beam* beam = crs[1]->beam();
        ASSERT_TRUE(beam);
        ASSERT_EQ(beam->activeBeamSegmentCount(), 2u);

        BeamSegment* seg0 = beam->beamSegments()[0];
        BeamSegment* seg1 = beam->beamSegments()[1];
        EXPECT_NEAR(seg0->slope(), 0.0, 1e-5);
        EXPECT_NEAR(seg1->slope(), 0.0, 1e-5);
        EXPECT_NEAR(seg0->beamLineSegments().front()->line.y2(), seg1->beamLineSegments().front()->line.y1(), 1e-4);
    }
}

TEST_F(Engraving_BeamTests, crossSystemBeamSingleNoteStubs)
{
    // 1 + 1 stub across system break: no hooks, two valid stub segments
    auto score = readInlineScore("cross_sys_1plus1.mscx",
                                 "<Measure><LayoutBreak><subtype>line</subtype></LayoutBreak><voice>"
                                 "<TimeSig><sigN>2</sigN><sigD>4</sigD></TimeSig>"
                                 "<Rest><durationType>quarter</durationType></Rest>"
                                 "<Rest><durationType>eighth</durationType></Rest>"
                                 "<Chord><durationType>eighth</durationType><Note><pitch>62</pitch><tpc>16</tpc></Note></Chord>"
                                 "</voice></Measure>"
                                 "<Measure><voice>"
                                 "<Chord><BeamMode>mid</BeamMode><durationType>eighth</durationType><Note><pitch>64</pitch><tpc>18</tpc></Note></Chord>"
                                 "<Rest><durationType>eighth</durationType></Rest>"
                                 "<Rest><durationType>quarter</durationType></Rest>"
                                 "</voice></Measure>");
    ASSERT_TRUE(score);
    ASSERT_EQ(score->systems().size(), 2u);

    auto crs = collectAllChordRests(score.get());
    Chord* c1 = toChord(crs[2]);
    Chord* c2 = toChord(crs[3]);
    ASSERT_TRUE(c1 && c2);
    EXPECT_EQ(c1->hook(), nullptr);
    EXPECT_EQ(c2->hook(), nullptr);

    Beam* beam = c1->beam();
    ASSERT_TRUE(beam);
    EXPECT_EQ(c2->beam(), beam);
    EXPECT_TRUE(beam->isCrossSystem());
    ASSERT_EQ(beam->activeBeamSegmentCount(), 2u);

    BeamSegment* seg0 = beam->beamSegments()[0];
    BeamSegment* seg1 = beam->beamSegments()[1];
    ASSERT_EQ(seg0->beamLineSegments().size(), 1u);
    ASSERT_EQ(seg1->beamLineSegments().size(), 1u);
    EXPECT_GT(seg0->beamLineSegments()[0]->line.x2() - seg0->beamLineSegments()[0]->line.x1(), 0.0);
    EXPECT_GT(seg1->beamLineSegments()[0]->line.x2() - seg1->beamLineSegments()[0]->line.x1(), 0.0);
    EXPECT_FALSE(seg0->beamLineSegments()[0]->isBeamlet);
    EXPECT_FALSE(seg1->beamLineSegments()[0]->isBeamlet);
    EXPECT_NEAR(seg0->beamLineSegments()[0]->line.y2(), seg1->beamLineSegments()[0]->line.y1(), 1e-4);

    // 1 + 2 stub across system break
    {
        auto score1N = readInlineScore("cross_sys_1plus2.mscx",
                                       "<Measure><LayoutBreak><subtype>line</subtype></LayoutBreak><voice>"
                                       "<TimeSig><sigN>2</sigN><sigD>4</sigD></TimeSig>"
                                       "<Rest><durationType>quarter</durationType></Rest>"
                                       "<Rest><durationType>eighth</durationType></Rest>"
                                       "<Chord><durationType>eighth</durationType><Note><pitch>60</pitch><tpc>14</tpc></Note></Chord>"
                                       "</voice></Measure>"
                                       "<Measure><voice>"
                                       "<Chord><BeamMode>mid</BeamMode><durationType>eighth</durationType><Note><pitch>62</pitch><tpc>16</tpc></Note></Chord>"
                                       "<Chord><durationType>eighth</durationType><Note><pitch>64</pitch><tpc>18</tpc></Note></Chord>"
                                       "<Rest><durationType>quarter</durationType></Rest>"
                                       "</voice></Measure>");
        ASSERT_TRUE(score1N);
        auto crs1N = collectAllChordRests(score1N.get());
        Chord* firstChord = toChord(crs1N[2]);
        ASSERT_TRUE(firstChord && firstChord->beam());
        EXPECT_EQ(firstChord->hook(), nullptr);
        EXPECT_TRUE(firstChord->beam()->isCrossSystem());
        EXPECT_EQ(firstChord->beam()->activeBeamSegmentCount(), 2u);
        EXPECT_FALSE(firstChord->beam()->beamSegments()[0]->beamLineSegments().empty());
        EXPECT_FALSE(firstChord->beam()->beamSegments()[0]->beamLineSegments()[0]->isBeamlet);
    }

    // 2 + 1 stub across system break
    {
        auto scoreN1 = readInlineScore("cross_sys_2plus1.mscx",
                                       "<Measure><LayoutBreak><subtype>line</subtype></LayoutBreak><voice>"
                                       "<TimeSig><sigN>2</sigN><sigD>4</sigD></TimeSig>"
                                       "<Rest><durationType>quarter</durationType></Rest>"
                                       "<Chord><durationType>eighth</durationType><Note><pitch>60</pitch><tpc>14</tpc></Note></Chord>"
                                       "<Chord><durationType>eighth</durationType><Note><pitch>62</pitch><tpc>16</tpc></Note></Chord>"
                                       "</voice></Measure>"
                                       "<Measure><voice>"
                                       "<Chord><BeamMode>mid</BeamMode><durationType>eighth</durationType><Note><pitch>64</pitch><tpc>18</tpc></Note></Chord>"
                                       "<Rest><durationType>eighth</durationType></Rest>"
                                       "<Rest><durationType>quarter</durationType></Rest>"
                                       "</voice></Measure>");
        ASSERT_TRUE(scoreN1);
        auto crsN1 = collectAllChordRests(scoreN1.get());
        Chord* lastChord = toChord(crsN1[3]);
        ASSERT_TRUE(lastChord && lastChord->beam());
        EXPECT_EQ(lastChord->hook(), nullptr);
        EXPECT_TRUE(lastChord->beam()->isCrossSystem());
        EXPECT_EQ(lastChord->beam()->activeBeamSegmentCount(), 2u);
        EXPECT_FALSE(lastChord->beam()->beamSegments()[1]->beamLineSegments().empty());
        EXPECT_FALSE(lastChord->beam()->beamSegments()[1]->beamLineSegments()[0]->isBeamlet);
    }
}

TEST_F(Engraving_BeamTests, crossSystemBeamLevelsAndRestBeaming)
{
    // 16th notes with MID vs BEGIN16
    auto make16thScore = [](const std::string& name, const std::string& mode) {
        return readInlineScore(name,
                               "<Measure><LayoutBreak><subtype>line</subtype></LayoutBreak><voice>"
                               "<TimeSig><sigN>2</sigN><sigD>4</sigD></TimeSig>"
                               "<Rest><durationType>quarter</durationType></Rest>"
                               "<Rest><durationType>eighth</durationType></Rest>"
                               "<Chord><durationType>16th</durationType><Note><pitch>64</pitch><tpc>18</tpc></Note></Chord>"
                               "<Chord><durationType>16th</durationType><Note><pitch>65</pitch><tpc>13</tpc></Note></Chord>"
                               "</voice></Measure>"
                               "<Measure><voice>"
                               "<Chord><BeamMode>" + mode + "</BeamMode><durationType>16th</durationType><Note><pitch>67</pitch><tpc>15</tpc></Note></Chord>"
                               "<Chord><durationType>16th</durationType><Note><pitch>69</pitch><tpc>17</tpc></Note></Chord>"
                               "<Rest><durationType>eighth</durationType></Rest>"
                               "<Rest><durationType>quarter</durationType></Rest>"
                               "</voice></Measure>");
    };

    {
        auto scoreMid = make16thScore("cross_sys_16_mid.mscx", "mid");
        ASSERT_TRUE(scoreMid);
        auto crs = collectAllChordRests(scoreMid.get());
        Beam* beam = crs[2]->beam();
        ASSERT_TRUE(beam && beam->isCrossSystem());
        BeamSegment* seg0 = beam->beamSegments()[0];
        BeamSegment* seg1 = beam->beamSegments()[1];
        ASSERT_EQ(seg0->beamLineSegments().size(), 2u);
        ASSERT_EQ(seg1->beamLineSegments().size(), 2u);
        EXPECT_NEAR(seg0->beamLineSegments()[0]->line.x2(), seg0->beamLineSegments()[1]->line.x2(), 1e-4);
        EXPECT_NEAR(seg1->beamLineSegments()[0]->line.x1(), seg1->beamLineSegments()[1]->line.x1(), 1e-4);
    }

    {
        auto scoreB16 = make16thScore("cross_sys_16_begin16.mscx", "begin16");
        ASSERT_TRUE(scoreB16);
        auto crs = collectAllChordRests(scoreB16.get());
        Beam* beam = crs[2]->beam();
        ASSERT_TRUE(beam && beam->isCrossSystem());
        BeamSegment* seg0 = beam->beamSegments()[0];
        BeamSegment* seg1 = beam->beamSegments()[1];
        ASSERT_EQ(seg0->beamLineSegments().size(), 2u);
        ASSERT_EQ(seg1->beamLineSegments().size(), 2u);
        // Level 0 crosses to system edge, level 1 stops at the chord
        EXPECT_GT(seg0->beamLineSegments()[0]->line.x2(), seg0->beamLineSegments()[1]->line.x2());
        EXPECT_LT(seg1->beamLineSegments()[0]->line.x1(), seg1->beamLineSegments()[1]->line.x1());
    }

    // 32nd notes with BEGIN32: levels 0 and 1 cross, level 2 stops at the chord
    {
        auto scoreB32 = readInlineScore("cross_sys_32_begin32.mscx",
                                        "<Measure><LayoutBreak><subtype>line</subtype></LayoutBreak><voice>"
                                        "<TimeSig><sigN>2</sigN><sigD>4</sigD></TimeSig>"
                                        "<Rest><durationType>quarter</durationType></Rest>"
                                        "<Rest><durationType>eighth</durationType></Rest>"
                                        "<Rest><durationType>16th</durationType></Rest>"
                                        "<Chord><durationType>32nd</durationType><Note><pitch>64</pitch><tpc>18</tpc></Note></Chord>"
                                        "<Chord><durationType>32nd</durationType><Note><pitch>65</pitch><tpc>13</tpc></Note></Chord>"
                                        "</voice></Measure>"
                                        "<Measure><voice>"
                                        "<Chord><BeamMode>begin32</BeamMode><durationType>32nd</durationType><Note><pitch>67</pitch><tpc>15</tpc></Note></Chord>"
                                        "<Chord><durationType>32nd</durationType><Note><pitch>69</pitch><tpc>17</tpc></Note></Chord>"
                                        "<Rest><durationType>16th</durationType></Rest>"
                                        "<Rest><durationType>eighth</durationType></Rest>"
                                        "<Rest><durationType>quarter</durationType></Rest>"
                                        "</voice></Measure>");
        ASSERT_TRUE(scoreB32);
        auto crs = collectAllChordRests(scoreB32.get());
        Beam* beam = crs[3]->beam();
        ASSERT_TRUE(beam && beam->isCrossSystem());
        BeamSegment* seg0 = beam->beamSegments()[0];
        BeamSegment* seg1 = beam->beamSegments()[1];
        ASSERT_EQ(seg0->beamLineSegments().size(), 3u);
        ASSERT_EQ(seg1->beamLineSegments().size(), 3u);
        EXPECT_NEAR(seg0->beamLineSegments()[0]->line.x2(), seg0->beamLineSegments()[1]->line.x2(), 1e-4);
        EXPECT_GT(seg0->beamLineSegments()[1]->line.x2(), seg0->beamLineSegments()[2]->line.x2());
        EXPECT_NEAR(seg1->beamLineSegments()[0]->line.x1(), seg1->beamLineSegments()[1]->line.x1(), 1e-4);
        EXPECT_LT(seg1->beamLineSegments()[1]->line.x1(), seg1->beamLineSegments()[2]->line.x1());
    }

    // Beamed rest crossing system break: [16th, 8th rest(mid)] | lineBreak | [16th(mid)]
    {
        auto scoreRest = readInlineScore("cross_sys_rest.mscx",
                                         "<Measure><LayoutBreak><subtype>line</subtype></LayoutBreak><voice>"
                                         "<TimeSig><sigN>2</sigN><sigD>4</sigD></TimeSig>"
                                         "<Rest><durationType>quarter</durationType></Rest>"
                                         "<Rest><durationType>16th</durationType></Rest>"
                                         "<Chord><durationType>16th</durationType><Note><pitch>64</pitch><tpc>18</tpc></Note></Chord>"
                                         "<Rest><BeamMode>mid</BeamMode><durationType>eighth</durationType></Rest>"
                                         "</voice></Measure>"
                                         "<Measure><voice>"
                                         "<Chord><BeamMode>mid</BeamMode><durationType>16th</durationType><Note><pitch>67</pitch><tpc>15</tpc></Note></Chord>"
                                         "<Rest><durationType>16th</durationType></Rest>"
                                         "<Rest><durationType>eighth</durationType></Rest>"
                                         "<Rest><durationType>quarter</durationType></Rest>"
                                         "</voice></Measure>");
        ASSERT_TRUE(scoreRest);
        auto crs = collectAllChordRests(scoreRest.get());
        Beam* beam = crs[2]->beam();
        ASSERT_TRUE(beam && beam->isCrossSystem());
        EXPECT_EQ(crs[3]->beam(), beam);
        EXPECT_EQ(crs[4]->beam(), beam);
        // Both level 0 and level 1 cross through the 8th rest
        EXPECT_EQ(beam->beamSegments()[0]->beamLineSegments().size(), 2u);
        EXPECT_EQ(beam->beamSegments()[1]->beamLineSegments().size(), 2u);
    }
}

TEST_F(Engraving_BeamTests, crossSystemBeamPageBreakSectionBreakAndVBox)
{
    // Page break preserves beam across pages with independent BspTree & accessibility links
    {
        auto score = readInlineScore("cross_sys_pagebreak.mscx",
                                     "<Measure><LayoutBreak><subtype>page</subtype></LayoutBreak><voice>"
                                     "<TimeSig><sigN>2</sigN><sigD>4</sigD></TimeSig>"
                                     "<Rest><durationType>quarter</durationType></Rest>"
                                     "<Chord><durationType>eighth</durationType><Note><pitch>60</pitch><tpc>14</tpc></Note></Chord>"
                                     "<Chord><durationType>eighth</durationType><Note><pitch>62</pitch><tpc>16</tpc></Note></Chord>"
                                     "</voice></Measure>"
                                     "<Measure><voice>"
                                     "<Chord><BeamMode>mid</BeamMode><durationType>eighth</durationType><Note><pitch>64</pitch><tpc>18</tpc></Note></Chord>"
                                     "<Chord><durationType>eighth</durationType><Note><pitch>65</pitch><tpc>13</tpc></Note></Chord>"
                                     "<Rest><durationType>quarter</durationType></Rest>"
                                     "</voice></Measure>");
        ASSERT_TRUE(score);
        ASSERT_EQ(score->pages().size(), 2u);

        auto crs = collectAllChordRests(score.get());
        Beam* beam = crs[1]->beam();
        ASSERT_TRUE(beam && beam->isCrossSystem());
        ASSERT_EQ(beam->activeBeamSegmentCount(), 2u);

        BeamSegment* seg0 = beam->beamSegments()[0];
        BeamSegment* seg1 = beam->beamSegments()[1];
        Page* page0 = score->pages()[0];
        Page* page1 = score->pages()[1];

        EXPECT_EQ(seg0->findAncestor(ElementType::PAGE), page0);
        EXPECT_EQ(seg1->findAncestor(ElementType::PAGE), page1);
        EXPECT_EQ(seg0->accessibleParentItem(), seg0->system());
        EXPECT_EQ(seg1->accessibleParentItem(), seg1->system());
        EXPECT_TRUE(muse::contains(seg0->system()->accessibleChildren(), static_cast<EngravingItem*>(seg0)));
        EXPECT_TRUE(muse::contains(seg1->system()->accessibleChildren(), static_cast<EngravingItem*>(seg1)));

        const PointF p0 = seg0->pageBoundingRect().center();
        const PointF p1 = seg1->pageBoundingRect().center();
        EXPECT_TRUE(muse::contains(page0->items(p0), static_cast<EngravingItem*>(seg0)));
        EXPECT_TRUE(muse::contains(page1->items(p1), static_cast<EngravingItem*>(seg1)));
    }

    // Section break must still break the beam
    {
        auto score = readInlineScore("cross_sys_sectionbreak.mscx",
                                     "<Measure><LayoutBreak><subtype>section</subtype></LayoutBreak><voice>"
                                     "<TimeSig><sigN>2</sigN><sigD>4</sigD></TimeSig>"
                                     "<Rest><durationType>quarter</durationType></Rest>"
                                     "<Chord><durationType>eighth</durationType><Note><pitch>60</pitch><tpc>14</tpc></Note></Chord>"
                                     "<Chord><durationType>eighth</durationType><Note><pitch>62</pitch><tpc>16</tpc></Note></Chord>"
                                     "</voice></Measure>"
                                     "<Measure><voice>"
                                     "<Chord><BeamMode>mid</BeamMode><durationType>eighth</durationType><Note><pitch>64</pitch><tpc>18</tpc></Note></Chord>"
                                     "<Chord><durationType>eighth</durationType><Note><pitch>65</pitch><tpc>13</tpc></Note></Chord>"
                                     "<Rest><durationType>quarter</durationType></Rest>"
                                     "</voice></Measure>");
        ASSERT_TRUE(score);
        auto crs = collectAllChordRests(score.get());
        EXPECT_NE(crs[1]->beam(), crs[3]->beam());
    }

    // VBox between measures must still break the beam
    {
        auto score = readInlineScore("cross_sys_vbox.mscx",
                                     "<Measure><voice>"
                                     "<TimeSig><sigN>2</sigN><sigD>4</sigD></TimeSig>"
                                     "<Rest><durationType>quarter</durationType></Rest>"
                                     "<Chord><durationType>eighth</durationType><Note><pitch>60</pitch><tpc>14</tpc></Note></Chord>"
                                     "<Chord><durationType>eighth</durationType><Note><pitch>62</pitch><tpc>16</tpc></Note></Chord>"
                                     "</voice></Measure>"
                                     "<VBox><height>5</height></VBox>"
                                     "<Measure><voice>"
                                     "<Chord><BeamMode>mid</BeamMode><durationType>eighth</durationType><Note><pitch>64</pitch><tpc>18</tpc></Note></Chord>"
                                     "<Chord><durationType>eighth</durationType><Note><pitch>65</pitch><tpc>13</tpc></Note></Chord>"
                                     "<Rest><durationType>quarter</durationType></Rest>"
                                     "</voice></Measure>");
        ASSERT_TRUE(score);
        auto crs = collectAllChordRests(score.get());
        EXPECT_NE(crs[1]->beam(), crs[3]->beam());
    }
}

TEST_F(Engraving_BeamTests, crossSystemBeamThreeSystemsAndFeathered)
{
    // 3 systems (BEGIN -> MIDDLE -> END)
    {
        auto score = readInlineScore("cross_sys_3systems.mscx",
                                     "<Measure><LayoutBreak><subtype>line</subtype></LayoutBreak><voice>"
                                     "<TimeSig><sigN>1</sigN><sigD>4</sigD></TimeSig>"
                                     "<Chord><durationType>eighth</durationType><Note><pitch>60</pitch><tpc>14</tpc></Note></Chord>"
                                     "<Chord><durationType>eighth</durationType><Note><pitch>62</pitch><tpc>16</tpc></Note></Chord>"
                                     "</voice></Measure>"
                                     "<Measure><LayoutBreak><subtype>line</subtype></LayoutBreak><voice>"
                                     "<Chord><BeamMode>mid</BeamMode><durationType>eighth</durationType><Note><pitch>64</pitch><tpc>18</tpc></Note></Chord>"
                                     "<Chord><BeamMode>mid</BeamMode><durationType>eighth</durationType><Note><pitch>65</pitch><tpc>13</tpc></Note></Chord>"
                                     "</voice></Measure>"
                                     "<Measure><voice>"
                                     "<Chord><BeamMode>mid</BeamMode><durationType>eighth</durationType><Note><pitch>67</pitch><tpc>15</tpc></Note></Chord>"
                                     "<Chord><durationType>eighth</durationType><Note><pitch>69</pitch><tpc>17</tpc></Note></Chord>"
                                     "</voice></Measure>");
        ASSERT_TRUE(score);
        ASSERT_EQ(score->systems().size(), 3u);

        auto crs = collectAllChordRests(score.get());
        Beam* beam = crs[0]->beam();
        ASSERT_TRUE(beam && beam->isCrossSystem());
        ASSERT_EQ(beam->activeBeamSegmentCount(), 3u);

        BeamSegment* seg0 = beam->beamSegments()[0];
        BeamSegment* seg1 = beam->beamSegments()[1];
        BeamSegment* seg2 = beam->beamSegments()[2];
        EXPECT_EQ(seg0->segmentType(), SpannerSegmentType::BEGIN);
        EXPECT_EQ(seg1->segmentType(), SpannerSegmentType::MIDDLE);
        EXPECT_EQ(seg2->segmentType(), SpannerSegmentType::END);
        EXPECT_NEAR(seg0->beamLineSegments()[0]->line.y2(), seg1->beamLineSegments()[0]->line.y1(), 1e-4);
        EXPECT_NEAR(seg1->beamLineSegments()[0]->line.y2(), seg2->beamLineSegments()[0]->line.y1(), 1e-4);
        EXPECT_NEAR(seg0->slope(), seg1->slope(), 1e-5);
        EXPECT_NEAR(seg1->slope(), seg2->slope(), 1e-5);
    }

    // Feathered 16th beam across system break maintains secondary beam spacing continuity across break
    {
        auto score = readInlineScore("cross_sys_feathered.mscx",
                                     "<Measure><LayoutBreak><subtype>line</subtype></LayoutBreak><voice>"
                                     "<TimeSig><sigN>2</sigN><sigD>4</sigD></TimeSig>"
                                     "<Rest><durationType>quarter</durationType></Rest>"
                                     "<Rest><durationType>eighth</durationType></Rest>"
                                     "<Chord><durationType>16th</durationType><Note><pitch>64</pitch><tpc>18</tpc></Note></Chord>"
                                     "<Chord><durationType>16th</durationType><Note><pitch>64</pitch><tpc>18</tpc></Note></Chord>"
                                     "</voice></Measure>"
                                     "<Measure><voice>"
                                     "<Chord><BeamMode>mid</BeamMode><durationType>16th</durationType><Note><pitch>64</pitch><tpc>18</tpc></Note></Chord>"
                                     "<Chord><durationType>16th</durationType><Note><pitch>64</pitch><tpc>18</tpc></Note></Chord>"
                                     "<Rest><durationType>eighth</durationType></Rest>"
                                     "<Rest><durationType>quarter</durationType></Rest>"
                                     "</voice></Measure>");
        ASSERT_TRUE(score);
        auto crs = collectAllChordRests(score.get());
        Beam* beam = crs[2]->beam();
        ASSERT_TRUE(beam && beam->isCrossSystem());
        beam->setGrowLeft(1.0);
        beam->setGrowRight(0.0);
        score->doLayout();

        BeamSegment* seg0 = beam->beamSegments()[0];
        BeamSegment* seg1 = beam->beamSegments()[1];
        ASSERT_EQ(seg0->beamLineSegments().size(), 2u);
        ASSERT_EQ(seg1->beamLineSegments().size(), 2u);
        const double gapExit = std::abs(seg0->beamLineSegments()[1]->line.y2() - seg0->beamLineSegments()[0]->line.y2());
        const double gapEntry = std::abs(seg1->beamLineSegments()[1]->line.y1() - seg1->beamLineSegments()[0]->line.y1());
        EXPECT_GT(gapExit, 0.0);
        EXPECT_NEAR(gapExit, gapEntry, 1e-4);
    }
}

TEST_F(Engraving_BeamTests, crossSystemBeamCrossStaff)
{
    auto score = readInlineScore("cross_sys_cross_staff.mscx",
                                 "<Measure><LayoutBreak><subtype>line</subtype></LayoutBreak><voice>"
                                 "<TimeSig><sigN>2</sigN><sigD>4</sigD></TimeSig>"
                                 "<Rest><durationType>quarter</durationType></Rest>"
                                 "<Chord><durationType>eighth</durationType><Note><pitch>64</pitch><tpc>18</tpc></Note></Chord>"
                                 "<Chord><staffMove>1</staffMove><durationType>eighth</durationType><Note><pitch>55</pitch><tpc>15</tpc></Note></Chord>"
                                 "</voice></Measure>"
                                 "<Measure><voice>"
                                 "<Chord><BeamMode>mid</BeamMode><durationType>eighth</durationType><Note><pitch>64</pitch><tpc>18</tpc></Note></Chord>"
                                 "<Chord><staffMove>1</staffMove><durationType>eighth</durationType><Note><pitch>55</pitch><tpc>15</tpc></Note></Chord>"
                                 "<Rest><durationType>quarter</durationType></Rest>"
                                 "</voice></Measure>",
                                 "      <Staff id=\"2\"><StaffType group=\"pitched\"><name>stdNormal</name></StaffType></Staff>\n",
                                 "    <Staff id=\"2\">"
                                 "<Measure><voice><TimeSig><sigN>2</sigN><sigD>4</sigD></TimeSig><Rest><durationType>measure</durationType><duration>2/4</duration></Rest></voice></Measure>"
                                 "<Measure><voice><Rest><durationType>measure</durationType><duration>2/4</duration></Rest></voice></Measure>"
                                 "    </Staff>\n");
    ASSERT_TRUE(score);
    ASSERT_EQ(score->systems().size(), 2u);

    auto crs = collectAllChordRests(score.get());
    Beam* beam = crs[1]->beam();
    ASSERT_TRUE(beam);
    EXPECT_TRUE(beam->cross());
    EXPECT_TRUE(beam->isCrossSystem());
    ASSERT_EQ(beam->activeBeamSegmentCount(), 2u);

    BeamSegment* seg0 = beam->beamSegments()[0];
    BeamSegment* seg1 = beam->beamSegments()[1];
    ASSERT_FALSE(seg0->beamLineSegments().empty());
    ASSERT_FALSE(seg1->beamLineSegments().empty());
    EXPECT_NEAR(seg0->beamLineSegments()[0]->line.y2(), seg1->beamLineSegments()[0]->line.y1(), 1e-4);
}

TEST_F(Engraving_BeamTests, crossSystemBeamViewSwitchAndPartialLayout)
{
    auto score = readInlineScore("cross_sys_view_switch.mscx",
                                 "<Measure><LayoutBreak><subtype>line</subtype></LayoutBreak><voice>"
                                 "<TimeSig><sigN>2</sigN><sigD>4</sigD></TimeSig>"
                                 "<Rest><durationType>quarter</durationType></Rest>"
                                 "<Chord><durationType>eighth</durationType><Note><pitch>60</pitch><tpc>14</tpc></Note></Chord>"
                                 "<Chord><durationType>eighth</durationType><Note><pitch>62</pitch><tpc>16</tpc></Note></Chord>"
                                 "</voice></Measure>"
                                 "<Measure><voice>"
                                 "<Chord><BeamMode>mid</BeamMode><durationType>eighth</durationType><Note><pitch>64</pitch><tpc>18</tpc></Note></Chord>"
                                 "<Chord><durationType>eighth</durationType><Note><pitch>65</pitch><tpc>13</tpc></Note></Chord>"
                                 "<Rest><durationType>quarter</durationType></Rest>"
                                 "</voice></Measure>");
    ASSERT_TRUE(score);
    auto crs = collectAllChordRests(score.get());
    Beam* beam = crs[1]->beam();
    ASSERT_TRUE(beam && beam->isCrossSystem());

    // Switch to Continuous View -> becomes single-system Beam
    score->setLayoutMode(LayoutMode::LINE);
    score->doLayout();
    EXPECT_FALSE(beam->isCrossSystem());
    EXPECT_FALSE(beam->beamLineSegments().empty());

    // Switch back to Page View -> restores cross-system BeamSegments
    score->setLayoutMode(LayoutMode::PAGE);
    score->doLayout();
    ASSERT_TRUE(beam->isCrossSystem());
    ASSERT_EQ(beam->activeBeamSegmentCount(), 2u);

    // Partial layout on measure 2 after raising 3rd note to create a mountain shape -> updates system 1 stub to flat
    Chord* c3 = toChord(crs[3]);
    c3->upNote()->setPitch(72);
    c3->upNote()->setTpcFromPitch();
    Measure* m2 = c3->measure();
    score->doLayoutRange(m2->tick(), m2->endTick());

    BeamSegment* seg0 = beam->beamSegments()[0];
    BeamSegment* seg1 = beam->beamSegments()[1];
    EXPECT_NEAR(seg0->slope(), 0.0, 1e-5);
    EXPECT_NEAR(seg1->slope(), 0.0, 1e-5);
    EXPECT_NEAR(seg0->beamLineSegments()[0]->line.y2(), seg1->beamLineSegments()[0]->line.y1(), 1e-4);
}

TEST_F(Engraving_BeamTests, crossSystemBeamGripEditFlipAndMscxRoundTrip)
{
    auto score = readInlineScore("cross_sys_edit.mscx",
                                 "<Measure><LayoutBreak><subtype>line</subtype></LayoutBreak><voice>"
                                 "<TimeSig><sigN>2</sigN><sigD>4</sigD></TimeSig>"
                                 "<Rest><durationType>quarter</durationType></Rest>"
                                 "<Chord><durationType>eighth</durationType><Note><pitch>60</pitch><tpc>14</tpc></Note></Chord>"
                                 "<Chord><durationType>eighth</durationType><Note><pitch>62</pitch><tpc>16</tpc></Note></Chord>"
                                 "</voice></Measure>"
                                 "<Measure><voice>"
                                 "<Chord><BeamMode>mid</BeamMode><durationType>eighth</durationType><Note><pitch>64</pitch><tpc>18</tpc></Note></Chord>"
                                 "<Chord><durationType>eighth</durationType><Note><pitch>65</pitch><tpc>13</tpc></Note></Chord>"
                                 "<Rest><durationType>quarter</durationType></Rest>"
                                 "</voice></Measure>");
    ASSERT_TRUE(score);
    auto crs = collectAllChordRests(score.get());
    Beam* beam = crs[1]->beam();
    ASSERT_TRUE(beam && beam->isCrossSystem());
    ASSERT_EQ(beam->activeBeamSegmentCount(), 2u);

    BeamSegment* seg0 = beam->beamSegments()[0];
    BeamSegment* seg1 = beam->beamSegments()[1];
    const PairF origPos0 = beam->beamPos(0);
    const PairF origPos1 = beam->beamPos(1);

    // Drag END grip on System 2 segment only
    EditData ed;
    ed.curGrip = Grip::END;
    ed.delta = PointF(0.0, -2.0 * beam->spatium());
    score->startCmd(TranslatableString::untranslatable("Drag cross-system beam segment"));
    seg1->startEdit(ed);
    seg1->dragGrip(ed);
    score->endCmd();
    score->doLayout();

    EXPECT_TRUE(beam->userModified());
    EXPECT_NEAR(beam->beamPos(0).first, origPos0.first, 1e-4);
    EXPECT_NEAR(beam->beamPos(0).second, origPos0.second, 1e-4);
    EXPECT_NEAR(beam->beamPos(1).first, origPos1.first, 1e-4);
    EXPECT_NEAR(beam->beamPos(1).second, origPos1.second - 2.0, 1e-4);

    // Undo and redo grip drag cleanly without dangling segment pointers
    EditData undoEd;
    score->undoRedo(true, &undoEd);
    score->doLayout();
    EXPECT_NEAR(beam->beamPos(1).second, origPos1.second, 1e-4);
    score->undoRedo(false, &undoEd);
    score->doLayout();
    EXPECT_NEAR(beam->beamPos(1).second, origPos1.second - 2.0, 1e-4);

    // Save and reload MSCX: both <Fragment> elements persist
    ASSERT_TRUE(ScoreRW::saveScore(score.get(), "cross_sys_edit_roundtrip.mscx"));
    std::unique_ptr<MasterScore> reopened(ScoreRW::readScore("cross_sys_edit_roundtrip.mscx", true));
    ASSERT_TRUE(reopened);
    auto reopenedCrs = collectAllChordRests(reopened.get());
    Beam* reopenedBeam = reopenedCrs[1]->beam();
    ASSERT_TRUE(reopenedBeam && reopenedBeam->isCrossSystem());
    EXPECT_TRUE(reopenedBeam->userModified());
    ASSERT_GE(reopenedBeam->beamFragments().size(), 2u);
    EXPECT_NEAR(reopenedBeam->beamPos(0).second, origPos0.second, 1e-2);
    EXPECT_NEAR(reopenedBeam->beamPos(1).second, origPos1.second - 2.0, 1e-2);

    // Flip with seg1 selected flips the whole logical Beam
    const bool wasUp = beam->up();
    score->select(seg1, SelectType::SINGLE);
    score->startCmd(TranslatableString::untranslatable("Flip cross-system beam segment"));
    Flip::flip(score->transactionManager()->currentOrDummyTransaction(), score.get());
    score->endCmd();
    score->doLayout();
    EXPECT_NE(beam->up(), wasUp);
    EXPECT_EQ(seg0->beam(), beam);
}
