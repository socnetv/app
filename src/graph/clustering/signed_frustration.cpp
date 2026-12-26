/**
 * @file signed_frustration.cpp
 * @brief Frustration index of a signed network: exact for small components, a bound otherwise.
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

#include "signed_frustration.h"

#include <QtConcurrent/QtConcurrent>
#include <QQueue>

#include <algorithm>
#include <atomic>
#include <cmath>

namespace
{

// A tie of a small working graph: endpoints, sign, and the cost of leaving it unsatisfied.
struct LEdge
{
    int u, v;
    bool positive;
    qreal cost;
};

struct LocalGraph
{
    int n = 0;
    QVector<LEdge> edges;
    QVector<QVector<QPair<int, int>>> inc; // vertex -> (edge index, other end)

    void init(int count)
    {
        n = count;
        edges.clear();
        inc = QVector<QVector<QPair<int, int>>>(count);
    }
    void addEdge(int u, int v, bool positive, qreal cost)
    {
        const int id = edges.size();
        edges.append({u, v, positive, cost});
        inc[u].append(qMakePair(id, v));
        inc[v].append(qMakePair(id, u));
    }
};

// A tie is unsatisfied when it is positive across the split, or negative inside a side.
inline bool unsatisfied(const LEdge &e, const QVector<qint8> &side)
{
    return (side[e.u] == side[e.v]) != e.positive;
}

qreal totalCost(const LocalGraph &g, const QVector<qint8> &side)
{
    qreal c = 0;
    for (const LEdge &e : g.edges)
        if (unsatisfied(e, side))
            c += e.cost;
    return c;
}

// Change of the total cost if vertex v changes side.
inline qreal flipDelta(const LocalGraph &g, const QVector<qint8> &side, int v)
{
    qreal d = 0;
    for (const QPair<int, int> &p : g.inc[v])
    {
        const LEdge &e = g.edges[p.first];
        d += unsatisfied(e, side) ? -e.cost : e.cost;
    }
    return d;
}

// Small, fixed-seed generator: the heuristic must give the same answer on every run.
struct Rng
{
    quint64 s;
    explicit Rng(quint64 seed) : s(seed ? seed : 0x9E3779B97F4A7C15ull) {}
    quint64 next()
    {
        s ^= s << 13;
        s ^= s >> 7;
        s ^= s << 17;
        return s;
    }
    double unit() { return double(next() >> 11) / double(1ull << 53); }
};

// Colours the graph from vertex 0 outward, satisfying every tie of a spanning tree. Returns
// true if every tie is satisfied (the graph is balanced).
bool treeColouring(const LocalGraph &g, QVector<qint8> &side)
{
    side.fill(-1, g.n);
    bool balanced = true;
    for (int start = 0; start < g.n; ++start)
    {
        if (side[start] != -1)
            continue;
        side[start] = 0;
        QQueue<int> q;
        q.enqueue(start);
        while (!q.isEmpty())
        {
            const int u = q.dequeue();
            for (const QPair<int, int> &p : g.inc[u])
            {
                const bool pos = g.edges[p.first].positive;
                const qint8 want = pos ? side[u] : qint8(1 - side[u]);
                if (side[p.second] == -1)
                {
                    side[p.second] = want;
                    q.enqueue(p.second);
                }
                else if (side[p.second] != want)
                {
                    balanced = false;
                }
            }
        }
    }
    return balanced;
}

// ---------------------------------------------------------------------------------------------
// Exact search: every split with vertex 0 fixed to side 0 (a split and its mirror cost the same),
// in Gray-code order so that consecutive splits differ by one vertex and the cost updates in
// O(degree). The splits are cut into chunks by the values of the last few vertices; the chunks
// run in parallel.
// ---------------------------------------------------------------------------------------------
struct ChunkResult
{
    qreal cost = 0;
    QVector<qint8> side;
};

bool solveExact(const LocalGraph &g, QVector<qint8> &bestSide, qreal &bestCost,
                const std::function<bool()> &canceled)
{
    const int n = g.n;
    const int high = std::min(n - 1, 6);   // vertices fixed per chunk
    const int freeBits = n - 1 - high;     // vertices 1..freeBits are enumerated in Gray order
    const int chunks = 1 << high;

    QList<int> ids;
    for (int c = 0; c < chunks; ++c)
        ids.append(c);

    std::atomic<bool> aborted(false);

    auto work = [&](int chunk) -> ChunkResult {
        ChunkResult r;
        QVector<qint8> side(n, 0);
        for (int h = 0; h < high; ++h)
            side[freeBits + 1 + h] = (chunk >> h) & 1;

        qreal cost = totalCost(g, side);
        r.cost = cost;
        r.side = side;

        const quint64 steps = (quint64(1) << freeBits) - 1;
        for (quint64 i = 1; i <= steps; ++i)
        {
            if ((i & 0xFFFFF) == 0)
            {
                if (aborted.load(std::memory_order_relaxed))
                    return r;
                if (canceled && canceled())
                {
                    aborted.store(true);
                    return r;
                }
            }
            const int v = 1 + int(qCountTrailingZeroBits(i)); // Gray code: flip the lowest set bit's vertex
            cost += flipDelta(g, side, v);
            side[v] ^= 1;
            if (cost < r.cost - 1e-9)
            {
                r.cost = cost;
                r.side = side;
            }
        }
        return r;
    };

    const QList<ChunkResult> results = QtConcurrent::blockingMapped<QList<ChunkResult>>(ids, work);
    if (aborted.load())
        return false;

    int bestChunk = 0;
    for (int c = 1; c < results.size(); ++c)
        if (results[c].cost < results[bestChunk].cost - 1e-9)
            bestChunk = c;

    bestSide = results[bestChunk].side;
    bestCost = totalCost(g, bestSide); // recomputed: the running sums may carry rounding error
    return true;
}

// ---------------------------------------------------------------------------------------------
// Heuristic for large components: simulated annealing from several starts, each finished by a
// descent to a local minimum. The result is an upper bound of the index. Seeded, so repeatable.
// ---------------------------------------------------------------------------------------------
void descend(const LocalGraph &g, QVector<qint8> &side, qreal &cost)
{
    bool improved = true;
    while (improved)
    {
        improved = false;
        for (int v = 0; v < g.n; ++v)
        {
            const qreal d = flipDelta(g, side, v);
            if (d < -1e-12)
            {
                side[v] ^= 1;
                cost += d;
                improved = true;
            }
        }
    }
}

bool solveHeuristic(const LocalGraph &g, const QVector<qint8> &start, QVector<qint8> &bestSide,
                    qreal &bestCost, const std::function<bool()> &canceled)
{
    const int n = g.n;
    qreal meanCost = 0;
    for (const LEdge &e : g.edges)
        meanCost += e.cost;
    meanCost = g.edges.isEmpty() ? 1.0 : meanCost / g.edges.size();

    const int restarts = 8;
    const int sweeps = 200;
    const double t0 = 1.5 * meanCost;
    const double t1 = 0.02 * meanCost;
    const double cool = std::pow(t1 / t0, 1.0 / std::max(1, sweeps - 1));

    Rng rng(0x5EED0000ull + quint64(n));

    bestSide = start;
    bestCost = totalCost(g, bestSide);
    {
        qreal c = bestCost;
        descend(g, bestSide, c);
        bestCost = c;
    }

    for (int r = 0; r < restarts; ++r)
    {
        QVector<qint8> side(n);
        if (r == 0)
            side = start;
        else
            for (int v = 0; v < n; ++v)
                side[v] = qint8(rng.next() & 1);
        qreal cost = totalCost(g, side);
        double t = t0;
        for (int sweep = 0; sweep < sweeps; ++sweep, t *= cool)
        {
            if (canceled && canceled())
                return false;
            for (int k = 0; k < n; ++k)
            {
                const int v = int(rng.next() % quint64(n));
                const qreal d = flipDelta(g, side, v);
                if (d <= 0 || rng.unit() < std::exp(-d / t))
                {
                    side[v] ^= 1;
                    cost += d;
                }
            }
        }
        descend(g, side, cost);
        cost = totalCost(g, side);
        if (cost < bestCost - 1e-9)
        {
            bestCost = cost;
            bestSide = side;
        }
    }
    return true;
}

} // namespace

/**
 * @brief Computes the frustration index of a signed semigraph, plain and weighted.
 *
 * Per connected component (leaves and isolated actors can always be satisfied, so they never
 * matter): a 2-colouring walk first tests whether the component is balanced, which makes it cost 0
 * at any size. Otherwise the component's 2-core (what is left after repeatedly removing actors
 * with one tie) is searched: exactly, over all splits, if it has at most `exactLimit` actors,
 * else by seeded simulated annealing, whose result is an upper bound. The removed actors are put
 * back on the side that satisfies their one tie, which costs nothing. The plain index and the
 * weighted one are searched separately, as their best splits can differ; the reported split is
 * the plain one, with each component's first actor on side 0.
 *
 * The result is verified by construction in the tests: the cost of the returned split, counted
 * tie by tie on the whole component, equals the cost the search reported.
 *
 * @param sg          The signed view of the network.
 * @param canceled    Polled during the search.
 * @param exactLimit  Largest core searched exactly.
 * @return The result; `computed` is true unless canceled.
 */
FrustrationResult computeFrustration(const SignedSemigraph &sg,
                                     const std::function<bool()> &canceled,
                                     int exactLimit)
{
    FrustrationResult res;
    res.actors = sg.size;
    res.signedPairs = sg.signedPairs();
    res.conflictedPairs = sg.conflicts.size();
    res.negativeLoops = sg.negativeLoops;
    res.split.fill(0, sg.size);

    for (int i = 0; i < sg.size; ++i)
        for (const SignedSemigraph::Tie &t : sg.adj.at(i))
            if (t.to > i)
                res.totalWeight += t.magnitude;

    QVector<int> compOf(sg.size, -1);

    for (int first = 0; first < sg.size; ++first)
    {
        if (compOf[first] != -1 || sg.adj.at(first).isEmpty())
            continue;

        // Members of the component, in index order.
        QList<int> members;
        {
            QQueue<int> q;
            q.enqueue(first);
            compOf[first] = first;
            while (!q.isEmpty())
            {
                const int u = q.dequeue();
                members.append(u);
                for (const SignedSemigraph::Tie &t : sg.adj.at(u))
                    if (compOf[t.to] == -1)
                    {
                        compOf[t.to] = first;
                        q.enqueue(t.to);
                    }
            }
            std::sort(members.begin(), members.end());
        }
        const int k = members.size();
        QHash<int, int> local;
        for (int i = 0; i < k; ++i)
            local.insert(members[i], i);

        // The component as a working graph, unit costs and |w| costs side by side.
        LocalGraph unit, weighted;
        unit.init(k);
        weighted.init(k);
        for (int i = 0; i < k; ++i)
            for (const SignedSemigraph::Tie &t : sg.adj.at(members[i]))
                if (t.to > members[i])
                {
                    unit.addEdge(i, local.value(t.to), t.sign > 0, 1.0);
                    weighted.addEdge(i, local.value(t.to), t.sign > 0, t.magnitude);
                }

        FrustrationResult::Component comp;
        comp.size = k;
        comp.ties = unit.edges.size();

        QVector<qint8> sideUnit(k, 0), sideWeighted(k, 0);

        QVector<qint8> tree;
        if (treeColouring(unit, tree))
        {
            sideUnit = tree;
            sideWeighted = tree;
        }
        else
        {
            // Peel off the actors with at most one tie left; they never add cost.
            QVector<int> degree(k);
            QVector<char> removed(k, 0);
            QQueue<int> leaves;
            for (int v = 0; v < k; ++v)
            {
                degree[v] = unit.inc[v].size();
                if (degree[v] <= 1)
                    leaves.enqueue(v);
            }
            struct Peeled { int v; int to; bool positive; };
            QVector<Peeled> peeled;
            while (!leaves.isEmpty())
            {
                const int v = leaves.dequeue();
                if (removed[v])
                    continue;
                removed[v] = 1;
                for (const QPair<int, int> &p : unit.inc[v])
                {
                    if (removed[p.second])
                        continue;
                    peeled.append({v, p.second, unit.edges[p.first].positive});
                    if (--degree[p.second] <= 1)
                        leaves.enqueue(p.second);
                }
            }

            // The core as its own working graphs.
            QVector<int> coreOf(k, -1);
            QVector<int> coreMembers;
            for (int v = 0; v < k; ++v)
                if (!removed[v])
                {
                    coreOf[v] = coreMembers.size();
                    coreMembers.append(v);
                }
            comp.coreSize = coreMembers.size();

            LocalGraph coreUnit, coreWeighted;
            coreUnit.init(comp.coreSize);
            coreWeighted.init(comp.coreSize);
            for (int e = 0; e < unit.edges.size(); ++e)
            {
                const LEdge &eu = unit.edges[e];
                if (removed[eu.u] || removed[eu.v])
                    continue;
                coreUnit.addEdge(coreOf[eu.u], coreOf[eu.v], eu.positive, 1.0);
                coreWeighted.addEdge(coreOf[eu.u], coreOf[eu.v], eu.positive, weighted.edges[e].cost);
            }

            QVector<qint8> coreSideUnit(comp.coreSize), coreSideWeighted(comp.coreSize);
            qreal cost = 0;
            bool ok = true;
            if (comp.coreSize <= exactLimit)
            {
                ok = solveExact(coreUnit, coreSideUnit, cost, canceled)
                     && solveExact(coreWeighted, coreSideWeighted, cost, canceled);
            }
            else
            {
                comp.exact = false;
                QVector<qint8> start;
                treeColouring(coreUnit, start);
                ok = solveHeuristic(coreUnit, start, coreSideUnit, cost, canceled)
                     && solveHeuristic(coreWeighted, start, coreSideWeighted, cost, canceled);
            }
            if (!ok)
            {
                res.canceled = true;
                return res;
            }

            // Put the peeled actors back, last peeled first, each on the side that satisfies
            // its one tie.
            for (int c = 0; c < comp.coreSize; ++c)
            {
                sideUnit[coreMembers[c]] = coreSideUnit[c];
                sideWeighted[coreMembers[c]] = coreSideWeighted[c];
            }
            for (int i = peeled.size() - 1; i >= 0; --i)
            {
                const Peeled &p = peeled[i];
                sideUnit[p.v] = p.positive ? sideUnit[p.to] : qint8(1 - sideUnit[p.to]);
                sideWeighted[p.v] = p.positive ? sideWeighted[p.to] : qint8(1 - sideWeighted[p.to]);
            }
        }

        // A split and its mirror are the same split: name them so that the first actor is on 0.
        if (sideUnit[0] == 1)
            for (qint8 &s : sideUnit)
                s ^= 1;

        for (int e = 0; e < unit.edges.size(); ++e)
        {
            if (unsatisfied(unit.edges[e], sideUnit))
                ++comp.frustrated;
            if (unsatisfied(weighted.edges[e], sideWeighted))
                comp.frustratedWeight += weighted.edges[e].cost;
        }

        for (int i = 0; i < k; ++i)
            res.split[members[i]] = sideUnit[i];

        res.frustratedTies += comp.frustrated;
        res.frustratedWeight += comp.frustratedWeight;
        if (!comp.exact)
            res.exact = false;
        res.components.append(comp);
    }

    res.computed = true;
    return res;
}
