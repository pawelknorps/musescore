// SPDX-License-Identifier: GPL-3.0-only
// MuseScore-Studio-CLA-applies
//
// Compilation unit for the vendored Ableton Link static library.
// Ableton Link itself is header-only; including the umbrella header here
// guarantees that the library is compiled and its Asio configuration is
// validated ahead of the MuseScore modules that consume it.

#include <ableton/Link.hpp>

namespace mu::link {
// Anchor symbol so that the static archive always contains an object file.
int abletonLinkLibraryAnchor()
{
    return static_cast<int>(sizeof(ableton::Link));
}
}
