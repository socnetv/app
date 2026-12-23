// SPDX-License-Identifier: GPL-3.0-or-later
// SocNetV - Social Network Visualizer
//
// Self-check of the file format registry (WS8) for socnetv-cli: --check-formats.
// Needs no input file. Prints one FORMAT_<id> line per format and CHECK_FAILED lines for each
// inconsistency, then FORMATS_OK=1 or 0. Returns 0 if all checks pass, 1 otherwise.
#pragma once

#include <QString>

namespace cli
{

/// @p sampleNetwork and @p sampleFormat (a FileType) name a small network the check saves in every
/// format; if @p sampleNetwork is empty that part is skipped. If @p dataDir (src/data) is not empty,
/// the open preview of every tabular file listed in the format manifest next to it is checked too.
int runCheckFormats(const QString &sampleNetwork, int sampleFormat, const QString &dataDir = QString());

} // namespace cli
