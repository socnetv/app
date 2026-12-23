// SPDX-License-Identifier: GPL-3.0-or-later
// SocNetV - Social Network Visualizer
//
// Format detection kernel (schema v12) for socnetv-cli (WS8 W8.7).
// Runs SocNetV::IO::detectFormat() over the files of a manifest, over byte-level and text-level
// cases built in memory, over run-time variants of every manifest file (byte order marks, UTF-16/32,
// line endings, swapped extensions) and over every prefix of every file plus random bytes. It needs
// no loaded network: the files it examines need not load.
#pragma once

#include "tools/cli/cli_common.h"

namespace cli
{

/// -i is the manifest (src/tools/baselines/format_detect/manifest.tsv); --detect-data-dir is the
/// folder its file names are relative to (default: src/data next to the baselines folder).
int runKernelFormatDetectV12(const CliConfig &cfg);

} // namespace cli
