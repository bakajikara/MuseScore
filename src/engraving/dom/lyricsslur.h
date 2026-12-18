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

#pragma once

#include "slurtie.h"

#include "global/allocator.h"

namespace mu::engraving {
class Lyrics;
class LyricsSlur;

//---------------------------------------------------------
//   LyricsSlurSegment
//---------------------------------------------------------

class LyricsSlurSegment final : public SlurTieSegment
{
    OBJECT_ALLOCATOR(engraving, LyricsSlurSegment)
    DECLARE_CLASSOF(ElementType::LYRICS_SLUR_SEGMENT)

public:
    LyricsSlurSegment(LyricsSlur* sp);
    LyricsSlurSegment(const LyricsSlurSegment& other);

    LyricsSlurSegment* clone() const override { return new LyricsSlurSegment(*this); }

    LyricsSlur* lyricsSlur() const { return toLyricsSlur(spanner()); }

    int verse() const;
    bool lyricsPlaceAbove() const;
    bool lyricsAddToSkyline() const;
    double lineSpacing() const;

    bool isEditAllowed(EditData& ed) const override;
    bool edit(EditData& ed) override;
    void dragGrip(EditData& ed) override;
    void move(const PointF& s) override;

    double endWidth() const override;
    double midWidth() const override;
    double dottedWidth() const override;

    Color curColor(const rendering::PaintOptions& opt) const override;

protected:
    void changeAnchor(EditData& ed, EngravingItem* element) override;
};

//---------------------------------------------------------
//   LyricsSlur
//---------------------------------------------------------

class LyricsSlur final : public SlurTie
{
    OBJECT_ALLOCATOR(engraving, LyricsSlur)
    DECLARE_CLASSOF(ElementType::LYRICS_SLUR)

public:
    LyricsSlur(DummyParent* parent);
    LyricsSlur(const LyricsSlur& other);
    ~LyricsSlur() override = default;

    LyricsSlur* clone() const override { return new LyricsSlur(*this); }
    void setOwnershipParent(EngravingObject*) = delete;

    Anchor anchor() const override { return Anchor::LYRICS; }

    void setTrack(track_idx_t val) override;

    Lyrics* startLyrics() const;
    Lyrics* endLyrics() const;

    int verse() const;
    bool lyricsPlaceAbove() const;
    bool lyricsAddToSkyline() const;
    double lineSpacing() const;

    LyricsSlurSegment* frontSegment() { return toLyricsSlurSegment(Spanner::frontSegment()); }
    const LyricsSlurSegment* frontSegment() const { return toLyricsSlurSegment(Spanner::frontSegment()); }
    LyricsSlurSegment* backSegment() { return toLyricsSlurSegment(Spanner::backSegment()); }
    const LyricsSlurSegment* backSegment() const { return toLyricsSlurSegment(Spanner::backSegment()); }
    LyricsSlurSegment* segmentAt(int n) { return toLyricsSlurSegment(Spanner::segmentAt(n)); }
    const LyricsSlurSegment* segmentAt(int n) const { return toLyricsSlurSegment(Spanner::segmentAt(n)); }

    SlurTieSegment* newSlurTieSegment() override { return new LyricsSlurSegment(this); }

    double scalingFactor() const override;

    void undoChangeStartEndElements(Lyrics* startLyrics, Lyrics* endLyrics);

private:
    friend class Factory;
};
} // namespace mu::engraving
