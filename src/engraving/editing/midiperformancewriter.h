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

#include <cstdint>
#include <string>
#include <vector>

#include "io/path.h"

namespace mu::engraving {

// A single captured (raw, pre-quantization) performance note.
struct PerformanceNote {
    int pitch = 60;
    int velocity = 80;
    int startTick = 0;      // PPQ ticks (PPQ = 480), relative to the exported time base
    int durationTicks = 0;  // 0 is allowed; the writer emits a minimal 1-tick note
};

struct PerformanceTrack {
    std::string name;
    std::vector<PerformanceNote> notes;
};

struct PerformanceTempo {
    int tick = 0;
    double bpm = 120.0;
};

// Minimal, dependency-free Standard MIDI File (SMF) type-1 writer.
// Conductor track carries track_name + set_tempo; each performance track
// carries track_name + note on/off + end_of_track. PPQ is always 480.
class MidiPerformanceWriter
{
public:
    static constexpr int PPQ = 480;

    static std::vector<uint8_t> buildSmf(const std::vector<PerformanceTrack>& tracks,
                                         const std::vector<PerformanceTempo>& tempos,
                                         int ppq = PPQ);

    static bool writeFile(const muse::io::path_t& path,
                          const std::vector<PerformanceTrack>& tracks,
                          const std::vector<PerformanceTempo>& tempos,
                          int ppq = PPQ);

    // Total note count across all tracks (used for logging / worker threshold).
    static size_t noteCount(const std::vector<PerformanceTrack>& tracks);
};

} // namespace mu::engraving
