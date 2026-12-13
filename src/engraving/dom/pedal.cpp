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

#include "pedal.h"

#include <optional>

#include "chord.h"
#include "chordrest.h"
#include "measure.h"
#include "note.h"
#include "part.h"
#include "rest.h"
#include "score.h"
#include "system.h"
#include "text.h"

#include "log.h"

using namespace mu;

namespace mu::engraving {
static const ElementStyle pedalStyle {
    { Sid::pedalText,                          Pid::BEGIN_TEXT },
    { Sid::pedalContinueText,                  Pid::CONTINUE_TEXT },
    { Sid::pedalRosetteEndText,                Pid::END_TEXT },
    { Sid::pedalFontFace,                      Pid::BEGIN_FONT_FACE },
    { Sid::pedalFontFace,                      Pid::CONTINUE_FONT_FACE },
    { Sid::pedalFontFace,                      Pid::END_FONT_FACE },
    { Sid::pedalFontSize,                      Pid::BEGIN_FONT_SIZE },
    { Sid::pedalFontSize,                      Pid::CONTINUE_FONT_SIZE },
    { Sid::pedalFontSize,                      Pid::END_FONT_SIZE },
    { Sid::pedalFontStyle,                     Pid::BEGIN_FONT_STYLE },
    { Sid::pedalFontStyle,                     Pid::CONTINUE_FONT_STYLE },
    { Sid::pedalFontStyle,                     Pid::END_FONT_STYLE },
    { Sid::pedalMusicalSymbolsScale,           Pid::BEGIN_TEXT_MUSICAL_SYMBOLS_SCALE },
    { Sid::pedalMusicalSymbolsScale,           Pid::CONTINUE_TEXT_MUSICAL_SYMBOLS_SCALE },
    { Sid::pedalMusicalSymbolsScale,           Pid::END_TEXT_MUSICAL_SYMBOLS_SCALE },
    { Sid::dummyMusicalSymbolSize,             Pid::BEGIN_TEXT_MUSIC_SYMBOLS_SIZE },
    { Sid::dummyMusicalSymbolSize,             Pid::CONTINUE_TEXT_MUSIC_SYMBOLS_SIZE },
    { Sid::dummyMusicalSymbolSize,             Pid::END_TEXT_MUSIC_SYMBOLS_SIZE },
    { Sid::pedalTextAlign,                     Pid::BEGIN_TEXT_ALIGN },
    { Sid::pedalTextAlign,                     Pid::CONTINUE_TEXT_ALIGN },
    { Sid::pedalTextAlign,                     Pid::END_TEXT_ALIGN },
    { Sid::pedalPosition,                      Pid::BEGIN_TEXT_POSITION },
    { Sid::pedalPosition,                      Pid::CONTINUE_TEXT_POSITION },
    { Sid::pedalPosition,                      Pid::END_TEXT_POSITION },
    { Sid::pedalHookHeight,                    Pid::BEGIN_HOOK_HEIGHT },
    { Sid::pedalHookHeight,                    Pid::END_HOOK_HEIGHT },
    { Sid::pedalLineWidth,                     Pid::LINE_WIDTH },
    { Sid::pedalDashLineLen,                   Pid::DASH_LINE_LEN },
    { Sid::pedalDashGapLen,                    Pid::DASH_GAP_LEN },
    { Sid::pedalPlacement,                     Pid::PLACEMENT },
    { Sid::pedalLineStyle,                     Pid::LINE_STYLE },
    { Sid::pedalPosBelow,                      Pid::OFFSET },
    { Sid::pedalFontSpatiumDependent,          Pid::TEXT_SIZE_SPATIUM_DEPENDENT },
    { Sid::pedalEndLineArrowHeight,            Pid::END_LINE_ARROW_HEIGHT },
    { Sid::pedalEndLineArrowWidth,             Pid::END_LINE_ARROW_WIDTH },
    { Sid::pedalBeginLineArrowHeight,          Pid::BEGIN_LINE_ARROW_HEIGHT },
    { Sid::pedalBeginLineArrowWidth,           Pid::BEGIN_LINE_ARROW_WIDTH },
    { Sid::pedalEndFilledArrowHeight,          Pid::END_FILLED_ARROW_HEIGHT },
    { Sid::pedalEndFilledArrowWidth,           Pid::END_FILLED_ARROW_WIDTH },
    { Sid::pedalBeginFilledArrowHeight,        Pid::BEGIN_FILLED_ARROW_HEIGHT },
    { Sid::pedalBeginFilledArrowWidth,         Pid::BEGIN_FILLED_ARROW_WIDTH },
};

const String Pedal::PEDAL_SYMBOL = u"<sym>keyboardPedalPed</sym>";
const String Pedal::STAR_SYMBOL = u"<sym>keyboardPedalUp</sym>";

PedalSegment::PedalSegment(Pedal* sp, System* parent)
    : TextLineBaseSegment(ElementType::PEDAL_SEGMENT, sp, parent, ElementFlag::MOVABLE | ElementFlag::ON_STAFF)
{
    m_text->setTextStyleType(propertyDefault(Pid::TEXT_STYLE).value<TextStyleType>());
    m_endText->setTextStyleType(propertyDefault(Pid::TEXT_STYLE).value<TextStyleType>());
}

//---------------------------------------------------------
//   getPropertyStyle
//---------------------------------------------------------

Sid PedalSegment::getPropertyStyle(Pid pid) const
{
    if (pid == Pid::OFFSET) {
        return spanner()->placeAbove() ? Sid::pedalPosAbove : Sid::pedalPosBelow;
    }
    return TextLineBaseSegment::getPropertyStyle(pid);
}

Sid Pedal::getPropertyStyle(Pid pid) const
{
    switch (pid) {
    case Pid::OFFSET:
        return placeAbove() ? Sid::pedalPosAbove : Sid::pedalPosBelow;
    case Pid::END_TEXT:
        return lineVisible() ? Sid::pedalEndText : Sid::pedalRosetteEndText;
    case Pid::BEGIN_TEXT:
        return beginHookType() == HookType::NONE ? Sid::pedalText : Sid::pedalHookText;
    case Pid::CONTINUE_TEXT:
        return beginHookType() == HookType::NONE ? Sid::pedalContinueText : Sid:: pedalContinueHookText;
    default:
        return TextLineBase::getPropertyStyle(pid);
    }
}

//---------------------------------------------------------
//   Pedal
//---------------------------------------------------------

Pedal::Pedal(EngravingItem* parent)
    : TextLineBase(ElementType::PEDAL, parent)
{
    initElementStyle(&pedalStyle);
    setLineVisible(true);

    resetProperty(Pid::LINE_WIDTH);
    resetProperty(Pid::LINE_STYLE);

    resetProperty(Pid::BEGIN_HOOK_TYPE);
    resetProperty(Pid::END_HOOK_TYPE);

    resetProperty(Pid::BEGIN_TEXT_PLACE);
    resetProperty(Pid::LINE_VISIBLE);
    resetProperty(Pid::END_TEXT);
}

//---------------------------------------------------------
//   createLineSegment
//---------------------------------------------------------

static const ElementStyle pedalSegmentStyle {
    { Sid::pedalPosBelow, Pid::OFFSET },
    { Sid::pedalMinDistance, Pid::MIN_DISTANCE },
};

LineSegment* Pedal::createLineSegment(System* parent)
{
    PedalSegment* p = new PedalSegment(this, parent);
    p->setTrack(track());
    p->initElementStyle(&pedalSegmentStyle);
    return p;
}

//---------------------------------------------------------
//   propertyDefault
//---------------------------------------------------------

engraving::PropertyValue Pedal::propertyDefault(Pid propertyId) const
{
    switch (propertyId) {
    case Pid::LINE_WIDTH:
        return style().styleS(Sid::pedalLineWidth);              // return point, not spatium

    case Pid::LINE_STYLE:
        return style().styleV(Sid::pedalLineStyle);

    case Pid::BEGIN_TEXT:
    case Pid::CONTINUE_TEXT:
    case Pid::END_TEXT:
        return style().styleV(getPropertyStyle(propertyId));

    case Pid::BEGIN_TEXT_PLACE:
    case Pid::CONTINUE_TEXT_PLACE:
    case Pid::END_TEXT_PLACE:
        return TextPlace::LEFT;

    case Pid::BEGIN_TEXT_OFFSET:
    case Pid::CONTINUE_TEXT_OFFSET:
    case Pid::END_TEXT_OFFSET:
        return PropertyValue::fromValue(PointF(0, 0));

    case Pid::BEGIN_HOOK_TYPE:
    case Pid::END_HOOK_TYPE:
        return HookType::NONE;

    case Pid::LINE_VISIBLE:
        return true;

    case Pid::PLACEMENT:
        return style().styleV(Sid::pedalPlacement);

    case Pid::TEXT_STYLE:
        return TextStyleType::PEDAL;

    default:
        return TextLineBase::propertyDefault(propertyId);
    }
}

bool Pedal::setProperty(Pid propertyId, const PropertyValue& v)
{
    // Update style flag for text
    if (propertyId == Pid::BEGIN_HOOK_TYPE) {
        setBeginHookType(v.value<HookType>());

        PropertyFlags beginTextStyleFlag = beginText() == propertyDefault(Pid::BEGIN_TEXT).value<String>()
                                           ? PropertyFlags::STYLED : PropertyFlags::UNSTYLED;
        setPropertyFlags(Pid::BEGIN_TEXT, beginTextStyleFlag);
        PropertyFlags continueTextStyleFlag = continueText() == propertyDefault(Pid::CONTINUE_TEXT).value<String>()
                                              ? PropertyFlags::STYLED : PropertyFlags::UNSTYLED;
        setPropertyFlags(Pid::CONTINUE_TEXT, continueTextStyleFlag);
    } else if (propertyId == Pid::LINE_VISIBLE) {
        setLineVisible(v.toBool());
        PropertyFlags endTextStyleFlag = endText() == propertyDefault(Pid::END_TEXT).value<String>()
                                         ? PropertyFlags::STYLED : PropertyFlags::UNSTYLED;
        setPropertyFlags(Pid::END_TEXT, endTextStyleFlag);
    } else {
        return TextLineBase::setProperty(propertyId, v);
    }

    triggerLayout();
    return true;
}

Pedal* Pedal::findNextInStaff() const
{
    Fraction endTick = tick2();
    auto spanners = score()->spannerMap().findOverlapping(endTick.ticks(), score()->endTick().ticks());
    for (auto element : spanners) {
        Spanner* spanner = element.value;
        if (spanner->isPedal() && spanner != this && spanner->staffIdx() == staffIdx() && spanner->tick() == endTick) {
            return toPedal(spanner);
        }
    }

    return nullptr;
}

Pedal* Pedal::findPrevInStaff() const
{
    const Fraction startTick = tick();
    if (startTick <= Fraction(0, 1)) {
        return nullptr;
    }

    auto spanners = score()->spannerMap().findOverlapping(startTick.ticks(), startTick.ticks());
    for (auto element : spanners) {
        Spanner* spanner = element.value;
        if (spanner->isPedal() && spanner != this && spanner->staffIdx() == staffIdx() && spanner->tick2() == startTick) {
            return toPedal(spanner);
        }
    }

    return nullptr;
}

void Pedal::triggerLayout() const
{
    Spanner::triggerLayout();
    if (score() && !score()->isPaletteScore() && part()) {
        if (const Pedal* prevPedal = findPrevInStaff()) {
            prevPedal->Spanner::triggerLayout();
        }
    }
}

bool Pedal::connect45HookToNext() const
{
    if (endHookType() != HookType::HOOK_45 || hasRosetteEnd()) {
        return false;
    }

    Pedal* nextPedal = findNextInStaff();

    return nextPedal && nextPedal->tick() == tick2() && nextPedal->beginHookType() == HookType::HOOK_45;
}

bool Pedal::hasRosetteEnd() const
{
    return !endText().empty()
           && (endHookType() == HookType::ROSETTE || endText() == STAR_SYMBOL);
}

bool Pedal::alignRosetteToEndSegment() const
{
    if (!hasRosetteEnd() || !score() || tick2() >= score()->endTick()) {
        return false;
    }

    if (findNextInStaff()) {
        return false;
    }

    const Segment* endSeg = endSegment();
    if (!endSeg || endSeg->tick() != tick2() || !(endSeg->isChordRestType() || endSeg->isTimeTickType())) {
        return false;
    }

    const Measure* endMeasure = endSeg->measure();
    if (!endMeasure || endMeasure->isMMRest()) {
        return false;
    }

    return true;
}

bool Pedal::canExtendAcrossSystemBreak() const
{
    return connect45HookToNext() || alignRosetteToEndSegment();
}

double Pedal::rosetteEndCenterOffsetX(const Segment* endSeg) const
{
    auto chordCenterOffsetX = [](const Chord* chord) -> double {
        const Note* note = chord->up() ? chord->downNote() : chord->upNote();
        return note ? chord->x() + note->x() + note->noteheadCenterX() : 0.0;
    };

    auto findPartCenterOffsetX = [this, &chordCenterOffsetX](const Segment* crSeg) -> std::optional<double> {
        const Part* p = part();
        if (!p) {
            return std::nullopt;
        }
        for (track_idx_t t = p->startTrack(); t < p->endTrack(); ++t) {
            const EngravingItem* el = crSeg->element(t);
            if (!el) {
                continue;
            }
            if (el->isChord()) {
                return chordCenterOffsetX(toChord(el));
            }
            if (el->isRest() && !toRest(el)->isFullMeasureRest()) {
                return el->x() + toRest(el)->centerX();
            }
        }
        return std::nullopt;
    };

    if (endSeg->isTimeTickType()) {
        const Segment* crSeg = endSeg->measure()->findSegmentR(SegmentType::ChordRest, endSeg->rtick());
        if (crSeg && crSeg->isActive()) {
            if (std::optional<double> partCenter = findPartCenterOffsetX(crSeg)) {
                return crSeg->x() - endSeg->x() + *partCenter;
            }
        }
        return 0.5 * symWidth(SymId::noteheadBlack);
    }

    const EngravingItem* item = endElement();
    if (!item || item->tick() != endSeg->tick()) {
        const track_idx_t tr2 = effectiveTrack2();
        item = endSeg->element(tr2);
        if (!item) {
            item = endSeg->firstElement(track2staff(tr2));
        }
    }

    if (item && item->isChord()) {
        return chordCenterOffsetX(toChord(item));
    }
    if (item && item->isRest()) {
        const Rest* rest = toRest(item);
        if (rest->isFullMeasureRest()) {
            if (std::optional<double> partCenter = findPartCenterOffsetX(endSeg)) {
                return *partCenter;
            }
            return rest->centerX();
        }
        return rest->x() + rest->centerX();
    }

    return 0.5 * symWidth(SymId::noteheadBlack);
}

double Pedal::startOffsetX(const Segment* startSeg) const
{
    if (beginText() == PEDAL_SYMBOL) {
        return -0.5 * spatium();
    }
    if (beginHookType() == HookType::HOOK_90 || beginHookType() == HookType::HOOK_90T) {
        return 0.5 * absoluteFromSpatium(lineWidth());
    }
    if (beginHookType() == HookType::HOOK_45) {
        const EngravingItem* item = startElement();
        if (!item || item->tick() != startSeg->tick()) {
            item = startSeg->element(track());
            if (!item) {
                item = startSeg->firstElement(staffIdx());
            }
        }
        if (item && item->isChord()) {
            return 0.5 * toChord(item)->downNote()->headWidth();
        }
        if (item && item->isRest()) {
            return toRest(item)->centerX();
        }
    }
    return 0.0;
}

//---------------------------------------------------------
//   linePos
//    return System() coordinates
//---------------------------------------------------------

PointF Pedal::linePos(Grip grip, System** sys) const
{
    bool start = grip == Grip::START;

    if (start) {
        Segment* startSeg = startSegment();
        if (!startSeg) {
            return PointF();
        }
        *sys = startSeg->measure()->system();
        double x = startSeg->x() + startSeg->measure()->x() + startOffsetX(startSeg);
        return PointF(x, 0.0);
    }

    Segment* endSeg = endSegment();
    if (!endSeg) {
        return PointF();
    }

    Pedal* nextPedal = findNextInStaff();

    if (nextPedal && endHookType() == HookType::HOOK_45 && !hasRosetteEnd()) {
        *sys = endSeg->measure()->system();
        double x = endSeg->x() + endSeg->measure()->x();
        EngravingItem* item = endElement();
        if (item && item->isChord()) {
            Note* downNote = toChord(item)->downNote();
            x += 0.5 * downNote->headWidth();
        } else if (item && item->isRest()) {
            x += toRest(item)->centerX();
        }
        return PointF(x, 0.0);
    }

    if (alignRosetteToEndSegment()) {
        *sys = endSeg->measure()->system();
        double x = endSeg->x() + endSeg->measure()->x() + rosetteEndCenterOffsetX(endSeg);
        return PointF(x, 0.0);
    }

    const bool endAtBarStart = endSeg->rtick() == Fraction(0, 1);
    const bool endAtMeasureEnd = endSeg->measure() && endSeg->rtick() >= endSeg->measure()->ticks();
    if (endAtBarStart) {
        const bool mmRest = style().styleB(Sid::createMultiMeasureRests);
        Segment* prevSeg = mmRest ? endSeg->prev1MM(SegmentType::EndBarLine) : endSeg->prev1(SegmentType::EndBarLine);
        if (prevSeg) {
            endSeg = prevSeg;
        }
    } else if (endAtMeasureEnd) {
        if (Segment* endBl = endSeg->measure()->findSegmentR(SegmentType::EndBarLine, endSeg->measure()->ticks())) {
            endSeg = endBl;
        }
    }

    *sys = endSeg->measure()->system();
    double x = endSeg->x() + endSeg->measure()->x();

    if (hasRosetteEnd() && nextPedal && !endSeg->isEndBarLineType()) {
        x += nextPedal->startOffsetX(endSeg) - 0.75 * spatium();
    } else {
        x -= (endSeg->isChordRestType() && nextPedal ? 1.25 : 0.75) * spatium();
    }

    return PointF(x, 0.0);
}
}
