/**
 * @file graph_frustration.cpp
 * @brief Graph::graphFrustration(): the frustration index of a signed network.
 * @author Dimitris B. Kalamaras
 * @copyright
 *   Copyright (C) 2005-2026 by Dimitris B. Kalamaras.
 *   This file is part of SocNetV (Social Network Visualizer).
 * @license
 *   This program is free software: you can redistribute it and/or modify
 *   it under the terms of the GNU General Public License as published by
 *   the Free Software Foundation, version 3 or later.
 *   For more details, see <http://www.gnu.org/licenses/>.
 * @see https://socnetv.org
 */

#include "graph.h"
#include "graph/clustering/signed_frustration.h"
#include "graph/clustering/signed_semigraph.h"

/**
 * @brief Computes the frustration index of the signed network and stores the best split.
 *
 * The frustration index is the fewest ties that disagree with some split of the actors into two
 * sides (a positive tie across the split, or a negative tie inside a side). It is 0 exactly when
 * the network is balanced, that is, clusterizable into two factions (graphClusterizability()), so
 * it says *how far* from balance a network is that graphClusterizability() only calls "not
 * balanced". The degree of balance is 1 minus the index over the number of signed pairs. A
 * weighted variant sums the size |w| of the disagreeing ties instead.
 *
 * Works on the SignedSemigraph, like graphStructuralBalance(): on a directed network the direction
 * of a tie is ignored and each pair of actors counts once; pairs whose two ties have opposite signs
 * have no sign, are left out of the index and are listed by graphSignedConflictedPairs(), as are
 * negative loops (graphSignedNegativeLoops()). Neither can be satisfied by any split, so a network
 * with one is not balanced even when the index is 0.
 *
 * The index is NP-hard in general. Each component is searched exactly when its 2-core has at most
 * kFrustrationExactLimit actors (the search tries 2^(n-1) splits in parallel), and by seeded
 * simulated annealing beyond that, which gives an upper bound; FrustrationResult::exact says which.
 * See signed_frustration.h and computeFrustration().
 *
 * Results: graphFrustrationResult() and GraphVertex::bestSplit() (0 or 1 per actor).
 *
 * @return false if the network has no negative-weight tie, or the run was canceled; true otherwise
 */
bool Graph::graphFrustration()
{
    qCDebug(lcClustering) << "Graph::graphFrustration()";

    m_frustration = FrustrationResult();

    if (!hasNegativeWeight())
    {
        qCDebug(lcClustering) << "Graph::graphFrustration() - graph has no negative-weight "
                                  "edge, refusing.";
        return false;
    }

    progressStatus(tr("Computing the frustration index. \nPlease wait..."));

    if (progressCanceled())
        return false;

    const SignedSemigraph sg = buildSignedSemigraph(m_graph, relationCurrent());
    m_signedConflictedPairs = sg.conflicts;
    m_signedNegativeLoops = sg.negativeLoops;

    m_frustration = computeFrustration(sg, [this]() { return progressCanceled(); });

    if (!m_frustration.computed)
        return false;

    for (int i = 0; i < sg.size; ++i)
        m_graph.at(i)->setBestSplit(m_frustration.split.at(i));

    return true;
}
