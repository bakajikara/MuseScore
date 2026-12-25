/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2026 MuseScore Limited
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 3 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <https://www.gnu.org/licenses/>.
 */

#include "editcrossstaff.h"

#include "editchord.h"

#include "../dom/chord.h"
#include "../dom/chordrest.h"
#include "../dom/note.h"
#include "../dom/part.h"
#include "../dom/score.h"
#include "../dom/staff.h"
#include "../dom/stafftype.h"

using namespace mu::engraving;

static bool canMoveBetweenStaves(const Staff* baseStaff, const Staff* sourceStaff, const Staff* targetStaff, const Fraction& tick)
{
    if (!baseStaff || !sourceStaff || !targetStaff) {
        return false;
    }
    if (targetStaff->isLinked() != baseStaff->isLinked()) {
        return false;
    }
    const StaffGroup sourceGroup = sourceStaff->staffType(tick)->group();
    const StaffGroup targetGroup = targetStaff->staffType(tick)->group();
    return (sourceGroup == StaffGroup::STANDARD || sourceGroup == StaffGroup::JIANPU)
           && (targetGroup == StaffGroup::STANDARD || targetGroup == StaffGroup::JIANPU);
}

void EditCrossStaff::moveUp(Transaction&, Score* score, ChordRest* cr)
{
    Staff* staff  = cr->staff();
    Part* part    = staff->part();
    const int rstaffInt = static_cast<int>(staff->rstaff());
    const std::vector<Staff*>& staves = part->staves();
    if (cr->isChord() && toChord(cr)->hasCrossStaffNotes()) {
        Chord* chord = toChord(cr);
        std::vector<std::pair<Note*, int> > targetMoves;
        targetMoves.reserve(chord->notes().size());
        bool anyMoved = false;
        for (Note* note : chord->notes()) {
            const int curMove = note->staffMove();
            int nextMove = curMove;
            if (rstaffInt + curMove > 0) {
                const Staff* sourceStaff = staves.at(static_cast<size_t>(rstaffInt + curMove));
                const Staff* targetStaff = staves.at(static_cast<size_t>(rstaffInt + curMove - 1));
                if (canMoveBetweenStaves(staff, sourceStaff, targetStaff, cr->tick())) {
                    nextMove = curMove - 1;
                    anyMoved = true;
                }
            }
            targetMoves.emplace_back(note, nextMove);
        }
        if (anyMoved) {
            score->undo(new ChangeChordStaffMove(chord, std::move(targetMoves)));
        }
        return;
    }

    int staffMove = cr->staffMove();

    if (rstaffInt + staffMove <= 0) {
        return;
    }

    // we know that staffMove+rstaff-1 index exists due to the previous condition.
    const Staff* sourceStaff = staves.at(static_cast<size_t>(rstaffInt + staffMove));
    const Staff* targetStaff = staves.at(static_cast<size_t>(rstaffInt + staffMove - 1));
    if (!canMoveBetweenStaves(staff, sourceStaff, targetStaff, cr->tick())) {
        LOGD("User attempted to move a note from/to an incompatible or linked staff - ignoring.");
    } else {
        // move the chord up a staff
        score->undo(new ChangeChordStaffMove(cr, staffMove - 1));
    }
}

void EditCrossStaff::moveDown(Transaction&, Score* score, ChordRest* cr)
{
    Staff* staff  = cr->staff();
    Part* part    = staff->part();
    const int rstaffInt = static_cast<int>(staff->rstaff());
    // calculate the number of staves available so that we know whether there is another staff to move down to
    const int rstavesInt = static_cast<int>(part->nstaves());
    const std::vector<Staff*>& staves = part->staves();
    if (cr->isChord() && toChord(cr)->hasCrossStaffNotes()) {
        Chord* chord = toChord(cr);
        std::vector<std::pair<Note*, int> > targetMoves;
        targetMoves.reserve(chord->notes().size());
        bool anyMoved = false;
        for (Note* note : chord->notes()) {
            const int curMove = note->staffMove();
            int nextMove = curMove;
            if (rstaffInt + curMove < rstavesInt - 1) {
                const Staff* sourceStaff = staves.at(static_cast<size_t>(rstaffInt + curMove));
                const Staff* targetStaff = staves.at(static_cast<size_t>(rstaffInt + curMove + 1));
                if (canMoveBetweenStaves(staff, sourceStaff, targetStaff, cr->tick())) {
                    nextMove = curMove + 1;
                    anyMoved = true;
                }
            }
            targetMoves.emplace_back(note, nextMove);
        }
        if (anyMoved) {
            score->undo(new ChangeChordStaffMove(chord, std::move(targetMoves)));
        }
        return;
    }

    int staffMove = cr->staffMove();

    if (rstaffInt + staffMove >= rstavesInt - 1) {
        LOGD("moveDown staffMove==%d  rstaff %d rstaves %d", staffMove, rstaffInt, rstavesInt);
        return;
    }

    // we know that staffMove+rstaff+1 index exists due to the previous condition.
    const Staff* sourceStaff = staves.at(static_cast<size_t>(rstaffInt + staffMove));
    const Staff* targetStaff = staves.at(static_cast<size_t>(rstaffInt + staffMove + 1));
    if (!canMoveBetweenStaves(staff, sourceStaff, targetStaff, cr->tick())) {
        LOGD("User attempted to move a note from/to an incompatible or linked staff - ignoring.");
    } else {
        // move the chord down a staff
        score->undo(new ChangeChordStaffMove(cr, staffMove + 1));
    }
}

void EditCrossStaff::moveUp(Transaction&, Score* score, Note* note)
{
    Chord* chord = note ? note->chord() : nullptr;
    if (!chord || !chord->staff()) {
        return;
    }

    Staff* staff = chord->staff();
    Part* part = staff->part();
    const int rstaff = static_cast<int>(staff->rstaff());
    const int noteStaffMove = note->staffMove();

    if (rstaff + noteStaffMove <= 0) {
        return;
    }

    const std::vector<Staff*>& staves = part->staves();
    const Staff* sourceStaff = staves.at(static_cast<size_t>(rstaff + noteStaffMove));
    const Staff* targetStaff = staves.at(static_cast<size_t>(rstaff + noteStaffMove - 1));
    if (!canMoveBetweenStaves(staff, sourceStaff, targetStaff, chord->tick())) {
        LOGD("User attempted to move a note from/to an incompatible or linked staff - ignoring.");
    } else {
        score->undo(new ChangeNoteStaffMove(note, noteStaffMove - 1));
    }
}

void EditCrossStaff::moveDown(Transaction&, Score* score, Note* note)
{
    Chord* chord = note ? note->chord() : nullptr;
    if (!chord || !chord->staff()) {
        return;
    }

    Staff* staff = chord->staff();
    Part* part = staff->part();
    const int rstaff = static_cast<int>(staff->rstaff());
    const int noteStaffMove = note->staffMove();
    const int rstaves = static_cast<int>(part->nstaves());

    if (rstaff + noteStaffMove >= rstaves - 1) {
        return;
    }

    const std::vector<Staff*>& staves = part->staves();
    const Staff* sourceStaff = staves.at(static_cast<size_t>(rstaff + noteStaffMove));
    const Staff* targetStaff = staves.at(static_cast<size_t>(rstaff + noteStaffMove + 1));
    if (!canMoveBetweenStaves(staff, sourceStaff, targetStaff, chord->tick())) {
        LOGD("User attempted to move a note from/to an incompatible or linked staff - ignoring.");
    } else {
        score->undo(new ChangeNoteStaffMove(note, noteStaffMove + 1));
    }
}
