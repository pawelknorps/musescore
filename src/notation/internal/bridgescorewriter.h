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

#include <vector>

#include <QJsonArray>
#include <QJsonObject>

#include "notation/inotation.h"

namespace mu::notation {
//! NOTE Walks measures/segments and produces the score envelope described in BRIDGE-PROTOCOL.md.
//! Notes are kept as separate objects so the server can chunk them without rebuilding the dump.
class BridgeScoreWriter
{
public:
    struct Dump {
        int division = 0;
        QJsonArray tempoMap;
        QJsonArray measures;
        QJsonArray tracks;
        QJsonArray dynamics;
        QJsonArray hairpins;
        QJsonArray slurs;
        std::vector<QJsonObject> notes;
    };

    static Dump write(const INotationPtr& notation);
};
}
