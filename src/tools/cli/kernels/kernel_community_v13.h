// SPDX-License-Identifier: GPL-3.0-or-later
// SocNetV - Social Network Visualizer
//
// Community detection kernel (schema v13) for socnetv-cli.
// Covers Graph::graphCommunitiesLouvain(): the communities and the modularity of the partition.
#pragma once

#include "tools/cli/cli_common.h"

class Graph;
struct HeadlessLoadResult;

namespace cli
{

int runKernelCommunityV13(const CliConfig &cfg,
                          const HeadlessLoadResult &load,
                          Graph &g);

} // namespace cli
