# SPDX-License-Identifier: GPL-3.0-only
# MuseScore-Studio-CLA-applies
#
# MuseScore Studio
# Music Composition & Notation
#
# Copyright (C) 2026 MuseScore Limited and others
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License version 3 as
# published by the Free Software Foundation.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program. If not, see <https://www.gnu.org/licenses/>.

# Ableton Link is vendored as a git submodule (tag Link-4.1.1).
# It is a header-only library; we wrap it in a static target so that it is
# compiled once with the correct platform/Asio definitions and linked in.
set(LINK_SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/link)

if (NOT EXISTS ${LINK_SOURCE_DIR}/CMakeLists.txt)
    message(FATAL_ERROR
        "Ableton Link submodule is missing at ${LINK_SOURCE_DIR}. "
        "Run: git submodule update --init --recursive thirdparty/link")
endif()

include(${LINK_SOURCE_DIR}/AbletonLinkConfig.cmake)

add_library(ableton_link STATIC
    ${CMAKE_CURRENT_SOURCE_DIR}/ableton_link.cpp
)

target_link_libraries(ableton_link PUBLIC Ableton::Link)
set_target_properties(ableton_link PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED ON
)
