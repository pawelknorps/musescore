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

#include "midiperformancewriter.h"

#include <algorithm>
#include <cmath>

#include "io/file.h"
#include "log.h"

namespace mu::engraving {
namespace {

void appendU16(std::vector<uint8_t>& out, uint16_t v)
{
    out.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
    out.push_back(static_cast<uint8_t>(v & 0xFF));
}

void appendU32(std::vector<uint8_t>& out, uint32_t v)
{
    out.push_back(static_cast<uint8_t>((v >> 24) & 0xFF));
    out.push_back(static_cast<uint8_t>((v >> 16) & 0xFF));
    out.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
    out.push_back(static_cast<uint8_t>(v & 0xFF));
}

void appendBytes(std::vector<uint8_t>& out, const char* data, size_t size)
{
    out.insert(out.end(), data, data + size);
}

void appendVarLen(std::vector<uint8_t>& out, uint32_t value)
{
    uint8_t buffer[5];
    int count = 0;
    buffer[count++] = static_cast<uint8_t>(value & 0x7F);
    while ((value >>= 7) != 0) {
        buffer[count++] = static_cast<uint8_t>((value & 0x7F) | 0x80);
    }
    for (int i = count - 1; i >= 0; --i) {
        out.push_back(buffer[i]);
    }
}

struct RawEvent {
    int tick = 0;
    int order = 0; // note-off before note-on at the same tick
    uint8_t status = 0;
    uint8_t data1 = 0;
    uint8_t data2 = 0;
};

void appendMeta(std::vector<uint8_t>& track, uint8_t type, const uint8_t* data, uint32_t size)
{
    track.push_back(0xFF);
    track.push_back(type);
    appendVarLen(track, size);

    if (size > 0 && data) {
        track.insert(track.end(), data, data + size);
    }
}

void appendTrackChunk(std::vector<uint8_t>& out, const std::vector<uint8_t>& trackData)
{
    appendBytes(out, "MTrk", 4);
    appendU32(out, static_cast<uint32_t>(trackData.size()));
    out.insert(out.end(), trackData.begin(), trackData.end());
}

std::vector<uint8_t> buildConductorTrack(const std::vector<PerformanceTempo>& tempos, const std::string& name)
{
    std::vector<uint8_t> track;

    appendVarLen(track, 0);
    appendMeta(track, 0x03, reinterpret_cast<const uint8_t*>(name.data()), static_cast<uint32_t>(name.size()));

    std::vector<PerformanceTempo> sorted = tempos;
    std::sort(sorted.begin(), sorted.end(), [](const PerformanceTempo& a, const PerformanceTempo& b) {
        return a.tick < b.tick;
    });

    int lastTick = 0;
    for (const auto& tempo : sorted) {
        double bpm = tempo.bpm > 0.0 ? tempo.bpm : 120.0;
        uint32_t microsPerQuarter = static_cast<uint32_t>(std::lround(60000000.0 / bpm));
        int tick = std::max(lastTick, tempo.tick);

        appendVarLen(track, static_cast<uint32_t>(tick - lastTick));
        uint8_t payload[3] = {
            static_cast<uint8_t>((microsPerQuarter >> 16) & 0xFF),
            static_cast<uint8_t>((microsPerQuarter >> 8) & 0xFF),
            static_cast<uint8_t>(microsPerQuarter & 0xFF),
        };
        appendMeta(track, 0x51, payload, 3);
        lastTick = tick;
    }

    appendVarLen(track, 0);
    appendMeta(track, 0x2F, nullptr, 0);
    return track;
}

std::vector<uint8_t> buildNoteTrack(const PerformanceTrack& performanceTrack)
{
    std::vector<RawEvent> events;
    events.reserve(performanceTrack.notes.size() * 2);

    for (const auto& note : performanceTrack.notes) {
        int pitch = std::clamp(note.pitch, 0, 127);
        int velocity = std::clamp(note.velocity, 0, 127);
        int start = std::max(0, note.startTick);
        int duration = std::max(1, note.durationTicks);
        int end = start + duration;

        events.push_back({ start, 1, static_cast<uint8_t>(0x90), static_cast<uint8_t>(pitch), static_cast<uint8_t>(velocity) });
        events.push_back({ end, 0, static_cast<uint8_t>(0x80), static_cast<uint8_t>(pitch), 0 });
    }

    std::stable_sort(events.begin(), events.end(), [](const RawEvent& a, const RawEvent& b) {
        if (a.tick != b.tick) {
            return a.tick < b.tick;
        }
        return a.order < b.order;
    });

    std::vector<uint8_t> track;

    appendVarLen(track, 0);
    appendMeta(track, 0x03, reinterpret_cast<const uint8_t*>(performanceTrack.name.data()),
               static_cast<uint32_t>(performanceTrack.name.size()));

    int lastTick = 0;
    for (const auto& event : events) {
        appendVarLen(track, static_cast<uint32_t>(std::max(0, event.tick - lastTick)));
        track.push_back(event.status);
        track.push_back(event.data1);
        track.push_back(event.data2);
        lastTick = event.tick;
    }

    appendVarLen(track, 0);
    appendMeta(track, 0x2F, nullptr, 0);
    return track;
}

} // namespace

std::vector<uint8_t> MidiPerformanceWriter::buildSmf(const std::vector<PerformanceTrack>& tracks,
                                                     const std::vector<PerformanceTempo>& tempos,
                                                     int ppq)
{
    std::vector<uint8_t> out;

    const uint16_t trackCount = static_cast<uint16_t>(tracks.size() + 1); // + conductor

    appendBytes(out, "MThd", 4);
    appendU32(out, 6);
    appendU16(out, 1); // format 1
    appendU16(out, trackCount);
    appendU16(out, static_cast<uint16_t>(ppq > 0 ? ppq : PPQ));

    appendTrackChunk(out, buildConductorTrack(tempos, "Conductor"));

    for (const auto& track : tracks) {
        appendTrackChunk(out, buildNoteTrack(track));
    }

    return out;
}

bool MidiPerformanceWriter::writeFile(const muse::io::path_t& path,
                                      const std::vector<PerformanceTrack>& tracks,
                                      const std::vector<PerformanceTempo>& tempos,
                                      int ppq)
{
    const std::vector<uint8_t> bytes = buildSmf(tracks, tempos, ppq);
    if (bytes.empty()) {
        return false;
    }

    const muse::ByteArray data(bytes.data(), bytes.size());
    muse::Ret ret = muse::io::File::writeFile(path, data);
    if (!ret) {
        LOGE() << "failed to write performance MIDI: " << path.toStdString() << ", err: " << ret.toString();
        return false;
    }

    return true;
}

size_t MidiPerformanceWriter::noteCount(const std::vector<PerformanceTrack>& tracks)
{
    size_t count = 0;
    for (const auto& track : tracks) {
        count += track.notes.size();
    }
    return count;
}

} // namespace mu::engraving
