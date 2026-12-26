/**
 * @file signed_semigraph.cpp
 * @brief Builds the signed, undirected view that structural balance works on.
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

#include "signed_semigraph.h"
#include "graphvertex.h"

#include <algorithm>
#include <cmath>

/**
 * @brief Builds the signed semigraph of the given vertices for one relation.
 *
 * One pass over the out-edges collects, for every pair of actors, the weight of the tie in each
 * direction. A second pass, over the pairs in sorted order, gives each pair its sign (see
 * SignedSemigraph for the rules) and fills the adjacency lists. O(V + E log E).
 *
 * @param vertices  The graph's vertex list.
 * @param relation  The relation to read.
 * @return The signed semigraph.
 */
SignedSemigraph buildSignedSemigraph(const QList<GraphVertex *> &vertices, int relation)
{
    SignedSemigraph sg;
    sg.size = vertices.size();
    sg.number.resize(sg.size);
    sg.adj.resize(sg.size);
    sg.indexOf.reserve(sg.size);
    for (int i = 0; i < sg.size; ++i)
    {
        sg.number[i] = vertices.at(i)->number();
        sg.indexOf.insert(sg.number[i], i);
    }

    // Pair (lower index, higher index) -> weight of lower->higher, weight of higher->lower.
    QHash<quint64, QPair<qreal, qreal>> pairs;
    pairs.reserve(sg.size * 4);

    for (int i = 0; i < sg.size; ++i)
    {
        const H_edges &out = vertices.at(i)->outEdges();
        for (H_edges::const_iterator it = out.cbegin(); it != out.cend(); ++it)
        {
            if (it.value().first != relation || !it.value().second.second)
                continue; // another relation, or disabled
            const qreal w = it.value().second.first;
            if (w == 0)
                continue;
            const int j = sg.indexOf.value(it.key(), -1);
            if (j < 0)
                continue;
            if (j == i)
            {
                if (w < 0)
                    ++sg.negativeLoops;
                continue;
            }
            const int lo = std::min(i, j);
            const int hi = std::max(i, j);
            QPair<qreal, qreal> &p = pairs[(quint64(lo) << 32) | quint64(hi)];
            (i == lo ? p.first : p.second) = w;
        }
    }

    // Fixed order, so the adjacency lists and everything computed from them are reproducible.
    QList<quint64> keys = pairs.keys();
    std::sort(keys.begin(), keys.end());

    for (quint64 key : keys)
    {
        const int lo = int(key >> 32);
        const int hi = int(key & 0xffffffffu);
        const QPair<qreal, qreal> &p = pairs.value(key);
        const int sLo = (p.first > 0) - (p.first < 0);
        const int sHi = (p.second > 0) - (p.second < 0);

        if (sLo && sHi && sLo != sHi)
        {
            sg.conflicts.append(qMakePair(sg.number[lo], sg.number[hi]));
            continue;
        }

        const int sign = sLo ? sLo : sHi;
        const qreal magnitude = (sLo && sHi) ? (std::fabs(p.first) + std::fabs(p.second)) / 2.0
                                             : std::fabs(sLo ? p.first : p.second);
        sg.adj[lo].append({hi, sign, magnitude});
        sg.adj[hi].append({lo, sign, magnitude});
        if (sign > 0)
            ++sg.positivePairs;
        else
            ++sg.negativePairs;
    }

    return sg;
}
