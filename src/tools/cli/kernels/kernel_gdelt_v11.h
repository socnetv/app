// SPDX-License-Identifier: GPL-3.0-or-later
// SocNetV - Social Network Visualizer
//
// GDELT GKG co-mention kernel (schema v11) for socnetv-cli.
// Reports the network built from a GKG file (-f 10), the row statistics of the build, and the
// outcome of GdeltZip::extractDataFile() on every .zip in --gdelt-zip-dir.
#pragma once

#include "tools/cli/cli_common.h"

class Graph;
struct HeadlessLoadResult;

namespace cli
{

int runKernelGdeltV11(const CliConfig &cfg,
                      const HeadlessLoadResult &load,
                      Graph &g);

} // namespace cli
