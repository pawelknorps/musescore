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
 * along with this program. If not, see <https://www.gnu.org/licenses/>.
 */

#include "linkmodule.h"

#include "modularity/ioc.h"

#include "ilinkcontroller.h"
#include "internal/linkcontroller.h"

using namespace mu::link;
using namespace muse;
using namespace muse::modularity;

std::string LinkModule::moduleName() const
{
    return "link";
}

void LinkModule::registerExports()
{
    m_controller = std::make_shared<LinkController>(iocContext());
    ioc()->registerExport<ILinkController>(moduleName(), m_controller);
}

void LinkModule::onInit(const IApplication::RunMode&)
{
    m_controller->init();
}

void LinkModule::onDeinit()
{
    m_controller->deinit();
}
