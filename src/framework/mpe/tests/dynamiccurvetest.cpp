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

#include <gtest/gtest.h>

#include "mpe/events.h"

using namespace muse;

namespace {
constexpr mpe::timestamp_t RAMP_THRESHOLD = 500 * 1000; // 500 ms
constexpr int RAMP_STEPS = 8;
}

TEST(Mpe_DynamicCurve, DenseHairpinPointsStayMonotonic)
{
    //! The playback context samples a hairpin into ~24 points; the sequencer must not reshape them.
    mpe::DynamicLevelMap levels;
    constexpr int points = 24;
    for (int i = 0; i <= points; ++i) {
        levels.emplace(i * 50000, 4250 + i * 150);
    }

    const std::vector<mpe::SampledDynamicPoint> curve = mpe::sampleDynamicLevels(levels, RAMP_THRESHOLD, RAMP_STEPS);

    ASSERT_EQ(curve.size(), levels.size());
    for (size_t i = 1; i < curve.size(); ++i) {
        EXPECT_LT(curve[i - 1].timestamp, curve[i].timestamp);
        EXPECT_LT(curve[i - 1].level, curve[i].level);
    }
    EXPECT_EQ(curve.front().level, 4250);
    EXPECT_EQ(curve.back().level, 4250 + points * 150);
}

TEST(Mpe_DynamicCurve, SparseDynamicsAreRampedNotStepped)
{
    //! p at t=0, f at t=2s: a single step would jump; the curve must interpolate between them.
    mpe::DynamicLevelMap levels;
    levels.emplace(0, mpe::dynamicLevelFromType(mpe::DynamicType::p));
    levels.emplace(2000000, mpe::dynamicLevelFromType(mpe::DynamicType::f));

    const std::vector<mpe::SampledDynamicPoint> curve = mpe::sampleDynamicLevels(levels, RAMP_THRESHOLD, RAMP_STEPS);

    ASSERT_EQ(curve.size(), 2u + RAMP_STEPS);
    EXPECT_EQ(curve.front().level, mpe::dynamicLevelFromType(mpe::DynamicType::p));
    EXPECT_EQ(curve.back().level, mpe::dynamicLevelFromType(mpe::DynamicType::f));
    EXPECT_EQ(curve.back().timestamp, 2000000);

    for (size_t i = 1; i < curve.size(); ++i) {
        EXPECT_LT(curve[i - 1].timestamp, curve[i].timestamp);
        EXPECT_LT(curve[i - 1].level, curve[i].level);
    }
}

TEST(Mpe_DynamicCurve, CcValuesScaleLinearlyAndClamp)
{
    EXPECT_EQ(mpe::dynamicLevelToMidiValue(mpe::MIN_DYNAMIC_LEVEL, 127), 0);
    EXPECT_EQ(mpe::dynamicLevelToMidiValue(mpe::MAX_DYNAMIC_LEVEL, 127), 127);
    //! ppp .. fff must produce strictly ascending CC11.
    const int ccPpp = mpe::dynamicLevelToMidiValue(mpe::dynamicLevelFromType(mpe::DynamicType::ppp), 127);
    const int ccFff = mpe::dynamicLevelToMidiValue(mpe::dynamicLevelFromType(mpe::DynamicType::fff), 127);
    EXPECT_LT(ccPpp, ccFff);
    EXPECT_EQ(ccFff, 86);
    //! CC1 uses a configurable peak so a library can trim the layer crossfade.
    EXPECT_EQ(mpe::dynamicLevelToMidiValue(mpe::MAX_DYNAMIC_LEVEL, 100), 100);
    EXPECT_EQ(mpe::dynamicLevelToMidiValue(mpe::dynamicLevelFromType(mpe::DynamicType::fff), 100), 68);
}
