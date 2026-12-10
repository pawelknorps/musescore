/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-CLA-applies
 *
 * MuseScore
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

#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdlib>

namespace muse::vst {

//! Legato overlap arithmetic, in microseconds.
//! NOTE: kept header-only and dependency-free (no VST SDK / Qt / sequencer types) so the clamp can
//! be asserted on in isolation, without spinning up a VST host or a full build target.
static constexpr int64_t LEGATO_OVERLAP_DEFAULT_US = 20 * 1000; // 20 ms
static constexpr int64_t LEGATO_OVERLAP_PER_SEMITONE_US = 1500; // 1.5 ms per semitone of interval
static constexpr int64_t LEGATO_OVERLAP_MAX_US = 45 * 1000;     // 45 ms ceiling

//! How far the previous note's note-off is pushed past the new note-on:
//!   default 20 ms + |interval| * 1.5 ms, clamped to the 45 ms ceiling, and finally clamped to the
//!   previous note's own duration so the extension can never exceed its length (the previous note
//!   stays a positive-duration note and does not more than double).
inline int64_t legatoOverlapUs(const int intervalSemitones, const int64_t previousDurationUs)
{
    int64_t overlap = LEGATO_OVERLAP_DEFAULT_US
                      + std::abs(static_cast<int64_t>(intervalSemitones)) * LEGATO_OVERLAP_PER_SEMITONE_US;
    overlap = std::min(overlap, LEGATO_OVERLAP_MAX_US);
    overlap = std::min(overlap, std::max<int64_t>(previousDurationUs, 0));
    return overlap;
}

} // namespace muse::vst
