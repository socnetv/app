/**
 * @file graph_structural_balance.cpp
 * @brief Implements Heider/Cartwright-Harary structural balance: the classification of closed
 * triads and the two-faction (clusterizability) test, for signed graphs, directed or not.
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
#include "graph/clustering/signed_semigraph.h"
#include <QtConcurrent/QtConcurrent>
#include <QQueue>

/**
 * @brief Classifies every closed triad (all 3 pairs of actors tied) of a signed network as
 * balanced or unbalanced by the product-of-signs rule (Heider/Cartwright-Harary): a positive
 * product of the 3 signs is balanced (0 or 2 negative ties), a negative product is unbalanced
 * (1 or 3 negative ties). Triples with fewer than 3 pairs tied ("open") are counted separately
 * and excluded from the balance ratio, matching the classical definition, which is only stated
 * for complete (closed) triads - see e.g. R's signnet::balance_score() ("triangles" method) and
 * count_signed_triangles(), which count complete triangles only.
 *
 * Directed networks (#303): balance is read on the semicycles, as Cartwright and Harary defined
 * it for signed digraphs - the direction of a tie is ignored and each pair of actors has one
 * sign (see SignedSemigraph, which spells out the rules). A tie in one direction, or ties in both
 * directions with the same sign, give the pair that sign. Ties in both directions with opposite
 * signs give it none: a triad containing such a pair is counted as "undefined" (bucket 5) and left
 * out of the ratio, and the pair is listed by graphSignedConflictedPairs(). On an undirected
 * network no pair is conflicted and the result is exactly the classical one.
 *
 * Signed only: refuses on a graph with no negative-weight tie at all. Every tie would implicitly
 * be positive, so every closed triad would trivially classify as "+++"/balanced - a mathematically
 * correct but misleading 100%-balanced result for a caller with no signed-network intent, not an
 * actual finding about the network's structure. Uses hasNegativeWeight() (cached O(n^2)/O(1)),
 * same guard style as P1's negative-weight refusal.
 *
 * Complexity: O(n^3), same shape as graphTriadCensus() - three nested loops each bounded by N,
 * parallelized the same way (QtConcurrent::blockingMap over the outer vertex loop, one
 * QAtomicInteger<int> counter per classification bucket to avoid a data race across worker
 * threads). The signs are read from an n x n byte table built once from the semigraph, so a
 * lookup costs the same on a directed and an undirected network.
 *
 * Results: structuralBalanceCounts (6 buckets, see graph.h), graphSignedConflictedPairs().
 *
 * @return false if the graph has no negative-weight tie, or the run was canceled; true otherwise
 */
bool Graph::graphStructuralBalance()
{
    qCDebug(lcClustering) << "Graph::graphStructuralBalance()";

    if (!hasNegativeWeight())
    {
        qCDebug(lcClustering) << "Graph::graphStructuralBalance() - graph has no negative-weight "
                                  "edge, refusing. Structural balance requires a signed network.";
        calculatedStructuralBalance = false;
        return false;
    }

    QString pMsg = tr("Computing Structural Balance. \nPlease wait...");
    progressStatus(pMsg);

    if (progressCanceled())
    {
        calculatedStructuralBalance = false;
        return false;
    }

    const SignedSemigraph sg = buildSignedSemigraph(m_graph, relationCurrent());
    m_signedConflictedPairs = sg.conflicts;
    m_signedNegativeLoops = sg.negativeLoops;

    const int N = sg.size;

    // Sign table: 0 = no tie, 1 = positive, 2 = negative, 3 = conflicted (no sign).
    QVector<quint8> table(qint64(N) * N, 0);
    for (int i = 0; i < N; ++i)
        for (const SignedSemigraph::Tie &t : sg.adj.at(i))
            table[qint64(i) * N + t.to] = (t.sign > 0) ? 1 : 2;
    for (const QPair<int, int> &c : sg.conflicts)
    {
        const int a = sg.indexOf.value(c.first);
        const int b = sg.indexOf.value(c.second);
        table[qint64(a) * N + b] = 3;
        table[qint64(b) * N + a] = 3;
    }

    // Bucket order: 0="+++" 1="++-" 2="+--" 3="---" (sign counts along each closed triad's 3
    // dyads, canonicalized by negative-edge count so traversal order of the 3 vertices doesn't
    // matter - a triad with exactly one negative edge is always bucket 1 regardless of which of
    // the 3 dyads that edge is). Bucket 4 = open (fewer than 3 dyads present). Bucket 5 =
    // undefined (3 dyads present, one of them conflicted).
    QVector<QAtomicInteger<int>> balanceCounts(6);

    QList<int> positions;
    positions.reserve(N);
    for (int i = 0; i < N; ++i)
        positions.append(i);

    QtConcurrent::blockingMap(positions, [&](int i) {
        for (int j = i + 1; j < N; ++j)
        {
            const quint8 s12 = table[qint64(i) * N + j];

            for (int k = j + 1; k < N; ++k)
            {
                const quint8 s13 = table[qint64(i) * N + k];
                const quint8 s23 = table[qint64(j) * N + k];

                if (!s12 || !s13 || !s23)
                {
                    balanceCounts[4].fetchAndAddOrdered(1); // open
                    continue;
                }
                if (s12 == 3 || s13 == 3 || s23 == 3)
                {
                    balanceCounts[5].fetchAndAddOrdered(1); // undefined
                    continue;
                }

                const int negCount = (s12 == 2 ? 1 : 0) + (s13 == 2 ? 1 : 0) + (s23 == 2 ? 1 : 0);
                balanceCounts[negCount].fetchAndAddOrdered(1);
            } // end 3rd loop
        } // end 2nd loop
    });

    structuralBalanceCounts.clear();
    for (int i = 0; i < 6; ++i)
        structuralBalanceCounts.append(balanceCounts[i].loadAcquire());

    calculatedStructuralBalance = true;

    return true;
}

/**
 * @brief Tests structural balance's strong theorem (Cartwright-Harary #304): an undirected
 * signed graph is fully balanced (every cycle positive, not just every closed triad - see
 * graphStructuralBalance()'s per-triad classification above for the weaker, local question) if
 * and only if its vertices can be partitioned into exactly two factions such that every positive
 * edge stays inside a faction and every negative edge crosses between factions.
 *
 * Genuinely distinct from graphStructuralBalance(): a graph can have zero closed triads at all
 * (e.g. a 4-cycle with signs +,+,+,- where only 4 of 6 possible pairs are tied) and still fail
 * this test, because full balance is a property of every cycle in the graph, not just 3-vertex
 * ones - graphStructuralBalance() would report "nothing to classify" on such a graph while this
 * function correctly finds it not clusterizable.
 *
 * Algorithm: BFS/2-coloring, the same shape as the classical "is this graph bipartite" check -
 * pick an unvisited vertex, assign it faction 0; for each of its edges, a positive edge forces
 * the neighbor onto the same faction, a negative edge forces the opposite faction; if a neighbor
 * is already assigned and the forced faction contradicts it, the graph is not clusterizable.
 * Repeats from any remaining unvisited vertex to cover disconnected components (each one
 * independently 2-colorable; isolated vertices trivially land on faction 0). This reduces the
 * problem to the classical graph-bipartiteness question, decidable in P (not NP-hard - contrast
 * the frustration index below); BFS/2-coloring is the standard exact algorithm for it and is
 * asymptotically optimal, O(V+E) - every edge must be examined at least once to know whether it
 * violates the coloring, and every vertex at least once to place isolates, so no exact algorithm
 * can do better in the worst case. (Other signed-graph balance algorithms exist - e.g. an
 * eigenvalue-based score - but those answer a different, continuous question and are typically
 * superlinear, not a faster way to answer this yes/no one.)
 *
 * Deliberately does NOT compute the frustration index (the minimum number of ties that would
 * need to change to make an unbalanced graph balanced) - that is a separate, NP-hard question
 * needing an LP/ILP solver, not a graph walk. See the WS18 roadmap doc.
 *
 * Directed networks (#303): the walk runs on the semigraph (see SignedSemigraph and
 * graphStructuralBalance()), so the direction of a tie is ignored. A pair with a positive tie one
 * way and a negative tie the other has no sign and no split can satisfy it, so a network with such
 * a pair is not clusterizable; a negative tie of an actor to itself has the same effect. They are
 * listed by graphSignedConflictedPairs() and graphSignedNegativeLoops(). Undirected networks
 * behave as before.
 *
 * Same signed guard as graphStructuralBalance() - see its own doc comment for why.
 *
 * @return false if the graph has no negative-weight edge, or is not clusterizable
 * into two factions; true if it is (in which case each GraphVertex::faction() holds its 0/1
 * assignment - same per-vertex-field convention as signedDegreePos() etc., not a parallel list
 * on Graph)
 */
bool Graph::graphClusterizability()
{
    qCDebug(lcClustering) << "Graph::graphClusterizability()";

    if (!hasNegativeWeight())
    {
        qCDebug(lcClustering) << "Graph::graphClusterizability() - graph has no negative-weight "
                                  "edge, refusing.";
        calculatedClusterizability = false;
        return false;
    }

    const SignedSemigraph sg = buildSignedSemigraph(m_graph, relationCurrent());
    m_signedConflictedPairs = sg.conflicts;
    m_signedNegativeLoops = sg.negativeLoops;

    // A pair with no sign, or a negative loop, cannot be satisfied by any split.
    bool clusterizable = sg.conflicts.isEmpty() && sg.negativeLoops == 0;

    QVector<int> faction(sg.size, -1); // index -> 0/1, -1 while unvisited

    for (int start = 0; start < sg.size && clusterizable; ++start)
    {
        if (faction[start] != -1)
            continue; // already visited in an earlier component's BFS

        faction[start] = 0;
        QQueue<int> queue;
        queue.enqueue(start);

        while (!queue.isEmpty() && clusterizable)
        {
            const int u = queue.dequeue();

            for (const SignedSemigraph::Tie &t : sg.adj.at(u))
            {
                const int forcedFaction = (t.sign > 0) ? faction[u] : (1 - faction[u]);

                if (faction[t.to] == -1)
                {
                    faction[t.to] = forcedFaction;
                    queue.enqueue(t.to);
                }
                else if (faction[t.to] != forcedFaction)
                {
                    clusterizable = false;
                    break;
                }
            }
        }
    }

    calculatedClusterizability = clusterizable;

    if (clusterizable)
    {
        for (int i = 0; i < sg.size; ++i)
            m_graph.at(i)->setFaction(faction[i] == -1 ? 0 : faction[i]);
    }

    return clusterizable;
}
