/**
 * @file signed_semigraph.h
 * @brief The signed, undirected view of a signed network that structural balance works on.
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

#ifndef SIGNED_SEMIGRAPH_H
#define SIGNED_SEMIGRAPH_H

#include <QHash>
#include <QList>
#include <QPair>
#include <QVector>

class GraphVertex;

/**
 * @brief One sign per pair of actors, whatever the direction of the ties.
 *
 * Structural balance (Cartwright and Harary, 1956) is defined on the semicycles of a signed
 * network: cycles that ignore the direction of the arcs. A signed digraph is balanced when every
 * semicycle has a positive sign product. This struct is that view of the network: each pair of
 * actors with at least one non-zero tie in the current relation becomes one undirected tie.
 *
 * - A tie in one direction only gives the pair that tie's sign.
 * - Ties in both directions with the same sign give the pair that sign.
 * - Ties in both directions with opposite signs (A to B positive, B to A negative) leave the pair
 *   without a sign. Such a pair is *conflicted*: it is kept out of `adj` and listed in
 *   `conflicts`. Whatever the split into factions, one of its two ties is always at odds with it.
 * - A negative tie from an actor to itself is a one-tie negative cycle, so it is always unbalanced.
 *   It is counted in `negativeLoops`. A positive loop changes nothing and is dropped.
 *
 * On an undirected network every tie is stored in both directions with one weight, so the view is
 * that network itself, and no pair is conflicted.
 *
 * Indexes are positions in the vertex list the view was built from, not vertex numbers.
 */
struct SignedSemigraph
{
    /** A tie of one actor to a neighbour, with the sign and the size of the pair's weight. */
    struct Tie
    {
        int to;           ///< Index of the neighbour.
        int sign;         ///< +1 or -1.
        qreal magnitude;  ///< |w|. For ties in both directions, the mean of the two |w|.
    };

    int size = 0;                       ///< Number of actors.
    QVector<int> number;                ///< Index -> vertex number.
    QHash<int, int> indexOf;            ///< Vertex number -> index.
    QVector<QVector<Tie>> adj;          ///< Index -> its signed ties (each pair appears on both ends).
    QList<QPair<int, int>> conflicts;   ///< Conflicted pairs, as vertex numbers, smaller first.
    int positivePairs = 0;              ///< Pairs with a positive sign.
    int negativePairs = 0;              ///< Pairs with a negative sign.
    int negativeLoops = 0;              ///< Actors with a negative tie to themselves.

    /** @return the number of pairs with a sign. */
    int signedPairs() const { return positivePairs + negativePairs; }
};

/**
 * @brief Builds the signed semigraph of the given vertices for one relation.
 * @param vertices  The graph's vertex list.
 * @param relation  The relation to read; disabled ties and ties of weight 0 are ignored.
 * @return The view. Pairs and ties are in a fixed order, so results derived from it do not depend
 *         on the hash order of the vertices' edge tables.
 */
SignedSemigraph buildSignedSemigraph(const QList<GraphVertex *> &vertices, int relation);

#endif // SIGNED_SEMIGRAPH_H
