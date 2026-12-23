/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2023 MuseScore Limited and others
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
#ifndef MU_ENGRAVING_BEAMLAYOUT_DEV_H
#define MU_ENGRAVING_BEAMLAYOUT_DEV_H

#include <vector>

#include "../../types/types.h"
#include "../../dom/beam.h"

#include "layoutcontext.h"

namespace mu::engraving {
class Beam;
class Chord;
class Rest;
class ChordRest;
class Measure;
class Score;
class Segment;
}

namespace mu::engraving::rendering::score {
class BeamLayout
{
public:

    static void layout(Beam* item, const LayoutContext& ctx);
    static void layoutIfNeed(Beam* item, const LayoutContext& ctx);
    static void layout1(Beam* item, LayoutContext& ctx);

    static bool isStartOfNonCrossBeam(ChordRest* cr);
    static bool isStartOfCrossBeam(ChordRest* cr);
    static void createBeams(LayoutContext& ctx, Measure* measure);
    static void restoreBeams(Measure* m, LayoutContext& ctx);
    static bool measureMayHaveBeamsJoinedIntoNext(const Measure* measure);
    static void breakCrossMeasureBeams(Measure* measure, LayoutContext& ctx);
    static void layoutNonCrossBeams(ChordRest* cr, LayoutContext& ctx);
    static void layoutSystem(System* system, LayoutContext& ctx, bool crossStaffOnly = false);
    static void verticalAdjustBeamedRests(Rest* rest, Beam* beam, LayoutContext& ctx);
    static void checkCrossPosAndStemConsistency(Beam* beam, LayoutContext& ctx);

    static PointF chordBeamAnchor(const Beam* item, const ChordRest* chord, ChordBeamAnchorType anchorType);
    static double chordBeamAnchorY(const Beam* item, const ChordRest* chord);
    static void setTremAnchors(Beam* item, const LayoutContext& ctx);

private:
    static void beamGraceNotes(LayoutContext& ctx, Chord* mainNote, bool after);

    static void layout2(Beam* item, BeamSegment* sysSeg, const LayoutContext& ctx, const std::vector<ChordRest*>& chordRests,
                        SpannerSegmentType, int frag);

    struct SystemBeamSpan {
        size_t firstGlobalIndex = 0;
        int incomingLevels = 0;
        int outgoingLevels = 0;
        double sysOffsetX = 0.0;
        double totalWidth = 0.0;
    };

    static void createBeamLineSegments(Beam* item, BeamSegment* sysSeg, const LayoutContext& ctx,
                                       const std::vector<ChordRest*>& chordRests,
                                       const SystemBeamSpan& span);
    static bool calcIsBeamletBefore(const Beam* item, Chord* chord, int i, int level, bool isAfter32Break, bool isAfter64Break);
    static void createBeamLineSegment(Beam* item, BeamSegment* sysSeg, ChordRest* startChord, ChordRest* endChord, int level,
                                      bool shortStems, bool startAtLeftBoundary = false, bool endAtRightBoundary = false,
                                      double sysOffsetX = 0.0, double totalWidth = 0.0);
    static void createBeamletLineSegment(Beam* item, BeamSegment* sysSeg, const LayoutContext& ctx, ChordRest* chord, bool isBefore,
                                         int level, double sysOffsetX = 0.0, double totalWidth = 0.0);

    static bool computeUpForMovedCross(Beam* item);
};
}

#endif // MU_ENGRAVING_BEAMLAYOUT_DEV_H
