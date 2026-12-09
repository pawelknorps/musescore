/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-CLA-applies
 *
 * MuseScore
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

#pragma once

#include "abstractstyledialogmodel.h"

namespace mu::notation {
class AccidentalsPageModel : public AbstractStyleDialogModel
{
    Q_OBJECT

    Q_PROPERTY(mu::notation::StyleItem * bracketedAccidentalPadding READ bracketedAccidentalPadding CONSTANT)
    Q_PROPERTY(mu::notation::StyleItem * courtesyAccidentalsEnabled READ courtesyAccidentalsEnabled CONSTANT)
    Q_PROPERTY(mu::notation::StyleItem * courtesyAccidentalMeasures READ courtesyAccidentalMeasures CONSTANT)
    Q_PROPERTY(mu::notation::StyleItem * parenthesizeCourtesyAccidentals READ parenthesizeCourtesyAccidentals CONSTANT)
    Q_PROPERTY(mu::notation::StyleItem * midiChordHomonymPenalty READ midiChordHomonymPenalty CONSTANT)
    Q_PROPERTY(mu::notation::StyleItem * midiChordKeyInfluence READ midiChordKeyInfluence CONSTANT)
    Q_PROPERTY(mu::notation::StyleItem * midiMelodicKeyWeight READ midiMelodicKeyWeight CONSTANT)
    Q_PROPERTY(mu::notation::StyleItem * midiMelodicIntervalWeight READ midiMelodicIntervalWeight CONSTANT)

    Q_PROPERTY(mu::notation::StyleItem * accidFollowNoteOffset READ accidFollowNoteOffset CONSTANT)
    Q_PROPERTY(mu::notation::StyleItem * alignAccidentalOctavesAcrossSubChords READ alignAccidentalOctavesAcrossSubChords CONSTANT)
    Q_PROPERTY(mu::notation::StyleItem * keepAccidentalSecondsTogether READ keepAccidentalSecondsTogether CONSTANT)
    Q_PROPERTY(mu::notation::StyleItem * alignOffsetOctaveAccidentals READ alignOffsetOctaveAccidentals CONSTANT)

    QML_ELEMENT

public:
    explicit AccidentalsPageModel(QObject* parent = nullptr);

    StyleItem* bracketedAccidentalPadding() const;
    StyleItem* courtesyAccidentalsEnabled() const;
    StyleItem* courtesyAccidentalMeasures() const;
    StyleItem* parenthesizeCourtesyAccidentals() const;
    StyleItem* midiChordHomonymPenalty() const;
    StyleItem* midiChordKeyInfluence() const;
    StyleItem* midiMelodicKeyWeight() const;
    StyleItem* midiMelodicIntervalWeight() const;
    StyleItem* accidFollowNoteOffset() const;
    StyleItem* alignAccidentalOctavesAcrossSubChords() const;
    StyleItem* keepAccidentalSecondsTogether() const;
    StyleItem* alignOffsetOctaveAccidentals() const;
};
}
