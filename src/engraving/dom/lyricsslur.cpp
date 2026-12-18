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

#include "lyricsslur.h"

#include "../editing/editspanner.h"
#include "../editing/mscoreview.h"
#include "../editing/navigation.h"
#include "../editing/transaction/transaction.h"
#include "../rendering/iscorerenderer.h"

#include "dummyparent.h"
#include "lyrics.h"
#include "masterscore.h"
#include "score.h"

using namespace mu::engraving;

namespace mu::engraving {
static constexpr double LYRICS_SLUR_WIDTH_SCALE = 0.85;

//---------------------------------------------------------
//   LyricsSlurSegment
//---------------------------------------------------------

LyricsSlurSegment::LyricsSlurSegment(LyricsSlur* sp)
    : SlurTieSegment(ElementType::LYRICS_SLUR_SEGMENT, sp)
{
}

LyricsSlurSegment::LyricsSlurSegment(const LyricsSlurSegment& other)
    : SlurTieSegment(other)
{
}

int LyricsSlurSegment::verse() const
{
    return lyricsSlur()->verse();
}

bool LyricsSlurSegment::lyricsPlaceAbove() const
{
    return lyricsSlur()->lyricsPlaceAbove();
}

bool LyricsSlurSegment::lyricsAddToSkyline() const
{
    return lyricsSlur()->lyricsAddToSkyline();
}

double LyricsSlurSegment::lineSpacing() const
{
    return lyricsSlur()->lineSpacing();
}

bool LyricsSlurSegment::isEditAllowed(EditData& ed) const
{
    if (SlurTieSegment::isEditAllowed(ed)) {
        return true;
    }

    const bool moveStart = ed.curGrip == Grip::START;
    const bool moveEnd = ed.curGrip == Grip::END || ed.curGrip == Grip::DRAG;

    if (!((ed.modifiers & ShiftModifier)
          && (isSingleType() || (isBeginType() && moveStart) || (isEndType() && moveEnd)))) {
        return false;
    }

    return ed.key == Key_Left || ed.key == Key_Right;
}

bool LyricsSlurSegment::edit(EditData& ed)
{
    if (!isEditAllowed(ed)) {
        return false;
    }

    if (SlurTieSegment::edit(ed)) {
        return true;
    }

    LyricsSlur* ls = lyricsSlur();
    const bool moveStart = ed.curGrip == Grip::START;
    Lyrics* anchorLyrics = moveStart ? ls->startLyrics() : ls->endLyrics();
    Lyrics* otherLyrics = moveStart ? ls->endLyrics() : ls->startLyrics();
    if (!anchorLyrics || !otherLyrics) {
        return false;
    }

    Lyrics* targetLyrics = nullptr;
    if (ed.key == Key_Left) {
        targetLyrics = Navigation::prevLyrics(anchorLyrics);
    } else if (ed.key == Key_Right) {
        targetLyrics = Navigation::nextLyrics(anchorLyrics);
    } else {
        return false;
    }

    if (!targetLyrics) {
        return true;
    }

    // Keep start at or before end; equality is valid for a single-syllable slur.
    if (moveStart && targetLyrics->tick() > otherLyrics->tick()) {
        return true;
    }
    if (!moveStart && targetLyrics->tick() < otherLyrics->tick()) {
        return true;
    }

    changeAnchor(ed, targetLyrics);
    return true;
}

void LyricsSlurSegment::dragGrip(EditData& ed)
{
    const Grip g = ed.curGrip;

    switch (g) {
    case Grip::START:
    case Grip::END:
        ups(g).off += ed.delta;
        if ((g == Grip::START && isSingleBeginType()) || (g == Grip::END && isSingleEndType())) {
            LyricsSlur* ls = lyricsSlur();
            EngravingItem* e = ed.view() ? ed.view()->elementNear(ed.pos) : nullptr;
            if (e && e->isLyrics()) {
                Lyrics* lyr = toLyrics(e);
                const bool sameRow = lyr->staffIdx() == ls->staffIdx()
                                     && lyr->verse() == ls->verse()
                                     && lyr->placeAbove() == ls->lyricsPlaceAbove();
                const bool validOrder = (g == Grip::END && lyr->tick() >= ls->tick())
                                        || (g == Grip::START && lyr->tick() <= ls->tick2());
                if (sameRow && validOrder && ed.modifiers != (ShiftModifier | ControlModifier)) {
                    ed.view()->setDropTarget(lyr);
                    Lyrics* current = g == Grip::START ? ls->startLyrics() : ls->endLyrics();
                    if (lyr != current) {
                        changeAnchor(ed, lyr);
                    }
                }
            } else if (ed.view()) {
                ed.view()->setDropTarget(nullptr);
            }
        }
        renderer()->computeBezier(this);
        break;
    case Grip::BEZIER1:
    case Grip::BEZIER2:
        ups(g).off += ed.delta;
        renderer()->computeBezier(this);
        break;
    case Grip::SHOULDER:
        ups(g).off = PointF();
        renderer()->computeBezier(this, ed.delta);
        break;
    case Grip::DRAG:
        ups(Grip::DRAG).off = PointF();
        roffset() += ed.delta;
        break;
    default:
        UNREACHABLE;
        return;
    }

    triggerLayout();
}

void LyricsSlurSegment::move(const PointF& s)
{
    // Grip positions are stored relative to pos(), so only shift the segment position.
    EngravingItem::move(s);
}

void LyricsSlurSegment::changeAnchor(EditData& ed, EngravingItem* element)
{
    Transaction& tx = masterScore()->transactionManager()->currentOrDummyTransaction();

    Lyrics* lyr = element && element->isLyrics() ? toLyrics(element) : nullptr;
    Lyrics* startLyr = lyricsSlur()->startLyrics();
    Lyrics* endLyr = lyricsSlur()->endLyrics();
    if (!lyr || !startLyr || !endLyr) {
        return;
    }

    for (EngravingObject* e : spanner()->linkList()) {
        Spanner* sp = toSpanner(e);
        tx.pushWithoutPerforming(new ChangeStartEndSpanner(sp, sp->startElement(), sp->endElement()));
    }

    if (ed.curGrip == Grip::START) {
        spanner()->undoChangeProperty(Pid::SPANNER_TICK, lyr->tick());
        const Fraction ticks = endLyr->tick() - lyr->tick();
        spanner()->undoChangeProperty(Pid::SPANNER_TICKS, ticks);
        const int diff = static_cast<int>(lyr->track() - spanner()->track());
        for (EngravingObject* e : spanner()->linkList()) {
            Spanner* s = toSpanner(e);
            s->undoChangeProperty(Pid::TRACK, s->track() + diff);
        }
        startLyr = lyr;
    } else {
        const Fraction ticks = lyr->tick() - startLyr->tick();
        spanner()->undoChangeProperty(Pid::SPANNER_TICKS, ticks);
        const int diff = static_cast<int>(lyr->track() - spanner()->track());
        for (EngravingObject* e : spanner()->linkList()) {
            Spanner* s = toSpanner(e);
            s->undoChangeProperty(Pid::SPANNER_TRACK2, s->track() + diff);
        }
        endLyr = lyr;
    }

    lyricsSlur()->undoChangeStartEndElements(startLyr, endLyr);

    const size_t segments = spanner()->spannerSegments().size();
    ups(ed.curGrip).off = PointF();
    renderer()->layoutItem(spanner());
    if (ed.view() && spanner()->spannerSegments().size() != segments && !spanner()->segmentsEmpty()) {
        const std::vector<SpannerSegment*>& ss = spanner()->spannerSegments();
        const bool moveEnd = ed.curGrip == Grip::END || ed.curGrip == Grip::DRAG;
        LyricsSlurSegment* newSegment = toLyricsSlurSegment(moveEnd ? ss.back() : ss.front());
        ed.view()->changeEditElement(newSegment);
        triggerLayout();
    }
}

double LyricsSlurSegment::endWidth() const
{
    return style().styleAbsolute(Sid::slurEndWidth) * LYRICS_SLUR_WIDTH_SCALE;
}

double LyricsSlurSegment::midWidth() const
{
    return style().styleAbsolute(Sid::slurMidWidth) * LYRICS_SLUR_WIDTH_SCALE;
}

double LyricsSlurSegment::dottedWidth() const
{
    return style().styleAbsolute(Sid::slurDottedWidth) * LYRICS_SLUR_WIDTH_SCALE;
}

Color LyricsSlurSegment::curColor(const rendering::PaintOptions& opt) const
{
    return EngravingItem::curColor(getProperty(Pid::VISIBLE).toBool(), getProperty(Pid::COLOR).value<Color>(), opt);
}

//---------------------------------------------------------
//   LyricsSlur
//---------------------------------------------------------

LyricsSlur::LyricsSlur(DummyParent* parent)
    : SlurTie(ElementType::LYRICS_SLUR, parent)
{
    m_up = false;
}

LyricsSlur::LyricsSlur(const LyricsSlur& other)
    : SlurTie(other)
{
}

void LyricsSlur::setTrack(track_idx_t val)
{
    EngravingItem::setTrack(val);
    for (SpannerSegment* ss : spannerSegments()) {
        ss->setTrack(val);
    }
}

Lyrics* LyricsSlur::startLyrics() const
{
    return startElement() && startElement()->isLyrics() ? toLyrics(startElement()) : nullptr;
}

Lyrics* LyricsSlur::endLyrics() const
{
    return endElement() && endElement()->isLyrics() ? toLyrics(endElement()) : nullptr;
}

int LyricsSlur::verse() const
{
    if (const Lyrics* lyr = startLyrics()) {
        return lyr->verse();
    }
    if (const Lyrics* lyr = endLyrics()) {
        return lyr->verse();
    }
    return 0;
}

bool LyricsSlur::lyricsPlaceAbove() const
{
    if (const Lyrics* lyr = startLyrics()) {
        return lyr->placeAbove();
    }
    if (const Lyrics* lyr = endLyrics()) {
        return lyr->placeAbove();
    }
    return false;
}

bool LyricsSlur::lyricsAddToSkyline() const
{
    const Lyrics* startLyr = startLyrics();
    const Lyrics* endLyr = endLyrics();
    return (startLyr && startLyr->addToSkyline()) || (endLyr && endLyr->addToSkyline());
}

double LyricsSlur::lineSpacing() const
{
    if (const Lyrics* lyr = startLyrics()) {
        return lyr->lineSpacing();
    }
    if (const Lyrics* lyr = endLyrics()) {
        return lyr->lineSpacing();
    }
    return spatium();
}

double LyricsSlur::scalingFactor() const
{
    return 1.0;
}

void LyricsSlur::undoChangeStartEndElements(Lyrics* startLyr, Lyrics* endLyr)
{
    for (EngravingObject* lsp : linkList()) {
        Spanner* sp = toSpanner(lsp);
        if (sp == this) {
            score()->undo(new ChangeSpannerElements(this, startLyr, endLyr));
        } else {
            EngravingItem* se = nullptr;
            EngravingItem* ee = nullptr;
            if (startLyr) {
                for (EngravingObject* lObj : startLyr->linkList()) {
                    EngravingItem* le = toEngravingItem(lObj);
                    if (le->score() == sp->score() && le->track() == sp->track()) {
                        se = le;
                        break;
                    }
                }
            }
            if (endLyr) {
                for (EngravingObject* lObj : endLyr->linkList()) {
                    EngravingItem* le = toEngravingItem(lObj);
                    if (le->score() == sp->score() && le->track() == sp->effectiveTrack2()) {
                        ee = le;
                        break;
                    }
                }
            }
            if (se && ee) {
                score()->undo(new ChangeStartEndSpanner(sp, se, ee));
                sp->triggerLayout();
            }
        }
    }
}
} // namespace mu::engraving
