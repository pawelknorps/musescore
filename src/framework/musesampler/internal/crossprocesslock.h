/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-CLA-applies
 *
 * MuseScore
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

#include <cerrno>
#include <chrono>
#include <string>

#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>

#include "log.h"

namespace muse::musesampler {

// Serialises access to the closed MuseSampler library across processes.
// The library keeps process-global state that is not safe to init/teardown
// concurrently (see the __cxa_decrement_exception_refcount crashes), so a
// whole-machine advisory lock guards the open/init and deinit/close windows.
//
// The lock file is never unlinked: removing it would let two processes lock
// different inodes and defeat the exclusion. flock() locks are released by the
// kernel when the process dies, so a stale file is harmless.
class CrossProcessLock
{
public:
    CrossProcessLock()
    {
        const std::string path = "/tmp/musescore-musesampler-" + std::to_string(::getuid()) + ".lock";

        m_fd = ::open(path.c_str(), O_CREAT | O_RDWR, 0600);
        if (m_fd < 0) {
            LOGW() << "Could not open MuseSampler lock file: " << path << ", errno: " << errno;
            return;
        }

        const auto start = std::chrono::steady_clock::now();
        int rc = 0;
        do {
            rc = ::flock(m_fd, LOCK_EX);
        } while (rc != 0 && errno == EINTR);

        if (rc != 0) {
            LOGW() << "Could not acquire MuseSampler lock: " << path << ", errno: " << errno
                   << " -- continuing without cross-process lock";
            ::close(m_fd);
            m_fd = -1;
            return;
        }

        m_locked = true;
        const auto waitedMs = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - start).count();
        if (waitedMs > 1000) {
            LOGW() << "Waited " << waitedMs << " ms for the MuseSampler lock (" << path
                   << "); another process is probably initialising or tearing it down";
        }
    }

    ~CrossProcessLock()
    {
        if (m_fd >= 0) {
            if (m_locked) {
                ::flock(m_fd, LOCK_UN);
            }
            ::close(m_fd);
        }
    }

    CrossProcessLock(const CrossProcessLock&) = delete;
    CrossProcessLock& operator=(const CrossProcessLock&) = delete;

    bool locked() const { return m_locked; }

private:
    int m_fd = -1;
    bool m_locked = false;
};

} // namespace muse::musesampler
