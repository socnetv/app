/**
 * @file graphvertex.cpp
 * @brief Implements the GraphVertex class for representing and managing vertices in the network graph structure.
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


#include "graphvertex.h"

#include <QtDebug>		//used for qDebug messages

#include "graph.h"

/**
 * @brief Creates the vertex with the given number, appearance and relation.
 *
 * The vertex starts enabled, with no edges, and with every measure it stores (centralities, prestige,
 * clustering coefficient, signed degree, faction) at 0. `relation` becomes the vertex's current relation:
 * every edge call below that does not name a relation works on it. `Graph` keeps all its vertices on the
 * same relation (see setRelation()).
 *
 * @param parentGraph    Owning graph; used only to report edge-visibility changes.
 * @param name           The vertex number (1-based, unique in the graph).
 * @param relation       The current relation of the graph.
 * @param size           Node size on the canvas.
 * @param color          Node color (a color name or `#rrggbb`).
 * @param numColor       Color of the number drawn next to the node.
 * @param numSize        Font size of that number.
 * @param label          Node label.
 * @param labelColor     Label color.
 * @param labelSize      Label font size.
 * @param p              Initial position, in canvas pixels.
 * @param shape          Node shape name (`circle`, `box`, ... or `custom`).
 * @param iconPath       Image path when the shape is `custom`.
 * @param edgesEstimate  Number of edges to reserve room for in the edge hashes, to avoid reallocations;
 *                       0 or less reserves nothing. It is only a hint.
 * @param customAttributes Key/value attributes of the node.
 */
GraphVertex::GraphVertex(Graph* parentGraph,
                         const int &name,
                         const int &relation,
                         const int &size,
                         const QString &color,
                         const QString &numColor,
                         const int &numSize,
                         const QString &label,
                         const QString &labelColor,
                         const int &labelSize,
                         const QPointF &p,
                         const QString &shape,
                         const QString &iconPath,
                         const int &edgesEstimate,
                         const QHash<QString,QString> &customAttributes
                         ): m_graph (parentGraph)
{ 
    qCDebug(lcGraphCore) << "vertex:"<< name << "initializing...edgesEstimate:" << edgesEstimate;

    m_number=name;
	m_size=size;
	m_color=color;
	m_numberColor=numColor;
	m_numberSize=numSize;
	m_label=label;
	m_labelColor=labelColor;
	m_labelSize=labelSize;
	m_shape=shape;
    m_iconPath=iconPath;
	m_x=p.x();
	m_y=p.y();
    // Use the given edges estimate to allocate memory
    // to prevent reallocations and memory fragmentation.
    if (edgesEstimate > 0) {
        //FIXME m_outLinkColors list need update when we remove vertices/edges
        //m_outLinkColors.reserve(edgesEstimate);
        m_outEdgeLabels.reserve(edgesEstimate);
        m_outEdges.reserve(edgesEstimate);
        m_inEdges.reserve(edgesEstimate);
    }

    m_customAttributes = customAttributes;

    m_outEdgesCounter = 0;
    m_inEdgesCounter = 0;
    m_outDegree = 0;
    m_inDegree = 0;
    m_localDegree = 0;
    m_outEdgesNonSym = 0;
    m_inEdgesNonSym = 0;
    m_outEdgesSym = 0;
    m_Eccentricity = 0;
    m_distanceSum = 0;
    m_DC=0; m_SDC=0; m_DP=0; m_SDP=0; m_CC=0; m_SCC=0; m_BC=0; m_SBC=0;
    m_signedDegreePos=0; m_signedDegreeNeg=0; m_signedDegreeRatio=0; m_signedDegreeNet=0;
    m_SC=0; m_SSC=0; m_IRCC=0; m_SIRCC=0;
    m_EC=0; m_SEC=0; m_PC=0; m_SPC=0; m_IC=0; m_SIC=0; m_PRC=0; m_SPRC=0;
    m_PP=0; m_SPP=0; m_EVC=0; m_SEVC=0; m_KC=0; m_SKC=0; m_BPC=0; m_SBPC=0;
    m_PN=0;
    m_CLC=0; m_hasCLC=false;
    m_curRelation=relation;
    m_enabled = true;
}


/**
 * @brief Returns the vertex number
 * @return
 */
int GraphVertex::number() const {
    return m_number;
}

/**
 * @brief Sets the vertex number
 * @param number
 */
void GraphVertex::setNumber(const int &number) {
    m_number=number;
}

/**
 * @brief Toggles the status of the vertex
 * @param flag
 */
void GraphVertex::setEnabled(const bool &status) {
    m_enabled=status;
}

/**
 * @brief Returns true if the vertex is enabled
 * @return bool
 */
bool GraphVertex::isEnabled() const {
    return m_enabled;
}

/**
 * @brief Sets the size of the vertex
 * @param size
 */
void GraphVertex::setSize(const int &size ) {
    m_size=size;
}

/**
 * @brief Returns the size of the vertex
 * @return
 */
int GraphVertex::size() const {
    return m_size;
}

/**
 * @brief Sets the shape of the vertex
 * @param shape
 * @param iconPath
 */
void GraphVertex::setShape(const QString &shape, const QString &iconPath) {
    m_shape=shape;
    m_iconPath=iconPath;
}

/**
 * @brief Returns the shape of the vertex
 * @return
 */
QString GraphVertex::shape() const {
    return m_shape;
}

/**
 * @brief Returns the path of the custom vertex icon
 * @return
 */
QString GraphVertex::shapeIconPath() {
    return m_iconPath;
}

/**
 * @brief Sets the vertex color
 * @param color
 */
void GraphVertex::setColor(const QString &color) {
    m_color=color;
}

/**
 * @brief Returns the vertex color
 * @return QString
 */
QString GraphVertex::color() const {
    return m_color;
}

/**
 * @brief Returns the vertex color in pajek format
 */
QString GraphVertex::colorToPajek(){
    if (m_color.startsWith("#")) {
        return  ("RGB"+m_color.right( m_color.size()-1 )).toUpper()  ;
    }
    return m_color;
}

/**
 * @brief Sets the color of the vertex number
 * @param color
 */
void GraphVertex::setNumberColor (const QString &color) {
    m_numberColor = color;
}

/**
 * @brief Returns the color of the vertex number
 * @return
 */
QString GraphVertex::numberColor() const {
    return m_numberColor;
}

/**
 * @brief Sets the size of the vertex number
 * @param size
 */
void GraphVertex::setNumberSize (const int &size) {
    m_numberSize=size;
}

/**
 * @brief Returns the size of the vertex number
 * @return
 */
int GraphVertex::numberSize() const {
    return m_numberSize;
}

/**
 * @brief Sets the distance (in pixels) of the vertex number from the vertex
 * @param distance
 */
void GraphVertex::setNumberDistance (const int &distance) {
    m_numberDistance=distance;
}

/**
 * @brief Returns the distance (in pixels) of the vertex number from the vertex
 * @return
 */
int GraphVertex::numberDistance() const {
    return m_numberDistance;
}

/**
 * @brief Sets the label of the vertex
 * @param label
 */
void GraphVertex::setLabel (const QString &label) {
    m_label=label;
}

/**
 * @brief Returns the vertex label
 * @return
 */
QString GraphVertex::label() const {
    return m_label;
}

/**
 * @brief Sets the color of the vertex label
 * @param labelColor
 */
void GraphVertex::setLabelColor (const QString &labelColor) {
    m_labelColor=labelColor;
}

/**
 * @brief Returns the color of the vertex label
 * @return
 */
QString GraphVertex::labelColor() const {
    return m_labelColor;
}

/**
 * @brief Sets the size of the vertex label
 * @param size
 */
void GraphVertex::setLabelSize(const int &size) {
    m_labelSize=size;
}

/**
 * @brief Returns the size of the vertex label
 * @return
 */
int GraphVertex::labelSize() const {
    return m_labelSize;
}

/**
 * @brief Sets the distance (in pixels) of the label from the vertex
 * @param distance
 */
void GraphVertex::setLabelDistance (const int &distance) {
    m_labelDistance=distance;
}

/**
 * @brief Returns the distance (in pixels) of the label from the vertex
 * @return
 */
int GraphVertex::labelDistance() const {
    return m_labelDistance;
}

/**
 * @brief Sets custom attributes for the graph vertex.
 * 
 * The custom attributes are provided as a QHash with QString keys and values.
 * 
 * @param customAttributes A QHash containing the custom attributes to be set.
 */
void GraphVertex::setCustomAttributes(QHash<QString,QString> customAttributes){
    m_customAttributes = customAttributes;
}

/**
 * @brief Returns the custom attributes of the graph vertex.
 * 
 * The custom attributes are returned as a QHash with QString keys and values.
 * 
 * @return A QHash containing the custom attributes of the graph vertex.
 */
QHash<QString,QString> GraphVertex::customAttributes() const {
    return m_customAttributes;
}

/**
 * @brief Sets the horizontal position (in pixels) of the vertex
 * @param x
 */
void GraphVertex::setX(const qreal &x) {
    m_x=x;
}

/**
 * @brief Returns the horizontal position (in pixels) of the vertex
 * @return
 */
qreal GraphVertex::x() const {
    return m_x;
}

/**
 * @brief Sets the vertical position (in pixels) of the vertex
 * @param y
 */
void GraphVertex::setY(const qreal &y) {
    m_y=y;
}

/**
 * @brief Returns the vertical position (in pixels) of the vertex
 * @return
 */
qreal GraphVertex::y() const {
    return m_y;
}

/**
 * @brief Sets the point where the vertex is positioned
 * @param p
 */
void GraphVertex::setPos (QPointF &p) {
    m_x=p.x();
    m_y=p.y();
}


/**
 * @brief Returns the point where the vertex is positioned
 * @return
 */
QPointF GraphVertex::pos () const {
    return QPointF ( x(), y() );
}


/**
 * @brief Sets the x coordinate of the displacement vector
 * @param x
 */
void GraphVertex::set_dispX (qreal x) { m_disp.rx() = x ; }

/**
 * @brief Sets the y coordinate of the displacement vector
 * @param y
 */
void GraphVertex::set_dispY (qreal y) { m_disp.ry() = y ; }


/**
 * @brief Returns displacement vector
 * @return
 */
QPointF& GraphVertex::disp() { return m_disp; }


/**
 * @brief Switches this vertex to another relation and returns the visibility changes it caused.
 *
 * Disables every out-edge of the old relation, enables every out-edge of the new one and stores the new
 * relation as the current one. Only `m_outEdges` flags change; in-edge entries are never toggled by a
 * relation switch, because every in-edge lookup already filters on `relation == current relation`.
 * The returned list has one entry per edge touched, so that the caller (Graph::relationSet()) can tell the
 * canvas once, in a batch, which edges to show and hide.
 *
 * @param newRel Number of the relation to switch to (0-based).
 * @return One EdgeVisibilityChange per out-edge of the old and of the new relation.
 */
QList<EdgeVisibilityChange> GraphVertex::setRelation(int newRel) {
    // first make false all edges of current relation
    QList<EdgeVisibilityChange> changes = setEnabledEdgesByRelation(m_curRelation, false);
    // then make true all edges of new relation
    changes.append(setEnabledEdgesByRelation(newRel, true));
    // update current relation
    m_curRelation=newRel;
    return changes;
}


/**
 * @brief Adds an enabled out-edge to vertex `v2` in the current relation.
 *
 * The entry goes into `m_outEdges`, a QMultiHash: adding a second edge to the same neighbor in the same
 * relation does not replace the first, it adds a duplicate. Callers that may re-create an edge check
 * hasEdgeTo() first, or call setOutEdgeWeight(). The color and label are stored per target vertex, not per
 * relation, so an edge to the same vertex in another relation shares them (and overwrites them here).
 *
 * @param v2     Target vertex number.
 * @param weight Edge weight (0 is allowed; such an edge is stored but not counted by outEdgesCount()).
 * @param color  Edge color.
 * @param label  Edge label.
 */
void GraphVertex::addOutEdge (const int &v2, const qreal &weight, const QString &color, const QString &label) {
    // do not use [] operator - silently creates an item if key do not exist
    m_outEdges.insert(
                v2, pair_i_fb(m_curRelation, pair_f_b(weight, true) ) );
    setOutLinkColor(v2, color);
    setOutEdgeLabel(v2, label);
}


/**
 * @brief Returns the weight of the enabled out-edge to `v2`, or 0 if there is none.
 *
 * By default only the current relation is looked at: a disabled edge, or an edge that exists only in
 * another relation, gives 0. This is the canonical single-relation weight lookup. Note that 0 is also a
 * valid weight, so the result cannot tell "no edge" from "edge of weight 0".
 *
 * With `allRelations`, the first stored entry for `v2` is returned whatever its relation and whether it is
 * enabled or not.
 *
 * @param v2           Target vertex number.
 * @param allRelations Look at every relation, and at disabled edges, instead of the current relation.
 * @return The edge weight, or 0.
 */
qreal GraphVertex::hasEdgeTo(const int &v2, const bool &allRelations){
    qreal m_weight=0;
    bool edgeStatus=false;
    H_edges::const_iterator it1=m_outEdges.constFind(v2);
    while (it1 != m_outEdges.constEnd() && it1.key() == v2 ) {
        if (!allRelations) {
            if ( it1.value().first == m_curRelation  ) {
                edgeStatus=it1.value().second.second;
                if ( edgeStatus == true) {
                    m_weight=it1.value().second.first;
                }
                return m_weight;
            }
        }
        else {
                m_weight=it1.value().second.first;
                return m_weight;
        }
        ++it1;
    }

    return m_weight;
}



/**
 * @brief Removes the out-edge to `v2` in the current relation.
 *
 * Only the entry of the current relation is erased; entries to the same neighbor in other relations stay.
 * With `allRelations` the entries of every relation are erased. Does nothing if there is no such edge. The
 * color, label and custom attributes stored for `v2` are not cleared (they are per target vertex), so a
 * later edge to `v2` finds them again; forgetNeighbor() clears them when `v2` itself is gone.
 *
 * @param v2           Target vertex number.
 * @param allRelations Erase the edges to `v2` of every relation, not only of the current one.
 */
void GraphVertex::removeOutEdge (const int v2, const bool &allRelations) {

    if (allRelations) {
        m_outEdges.remove(v2);
        return;
    }

    if (outEdgesCount() == 0) {
        return;
    }

    H_edges::const_iterator it1=m_outEdges.constFind(v2);
    while (it1 != m_outEdges.constEnd() && it1.key() == v2 ) {
        if ( it1.value().first == m_curRelation ) {
            m_outEdges.erase(it1);
            break;
        }
        ++it1;

    }

}


/**
 * @brief Shows or hides the out-edge to `target` in the current relation.
 *
 * The edge keeps its weight; only its enabled flag changes, and Graph::notifyEdgeVisibilityChanged() tells
 * the canvas. Edge filters use this to hide edges without deleting them. The lookup scans every out-edge
 * of the vertex (linear in its out-degree over all relations). Does nothing if the edge does not exist.
 *
 * @param target Target vertex number.
 * @param status true to enable the edge, false to disable it.
 */
void GraphVertex::setOutEdgeEnabled (const int &target, bool status){
    int linkTarget=0;
    qreal weight =0;
    int relation = 0;
    H_edges::iterator it1;
    for ( it1 = m_outEdges.begin(); it1 != m_outEdges.end(); ++ it1) {
        relation = it1.value().first;
        if ( relation == m_curRelation ) {
            linkTarget=it1.key();
            if ( linkTarget == target ) {
                weight = it1.value().second.first;
                it1.value() = pair_i_fb(m_curRelation, pair_f_b(weight, status) );
                m_graph->notifyEdgeVisibilityChanged(m_curRelation, m_number, target, status);
                break;
            }
        }
    }
}


/**
 * @brief Sets the weight of the out-edge to `target` in the current relation.
 *
 * Implemented as erase and insert, so the edge is enabled afterwards even if it was disabled, and an edge
 * is created if none existed. The color, label and custom attributes are untouched.
 *
 * @param target Target vertex number.
 * @param weight New weight.
 */
void GraphVertex::setOutEdgeWeight(const int &target, const qreal &weight){
    H_edges::const_iterator it1=m_outEdges.constFind(target);
    // Find the current edge, remove it and add an updated one.
    while (it1 != m_outEdges.constEnd() ) {
        if ( it1.key() == target && it1.value().first == m_curRelation ) {
            m_outEdges.erase(it1);
            break;
        }
        ++it1;
    }
    // Insert the updated edge
    m_outEdges.insert(
                target, pair_i_fb(m_curRelation, pair_f_b(weight, true) ) );
}


/**
 * @brief Sets the color of the out-edge to `v2`.
 *
 * Stored per target vertex, not per relation: in a multirelational network the edges to `v2` of all
 * relations share one color.
 *
 * @param v2    Target vertex number.
 * @param color Edge color.
 */
void GraphVertex::setOutLinkColor(const int &v2, const QString &color) {
    m_outLinkColors[v2]=color;
}


/**
 * @brief Returns the color of the out-edge to `v2`, or "black" if none was set.
 *
 * Per target vertex, shared by all relations (see setOutLinkColor()).
 *
 * @param v2 Target vertex number.
 * @return The color name or `#rrggbb` string.
 */
QString GraphVertex::outLinkColor(const int &v2) {
    return ( m_outLinkColors.contains(v2) ) ? m_outLinkColors.value(v2) : "black";
}

/**
 * @brief Sets the label of the out-edge to `v2`.
 *
 * Stored per target vertex, shared by all relations, like the color.
 *
 * @param v2    Target vertex number.
 * @param label Edge label.
 */
void GraphVertex::setOutEdgeLabel(const int &v2, const QString &label) {
    m_outEdgeLabels[v2]=label;
}

/**
 * @brief Returns the label of the out-edge to `v2`, or an empty string if none was set.
 *
 * @param v2 Target vertex number.
 */
QString GraphVertex::outEdgeLabel(const int &v2) const {
    return ( m_outEdgeLabels.contains(v2) ) ? m_outEdgeLabels.value(v2) : QString();
}

/**
 * @brief Sets all custom attributes on the outbound edge to vertex @p v2,
 * replacing any previously stored attributes for that edge.
 * @param v2   Target vertex number.
 * @param attrs Key/value map of custom attributes.
 */
void GraphVertex::setOutEdgeCustomAttributes(const int &v2, const QHash<QString,QString> &attrs)
{
    m_outEdgeCustomAttributes[v2] = attrs;
}

/**
 * @brief Returns the custom attributes stored on the outbound edge to vertex @p v2.
 * Returns an empty hash if no attributes have been set for that edge.
 * @param v2 Target vertex number.
 */
QHash<QString,QString> GraphVertex::outEdgeCustomAttributes(const int &v2) const
{
    return m_outEdgeCustomAttributes.value(v2);
}


/**
 * @brief Records an enabled in-edge from vertex `v1` in the current relation.
 *
 * `m_inEdges` mirrors the out-edges of the other vertices, with the weight and the enabled flag only (no
 * color, label or attributes). Graph::edgeCreate() calls this on the target together with addOutEdge() on
 * the source; like there, a second call for the same neighbor and relation adds a duplicate entry.
 *
 * @param v1     Source vertex number.
 * @param weight Edge weight.
 */
void GraphVertex::addInEdge (const int &v1, const qreal &weight) {
    m_inEdges.insert(
                v1, pair_i_fb (m_curRelation, pair_f_b(weight, true) ) );
}


/**
 * @brief Returns the weight of the enabled in-edge from `v2`, or 0 if there is none.
 *
 * The mirror of hasEdgeTo(), on `m_inEdges`: current relation only by default, and with `allRelations`
 * the first stored entry for `v2` whatever its relation or enabled flag. As there, 0 is also a valid weight.
 *
 * @param v2           Source vertex number.
 * @param allRelations Look at every relation instead of the current one.
 * @return The edge weight, or 0.
 */
qreal GraphVertex::hasEdgeFrom(const int &v2, const bool &allRelations){
    qreal m_weight=0;
    bool edgeStatus=false;
    H_edges::const_iterator it1=m_inEdges.constFind(v2);
    while (it1 != m_inEdges.constEnd() && it1.key() == v2) {
        if (!allRelations) {
            if ( it1.value().first == m_curRelation  ) {
                edgeStatus=it1.value().second.second;
                if ( edgeStatus == true) {
                    m_weight=it1.value().second.first;
                    return m_weight;
                }
                return m_weight;
            }
        }
        else {
                m_weight=it1.value().second.first;
                return m_weight;
        }
        ++it1;
    }

    return m_weight;
}



/**
 * @brief Forgets what this vertex keeps per neighbor `v`: the color, label and custom attributes of its
 *        out-edge to `v`.
 *
 * Called when vertex `v` is removed from the network, so that a new vertex that gets the same number does not
 * inherit them. The edges themselves are erased by removeOutEdge() and removeInEdge().
 *
 * @param v Number of the vertex that is gone.
 */
void GraphVertex::forgetNeighbor(const int &v) {
    m_outLinkColors.remove(v);
    m_outEdgeLabels.remove(v);
    m_outEdgeCustomAttributes.remove(v);
}

/**
 * @brief Removes the in-edge from `v2` in the current relation.
 *
 * Does nothing if there is no such edge; entries of other relations stay, unless `allRelations` is set,
 * which erases the in-edges from `v2` of every relation.
 *
 * @param v2           Source vertex number.
 * @param allRelations Erase the edges from `v2` of every relation, not only of the current one.
 */
void GraphVertex::removeInEdge(const int v2, const bool &allRelations){

    if (allRelations) {
        m_inEdges.remove(v2);
        return;
    }

    if (inEdgesCount()==0) {
        return;
    }

    H_edges::const_iterator it=m_inEdges.constFind(v2);
    while (it != m_inEdges.constEnd() ) {
        if ( it.key() == v2 && it.value().first == m_curRelation ) {
            m_inEdges.erase(it);
            break;
        }
        ++it;
    }

}



/**
 * @brief Shows or hides the in-edge from `source` in the current relation.
 *
 * Keeps the weight, changes the enabled flag, and notifies Graph::notifyEdgeVisibilityChanged() with the
 * edge's source and this vertex as its target. Does nothing if the edge does not exist.
 *
 * @param source Source vertex number.
 * @param status true to enable the edge, false to disable it.
 */
void GraphVertex::setInEdgeEnabled (const int &source, bool status){
    int linkTarget=0;
    qreal weight =0;
    int relation = 0;
    H_edges::iterator it1;
    for ( it1 = m_inEdges.begin(); it1 != m_inEdges.end(); ++ it1) {
        relation = it1.value().first;
        if ( relation == m_curRelation ) {
            linkTarget=it1.key();
            if ( linkTarget == source ) {
                weight = it1.value().second.first;
                it1.value() = pair_i_fb(m_curRelation, pair_f_b(weight, status) );
                m_graph->notifyEdgeVisibilityChanged(m_curRelation, source, m_number, status);
                break;
            }
        }
    }
}


/**
 * @brief Sets the weight of the in-edge from `source` in the current relation.
 *
 * Erase and insert, as setOutEdgeWeight(): the edge is enabled afterwards, and created if it did not exist.
 *
 * @param source Source vertex number.
 * @param weight  New weight.
 */
void GraphVertex::setInEdgeWeight(const int &source, const qreal &weight){
    H_edges::const_iterator it1=m_inEdges.constFind(source);
    // Find the current edge, remove it and add an updated one.
    while (it1 != m_inEdges.constEnd() ) {
        if ( it1.key() == source && it1.value().first == m_curRelation ) {
            m_inEdges.erase(it1);
            break;
        }
        ++it1;
    }
    // Insert the updated edge
    m_inEdges.insert(
                source, pair_i_fb(m_curRelation, pair_f_b(weight, true) ) );
}



/**
 * @brief Counts the out-edges that are enabled, in the current relation, and not of weight 0.
 *
 * Graph::edgesEnabled() sums this over all vertices and halves the sum for an undirected graph, because an
 * undirected edge is stored as two symmetric out-edges. Zero-weight edges are stored but do not count as
 * structural edges, otherwise density, reachability and similar measures would be wrong (fix #30).
 * A self-loop is stored once and counted once; whether the graph-level totals should treat loops
 * differently is not decided.
 *
 * Not thread-safe: the result is also stored in `m_outEdgesCounter`. Parallel code uses isOutLinked() or
 * isIsolated() instead.
 *
 * @return The number of counted out-edges.
 */
// Not thread-safe: writes m_outEdgesCounter. Parallel code must use isOutLinked()/isIsolated().
int GraphVertex::outEdgesCount()
{
    m_outEdgesCounter = 0;

    H_edges::const_iterator it1 = m_outEdges.constBegin();
    while (it1 != m_outEdges.constEnd())
    {
        const int relation = it1.value().first;
        if (relation == m_curRelation)
        {
            const bool edgeStatus = it1.value().second.second;
            // Fix #30: zero-weight edges are stored but must not count as
            // structural edges (density, reachability, etc. would be wrong).
            const qreal edgeWeight = it1.value().second.first;
            if (edgeStatus && edgeWeight != 0)
            {
                m_outEdgesCounter++;
            }
        }
        ++it1;
    }

    return m_outEdgesCounter;
}


/**
 * @brief Returns the count stored by the last outEdgesCount() call, without recounting.
 *
 * Only meaningful after outEdgesCount() ran for the current relation; it is 0 before that.
 *
 * @return The stored out-edge count.
 */
int GraphVertex::outEdgesCountConst() const {
    return m_outEdgesCounter;
}



/**
 * @brief Counts the in-edges that are enabled, in the current relation.
 *
 * Unlike outEdgesCount(), a zero-weight in-edge is counted: the #30 rule was applied to out-edges only.
 *
 * Not thread-safe: the result is also stored in `m_inEdgesCounter`. Parallel code uses isInLinked() or
 * isIsolated() instead.
 *
 * @return The number of counted in-edges.
 */
// Not thread-safe: writes m_inEdgesCounter. Parallel code must use isInLinked()/isIsolated().
int GraphVertex::inEdgesCount() {
    m_inEdgesCounter = 0;
    int relation=0;
    bool edgeStatus = false;
    H_edges::const_iterator it1=m_inEdges.constBegin();
    while (it1 != m_inEdges.constEnd() ) {
        relation = it1.value().first;
        if ( relation == m_curRelation ) {
            edgeStatus=it1.value().second.second;
            if ( edgeStatus == true) {
                m_inEdgesCounter++;
            }
        }
        ++it1;
    }
    return m_inEdgesCounter;
}


/**
 * @brief Returns the count stored by the last inEdgesCount() call, without recounting.
 *
 * Only meaningful after inEdgesCount() ran for the current relation; it is 0 before that.
 *
 * @return The stored in-edge count.
 */
int GraphVertex::inEdgesCountConst() const {
    return m_inEdgesCounter;
}


/**
 * @brief Returns true if the vertex has an out-edge that is enabled, in the current relation, and not of weight 0.
 *
 * The same rule as outEdgesCount(), but it only reads, so parallel loops can call it on every vertex.
 *
 * @return true if there is such an out-edge.
 */
bool GraphVertex::isOutLinked() const {
    // Same rule outEdgesCount() counts by (current relation, enabled, non-zero weight), but
    // read-only: parallel loops call this on every vertex from every worker thread, so it must
    // not touch m_outEdgesCounter.
    for (H_edges::const_iterator it = m_outEdges.constBegin(); it != m_outEdges.constEnd(); ++it)
    {
        if (it.value().first == m_curRelation && it.value().second.second && it.value().second.first != 0)
        {
            return true;
        }
    }
    return false;
}


/**
 * @brief Returns true if the vertex has an enabled in-edge in the current relation.
 *
 * The same rule as inEdgesCount() (a zero-weight in-edge counts), but read-only and safe in parallel loops.
 *
 * @return true if there is such an in-edge.
 */
bool GraphVertex::isInLinked() const {
    // Same rule inEdgesCount() counts by (current relation, enabled), but read-only. See isOutLinked().
    for (H_edges::const_iterator it = m_inEdges.constBegin(); it != m_inEdges.constEnd(); ++it)
    {
        if (it.value().first == m_curRelation && it.value().second.second)
        {
            return true;
        }
    }
    return false;
}


/**
 * @brief Stores the isolated flag `m_isolated`.
 *
 * Nothing in the program calls this or reads the flag (the constructor leaves it uninitialised):
 * isIsolated() computes the answer from the edges.
 *
 * @param isolated The value to store.
 */
void GraphVertex::setIsolated(bool isolated) {
    m_isolated = isolated;
}


/**
 * @brief Returns true if the vertex has no usable out-edge and no usable in-edge in the current relation.
 *
 * Computed from the edges (see isOutLinked() and isInLinked()), not from the flag set by setIsolated().
 *
 * @return true if the vertex is isolated in the current relation.
 */
bool GraphVertex::isIsolated() const {
    return !(isOutLinked() || isInLinked()) ;
}


/**
 * @brief Returns the enabled out-edges as a hash from neighbor number to weight.
 *
 * With `allRelations` false (the default) only the current relation is read. With it true every relation
 * is read and each neighbor appears once, with the weight of the first enabled entry found. Returned by
 * value; it is a copy.
 *
 * @param allRelations Read every relation, not only the current one.
 * @return neighbor number -> weight.
 */
QHash<int,qreal> GraphVertex::outEdgesEnabledHash(const bool &allRelations){
    QHash<int,qreal> enabledOutEdges;
    qreal m_weight=0;
    int relation = 0;
    bool edgeStatus=false;
    H_edges::const_iterator it1=m_outEdges.constBegin();
    while (it1 != m_outEdges.constEnd() ) {
        relation = it1.value().first;
        if (!allRelations) {
            if ( relation == m_curRelation ) {
                edgeStatus=it1.value().second.second;
                if ( edgeStatus == true) {
                    m_weight=it1.value().second.first;
                    enabledOutEdges.insert(it1.key(), m_weight);
                }
            }
        }
        else {
            if ( !enabledOutEdges.contains(it1.key() )) {
                edgeStatus=it1.value().second.second;
                if ( edgeStatus == true) {
                    m_weight=it1.value().second.first;
                    enabledOutEdges.insert(it1.key(), m_weight);
                }
            }
        }
        ++it1;
    }
    return enabledOutEdges;
}


/**
 * @brief Returns every out-edge neighbor of any relation, once, with the weight of the first entry found.
 *
 * Enabled flags are ignored. The hash is allocated with `new`: the caller owns it and must delete it.
 *
 * @return A new hash, neighbor number -> weight.
 */
QHash<int, qreal>* GraphVertex::outEdgesAllRelationsUniqueHash() {
    QHash<int,qreal> *outEdgesAll = new QHash<int,qreal>;
    qreal m_weight=0;
    H_edges::const_iterator it1=m_outEdges.constBegin();
    while (it1 != m_outEdges.constEnd() ) {
        if ( !outEdgesAll->contains(it1.key() )) {
                m_weight=it1.value().second.first;
                outEdgesAll->insert(it1.key(), m_weight);
        }
        ++it1;
    }
    return outEdgesAll;

}

/**
 * @brief Returns the out-neighbors whose edge back to this vertex has the same weight, in the current relation.
 *
 * A neighbor is included when the out-edge is enabled and `hasEdgeFrom(neighbor)` equals its weight, so an
 * edge pair of different weights is not reciprocal here (reciprocalNeighborhoodList() only asks that the
 * reverse weight is not 0).
 *
 * Thread-safety (WS15 P4): pure function - the result hash is a local, not member state (m_reciprocalEdges
 * used to be a GraphVertex-instance field used as scratch space, which was never read externally;
 * converted to a local), so this is safe to call concurrently across worker threads, e.g. from
 * QtConcurrent::blockingMap loops.
 *
 * @return neighbor number -> weight, by value.
 */
QHash<int, qreal> GraphVertex::reciprocalEdgesHash(){
    QHash<int, qreal> reciprocalEdges;
    qreal m_weight=0;
    int relation = 0;
    bool edgeStatus=false;
    H_edges::const_iterator it1=m_outEdges.constBegin();
    while (it1 != m_outEdges.constEnd() ) {
        relation = it1.value().first;
        if ( relation == m_curRelation ) {
            edgeStatus=it1.value().second.second;
            if ( edgeStatus == true) {
                m_weight=it1.value().second.first;
                if (this->hasEdgeFrom (it1.key()) == m_weight ) {
                    reciprocalEdges.insert(it1.key(), m_weight);
                }
            }
        }
        ++it1;
    }

    return reciprocalEdges;
}


/**
 * @brief Returns a list of all vertices reciprocally connected to this vertex
 *        in the active relation.
 *
 * A vertex is included only if:
 * - There is an enabled out-edge from this vertex to it in the current relation.
 * - There is a reciprocal in-edge from it back to this vertex.
 * - The reverse edge weight is non-zero (existence check, not exact equality).
 * - The vertex is not this vertex itself (no self-loops).
 *
 * Note: this function returns MUTUAL neighbors only. For general 1-hop
 * neighbors (out-edges only, regardless of reciprocity), use a direct
 * iteration over m_outEdges instead.
 *
 * @return QList<int> of vertex numbers reciprocally connected to this vertex.
 */
QList<int> GraphVertex::reciprocalNeighborhoodList() {
    QList<int> result;
    H_edges::const_iterator it1 = m_outEdges.constBegin();
    while (it1 != m_outEdges.constEnd()) {
        if (it1.value().first == m_curRelation
            && it1.value().second.second == true
            && it1.key() != this->number()
            && this->hasEdgeFrom(it1.key()) != 0)
        {
            result << it1.key();
        }
        ++it1;
    }
    return result;
}



/**
 * @brief Returns the enabled in-edges of the current relation as a hash from neighbor number to weight.
 *
 * The hash is allocated with `new`: the caller owns it and must delete it.
 *
 * @return A new hash, neighbor number -> weight.
 */
QHash<int,qreal>* GraphVertex::inEdgesEnabledHash() {
    QHash<int,qreal> *enabledInEdges = new QHash<int,qreal>;
    qreal m_weight=0;
    int relation = 0;
    bool edgeStatus=false;
    H_edges::const_iterator it1=m_inEdges.constBegin();
    while (it1 != m_inEdges.constEnd() ) {
        relation = it1.value().first;
        if ( relation == m_curRelation ) {
            edgeStatus=it1.value().second.second;
            if ( edgeStatus == true) {
                m_weight=it1.value().second.first;
                enabledInEdges->insert(it1.key(), m_weight);
            }
        }
        ++it1;
    }
    return enabledInEdges;
}





/**
 * @brief Returns the sum of the weights of the enabled out-edges in the current relation, and stores it.
 *
 * The sum is kept in an int member, so fractional weights are truncated as they are added (0.5 + 0.5 gives
 * 0, not 1). For integer weights it is exact. Also stored for outDegreeConst().
 *
 * @return The out-degree.
 */
int GraphVertex::degreeOut() {
    m_outDegree=0;
    qreal m_weight=0;
    int relation = 0;
    bool edgeStatus=false;
    H_edges::const_iterator it1=m_outEdges.constBegin();
    while (it1 != m_outEdges.constEnd() ) {
        relation = it1.value().first;
        if ( relation == m_curRelation ) {
            edgeStatus=it1.value().second.second;
            if ( edgeStatus == true) {
                m_weight=it1.value().second.first;
                m_outDegree += m_weight;
            }
        }
        ++it1;
    }
    return m_outDegree;
}

/**
 * @brief Returns the value stored by the last degreeOut() call, without recomputing.
 *
 * @return The stored out-degree.
 */
int GraphVertex::outDegreeConst() {
    return m_outDegree;
}


/**
 * @brief Returns the sum of the weights of the enabled in-edges in the current relation, and stores it.
 *
 * Kept in an int member like degreeOut(), so fractional weights are truncated as they are added.
 * Also stored for inDegreeConst().
 *
 * @return The in-degree.
 */
int GraphVertex::degreeIn() {
    m_inDegree=0;
    qreal m_weight=0;
    int relation = 0;
    bool edgeStatus=false;
    H_edges::const_iterator it1=m_inEdges.constBegin();
    while (it1 != m_inEdges.constEnd() ) {
        relation = it1.value().first;
        if ( relation == m_curRelation ) {
            edgeStatus=it1.value().second.second;
            if ( edgeStatus == true) {
                m_weight=it1.value().second.first;
                m_inDegree += m_weight;
            }
        }
        ++it1;
    }

    return m_inDegree;
}


/**
 * @brief Returns the value stored by the last degreeIn() call, without recomputing.
 *
 * @return The stored in-degree.
 */
int GraphVertex::inDegreeConst() {
    return m_inDegree;
}



/**
 * @brief Returns degreeOut() + degreeIn(), minus one for every enabled out-neighbor that also has an edge back.
 *
 * A mutual tie is thus counted once. It is the vertex's degree when its ties are read as undirected.
 * The result is also stored in `m_localDegree`.
 *
 * @return The local degree.
 */
int GraphVertex::localDegree(){  int v2=0;
    int relation = 0;
    bool edgeStatus=false;
    m_localDegree = (degreeOut() + degreeIn() );

    H_edges::const_iterator it1=m_outEdges.constBegin();
    while (it1 != m_outEdges.constEnd() ) {
        relation = it1.value().first;
        if ( relation == m_curRelation ) {
            edgeStatus=it1.value().second.second;
            if ( edgeStatus == true) {
                v2=it1.key();
                if (this->hasEdgeFrom (v2) ) m_localDegree--;
            }
        }
        ++it1;
    }

	return m_localDegree;
}



/**
 * @brief Sets the enabled flag of every out-edge that has no edge back, in the current relation.
 *
 * An edge is unilateral if `hasEdgeFrom(target)` is 0. Reciprocated edges are left as they are.
 *
 * @param status true to enable the unilateral edges, false to disable them.
 * @return One EdgeVisibilityChange per edge touched.
 */
QList<EdgeVisibilityChange> GraphVertex::setEnabledUnilateralEdges(const bool &status){
    QList<EdgeVisibilityChange> changes;
    int target=0;
    qreal weight=0;
    H_edges::iterator it;
    for ( it = m_outEdges.begin(); it != m_outEdges.end(); ++it) {
        if ( it.value().first == m_curRelation ) {
            target=it.key();
            weight = it.value().second.first;
            if (hasEdgeFrom(target)==0) {
                it.value() = pair_i_fb(m_curRelation, pair_f_b(weight, status) );
                changes.append(EdgeVisibilityChange(m_curRelation, m_number, target, status));
            }
        }
    }
    return changes;
}



/**
 * @brief Sets the enabled flag of every out-edge of the given relation, and reports each change.
 *
 * Works on `m_outEdges` only. setRelation() calls it twice, to hide the old relation and show the new one.
 *
 * @param relation The relation whose out-edges change.
 * @param status   true to enable them, false to disable them.
 * @return One EdgeVisibilityChange per edge touched, in storage order.
 */
QList<EdgeVisibilityChange> GraphVertex::setEnabledEdgesByRelation(const int relation, const bool status ){
    QList<EdgeVisibilityChange> changes;
    int target=0;
    qreal weight =0;
    int edgeRelation=0;
    H_edges::iterator it1;
    for ( it1 = m_outEdges.begin(); it1 != m_outEdges.end(); ++ it1) {
        edgeRelation = it1.value().first;
        if ( edgeRelation == relation ) {
            target=it1.key();
            weight = it1.value().second.first;
            it1.value() = pair_i_fb(relation, pair_f_b(weight, status) );
            changes.append(EdgeVisibilityChange(relation, m_number, target, status));
        }
    }
    return changes;
}


/**
 * @brief Stores the eccentricity of the vertex
 * @param c
 */
void GraphVertex::setEccentricity(const qreal &c){
    m_Eccentricity=c;
}

/**
 * @brief Returns the stored eccentricity of the vertex
 * @return
 */
qreal GraphVertex::eccentricity() {
    return m_Eccentricity;
}

/**
 * @brief  Returns the number of cliques sized size this vertex belongs to
 *
 * @param size
 * @return
 */
int GraphVertex::cliques (const int &ofSize)
{
    return m_cliques.values( ofSize ).size();
}


/**
 * @brief Adds clique to my cliques
 *
 * @param clique
 */
void GraphVertex::cliqueAdd (const QList<int> &clique) {
    m_cliques.insert(clique.size(), clique);
}


GraphVertex::~GraphVertex() {
    m_outEdges.clear();
    m_outEdges.squeeze();
    m_inEdges.clear();
    m_inEdges.squeeze();

    m_outLinkColors.clear();
    m_outLinkColors.squeeze();

    m_outEdgeLabels.clear();
    m_outEdgeLabels.squeeze();

    m_outEdgeCustomAttributes.clear();

    m_cliques.clear();
    m_cliques.squeeze();

}


