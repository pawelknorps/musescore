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

#ifndef MU_ENGRAVING_SWING_H
#define MU_ENGRAVING_SWING_H

#include "types/fraction.h"

namespace mu::engraving {
class Chord;
struct SwingParameters;

class Swing
{
public:
    struct ChordDurationAdjustment
    {
        double remainingDurationMultiplier = 0.;
        double durationMultiplier = 0.;

        bool isNull() const;
    };

    static ChordDurationAdjustment applySwing(const Chord* chord, const SwingParameters& params);
    static void swingAdjustParams(const Chord* chord, const SwingParameters& params, int& onTime, int& gateTime);

    /// Applies the same swing transform to an arbitrary chordrest-like position (e.g. a chord symbol),
    /// described by its tick within the measure (including the anacrusis offset) and its nominal duration.
    /// `subdivided` tells whether the position falls on a subdivided beat that must not swing.
    static ChordDurationAdjustment applySwing(const Fraction& tickInMeasure, int actualTicks, bool subdivided,
                                              const SwingParameters& params);
};
}

#endif // MU_ENGRAVING_SWING_H
