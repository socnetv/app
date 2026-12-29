/**
 * @file graph_community_louvain.cpp
 * @brief Community detection by modularity optimization (Louvain) for the Graph class.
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
#include "graphvertex.h"

#include <QDebug>

#include <algorithm>
#include <map>
#include <vector>

namespace
{

/**
 * The network as the Louvain method sees it: a symmetric weighted graph on n nodes. adj[i] lists
 * the neighbors j != i of node i, sorted by j, with a_ij; loop[i] is a_ii; k[i] is the degree of
 * node i, loop[i] plus the sum of a_ij. twoM is the sum of all degrees, so that the modularity is
 * Q = sum over communities c of ( in_c / twoM - gamma * ( tot_c / twoM )^2 ), where in_c is the sum
 * of a_ij over the ordered pairs (i,j) inside c, diagonal included, and tot_c the sum of the
 * degrees in c.
 */
struct CommunityGraph
{
    int n = 0;
    std::vector<std::vector<std::pair<int, double>>> adj;
    std::vector<double> loop;
    std::vector<double> k;
    double twoM = 0;
};

/**
 * Modularity of the partition comm (a community number per node) of g at resolution gamma.
 * A network without ties has no modularity: 0.
 */
double modularityOf(const CommunityGraph &g, const std::vector<int> &comm, const double gamma)
{
    if (g.twoM <= 0)
        return 0;

    int communities = 0;
    for (int c : comm)
        communities = std::max(communities, c + 1);

    std::vector<double> in(communities, 0.0), tot(communities, 0.0);
    for (int i = 0; i < g.n; ++i)
    {
        const int c = comm[i];
        tot[c] += g.k[i];
        in[c] += g.loop[i];
        for (const auto &e : g.adj[i])
            if (comm[e.first] == c)
                in[c] += e.second;
    }

    double q = 0;
    for (int c = 0; c < communities; ++c)
        q += in[c] / g.twoM - gamma * (tot[c] / g.twoM) * (tot[c] / g.twoM);
    return q;
}

/**
 * Renumbers the communities in comm from 0, in the order of their lowest node. Returns their count.
 */
int renumber(std::vector<int> &comm)
{
    std::map<int, int> newId;
    for (int &c : comm)
    {
        auto it = newId.find(c);
        if (it == newId.end())
            it = newId.emplace(c, int(newId.size())).first;
        c = it->second;
    }
    return int(newId.size());
}

} // namespace

static void buildCommunityGraph(Graph &graph, const QList<int> &numbers, const bool &directed,
                                const bool &considerWeights, CommunityGraph &out);

/**
 * @brief Finds communities, groups of actors with more ties inside than between them, by
 * modularity optimization (the Louvain method, Blondel, Guillaume, Lambiotte and Lefebvre, 2008).
 *
 * Every actor starts in a community of its own. The actors are visited in vertex order, and each
 * moves to the community of one of its neighbors if that raises the modularity the most (the
 * lowest community number wins a tie; an actor stays unless a move is a strict gain). The visits
 * repeat until no actor moves. Then each community becomes one node of a smaller network, whose
 * ties are the sums of the ties between the communities, and the same is done on it, until a
 * level moves nothing. The order and the tie rule make the result the same on every run, and it
 * is one of many partitions with a high modularity: another order of the actors can give another
 * one, and tools that shuffle the actors give a different partition each time.
 *
 * Louvain can leave a community whose actors are not all connected through it. Each such
 * community is split into its connected parts, which never lowers the modularity.
 *
 * The modularity is Q = sum over communities c of ( in_c / 2m - gamma * ( tot_c / 2m )^2 ), the
 * Newman-Girvan measure with the resolution gamma of Reichardt and Bornholdt: in_c is the sum of
 * the tie weights inside c counted for both ends, tot_c the sum of the degrees in c, and 2m the
 * sum of all degrees. A resolution above 1 favors more, smaller communities and one below 1
 * fewer, larger ones. A network with no ties has no modularity: every actor is its own community
 * and Q is 0.
 *
 * A directed network is read as undirected, adding the weights of the two directions (see
 * buildCommunityGraph()). A network with a tie of negative weight is refused, as modularity is
 * defined for non-negative weights.
 *
 * The result is kept in vertexCommunity() (community numbers 1.., in the order of the lowest
 * actor of each), graphCommunityCount() and graphCommunitiesModularity(), until the network
 * changes. On a refusal or a cancel the previous result is cleared.
 *
 * @param considerWeights Use the tie weights; false counts every tie as 1.
 * @param resolution The resolution gamma, above 0.
 * @return true if the communities were found; false if the network has a negative weight, the
 * resolution is not above 0, the network is empty, or the user canceled.
 */
bool Graph::graphCommunitiesLouvain(const bool &considerWeights, const qreal &resolution)
{
    qCDebug(lcClustering) << "Graph::graphCommunitiesLouvain() - considerWeights" << considerWeights
                          << "resolution" << resolution;

    m_vertexCommunity.clear();
    m_communityCount = 0;
    m_graphModularity = 0;

    if (!(resolution > 0) || hasNegativeWeight())
        return false;

    QList<int> numbers;
    for (VList::const_iterator it = m_graph.cbegin(); it != m_graph.cend(); ++it)
        if ((*it)->isEnabled())
            numbers << (*it)->number();
    if (numbers.isEmpty())
        return false;

    progressStatus(tr("Finding communities. \nPlease wait..."));

    CommunityGraph g0;
    buildCommunityGraph(*this, numbers, isDirected(), considerWeights, g0);

    const double gamma = resolution;
    const int n0 = g0.n;

    // The community of each original node, followed through the levels.
    std::vector<int> nodeComm(n0);
    for (int i = 0; i < n0; ++i)
        nodeComm[i] = i;

    CommunityGraph level = g0;
    const double eps = 1e-12 * level.twoM;

    while (level.twoM > 0)
    {
        const int n = level.n;
        std::vector<int> comm(n);
        std::vector<double> tot(n);
        for (int i = 0; i < n; ++i)
        {
            comm[i] = i;
            tot[i] = level.k[i];
        }

        std::vector<double> weightTo(n, 0.0);
        std::vector<int> touched;
        bool movedAny = false;

        for (int sweep = 0; sweep < 10000; ++sweep)
        {
            if (progressCanceled())
                return false;

            bool moved = false;
            for (int i = 0; i < n; ++i)
            {
                const int own = comm[i];
                touched.clear();
                for (const auto &e : level.adj[i])
                {
                    const int c = comm[e.first];
                    if (weightTo[c] == 0.0)
                        touched.push_back(c);
                    weightTo[c] += e.second;
                }

                tot[own] -= level.k[i];

                // gain of joining community c, up to the factor 2/twoM shared by all of them
                const double ki = level.k[i];
                double bestGain = weightTo[own] - gamma * tot[own] * ki / level.twoM;
                int best = own;
                std::sort(touched.begin(), touched.end());
                for (int c : touched)
                {
                    if (c == own)
                        continue;
                    const double gain = weightTo[c] - gamma * tot[c] * ki / level.twoM;
                    if (gain > bestGain + eps)
                    {
                        bestGain = gain;
                        best = c;
                    }
                }

                tot[best] += ki;
                comm[i] = best;
                if (best != own)
                    moved = true;

                for (int c : touched)
                    weightTo[c] = 0.0;
                weightTo[own] = 0.0;
            }

            if (!moved)
                break;
            movedAny = true;
        }

        if (!movedAny)
            break;

        const int communities = renumber(comm);
        for (int o = 0; o < n0; ++o)
            nodeComm[o] = comm[nodeComm[o]];

        // the next level: one node per community
        CommunityGraph next;
        next.n = communities;
        next.adj.assign(communities, {});
        next.loop.assign(communities, 0.0);
        next.k.assign(communities, 0.0);
        next.twoM = level.twoM;
        std::vector<std::map<int, double>> sums(communities);
        for (int i = 0; i < n; ++i)
        {
            const int c = comm[i];
            next.loop[c] += level.loop[i];
            next.k[c] += level.k[i];
            for (const auto &e : level.adj[i])
            {
                const int d = comm[e.first];
                if (d == c)
                    next.loop[c] += e.second;
                else
                    sums[c][d] += e.second;
            }
        }
        for (int c = 0; c < communities; ++c)
            next.adj[c].assign(sums[c].begin(), sums[c].end());

        const bool done = (communities == n);
        level = std::move(next);
        if (done)
            break;
    }

    // Split a community whose actors are not connected through it into its connected parts.
    std::vector<int> final_(n0, -1);
    int parts = 0;
    std::vector<int> stack;
    for (int s = 0; s < n0; ++s)
    {
        if (final_[s] >= 0)
            continue;
        final_[s] = parts;
        stack.assign(1, s);
        while (!stack.empty())
        {
            const int u = stack.back();
            stack.pop_back();
            for (const auto &e : g0.adj[u])
                if (final_[e.first] < 0 && nodeComm[e.first] == nodeComm[s])
                {
                    final_[e.first] = parts;
                    stack.push_back(e.first);
                }
        }
        ++parts;
    }
    // the parts are numbered in the order of their lowest node, as renumber() would
    const double q = modularityOf(g0, final_, gamma);

    for (int i = 0; i < n0; ++i)
        m_vertexCommunity.insert(numbers.at(i), final_[i] + 1);
    m_communityCount = parts;
    m_graphModularity = q;

    qCDebug(lcClustering) << "Graph::graphCommunitiesLouvain() -" << parts << "communities, modularity" << q;
    return true;
}

/**
 * @brief Stores the community of each actor, from the last graphCommunitiesLouvain(), as the
 * custom attribute key (default "community") of the actor: the community number as text. An
 * attribute of that name is replaced. The attributes are saved with the network (GraphML, GML)
 * and can be used by the filters. Does nothing if no communities have been found.
 *
 * @param key The attribute name.
 */
void Graph::graphCommunitiesToAttribute(const QString &key)
{
    if (m_vertexCommunity.isEmpty())
        return;

    for (auto it = m_vertexCommunity.constBegin(); it != m_vertexCommunity.constEnd(); ++it)
    {
        GraphVertex *v = vertexPtr(it.key());
        if (!v)
            continue;
        QHash<QString, QString> attributes = v->customAttributes();
        attributes.insert(key, QString::number(it.value()));
        v->setCustomAttributes(attributes);
    }
    setModStatus(ModStatus::VertexMetadata);
}

/**
 * @brief Modularity of a given partition of the actors, with the measure and the reading of the
 * ties that graphCommunitiesLouvain() uses (see there). Use it to score a grouping you have, such
 * as an attribute of the actors, or to compare it with the detected communities.
 *
 * @param partition The community of each vertex number. Every enabled vertex must be in it.
 * @param considerWeights Use the tie weights; false counts every tie as 1.
 * @param resolution The resolution gamma.
 * @return The modularity; 0 if the network has no ties, a vertex has no community, or the
 * network has a negative weight.
 */
qreal Graph::graphModularity(const QHash<int, int> &partition, const bool &considerWeights,
                             const qreal &resolution)
{
    QList<int> numbers;
    for (VList::const_iterator it = m_graph.cbegin(); it != m_graph.cend(); ++it)
        if ((*it)->isEnabled())
            numbers << (*it)->number();
    if (numbers.isEmpty() || hasNegativeWeight())
        return 0;

    CommunityGraph g;
    buildCommunityGraph(*this, numbers, isDirected(), considerWeights, g);

    std::vector<int> comm(g.n);
    for (int i = 0; i < g.n; ++i)
    {
        if (!partition.contains(numbers.at(i)))
            return 0;
        comm[i] = partition.value(numbers.at(i));
    }
    renumber(comm);
    return modularityOf(g, comm, resolution);
}

/**
 * @brief Builds, from the current relation, the symmetric weighted graph the community detection
 * works on.
 *
 * One node per number in numbers; only enabled ties count, and a tie of weight 0
 * is left out, as in every other computation. With considerWeights false every tie has weight 1.
 * In an undirected network each tie is stored at both ends and gives a_ij = a_ji = its weight.
 * In a directed network the two directions are added, a_ij = w(i,j) + w(j,i), so a reciprocated
 * pair counts twice what a one-way tie does; modularity does not change if all weights are
 * multiplied by the same number. A tie of a vertex with itself adds 2w to a_ii, as an
 * undirected tie adds w to both a_ij and a_ji. The neighbors of a node are summed in the order
 * of their node number, so that the result does not depend on how the ties are stored.
 *
 * @param graph The network.
 * @param numbers The vertex number of each node: the enabled vertices, in vertex order.
 * @param directed True if the network is directed.
 * @param considerWeights Use the tie weights.
 * @param out Output: the graph.
 */
static void buildCommunityGraph(Graph &graph, const QList<int> &numbers, const bool &directed,
                                const bool &considerWeights, CommunityGraph &out)
{
    const int n = numbers.size();
    out.n = n;
    out.adj.assign(n, {});
    out.loop.assign(n, 0.0);
    out.k.assign(n, 0.0);
    out.twoM = 0;

    QHash<int, int> nodeOf;
    nodeOf.reserve(n);
    for (int i = 0; i < n; ++i)
        nodeOf.insert(numbers.at(i), i);

    std::vector<std::map<int, double>> sums(n);
    for (int i = 0; i < n; ++i)
    {
        GraphVertex *v = graph.vertexPtr(numbers.at(i));
        if (!v)
            continue;
        const QHash<int, qreal> ties = v->outEdgesEnabledHash();
        for (auto it = ties.constBegin(); it != ties.constEnd(); ++it)
        {
            if (it.value() == 0 || !nodeOf.contains(it.key()))
                continue;
            const int j = nodeOf.value(it.key());
            const double w = considerWeights ? double(it.value()) : 1.0;
            if (i == j)
            {
                out.loop[i] += 2 * w;
            }
            else if (directed)
            {
                sums[i][j] += w;
                sums[j][i] += w;
            }
            else
            {
                sums[i][j] += w;
            }
        }
    }
    for (int i = 0; i < n; ++i)
    {
        out.adj[i].assign(sums[i].begin(), sums[i].end());
        double degree = out.loop[i];
        for (const auto &e : out.adj[i])
            degree += e.second;
        out.k[i] = degree;
        out.twoM += degree;
    }
}
