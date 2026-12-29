/**
 * @file graph_layouts_basic.cpp
 * @brief Implements basic graph layout algorithms of the Graph class (e.g., circular, random, grid and related positioning strategies).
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

#include <QDebug>
#include <QColor>
#include <QtMath>
#include <cmath>

/**
 * @brief Repositions all nodes on random positions
 * Emits setNodePos(i, x,y) to tell GW that the node item should be moved.
 * @param maxWidth
 * @param maxHeight
 */
void Graph::layoutRandom()
{
    qCDebug(lcLayouts) << "Graph::layoutRandom() ";
    double new_x = 0, new_y = 0;
    VList::const_iterator it;

    QString pMsg = tr("Embedding Random Layout. \n"
                      "Please wait...");
    progressStatus(pMsg);

    for (it = m_graph.cbegin(); it != m_graph.cend(); ++it)
    {
        new_x = canvasRandomX();
        new_y = canvasRandomY();
        (*it)->setX(new_x);
        (*it)->setY(new_y);
        qCDebug(lcLayouts) << "Graph::layoutRandom() - "
                 << " vertex " << (*it)->number()
                 << " emitting setNodePos to new pos " << new_x << " , " << new_y;
        emit setNodePos((*it)->number(), new_x, new_y);
    }

    setModStatus(ModStatus::VertexPositions);
    emit signalLayoutFinished();
}

/**
 * @brief Repositions all nodes on the periphery of
 * different circles with random radius
 * @param x0
 * @param y0
 * @param maxRadius
 */
void Graph::layoutRadialRandom(const bool &guides)
{
    qCDebug(lcLayouts) << "Graph::layoutRadialRandom - ";
    double rad = 0, new_radius = 0, new_x = 0, new_y = 0;
    double i = 0;
    double x0 = canvasWidth / 2.0;
    double y0 = canvasHeight / 2.0;

    double maxRadius = canvasMaxRadius();
    // offset controls how far from the centre the central nodes be positioned
    qreal offset = 0.06, randomDecimal = 0;
    VList::const_iterator it;

    int N = vertices();

    QString pMsg = tr("Embedding Random Radial layout. \n"
                      "Please wait ....");
    progressStatus(pMsg);

    for (it = m_graph.cbegin(); it != m_graph.cend(); ++it)
    {

        randomDecimal = (qreal)(rand() % 100) / 100.0;
        new_radius = (maxRadius - (randomDecimal - offset) * maxRadius);

        qCDebug(lcLayouts) << "Vertice " << (*it)->number()
                 << " at x=" << (*it)->x()
                 << ", y= " << (*it)->y()
                 << ", maxradius " << maxRadius
                 << " randomDecimal " << randomDecimal
                 << " new radius " << new_radius;

        // Calculate new position
        rad = (2.0 * M_PI / N);
        new_x = x0 + new_radius * cos(i * rad);
        new_y = y0 + new_radius * sin(i * rad);
        (*it)->setX(new_x);
        (*it)->setY(new_y);
        qCDebug(lcLayouts, "Vertice will move to x=%f and y=%f ", new_x, new_y);
        // Move node to new position
        emit setNodePos((*it)->number(), new_x, new_y);
        i++;
        if (guides)
        {
            emit addGuideCircle(x0, y0, new_radius);
        }
    }

    setModStatus(ModStatus::VertexPositions);
    emit signalLayoutFinished();
}


/**
 * @brief Repositions all vertices at random coordinates without emitting any signals.
 *
 * Used internally by force-directed layout algorithms (Eades, FR) to set up
 * initial particle positions before the iteration loop begins. Since the iteration
 * loop will immediately overwrite these positions and emits a bulk setNodePos pass
 * at the end, there is no need to signal the graphics scene here.
 *
 * For the standalone random layout action (with progress dialog and scene update),
 * use layoutRandom() instead.
 */
void Graph::layoutRandomInMemory()
{
    qCDebug(lcLayouts) << "Graph::layoutRandomInMemory()";
    VList::const_iterator it;
    for (it = m_graph.cbegin(); it != m_graph.cend(); ++it)
    {
        (*it)->setX(canvasRandomX());
        (*it)->setY(canvasRandomY());
    }
}


/**
 * @brief Repositions all nodes on the periphery of a circle with given radius
 * @param x0
 * @param y0
 * @param maxRadius
 */
void Graph::layoutCircular(const double &x0, const double &y0,
                           const double &newRadius, const bool &guides)
{
    qCDebug(lcLayouts) << "Graph::layoutCircular - ";
    double rad = 0, new_x = 0, new_y = 0;
    double i = 0;
    VList::const_iterator it;
    int N = vertices();

    QString pMsg = tr("Applying circular layout. \nPlease wait...");
    progressStatus(pMsg);

    for (it = m_graph.cbegin(); it != m_graph.cend(); ++it)
    {

        if (!(*it)->isEnabled())
        {
            qCDebug(lcLayouts) << "  vertex i" << (*it)->number() << " disabled. Continue";
            continue;
        }

        // Calculate new position
        rad = (2.0 * M_PI / N);
        new_x = x0 + newRadius * cos(i * rad);
        new_y = y0 + newRadius * sin(i * rad);
        (*it)->setX(new_x);
        (*it)->setY(new_y);
        qCDebug(lcLayouts, "Vertice will move to x=%f and y=%f ", new_x, new_y);
        // Move node to new position
        emit setNodePos((*it)->number(), new_x, new_y);
        i++;

        if (guides)
        {
            emit addGuideCircle(x0, y0, newRadius);
        }
    }

    setModStatus(ModStatus::VertexPositions);
}

/**
 * @brief Convenience method
 * Changes the size of all nodes to be proportional to their outDegree (Degree Centrality)
 * Calls layoutByProminenceIndex
 */
void Graph::layoutVertexSizeByOutdegree()
{

    layoutByProminenceIndex(1, 2);
}

/**
 * @brief Convenience method
 * Changes the size of all nodes to be proportional to their InDegree (Degree Prestige)
 * Calls layoutByProminenceIndex
 */
void Graph::layoutVertexSizeByIndegree()
{

    layoutByProminenceIndex(10, 2);
}

/**
 * @brief Applies a layout according to each actor's prominence index score.
 * The layout type can be radial (0), level (1), node sizes (2) or node colors (3), as follows:
 * layoutType=0 - Repositions all nodes on the periphery of concentric circles with radius analogous to their prominence index
 * layoutType=1 - Repositions all nodes on different top-down levels according to their centrality
 * layoutType=2 - Changes node sizes to be proportional to their prominence index score
 * layoutType=2 - Changes node colors to reflect their prominence index score (from red to green)
 * @param prominenceIndex, 0-12
 * @param layoutType: 0,1,2,3
 * @param considerWeights
 * @param inverseWeights
 * @param dropIsolates
 */
void Graph::layoutByProminenceIndex(int prominenceIndex, int layoutType,
                                    const bool &considerWeights,
                                    const bool &inverseWeights,
                                    const bool &dropIsolates)
{
    qCDebug(lcLayouts) << "Applying layout by prominence index:"
             << prominenceIndex
             << "type:" << layoutType;

    double i = 0, stdC = 0, norm = 0;
    double new_x = 0, new_y = 0;
    qreal C = 0, maxC = 0;
    double x0 = 0, y0 = 0, maxRadius = 0, new_radius = 0, rad = 0;
    double maxWidth = 0, maxHeight = 0;
    qreal offset = 0;
    int new_size = 0;

    int N = vertices();
    VList::const_iterator it;

    QColor new_color;

    switch (layoutType)
    {
    case 0:
    { // radial
        x0 = canvasWidth / 2.0;
        y0 = canvasHeight / 2.0;
        offset = 0.06;
        maxRadius = canvasMaxRadius();
        break;
    }
    case 1:
    { // level
        offset = 50;
        maxHeight = canvasHeight - offset;
        maxWidth = canvasWidth - offset;
        break;
    }
    };

    progressStatus(tr("Computing centrality/prestige scores. Please wait..."));

    // first compute centrality indices if needed

    if (prominenceIndex == 0)
    {
        // do nothing
    }
    else if (prominenceIndex == IndexType::DC)
    {
        centralityDegree(considerWeights, dropIsolates);
    }
    else if (prominenceIndex == IndexType::IRCC)
    {
        centralityClosenessIR(considerWeights, inverseWeights, dropIsolates);
    }
    else if (prominenceIndex == IndexType::IC)
    {
        centralityInformation(considerWeights, inverseWeights);
    }
    else if (prominenceIndex == IndexType::EVC)
    {
        centralityEigenvector(considerWeights, inverseWeights, dropIsolates);
    }
    else if (prominenceIndex == IndexType::DP)
    {
        prestigeDegree(considerWeights, dropIsolates);
    }
    else if (prominenceIndex == IndexType::PRP)
    {
        prestigePageRank(dropIsolates);
    }
    else if (prominenceIndex == IndexType::PP)
    {
        prestigeProximity(considerWeights, inverseWeights, dropIsolates);
    }
    else if (prominenceIndex == IndexType::CLC)
    {
        clusteringCoefficient();
    }
    else if (prominenceIndex == IndexType::KATZ)
    {
        if (m_lastKatzAlpha < 0)
        {
            progressStatus(tr("Please compute Katz Centrality first "
                              "(Analyze > Centrality > Katz Centrality), then try this layout again."));
            return;
        }
        centralityKatz(m_lastKatzAlpha, considerWeights, inverseWeights, dropIsolates);
    }
    else if (prominenceIndex == IndexType::BPC)
    {
        if (m_lastBonacichAlpha < 0)
        {
            progressStatus(tr("Please compute Bonacich Power Centrality first "
                              "(Analyze > Centrality > Bonacich Power Centrality), then try "
                              "this layout again."));
            return;
        }
        centralityBonacich(m_lastBonacichAlpha, m_lastBonacichBeta, considerWeights,
                           inverseWeights, dropIsolates);
    }
    else if (prominenceIndex == IndexType::SIGNED_DEGREE)
    {
        // WS18 P3: four variants (pos/neg/ratio/net), no single standardized score to lay out
        // by - explicit early return rather than falling through to the geodesic-distance
        // branch below (wrong computation entirely) or the layoutType switch further down
        // (which would silently reuse stale C/stdC/maxC from whatever last ran).
        progressStatus(tr("Signed Degree Centrality has no single score to lay out by yet - "
                          "use Analyze > Centrality and Prestige indices > Signed Degree "
                          "Centrality for its report instead."));
        return;
    }
    else
    {
        graphDistancesGeodesic(true, considerWeights,
                               inverseWeights, dropIsolates);
    }
    if (progressCanceled())
    {
        return;
    }
    if (negativeWeightsDetected())
    {
        return;
    }
    QString pMsg;
    switch (layoutType)
    {
    case 0:
    { // radial
        pMsg = tr("Embedding Radial layout by Prominence Score. \nPlease wait...");
        break;
    }
    case 1:
    { // level
        pMsg = tr("Embedding Level layout by Prominence Score. \nPlease wait...");
        break;
    }
    case 2:
    { // node size
        pMsg = tr("Embedding Node Size by Prominence Score layout. \nPlease wait...");
        break;
    }
    case 3:
    { // node color
        pMsg = tr("Embedding Node Color by Prominence Score layout. \nPlease wait...");
        break;
    }
    }
    progressStatus(pMsg);
    for (it = m_graph.cbegin(); it != m_graph.cend(); ++it)
    {

        switch (prominenceIndex)
        {
        case 0:
        {
            C = 0;
            maxC = 0;
            break;
        }
        case IndexType::DC:
        {
            C = (*it)->SDC();
            stdC = (*it)->SDC();
            maxC = maxSDC;
            break;
        }
        case IndexType::CC:
        {
            C = (*it)->CC();
            stdC = (*it)->SCC();
            maxC = maxSCC;
            break;
        }
        case IndexType::IRCC:
        {
            C = (*it)->IRCC();
            stdC = (*it)->SIRCC();
            maxC = maxIRCC;
            break;
        }
        case IndexType::BC:
        {
            C = (*it)->BC();
            stdC = (*it)->SBC();
            maxC = maxSBC;
            break;
        }
        case IndexType::SC:
        {
            C = (*it)->SC();
            stdC = (*it)->SSC();
            maxC = maxSSC;
            break;
        }
        case IndexType::EC:
        {
            C = (*it)->EC();
            stdC = (*it)->SEC();
            maxC = maxEC;
            break;
        }
        case IndexType::PC:
        {
            C = (*it)->PC();
            stdC = (*it)->SPC();
            maxC = maxSPC;
            break;
        }
        case IndexType::IC:
        {
            C = (*it)->IC();
            stdC = (*it)->SIC();
            maxC = maxIC;
            break;
        }
        case IndexType::EVC:
        {
            C = (*it)->EVC();
            stdC = (*it)->SEVC();
            maxC = 1;
            break;
        }
        case IndexType::DP:
        {
            C = (*it)->SDP();
            stdC = (*it)->SDP();
            maxC = maxSDP;
            break;
        }
        case IndexType::PRP:
        {
            C = (*it)->PRP();
            stdC = (*it)->SPRP();
            maxC = 1;
            break;
        }
        case IndexType::PP:
        {
            C = (*it)->PP();
            stdC = (*it)->SPP();
            maxC = maxPP;
            break;
        }
        case IndexType::CLC:
        {
            C = (*it)->CLC();
            stdC = (*it)->CLC();
            maxC = 1;
            break;
        }
        case IndexType::KATZ:
        {
            C = (*it)->KC();
            stdC = (*it)->SKC();
            maxC = 1;
            break;
        }
        case IndexType::BPC:
        {
            C = (*it)->BPC();
            stdC = (*it)->SBPC();
            maxC = 1;
            break;
        }
        };

        norm = stdC / maxC;

        switch (layoutType)
        {

        case 0:
        { // radial

            qCDebug(lcLayouts) << "vertex" << (*it)->number()
                     << "pos x" << (*it)->x() << "y" << (*it)->y()
                     << "C" << C << "stdC" << stdC << "maxC" << maxC
                     << "norm (stdC/maxC)" << norm
                     << "maxradius" << maxRadius
                     << "newradius" << maxRadius - (norm - offset) * maxRadius;

            // Compute new vertex position
            switch (static_cast<int>(ceil(maxC)))
            {

            case 0:
            {
                qCDebug(lcLayouts, "maxC=0.   Using maxRadius");
                new_radius = maxRadius;
                break;
            }

            default:
            {
                new_radius = (maxRadius - (norm - offset) * maxRadius);
                break;
            }
            };

            rad = (2.0 * M_PI / N);
            new_x = x0 + new_radius * cos(i * rad);
            new_y = y0 + new_radius * sin(i * rad);

            qCDebug(lcLayouts) << "Finished calculation. "
                        "new radial pos: x"
                     << new_x << "y" << new_y;

            // Move vertex to new position
            (*it)->setX(new_x);
            (*it)->setY(new_y);

            emit setNodePos((*it)->number(), new_x, new_y);

            i++;

            emit addGuideCircle(x0, y0, new_radius);

            break;
        }

        case 1:
        { // level

            qCDebug(lcLayouts) << "vertex" << (*it)->number()
                     << "pos x" << (*it)->x() << "y" << (*it)->y()
                     << "C" << C << "stdC" << stdC << "maxC " << maxC
                     << "norm (stdC/maxC)" << norm
                     << "maxWidth " << maxWidth
                     << " maxHeight " << maxHeight
                     << "maxHeight-(norm)*maxHeight "
                     << maxHeight - (norm)*maxHeight;

            // Compute new vertex position
            switch (static_cast<int>(ceil(maxC)))
            {

            case 0:
            {
                qCDebug(lcLayouts, "maxC=0.   Using maxHeight");
                new_y = maxHeight;
                break;
            }

            default:
            {
                new_y = offset / 2.0 + maxHeight - (norm)*maxHeight;
                break;
            }
            };

            new_x = offset / 2.0 + rand() % (static_cast<int>(maxWidth));

            qCDebug(lcLayouts) << "Finished calculation. "
                        "new level pos: x"
                     << new_x << "y" << new_y;

            // Move vertex to new position
            (*it)->setX(new_x);
            (*it)->setY(new_y);

            emit setNodePos((*it)->number(), new_x, new_y);

            i++;

            emit addGuideHLine(new_y);

            break;
        }

        case 2:
        { // node size

            qCDebug(lcLayouts) << "vertex" << (*it)->number()
                     << "C=" << C << ", stdC=" << stdC << "maxC" << maxC
                     << "initVertexSize " << initVertexSize
                     << "norm (stdC/maxC) " << norm
                     << ", (norm) * initVertexSize " << (norm * initVertexSize);

            // Calculate new node size
            switch (static_cast<int>(ceil(maxC)))
            {

            case 0:
            {
                qCDebug(lcLayouts) << "maxC=0.   Using initVertexSize";
                new_size = initVertexSize;
                break;
            }

            default:
            {
                new_size = ceil(initVertexSize / 2.0 + (qreal)initVertexSize * (norm));
                break;
            }
            };

            // set new vertex size and emit signal to change node size
            qCDebug(lcLayouts) << "Finished calculation. "
                     << "new vertex size " << new_size << " call setSize()";
            (*it)->setSize(new_size);
            emit setNodeSize((*it)->number(), new_size);

            break;
        }

        case 3:
        { // node color

            qCDebug(lcLayouts) << "vertex" << (*it)->number()
                     << "C=" << C << ", stdC=" << stdC << "maxC" << maxC
                     << "initVertexColor " << initVertexColor
                     << "norm (stdC/maxC) " << norm;

            // Calculate new node color
            switch (static_cast<int>(ceil(maxC)))
            {
            case 0:
            {
                qCDebug(lcLayouts) << "maxC=0.   Using initVertexColor";
                new_color = QColor(initVertexColor);
                break;
            }
            default:
            {
                // H = 0 (red) for most important nodes
                // H = 240 (blue) for least important nodes
                new_color.setHsv(240 - norm * 240, 255, 255, 255);
                break;
            }
            };

            // change vertex color and emit signal to change node color as well
            qCDebug(lcLayouts) << "new vertex color " << new_color << " call setSize()";
            (*it)->setColor(new_color.name());

            emit setNodeColor((*it)->number(), new_color.name());

            break;
        }
        };
    }

    setModStatus(ModStatus::VertexPositions);

    prominenceDistribution(prominenceIndex, m_reportsChartType);
    emit signalLayoutFinished();
}


/**
 * @brief Ego-centered radial layout.
 *
 * Places @p egoVertex at the canvas center, its 1-hop out-neighbors (in the
 * current relation) on an inner ring, and all remaining enabled nodes on an
 * outer ring. Only node positions are changed — graph structure is untouched.
 *
 * Ring radii are fixed fractions of canvasMaxRadius():
 *   ring1 = 0.35 × maxRadius  (ego neighbors)
 *   ring2 = 0.75 × maxRadius  (all other nodes)
 *
 * Edge case: if @p egoVertex does not exist, emits a status message and returns.
 *
 * @param egoVertex  The vertex number to place at the center.
 */
void Graph::layoutEgoRadial(const int egoVertex)
{
    qCDebug(lcLayouts) << "Graph::layoutEgoRadial() - ego:" << egoVertex;

    if (!vertexExists(egoVertex))
    {
        progressStatus(tr("Ego radial layout: vertex %1 not found.").arg(egoVertex));
        return;
    }

    const int N = vertices();
    const double x0 = canvasWidth / 2.0;
    const double y0 = canvasHeight / 2.0;
    const double maxRadius = canvasMaxRadius();
    const double ring1Radius = maxRadius * 0.35;
    const double ring2Radius = maxRadius * 0.75;

    // --- Build neighbor set: all enabled out-edges of ego in current relation ---
    const QSet<int> neighbors = vertexOutNeighborsSet(egoVertex);

    qCDebug(lcLayouts) << "Graph::layoutEgoRadial() - neighbors:" << neighbors.size()
             << "other nodes:" << (N - 1 - neighbors.size());

    QString pMsg = tr("Embedding Ego Radial layout. \nPlease wait...");
    progressStatus(pMsg);

    // --- Place ego at center ---
    m_graph[vpos[egoVertex]]->setX(x0);
    m_graph[vpos[egoVertex]]->setY(y0);
    emit setNodePos(egoVertex, x0, y0);

    // --- Place neighbors evenly on ring1 ---
    const int ring1Count = neighbors.size();
    if (ring1Count > 0)
    {
        const double ring1Step = 2.0 * M_PI / ring1Count;
        int i = 0;
        for (const int neighbor : neighbors)
        {
            const double new_x = canvasVisibleX(x0 + ring1Radius * cos(i * ring1Step));
            const double new_y = canvasVisibleY(y0 + ring1Radius * sin(i * ring1Step));
            m_graph[vpos[neighbor]]->setX(new_x);
            m_graph[vpos[neighbor]]->setY(new_y);
            emit setNodePos(neighbor, new_x, new_y);
            ++i;
        }
        emit addGuideCircle(x0, y0, ring1Radius);
    }

    // --- Place remaining enabled nodes on ring2 ---
    // Collect them first so we know the count for even spacing.
    QList<int> ring2Nodes;
    VList::const_iterator it;
    for (it = m_graph.cbegin(); it != m_graph.cend(); ++it)
    {
        if (!(*it)->isEnabled()) continue;
        const int vnum = (*it)->number();
        if (vnum == egoVertex) continue;
        if (neighbors.contains(vnum)) continue;
        ring2Nodes.append(vnum);
    }

    const int ring2Count = ring2Nodes.size();
    if (ring2Count > 0)
    {
        const double ring2Step = 2.0 * M_PI / ring2Count;
        for (int i = 0; i < ring2Count; ++i)
        {
            const double new_x = canvasVisibleX(x0 + ring2Radius * cos(i * ring2Step));
            const double new_y = canvasVisibleY(y0 + ring2Radius * sin(i * ring2Step));
            m_graph[vpos[ring2Nodes[i]]]->setX(new_x);
            m_graph[vpos[ring2Nodes[i]]]->setY(new_y);
            emit setNodePos(ring2Nodes[i], new_x, new_y);
        }
        emit addGuideCircle(x0, y0, ring2Radius);
    }

    setModStatus(ModStatus::VertexPositions);
    emit signalLayoutFinished();
}

/**
 * @brief Arranges the actors of a signed network by faction: the two sides of a best split of the
 * network (see graphFrustration()) on two circles side by side, the actors of side 0 on the left
 * one, side 1 on the right one. If the network is balanced these are exactly its two factions
 * (friendly inside a circle, hostile between them); if not, the split that disagrees with the
 * fewest ties, which the caller can report from graphFrustrationResult().
 *
 * Each circle has radius 0.42 of canvasMaxRadius(), centered 0.5 of it left or right of the canvas
 * center, so both fit the canvas; guide circles are drawn when the guides option is on. Only
 * positions of enabled actors change; the graph structure is untouched.
 *
 * @return false, with nothing changed, if the network has no negative-weight tie or the run was
 * canceled; true otherwise
 */
bool Graph::layoutFactionPositions()
{
    qCDebug(lcLayouts) << "Graph::layoutFactionPositions()";

    if (!graphFrustration())
        return false;

    progressStatus(tr("Embedding the faction layout. \nPlease wait..."));

    const double x0 = canvasWidth / 2.0;
    const double y0 = canvasHeight / 2.0;
    const double maxRadius = canvasMaxRadius();
    const double ringRadius = maxRadius * 0.42;

    QList<GraphVertex *> sides[2];
    for (VList::const_iterator it = m_graph.cbegin(); it != m_graph.cend(); ++it)
    {
        if (!(*it)->isEnabled())
            continue;
        sides[(*it)->bestSplit() == 0 ? 0 : 1].append(*it);
    }

    for (int side = 0; side < 2; ++side)
    {
        const double cx = x0 + (side == 0 ? -0.5 : 0.5) * maxRadius;
        const int count = sides[side].size();
        for (int i = 0; i < count; ++i)
        {
            double new_x = cx;
            double new_y = y0;
            if (count > 1)
            {
                const double rad = 2.0 * M_PI / count;
                new_x = canvasVisibleX(cx + ringRadius * cos(i * rad));
                new_y = canvasVisibleY(y0 + ringRadius * sin(i * rad));
            }
            sides[side][i]->setX(new_x);
            sides[side][i]->setY(new_y);
            emit setNodePos(sides[side][i]->number(), new_x, new_y);
        }
        if (count > 1)
            emit addGuideCircle(cx, y0, ringRadius);
    }

    setModStatus(ModStatus::VertexPositions);
    emit signalLayoutFinished();
    return true;
}

/**
 * @brief The color of community number id (1 and up) as "#rrggbb". The first 15 communities get
 * a palette of distinct colors; further ones get hues spaced by the golden angle, so that
 * neighbors in the numbering stay distinct however many there are.
 */
static QString communityColor(const int id)
{
    static const QStringList palette = {
        "#e74c3c", "#3498db", "#2ecc71", "#f39c12", "#9b59b6",
        "#1abc9c", "#e67e22", "#34495e", "#e91e63", "#00bcd4",
        "#8bc34a", "#ff5722", "#673ab7", "#009688", "#ffc107"};
    if (id >= 1 && id <= palette.size())
        return palette.at(id - 1);
    const int hue = int(std::fmod(id * 137.508, 360.0));
    return QColor::fromHsv(hue, 170, 225).name();
}

/**
 * @brief Colors the actors by their community (see graphCommunitiesLouvain()): the actors of a
 * community share a color. Replaces the node colors. Optionally also stores each actor's
 * community as its custom attribute "community" (see graphCommunitiesToAttribute()).
 *
 * @param considerWeights Use the tie weights when finding the communities.
 * @param resolution The resolution of the community detection.
 * @param storeAttribute Also store the community of each actor as an attribute.
 * @return false, with nothing changed, if the communities could not be found (a negative weight,
 * an empty network, or a cancel); true otherwise
 */
bool Graph::layoutCommunityColors(const bool &considerWeights, const qreal &resolution,
                                  const bool &storeAttribute)
{
    qCDebug(lcLayouts) << "Graph::layoutCommunityColors()";

    if (!graphCommunitiesLouvain(considerWeights, resolution))
        return false;

    progressStatus(tr("Coloring the actors by community. \nPlease wait..."));

    for (VList::const_iterator it = m_graph.cbegin(); it != m_graph.cend(); ++it)
    {
        if (!(*it)->isEnabled())
            continue;
        const QString c = communityColor(m_vertexCommunity.value((*it)->number(), 1));
        (*it)->setColor(c);
        emit setNodeColor((*it)->number(), c);
    }

    if (storeAttribute)
        graphCommunitiesToAttribute();

    setModStatus(ModStatus::VertexMetadata);
    emit signalLayoutFinished();
    return true;
}

/**
 * @brief Colors the actors of a signed network by the side of a best split (see
 * graphFrustration(), and layoutFactionPositions() for what the split is): side 0 blue, side 1
 * orange - a pair that stays distinct for most color vision deficiencies. Replaces the node colors.
 *
 * @return false, with nothing changed, if the network has no negative-weight tie or the run was
 * canceled; true otherwise
 */
bool Graph::layoutFactionColors()
{
    qCDebug(lcLayouts) << "Graph::layoutFactionColors()";

    if (!graphFrustration())
        return false;

    progressStatus(tr("Coloring the actors by faction. \nPlease wait..."));

    const QString colors[2] = {QStringLiteral("#2e86de"), QStringLiteral("#e67e22")};

    for (VList::const_iterator it = m_graph.cbegin(); it != m_graph.cend(); ++it)
    {
        const QString &c = colors[(*it)->bestSplit() == 0 ? 0 : 1];
        (*it)->setColor(c);
        emit setNodeColor((*it)->number(), c);
    }

    setModStatus(ModStatus::VertexMetadata);
    emit signalLayoutFinished();
    return true;
}
