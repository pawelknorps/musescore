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

#include "swing.h"

#include "realfn.h"

#include "chord.h"
#include "measure.h"
#include "navigate.h"
#include "staff.h"

using namespace mu::engraving;

bool Swing::ChordDurationAdjustment::isNull() const
{
    return muse::RealIsNull(remainingDurationMultiplier) && muse::RealIsNull(durationMultiplier);
}

//---------------------------------------------------------
//   isSubdivided
//   Check for subdivided beat
//---------------------------------------------------------

static bool isSubdivided(const ChordRest* chord, int swingUnit)
{
    if (!chord) {
        return false;
    }

    const ChordRest* prev = prevChordRest(chord);
    if (chord->actualTicks().ticks() < swingUnit || (prev && prev->actualTicks().ticks() < swingUnit)) {
        return true;
    }

    return false;
}

//---------------------------------------------------------
//   swingAdjustParamsAtTick
//   Core swing arithmetic shared by notation chords and chord symbols.
//   startTick is measured from the measure start, including the anacrusis offset.
//---------------------------------------------------------

static void swingAdjustParamsAtTick(int startTick, int ticksDuration, bool startSubdivided, bool endSubdivided,
                                    const SwingParameters& params, int& onTime, int& gateTime)
{
    int swingBeat            = params.swingUnit * 2;
    double swingTickAdjust   = ((double)swingBeat) * (((double)(params.swingRatio - 50)) / 100.0);
    double swingActualAdjust = (swingTickAdjust / (double)ticksDuration) * 1000.0;

    //Check the position of the chord to apply changes accordingly
    if (startTick % swingBeat == params.swingUnit) {
        if (!startSubdivided) {
            onTime = onTime + swingActualAdjust;
            gateTime = (200 - (gateTime + (swingActualAdjust / 10)));
        }
    }

    int endTick = startTick + ticksDuration;
    if (endTick % swingBeat == params.swingUnit) {
        if (!endSubdivided) {
            gateTime = gateTime + (swingActualAdjust / 10);
        }
    }
}

static Swing::ChordDurationAdjustment makeDurationAdjustment(int onTime, int gateTime)
{
    if (gateTime <= 0) {
        gateTime = 100;
    }

    Swing::ChordDurationAdjustment result;
    result.remainingDurationMultiplier = static_cast<double>(onTime) / 1000.;
    result.durationMultiplier = static_cast<double>(gateTime) / 100.;

    return result;
}

void Swing::swingAdjustParams(const Chord* chord, const SwingParameters& params, int& onTime, int& gateTime)
{
    Fraction tick = chord->rtick() + chord->measure()->anacrusisOffset();

    const ChordRest* ncr = nextChordRest(chord);
    swingAdjustParamsAtTick(tick.ticks(), chord->actualTicks().ticks(),
                            isSubdivided(chord, params.swingUnit), isSubdivided(ncr, params.swingUnit),
                            params, onTime, gateTime);
}

Swing::ChordDurationAdjustment Swing::applySwing(const Chord* chord, const SwingParameters& params)
{
    int onTime = 0;
    int gateTime = 100;

    swingAdjustParams(chord, params, onTime, gateTime);

    return makeDurationAdjustment(onTime, gateTime);
}

Swing::ChordDurationAdjustment Swing::applySwing(const Fraction& tickInMeasure, int actualTicks, bool subdivided,
                                                 const SwingParameters& params)
{
    int onTime = 0;
    int gateTime = 100;

    swingAdjustParamsAtTick(tickInMeasure.ticks(), actualTicks, subdivided, subdivided, params, onTime, gateTime);

    return makeDurationAdjustment(onTime, gateTime);
}
