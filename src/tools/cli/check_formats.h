// SPDX-License-Identifier: GPL-3.0-or-later
// SocNetV - Social Network Visualizer
//
// Self-check of the file format registry (WS8) for socnetv-cli: --check-formats.
// Needs no input file. Prints one FORMAT_<id> line per format and CHECK_FAILED lines for each
// inconsistency, then FORMATS_OK=1 or 0. Returns 0 if all checks pass, 1 otherwise.
#pragma once

namespace cli
{

int runCheckFormats();

} // namespace cli
