/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2025 MuseScore Limited and others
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

#include "editchord.h"

#include "../dom/arpeggio.h"
#include "../dom/articulation.h"
#include "../dom/chord.h"
#include "../dom/chordrest.h"
#include "../dom/factory.h"
#include "../dom/hook.h"
#include "../dom/note.h"
#include "../dom/part.h"
#include "../dom/score.h"
#include "../dom/segment.h"
#include "../dom/staff.h"
#include "../dom/stem.h"
#include "../dom/tapping.h"
#include "../dom/tremolotwochord.h"
#include "../dom/utils.h"

using namespace mu::engraving;

void EditChord::addChordParentheses(Chord* chord, std::vector<Note*> notes, bool addToLinked, bool generated)
{
    if (notes.empty()) {
        return;
    }
    undoAddParenthesesToNotes(chord, notes, addToLinked, generated);
}

//---------------------------------------------------------
//   toggleArticulation
///   Toggle attribute \a attr for all selected notes/rests.
//---------------------------------------------------------

void EditChord::toggleArticulation(Score* score, SymId attr)
{
    std::set<Chord*> set;
    for (EngravingItem* el : score->selection().elements()) {
        if (el->isNote() || el->isChord()) {
            Chord* cr = nullptr;
            if (el->isNote()) {
                cr = toNote(el)->chord();
                if (muse::contains(set, cr)) {
                    continue;
                }
            }
            Articulation* na = Factory::createArticulation(score->dummy());
            na->setSymId(attr);
            if (!EditChord::toggleArticulation(score, el, na)) {
                delete na;
            }
            if (cr) {
                set.insert(cr);
            }
        }
    }
}

bool EditChord::toggleArticulation(Score* score, EngravingItem* el, Articulation* a)
{
    Chord* c;
    if (el->isNote()) {
        c = toNote(el)->chord();
    } else if (el->isChord()) {
        c = toChord(el);
    } else {
        return false;
    }
    Articulation* oa = c->hasArticulation(a);
    if (oa) {
        score->undoRemoveElement(oa);
        return false;
    }

    Tapping* tap = c->tapping();
    if (tap) {
        score->undoRemoveElement(tap);
    }

    if (!a->isDouble()) {
        a->setOwnershipParent(c);
        a->setTrack(c->track());
        score->undoAddElement(a);
        return true;
    }

    std::set<SymId> newSubComponentIds = splitArticulations({ a->symId() });
    for (const SymId& id : newSubComponentIds) {
        Articulation* articCopy = a->clone();
        articCopy->setSymId(id);

        if (!c->hasArticulation(articCopy)) {
            articCopy->setOwnershipParent(c);
            articCopy->setTrack(c->track());
            score->undoAddElement(articCopy);
            continue;
        }
        delete articCopy;
    }
    return true;
}

static Chord* selectedChordForVoiceColumn(EngravingItem* el)
{
    if (!el) {
        return nullptr;
    }

    Chord* chord = nullptr;
    if (el->isChord()) {
        chord = toChord(el);
    } else if (el->isNote()) {
        chord = toNote(el)->chord();
    } else if (el->isStem()) {
        chord = toStem(el)->chord();
    } else if (el->isHook()) {
        chord = toHook(el)->chord();
    }

    if (!chord || chord->isGrace() || !chord->segment()) {
        return nullptr;
    }
    return chord;
}

static std::vector<Chord*> collectSegmentStaffChords(Segment* segment, staff_idx_t staffIdx)
{
    std::vector<Chord*> result;
    if (!segment) {
        return result;
    }

    const Staff* staff = segment->score()->staff(staffIdx);
    const track_idx_t startTrack = staffIdx * VOICES;
    const track_idx_t endTrack = startTrack + VOICES;
    const Part* part = staff ? staff->part() : nullptr;
    const TrackRange range = part ? part->trackRange() : TrackRange { startTrack, endTrack };

    for (track_idx_t track = range.startTrack; track < range.endTrack; ++track) {
        EngravingItem* item = segment->element(track);
        if (item && item->isChord()) {
            Chord* chord = toChord(item);
            if (!chord->isGrace() && chord->vStaffIdx() == staffIdx) {
                result.push_back(chord);
            }
        }
    }
    return result;
}

bool EditChord::canSwapVoiceColumns(const std::vector<EngravingItem*>& elements)
{
    std::set<std::pair<Segment*, staff_idx_t>> checked;
    for (EngravingItem* el : elements) {
        Chord* chord = selectedChordForVoiceColumn(el);
        if (!chord) {
            continue;
        }
        const auto key = std::make_pair(chord->segment(), chord->vStaffIdx());
        if (!checked.insert(key).second) {
            continue;
        }
        if (collectSegmentStaffChords(key.first, key.second).size() >= 2) {
            return true;
        }
    }
    return false;
}

bool EditChord::swapVoiceColumns(Score* score)
{
    if (!score) {
        return false;
    }

    // Group selected non-grace chords by (segment, vStaffIdx)
    std::map<std::pair<Segment*, staff_idx_t>, std::set<Chord*>> selectedByGroup;
    for (EngravingItem* el : score->selection().elements()) {
        Chord* chord = selectedChordForVoiceColumn(el);
        if (!chord) {
            continue;
        }
        selectedByGroup[{ chord->segment(), chord->vStaffIdx() }].insert(chord);
    }

    bool changed = false;
    for (const auto& [key, selectedChords] : selectedByGroup) {
        Segment* segment = key.first;
        const staff_idx_t staffIdx = key.second;
        std::vector<Chord*> chords = collectSegmentStaffChords(segment, staffIdx);
        if (chords.size() < 2) {
            continue;
        }

        const bool hasExplicit = std::any_of(chords.begin(), chords.end(), [](const Chord* c) {
            return c->voiceColumnIndex() != Chord::VOICE_COLUMN_AUTO;
        });

        // Build current left-to-right column grouping
        std::vector<std::vector<Chord*>> cols;
        if (hasExplicit) {
            std::map<int, std::vector<Chord*>> colMap;
            std::vector<Chord*> autoChords;
            for (Chord* c : chords) {
                if (c->voiceColumnIndex() >= 0) {
                    colMap[c->voiceColumnIndex()].push_back(c);
                } else {
                    autoChords.push_back(c);
                }
            }
            for (Chord* c : autoChords) {
                int targetCol = 0;
                auto it0 = colMap.find(0);
                if (it0 != colMap.end()) {
                    bool collides = false;
                    for (const Chord* existing : it0->second) {
                        if (c->up() != existing->up()) {
                            const Chord* upC = c->up() ? c : existing;
                            const Chord* downC = c->up() ? existing : c;
                            if (!upC->notes().empty() && !downC->notes().empty()
                                && downC->upNote()->stringOrLine() - upC->downNote()->stringOrLine() <= 1) {
                                collides = true;
                                break;
                            }
                        } else if (!Chord::combineVoice(c, existing) && !c->notes().empty() && !existing->notes().empty()
                                   && c->upNote()->stringOrLine() <= existing->downNote()->stringOrLine() + 1
                                   && existing->upNote()->stringOrLine() <= c->downNote()->stringOrLine() + 1) {
                            collides = true;
                            break;
                        }
                    }
                    if (collides) {
                        targetCol = 1;
                        while (colMap.count(targetCol)) {
                            ++targetCol;
                        }
                    }
                }
                colMap[targetCol].push_back(c);
            }
            for (auto& [idx, group] : colMap) {
                cols.push_back(std::move(group));
            }
        } else {
            // Sort by current visual X position and group chords sharing the same X
            const double sp = score->staff(staffIdx)->spatium(segment->tick());
            const double xTolerance = 0.05 * sp;
            std::sort(chords.begin(), chords.end(), [](const Chord* a, const Chord* b) {
                if (!muse::RealIsEqual(a->pos().x(), b->pos().x())) {
                    return a->pos().x() < b->pos().x();
                }
                return a->track() < b->track();
            });
            for (Chord* c : chords) {
                if (cols.empty() || std::abs(c->pos().x() - cols.back().front()->pos().x()) > xTolerance) {
                    cols.push_back({ c });
                } else {
                    cols.back().push_back(c);
                }
            }
        }

        // Compute the swapped column order
        if (cols.size() == 1) {
            // Split stacked/shared chords (e.g. shared unison) into two columns
            std::vector<Chord*> groupA;
            std::vector<Chord*> groupB;
            for (Chord* c : cols.front()) {
                if (c->up()) {
                    groupA.push_back(c);
                } else {
                    groupB.push_back(c);
                }
            }
            if (groupA.empty() || groupB.empty()) {
                groupA.clear();
                groupB.clear();
                for (Chord* c : cols.front()) {
                    if (selectedChords.count(c)) {
                        groupA.push_back(c);
                    } else {
                        groupB.push_back(c);
                    }
                }
            }
            if (groupA.empty() || groupB.empty()) {
                groupA.clear();
                groupB.clear();
                groupA.push_back(cols.front().front());
                groupB.insert(groupB.end(), cols.front().begin() + 1, cols.front().end());
            }
            cols = { std::move(groupA), std::move(groupB) };
        } else if (cols.size() == 2) {
            std::swap(cols[0], cols[1]);
        } else {
            std::vector<size_t> selectedColIndices;
            for (size_t i = 0; i < cols.size(); ++i) {
                for (Chord* c : cols[i]) {
                    if (selectedChords.count(c)) {
                        selectedColIndices.push_back(i);
                        break;
                    }
                }
            }

            if (selectedColIndices.size() == 1) {
                const size_t idx = selectedColIndices.front();
                const size_t neighbor = (idx + 1 < cols.size()) ? (idx + 1) : (idx - 1);
                std::swap(cols[idx], cols[neighbor]);
            } else if (selectedColIndices.size() == cols.size()) {
                std::reverse(cols.begin(), cols.end());
            } else if (selectedColIndices.size() >= 2) {
                for (size_t l = 0, r = selectedColIndices.size() - 1; l < r; ++l, --r) {
                    std::swap(cols[selectedColIndices[l]], cols[selectedColIndices[r]]);
                }
            }
        }

        for (size_t colIdx = 0; colIdx < cols.size(); ++colIdx) {
            for (Chord* chord : cols[colIdx]) {
                chord->undoChangeProperty(Pid::VOICE_COLUMN_INDEX, static_cast<int>(colIdx));
                changed = true;
            }
        }
    }

    return changed;
}

void EditChord::removeChordParentheses(Chord* chord, std::vector<Note*> notes, bool addToLinked, bool generated)
{
    if (notes.empty()) {
        return;
    }
    // Split based on parentheses group
    std::map<const NoteParenthesisInfo*, std::vector<Note*> > notesByGroup;

    for (Note* n : notes) {
        const NoteParenthesisInfo* noteParenInfo = chord->findNoteParenthesisInfo(n);
        if (!noteParenInfo) {
            continue;
        }

        auto groupIt = notesByGroup.find(noteParenInfo);

        if (groupIt == notesByGroup.end()) {
            std::vector<Note*> noteVec { n };
            notesByGroup.insert(std::make_pair(noteParenInfo, noteVec));
            continue;
        }

        groupIt->second.push_back(n);
    }

    for (auto pairIterator = notesByGroup.rbegin(); pairIterator != notesByGroup.rend(); pairIterator = std::next(pairIterator)) {
        auto groupNotesPair = *pairIterator;
        const NoteParenthesisInfo* parenInfo = groupNotesPair.first;
        if (parenInfo->notes().size() == groupNotesPair.second.size()) {
            // All notes marked for paren removal, clear parentheses group
            undoClearParenthesisGroup(chord, parenInfo->notes(), parenInfo->leftParen(), parenInfo->rightParen(), addToLinked);
            continue;
        }

        // Only some notes marked for removal. Remove from lowest note up. This keeps the paren group splitting logic safe
        for (auto noteIterator = groupNotesPair.second.begin(); noteIterator != groupNotesPair.second.end();
             noteIterator = std::next(noteIterator)) {
            // Remove paren from single note and create new paren group for all notes below
            Note* note = *noteIterator;
            const NoteParenthesisInfo* curParenInfo = note->parenthesisInfo();
            const std::vector<Note*> notesList = curParenInfo->notes();
            Parenthesis* leftParen = curParenInfo->leftParen();
            Parenthesis* rightParen = curParenInfo->rightParen();
            auto notePos = std::find(notesList.begin(), notesList.end(), note);

            if (notePos != notesList.end() && std::next(notePos) != notesList.end() && notePos != notesList.begin()) {
                // Create new group
                std::vector<Note*> newNoteGroup(notePos + 1, notesList.end());

                for (Note* noteToRemove : newNoteGroup) {
                    if (curParenInfo->notes().size() == 1) {
                        undoClearParenthesisGroup(chord, { noteToRemove }, leftParen, rightParen, addToLinked);
                    } else {
                        undoRemoveParenthesesFromNote(chord, noteToRemove, leftParen, addToLinked);
                    }
                }

                undoAddParenthesesToNotes(chord, newNoteGroup, addToLinked, generated);
            }
            if (curParenInfo->notes().size() == 1) {
                undoClearParenthesisGroup(chord, { note }, leftParen, rightParen, addToLinked);
            } else {
                undoRemoveParenthesesFromNote(chord, note, leftParen, addToLinked);
            }
        }
    }
}

void EditChord::undoAddParenthesesToNotes(Chord* chord, std::vector<Note*> notes, bool addToLinked, bool generated)
{
    track_idx_t track = chord->track();
    Parenthesis* leftParen = Factory::createParenthesis(chord);
    leftParen->setTrack(track);
    leftParen->setDirection(DirectionH::LEFT);
    leftParen->setGenerated(generated);
    Parenthesis* rightParen = Factory::createParenthesis(chord);
    rightParen->setTrack(track);
    rightParen->setDirection(DirectionH::RIGHT);
    rightParen->setGenerated(generated);

    if (!addToLinked) {
        doAddNoteParentheses(chord, notes, leftParen, rightParen);
        return;
    }

    for (EngravingObject* linkedObject : chord->linkList()) {
        if (linkedObject == chord) {
            doAddNoteParentheses(chord, notes, leftParen, rightParen);
            continue;
        }

        Chord* linkedChord = toChord(linkedObject);
        Score* linkedScore = linkedChord->score();
        Staff* linkedStaff = linkedChord->staff();

        std::vector<Note*> linkedNotes;
        linkedNotes.reserve(notes.size());
        for (Note* note : notes) {
            Note* linkedNote = toNote(note->findLinkedInStaff(linkedStaff));
            if (!linkedNote) {
                continue;
            }
            linkedNotes.push_back(linkedNote);
        }
        if (linkedNotes.empty()) {
            continue;
        }

        Parenthesis* linkedParenLeft = toParenthesis(leftParen->linkedClone());
        linkedParenLeft->setScore(linkedScore);
        linkedParenLeft->setOwnershipParent(linkedChord);
        linkedParenLeft->setTrack(linkedChord->track());
        Parenthesis* linkedParenRight = toParenthesis(rightParen->linkedClone());
        linkedParenRight->setScore(linkedScore);
        linkedParenRight->setOwnershipParent(linkedChord);
        linkedParenRight->setTrack(linkedChord->track());

        doAddNoteParentheses(linkedChord, linkedNotes, linkedParenLeft, linkedParenRight);
    }
}

void EditChord::undoRemoveParenthesesFromNote(Chord* chord, Note* note, Parenthesis* leftParen, bool removeFromLinked)
{
    if (!removeFromLinked) {
        doRemoveSingleNoteParenthesis(chord, note, leftParen);
        return;
    }

    for (EngravingObject* linkedObject : chord->linkList()) {
        if (linkedObject == chord) {
            doRemoveSingleNoteParenthesis(chord, note, leftParen);
            continue;
        }

        Chord* linkedChord = toChord(linkedObject);
        Staff* linkedStaff = linkedChord->staff();
        Parenthesis* linkedLeftParen = toParenthesis(leftParen->findLinkedInStaff(linkedStaff));
        if (!linkedLeftParen) {
            continue;
        }

        Note* linkedNote = toNote(note->findLinkedInStaff(linkedStaff));
        if (!linkedNote) {
            continue;
        }

        const NoteParenthesisInfo* noteParenInfo = linkedChord->findNoteParenthesisInfo(linkedNote);
        if (noteParenInfo) {
            doRemoveSingleNoteParenthesis(linkedChord, linkedNote, linkedLeftParen);
        }
    }
}

void EditChord::undoClearParenthesisGroup(Chord* chord, std::vector<Note*> notes, Parenthesis* leftParen, Parenthesis* rightParen,
                                          bool removeFromLinked)
{
    if (!removeFromLinked) {
        doRemoveAllNoteParentheses(chord, leftParen);
        return;
    }

    for (EngravingObject* linkedObject : chord->linkList()) {
        if (linkedObject == chord) {
            doRemoveAllNoteParentheses(chord, leftParen);
            continue;
        }

        Chord* linkedChord = toChord(linkedObject);
        Staff* linkedStaff = linkedChord->staff();
        Parenthesis* linkedLeftParen = toParenthesis(leftParen->findLinkedInStaff(linkedStaff));
        Parenthesis* linkedRightParen = toParenthesis(rightParen->findLinkedInStaff(linkedStaff));

        if (!linkedLeftParen && !linkedRightParen) {
            continue;
        }

        std::vector<Note*> linkedNotes;
        linkedNotes.reserve(notes.size());
        for (Note* note : notes) {
            Note* linkedNote = toNote(note->findLinkedInStaff(linkedStaff));
            if (!linkedNote) {
                continue;
            }
            linkedNotes.push_back(linkedNote);
        }

        doRemoveAllNoteParentheses(linkedChord, linkedLeftParen);
    }
}

void EditChord::doAddNoteParentheses(Chord* chord, std::vector<Note*> notes, Parenthesis* leftParen, Parenthesis* rightParen)
{
    NoteParenthesisInfo* parenInfo = new NoteParenthesisInfo(leftParen, rightParen, notes);
    if (leftParen->generated()) {
        chord->addNoteParenthesisInfo(parenInfo);
    } else {
        Score* score = chord->score();
        score->undo(new AddNoteParenthesisInfo(chord, parenInfo));
    }
}

void EditChord::doRemoveSingleNoteParenthesis(Chord* chord, Note* note, Parenthesis* leftParen)
{
    if (leftParen->generated()) {
        chord->removeNoteFromParenthesisInfo(note, leftParen);

        chord->triggerLayout();
    } else {
        Score* score = chord->score();
        score->undo(new RemoveSingleNoteParentheses(chord, note, leftParen));
    }
}

void EditChord::doRemoveAllNoteParentheses(Chord* chord, Parenthesis* leftParen)
{
    if (leftParen->generated()) {
        const NoteParenthesisInfo* noteParenInfo = chord->findNoteParenthesisInfo(leftParen);

        chord->removeNoteParenthesisInfo(noteParenInfo);
        //! HACK: don't delete as it may still be used in PropertiesPanel - see Score::doUndoRemoveElement
        // delete noteParenInfo

        chord->triggerLayout();
    } else {
        Score* score = chord->score();
        NoteParenthesisInfo* noteParenInfo = chord->findNoteParenthesisInfo(leftParen);

        score->undo(new RemoveNoteParenthesisInfo(chord, noteParenInfo));
    }
}

//---------------------------------------------------------
//   ChangeChordStaffMove
//---------------------------------------------------------

void ChangeChordStaffMove::flip()
{
    int v = chordRest->staffMove();
    staff_idx_t oldStaff = chordRest->vStaffIdx();

    chordRest->setStaffMove(staffMove);
    chordRest->checkStaffMoveValidity();
    chordRest->triggerLayout();
    if (chordRest->vStaffIdx() == oldStaff) {
        return;
    }

    for (EngravingObject* e : chordRest->linkList()) {
        ChordRest* cr = toChordRest(e);
        if (cr == chordRest) {
            continue;
        }
        cr->setStaffMove(staffMove);
        cr->checkStaffMoveValidity();
        cr->triggerLayout();
    }
    staffMove = v;
}

//---------------------------------------------------------
//   SwapCR
//---------------------------------------------------------

void SwapCR::flip()
{
    Segment* s1 = cr1->segment();
    Segment* s2 = cr2->segment();
    track_idx_t track = cr1->track();

    if (cr1->isChord() && cr2->isChord() && toChord(cr1)->tremoloTwoChord()
        && (toChord(cr1)->tremoloTwoChord() == toChord(cr2)->tremoloTwoChord())) {
        TremoloTwoChord* t = toChord(cr1)->tremoloTwoChord();
        Chord* c1 = t->chord1();
        Chord* c2 = t->chord2();
        t->setOwnershipParent(toChord(c2));
        t->setChords(toChord(c2), toChord(c1));
    }

    EngravingItem* cr = s1->element(track);
    s1->setElement(track, s2->element(track));
    s2->setElement(track, cr);
    cr1->score()->setLayout(s1->tick(), cr1->staffIdx(), cr1);
    cr1->score()->setLayout(s2->tick(), cr1->staffIdx(), cr1);
}

//---------------------------------------------------------
//   ChangeSpanArpeggio
//---------------------------------------------------------

void ChangeSpanArpeggio::flip()
{
    Arpeggio* f_spanArp = m_chord->spanArpeggio();

    m_chord->setSpanArpeggio(m_spanArpeggio);
    m_spanArpeggio = f_spanArp;
}

void AddNoteParenthesisInfo::redo()
{
    m_chord->addNoteParenthesisInfo(m_noteParenInfo);

    m_chord->triggerLayout();
}

void mu::engraving::AddNoteParenthesisInfo::undo()
{
    m_chord->removeNoteParenthesisInfo(m_noteParenInfo);

    m_chord->triggerLayout();
}

void AddNoteParenthesisInfo::cleanup(bool wasDone)
{
    if (!wasDone) {
        delete m_noteParenInfo;
        m_noteParenInfo = nullptr;
    }
}

void RemoveNoteParenthesisInfo::redo()
{
    m_chord->removeNoteParenthesisInfo(m_noteParenInfo);

    m_chord->triggerLayout();
}

void RemoveNoteParenthesisInfo::undo()
{
    m_chord->addNoteParenthesisInfo(m_noteParenInfo);

    m_chord->triggerLayout();
}

void RemoveNoteParenthesisInfo::cleanup(bool wasDone)
{
    if (wasDone) {
        delete m_noteParenInfo;
        m_noteParenInfo = nullptr;
    }
}

void RemoveSingleNoteParentheses::redo()
{
    m_chord->removeNoteFromParenthesisInfo(m_note, m_paren);

    m_chord->triggerLayout();
}

void RemoveSingleNoteParentheses::undo()
{
    m_chord->addNoteToParenthesisInfo(m_note, m_paren);

    m_chord->triggerLayout();
}
