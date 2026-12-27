/**
 * @file graphicswidget.cpp
 * @brief Implements the GraphicsWidget class for handling the main visualization widget in the network graph interface.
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


#include "graphicswidget.h"

#include <QGraphicsScene>
#include <QResizeEvent>
#include <QMouseEvent>
#include <QtMath>
#include <QDebug>
#include <QLoggingCategory>
#include <QWheelEvent>

#ifndef QT_NO_OPENGL
#include <QOpenGLWidget>
#include <QSurfaceFormat>
#else
#include <QtWidgets>
#endif

#include "mainwindow.h"
#include "graphicsnode.h"
#include "graphicsedge.h"
#include "graphicsnodenumber.h"
#include "graphicsnodelabel.h"
#include "graphicsguide.h"
#include "graphicsnote.h"
#include "graphicsedgeweight.h"
#include "graphicsedgelabel.h"

// Disabled at runtime by default (no recompile needed to re-enable); used for
// the mouse/wheel/zoom event handlers, which fire on every pixel of drag/scroll.
Q_LOGGING_CATEGORY(lcGW, "socnetv.graphicswidget")

/**
 * @brief Constructs a GraphicsWidget object
 * @param sc
 * @param m_parent
 */
GraphicsWidget::GraphicsWidget(QGraphicsScene *sc, MainWindow* m_parent)  :
        QGraphicsView ( sc,m_parent) {

        qCDebug(lcGW) << "Constructing GraphicsWidget...";

        qRegisterMetaType<SelectedEdge>("SelectedEdge");
        qRegisterMetaType<QList<SelectedEdge> >();
        qRegisterMetaType<QList<int> >();

        // Set defaults
        hasDoubleClickedNode=false;
        m_isTransformationActive = false;
        m_isZooming = false;
        m_isClearing = false;
        m_viewCenterValid = false;
        m_nodeLabel="";

        // Note: Should be changed by a call to setMaxZoomIndex()
        m_zoomIndex=250;
        m_currentScaleFactor = 1;
        m_currentRotationAngle = 0;

        clickedEdge=0;
        // No upfront reserve() - QHash grows amortized O(1) regardless, and a fixed
        // reserve here pre-allocates the same bucket capacity for every widget instance,
        // whether it ends up holding 5 nodes or 500,000.

        m_edgeHighlighting = true;
        m_edgesBezier = false;
        m_edgeMinOffsetFromNode=6;
        m_arrowSize = 6;
        m_nodeNumberVisibility = true;
        m_nodeLabelVisibility = true;

        /* "QGraphicsScene applies an indexing algorithm to the scene, to speed up
         * item discovery functions like items() and itemAt().
         * Indexing is most efficient for static scenes (i.e., where items don't move around).
         * For dynamic scenes, or scenes with many animated items, the index bookkeeping
         * can outweight the fast lookup speeds."
         * The user can change this from Settings.
        */
        // Scene index method is set at startup via slotOptionsCanvasIndexMethod(appSettings["canvasIndexMethod"]).
        // Default appSetting is NoIndex; user can override via Settings > Canvas.

        // Debounce resize events: fire canvasSizeSet once, 150 ms after the last
        // resize event, instead of on every pixel of a window-drag resize.
        m_resizeTimer.setSingleShot(true);
        connect(&m_resizeTimer, &QTimer::timeout,
                this, [this]() { emit resized(width(), height()); });

        // Connect scene change signal to the slot that handles selected items
        connect ( scene() , &QGraphicsScene::selectionChanged,
                     this, &GraphicsWidget::handleSelectionChanged);

        // Set our scene dimensions. This closes #131
        scene()->setSceneRect(0,0, 3000, 3000);

        qCDebug(lcGW) << "Scene dimensions now:" << scene()->width() << "x" << scene()->height();


}



/**
 * @brief Toggles openGL
 *
 * @param enabled
 */
void GraphicsWidget::setOptionsOpenGL(const bool &enabled)
{
#ifndef QT_NO_OPENGL
    if (enabled) {
        QOpenGLWidget *gl = new QOpenGLWidget();
        QSurfaceFormat format;
        format.setSamples(4);
        gl->setFormat(format);
        setViewport(gl);
        qCDebug(lcGW) << "Enabled openGL in GraphicsWidget.";
    }
    else {
        setViewport(new QWidget);
        qCDebug(lcGW) << "Disabled openGL in GraphicsWidget.";
    }
#else
    qWarning() << "No OpenGL support! Cannot enable OpenGL in GraphicsWidget.";
#endif
}


/**
 * @brief Toggles QPainter render hints for primitive edges and text antialiasing
 *
 * @param toggle
 */
void GraphicsWidget::setOptionsAntialiasing(const bool &toggle)
{
    setRenderHint(QPainter::Antialiasing, toggle );
    setRenderHint(QPainter::TextAntialiasing, toggle );
}


/**
 * @brief Toggles QGraphicsView's antialiasing auto-adjustment of exposed areas.
 *
 * Default: false
 * Items that render antialiased lines on the boundaries of their QGraphicsItem::boundingRect()
 * can end up rendering parts of the line outside.
 * To prevent rendering artifacts, QGraphicsView expands all exposed regions by 2 pixels in all directions.
 * If you enable this flag, QGraphicsView will no longer perform these adjustments, minimizing the areas that require redrawing, which improves performance. A common side effect is that items that do draw with antialiasing can leave painting traces behind on the scene as they are moved.
 *
 * @param toggle
 */
void GraphicsWidget::setOptionsNoAntialiasingAutoAdjust(const bool &toggle)
{
    setOptimizationFlag(QGraphicsView::DontAdjustForAntialiasing, toggle);

}




/**
 * @brief Packs (relation, v1, v2) into a single quint64 key for edgesHash.
 *
 * Used to be a QString built as "relation:v1>v2" (e.g. "0:3>7"), which cost several heap
 * allocations per call (QString::number() x3 plus concatenation) and character-wise hashing
 * on every lookup. This is purely a UI-layer lookup key for GraphicsWidget's own edgesHash
 * (mapping a graph edge to its GraphicsEdge item) — it has nothing to do with Graph's own
 * data model or any algorithm kernel.
 *
 * The key is decimal-digit-packed, not bit-packed, so it stays readable in a debugger the
 * same way the old string was: reading left to right you get relation, then v1, then v2 -
 * e.g. relation=0, v1=3, v2=7 packs to 300000007. (Leading zeros aren't preserved by a plain
 * integer print, so a value like relation=0 won't visually show its 3-digit field width
 * unless printed zero-padded to 19 digits — this key is only ever used as an opaque hash
 * bucket key, never parsed back into fields, so that's not a correctness concern.)
 *
 * This is a positional encoding, not a mixing hash: as long as every field's value stays
 * within its allocated width (relation < 1000, v1 < 100'000'000, v2 < 100'000'000), the
 * mapping from (relation, v1, v2) to key is a true bijection - collisions between distinct
 * triples are structurally impossible, not just statistically unlikely. The three asserts
 * below exist because that guarantee only holds while every field stays under its digit
 * budget; an overflow would silently bleed into the next field and could produce a genuine
 * collision with a different triple.
 *
 * @param v1 Source node number (must be < 100,000,000)
 * @param v2 Target node number (must be < 100,000,000)
 * @param relation Relation index, or -1 to use the current relation (must be < 1000)
 * @return Packed key, unique per (relation, v1, v2) triple within the bounds above
 */
quint64 GraphicsWidget::edgeKey(const int &v1, const int &v2, const int &relation) {
    constexpr quint64 kRelationMult = 10'000'000'000'000'000ULL; // relation: 3-digit field
    constexpr quint64 kV1Mult       = 100'000'000ULL;            // v1: 8-digit field
    constexpr quint64 kFieldWidth   = 100'000'000ULL;            // v1 and v2 field width

    const int effectiveRelation = (relation != -1) ? relation : m_curRelation;

    Q_ASSERT_X(effectiveRelation >= 0 && quint64(effectiveRelation) < 1000,
               "GraphicsWidget::edgeKey", "relation exceeds the 3-digit field width");
    Q_ASSERT_X(v1 >= 0 && quint64(v1) < kFieldWidth,
               "GraphicsWidget::edgeKey", "v1 exceeds the 8-digit field width");
    Q_ASSERT_X(v2 >= 0 && quint64(v2) < kFieldWidth,
               "GraphicsWidget::edgeKey", "v2 exceeds the 8-digit field width");

    m_edgeKey = quint64(effectiveRelation) * kRelationMult
              + quint64(v1) * kV1Mult
              + quint64(v2);
    return m_edgeKey;
}



/**
 * @brief Clears the scene and all hashes, lists, var etc
 */
void GraphicsWidget::clear() {
    qCDebug(lcGW) << "Clearing graphics widget data...";
    nodeHash.clear();
    edgesHash.clear();
    m_selectedNodes.clear();
    m_selectedEdges.clear();
    qCDebug(lcGW) << "Clearing GW scene...";
    // scene()->clear() destroys every item unconditionally, so while it runs there is
    // no point in GraphicsNode/GraphicsEdge destructors also unlinking themselves from
    // their neighbours' edge lists - that's O(degree) wasted work per edge, repeated
    // across the whole network. See #260.
    m_isClearing = true;
    scene()->clear();
    m_isClearing = false;
    // scene()->clear() already deleted any guide items; just drop the now-dangling
    // pointers rather than calling clearGuides(), which would delete them again.
    m_guides.clear();
    m_noteItems.clear(); // the same: scene()->clear() deleted the items of the text notes
    m_curRelation=0;
    clickedEdge=0;
    firstDoubleClickedNode=0;
    secondDoubleClickedNode=0;
    hasDoubleClickedNode=false;
    m_viewCenterValid = false;  // next zoom re-centres on content after new network loads
    qCDebug(lcGW) << "Finished clearing graphics widget";
}



/**
 * @brief Changes the current relation
 *
 * @param relation
 */
void GraphicsWidget::relationSet(int relation) {
    qCDebug(lcGW) << "Setting relation to" << relation;
    m_curRelation = relation;
}



/**
 * @brief Draws a new node in the scene
 *
 * Called when we load files, or when the user presses "Add Node" button or
 * the user double clicks on the canvas.
 *
 * @param nodeNum
 * @param nodeSize
 * @param nodeColor
 * @param numberColor
 * @param numberSize
 * @param nodeLabel
 * @param labelColor
 * @param labelSize
 * @param p
 * @param nodeShape
 * @param showLabels
 * @param numberInsideNode
 * @param showNumbers
 */
void GraphicsWidget::drawNode( const QPointF &p,
                               const int &nodeNum,
                               const int &nodeSize,
                               const QString &nodeShape,
                               const QString &nodeIconPath,
                               const QString &nodeColor,
                               const QString &numberColor, const int &numberSize,
                               const int &numberDistance,
                               const QString &nodeLabel,
                               const QString &labelColor, const int &labelSize,
                               const int &labelDistance

                               ) {

    // Draw node
    GraphicsNode *jim= new GraphicsNode ( this,
                                          nodeNum,
                                          nodeSize,
                                          nodeColor,
                                          nodeShape,
                                          nodeIconPath,
                                          m_nodeNumberVisibility,
                                          m_nodeNumbersInside,
                                          numberColor,
                                          numberSize,
                                          numberDistance,
                                          m_nodeLabelVisibility,
                                          nodeLabel,
                                          labelColor,
                                          labelSize,
                                          labelDistance,
                                          m_edgeHighlighting,
                                          p
                                          );

    // Add new node to a container to ease finding, edge creation etc
    nodeHash.insert(nodeNum, jim);
}


/**
 * @brief Draws a new edge in the scene, from node with sourceNum to node with targetNum.
 *
 * Used when we do not have references to nodes but only node numbers:
 * a) when we load a network file
 * b) when the user clicks on the AddLink button on the MW.
 *
 * @param sourceNum
 * @param targetNum
 * @param weight
 * @param label       the edge label; an item for it is created only while edge labels are switched on
 * @param color
 * @param type
 * @param drawArrows
 * @param bezier
 * @param weightNumbers
 */
void GraphicsWidget::drawEdge(const int &sourceNum, const int &targetNum,
                              const qreal &weight,
                              const QString &label,
                              const QString &color,
                              const int &type,
                              const bool &drawArrows,
                              const bool &bezier,
                              const bool &weightNumbers)
{
    m_edgeKey = edgeKey(sourceNum, targetNum);

    if (type != EdgeType::Reciprocated)
    {
        GraphicsEdge *edge = new GraphicsEdge(
            this,
            nodeHash.value(sourceNum), nodeHash.value(targetNum),
            weight, label, color,
            Qt::SolidLine,
            type,
            drawArrows,
            (sourceNum == targetNum) ? true : (bezier || m_edgesBezier),
            weightNumbers,
            m_edgeHighlighting,
            m_arrowSize,
            m_edgeLabelsVisible);
        edgesHash.insert(m_edgeKey, edge);
    }
    else
    {
        // Reciprocated: do not create a new GraphicsEdge.
        // Find the existing opposite arc and upgrade its direction type.
        // The caller passes (newSource=v2, newTarget=v1) so that this lookup
        // edgeKey(targetNum, sourceNum) resolves to edgeKey(v1,v2),
        // matching the key under which the original forward arc was stored.
        m_edgeKey = edgeKey(targetNum, sourceNum);

        // Guard against a missing key. In normal flow this should not happen,
        // but defensive check prevents a null dereference if there is any
        // inconsistency between the data model and the visual state.
        GraphicsEdge *e = edgesHash.value(m_edgeKey, nullptr);
        if (!e)
        {
            return;
        }
        e->setDirectionType(type);
    }
}

/**
 * @brief Handles double-clicks (or middle-clicks) on the given node, creating a new edge if needed.
 *
 * If it is the first double/middle-click on a node, it saves the first node as source.
 * On a second double/middle-click on a node, it saves the second node as target and signals MW to notify activeGraph,
 * which will create a new edge from source to target and will signal back to GW to draw the edge on the canvas.
 *
 * @param node
 */
void GraphicsWidget::handleDoubleClickOnNode(GraphicsNode *node){
    if (hasDoubleClickedNode){
        secondDoubleClickedNode=node;
        emit userMiddleClicked(firstDoubleClickedNode->nodeNumber(), secondDoubleClickedNode->nodeNumber() );
        emit setCursor(Qt::ArrowCursor);
        hasDoubleClickedNode=false;
    }
    else{
        firstDoubleClickedNode=node;
        hasDoubleClickedNode=true;
        emit setCursor( Qt::PointingHandCursor );
    }
}



/**
 * @brief Clears clickedEdge and emits a signal to Graph.
 *
 * The signal is used to
 * - display node info on the status bar
 * - notify context menus for the clicked node.
 *
 * Called when the user clicks or double-clicks on a node.
 *
 * @param node
 */
void GraphicsWidget::setNodeClicked(GraphicsNode *node){
    if ( node ) {
        if (clickedEdge) {
            setEdgeClicked(0);
        }
        emit userClickedNode(
                    node->nodeNumber(),
                    QPointF(node->x(), node->y())
                   );
    }
}



/**
 * @brief Sets the clicked edge.
 *
 * Emits signal to Graph to:
 * - display edge info on the status bar
 * - notify context menus for the clicked edge.
 *
 * @param edge
 * @param openMenu
 */
void GraphicsWidget::setEdgeClicked(GraphicsEdge *edge, const bool &openMenu){
    if (edge) {
        clickedEdge=edge;
        emit userClickedEdge(edge->sourceNode()->nodeNumber(),
                             edge->targetNode()->nodeNumber(),
                             openMenu);
    }
    else {
        clickedEdge=0;
        emit userClickedEdge(0,0,openMenu);
    }

}






/**
 * @brief Moves the node with the given number to the new coordinates
 *
 * Called while creating random networks.
 *
 * @param nodeNum
 * @param x
 * @param y
 */
void GraphicsWidget::moveNode(const int &nodeNum, const qreal &x, const qreal &y){
    nodeHash.value(nodeNum)->setPos(x,y);
}



/**
 * @brief Deletes the node with the given number from the scene, if exists
 *
 * Called from Graph
 *
 * @param nodeNum
 */
void GraphicsWidget::removeNode(const int &nodeNum){
    if (GraphicsNode *node = nodeHash.value(nodeNum, nullptr)) {
        qCDebug(lcGW) << "Removing node with number:" << nodeNum
                      << "- nodeHash size before:" << nodeHash.size();
        delete node;
    }

}




/**
 * @brief Removes the edge from node sourceNum to node targetNum from the scene.
 *
 * Called when erasing edges using vertex numbers.
 * Also called when transforming directed edges to undirected.
 *
 * @param sourceNum
 * @param targetNum
 * @param removeReverse
 */
void GraphicsWidget::removeEdge(const int &sourceNum,
                                const int &targetNum,
                                const bool &removeReverse){

    m_edgeKey = edgeKey(sourceNum, targetNum);

    if (GraphicsEdge *edge = edgesHash.value(m_edgeKey, nullptr)) {
        int directionType = edge->directionType();
        delete edge;
        // Check if it was reciprocated
        if (directionType == EdgeType::Reciprocated) {
            // The deleted edge was reciprocated, draw the reverse edge.
            if (!removeReverse) {
                drawEdge(targetNum, sourceNum, 1,"");
            }
        }
    }
    else {
        // Check opposite edge. If it exists and is reciprocated, either downgrade it to a single
        // directed arc or delete it entirely, matching the removeReverse-found branch above. See #251.
        m_edgeKey = edgeKey(targetNum, sourceNum);
        if (GraphicsEdge *reverseEdge = edgesHash.value(m_edgeKey, nullptr)) {
            if (reverseEdge->directionType() == EdgeType::Reciprocated) {
                if (removeReverse) {
                    delete reverseEdge;
                }
                else {
                    reverseEdge->setDirectionType(EdgeType::Directed);
                }
                return;
            }
        }
    }


}





/**
 * @brief Removes a node item from the scene.
 *
 * Called from GraphicsNode::~GraphicsNode() to remove itself from nodeHash, scene and be deleted
 *
 * @param node
  */
void GraphicsWidget::removeItem( GraphicsNode *node){
    int i=node->nodeNumber();
    if (firstDoubleClickedNode == node) {
        hasDoubleClickedNode = false;
        emit setCursor(Qt::ArrowCursor);
    }
    nodeHash.remove(i);
    scene()->removeItem(node);
    node->deleteLater ();
}





/**
 * @brief Removes an edge item from the scene.
 *
 * Called from GraphicsEdge::~GraphicsEdge() to remove itself from edgesHash, scene and be deleted
 *
 * @param edge
 *
 */
void GraphicsWidget::removeItem( GraphicsEdge * edge){
    m_edgeKey = edgeKey(edge->sourceNodeNumber(), edge->targetNodeNumber() ) ;
    setEdgeClicked(0);
    edgesHash.remove(m_edgeKey);
    scene()->removeItem(edge);
    edge->deleteLater();
}


/**
 * @brief Removes an edge weight number item from the scene.
 *
 * @param edgeWeight
 */
void GraphicsWidget::removeItem( GraphicsEdgeWeight *edgeWeight){
    scene()->removeItem(edgeWeight);
    edgeWeight->deleteLater();
}



/**
 * @brief Removes an edge label item from the scene.
 *
 * @param edgeLabel
 */
void GraphicsWidget::removeItem( GraphicsEdgeLabel *edgeLabel){
    scene()->removeItem(edgeLabel);
    edgeLabel->deleteLater();
}



/**
 * @brief Removes a node label item from the scene.
 *
 * @param nodeLabel
 */
void GraphicsWidget::removeItem( GraphicsNodeLabel *nodeLabel){
    scene()->removeItem(nodeLabel);
    nodeLabel->deleteLater();
}


/**
 * @brief Removes a node number item from the scene.
 * @param nodeNumber
 */
void GraphicsWidget::removeItem( GraphicsNodeNumber *nodeNumber){
    scene()->removeItem(nodeNumber);
    nodeNumber->deleteLater();
}






/**
 * @brief Sets the color of an node.
 *
 * Called when the user changes the color of a node (right-clicking).
 *
 * @param nodeNumber
 * @param color
 * @return
 */
bool GraphicsWidget::setNodeColor(const int &nodeNum, const QString &color){
    nodeHash.value(nodeNum)->setColor(color);
    return true;
}



/**
 * @brief Sets the shape of an node.
 *
 * @param nodeNumber
 * @param shape
 * @param iconPath
 * @return
 */
bool GraphicsWidget::setNodeShape(const int &nodeNum,
                                  const QString &shape,
                                  const QString &iconPath){
    nodeHash.value(nodeNum)->setShape(shape,iconPath);
    return true;
\
}




/**
 * @brief Toggles the visibility of all node labels.
 *
 * @param toggle
 */
void GraphicsWidget::setNodeLabelsVisibility (const bool &toggle){
    viewport()->setUpdatesEnabled(false);
    foreach ( GraphicsNode *m_node, nodeHash) {
        m_node->setLabelVisibility(toggle);
    }
    viewport()->setUpdatesEnabled(true);
    m_nodeLabelVisibility = toggle;
}


/**
 * @brief Sets the label of an node.
 *
 * @param nodeNumber
 * @param label
 * @return
 */
bool GraphicsWidget::setNodeLabel(const int &nodeNumber, const QString &label){
    nodeHash.value(nodeNumber)->setLabelText (label);
    return true;

}



/**
 * @brief Toggles displaying node numbers in or out of nodes
 *
 * @param numIn
 */
void GraphicsWidget::setNumbersInsideNodes(const bool &toggle){
    viewport()->setUpdatesEnabled(false);
    foreach ( GraphicsNode *m_node, nodeHash) {
        m_node->setNumberInside(toggle);
    }
    viewport()->setUpdatesEnabled(true);
    m_nodeNumbersInside=toggle;
}





/**
 * @brief Sets initial node size from MW.
 *
 * It is called from MW on startup and when user changes it.
 *
 * @param size
 */
void GraphicsWidget::setInitNodeSize(int size){
    m_nodeSize=size;
}




/**
 * @brief Sets the initial zoom setting. Use setMaxZoomIndex() instead.
 * @param zoomIndex
 */
void GraphicsWidget::setInitZoomIndex(const int &zoomIndex) {
    m_zoomIndex = m_zoomIndexInit = zoomIndex;
}


/**
 * @brief Sets the max zoom allowed (and the initial zoom as half of it).
 * Called from MW on startup
 * @param zoomIndex
 */
void GraphicsWidget::setMaxZoomIndex(const int &maxZoomIndex) {
    m_zoomIndexMax = maxZoomIndex;
    m_zoomIndex = m_zoomIndexInit = m_zoomIndexMax / 2.0;
}





/**
 * @brief Changes the visibility of a Node
 * @param nodeNum
 * @param toggle
 */
void GraphicsWidget::setNodeVisibility(const int &nodeNum, const bool &toggle){
    if (GraphicsNode *node = nodeHash.value(nodeNum, nullptr)) {
        node->setVisible(toggle);
        node->setEnabled(toggle);
    }
}


/**
 * @brief Changes the size of a node
 *
 * @param nodeNum
 * @param size
 * @return bool
 */
bool GraphicsWidget::setNodeSize(const int &nodeNum, const int &size ){
    if (GraphicsNode *node = nodeHash.value(nodeNum, nullptr)) {
        node->setSize(size > 0 ? size : m_nodeSize);
        return true;
    }
    return false;
}





/**
 * @brief Toggles the visibility of node numbers
 *
 * @param toggle
 */
void GraphicsWidget::setNodeNumberVisibility(const bool &toggle){
    viewport()->setUpdatesEnabled(false);
    foreach ( GraphicsNode *m_node, nodeHash) {
        m_node->setNumberVisibility(toggle);
    }
    viewport()->setUpdatesEnabled(true);
    m_nodeNumberVisibility = toggle;
}




/**
 * @brief Changes the color of a node number
 *
 * @param nodeNumber
 * @param color
 */
void GraphicsWidget::setNodeNumberColor(const int &nodeNum, const QString &color) {
    if (!color.isNull()) {
        if (GraphicsNode *node = nodeHash.value(nodeNum, nullptr))
            node->setNumberColor(color);
    }
}


/**
 * @brief Changes the size of the number of a node
 *
 * @param nodeNum
 * @param size
 */
bool GraphicsWidget::setNodeNumberSize(const int &nodeNum, const int &size){
    if (size > 0) {
        if (GraphicsNode *node = nodeHash.value(nodeNum, nullptr)) {
            node->setNumberSize(size);
            return true;
        }
    }
    return false;
}



/**
 * @brief Changes the distance of the number of a node.
 * @param nodeNum
 * @param distance
 */
bool GraphicsWidget::setNodeNumberDistance(const int &nodeNum, const int &distance ){
    if (distance >= 0) {
        if (GraphicsNode *node = nodeHash.value(nodeNum, nullptr)) {
            node->setNumberDistance(distance);
            return true;
        }
    }
    return false;
}




/**
 * @brief Changes the label color of a node to 'color'.
 * @param nodeNum
 * @param color
 */
bool GraphicsWidget::setNodeLabelColor(const int &nodeNum, const QString &color){
    if (GraphicsNode *node = nodeHash.value(nodeNum, nullptr)) {
        node->setLabelColor(color);
        return true;
    }
    return false;
}




/**
 * @brief Changes the label size of a node to 'size'.
 * @param nodeNum
 * @param size
 */
bool GraphicsWidget::setNodeLabelSize(const int &nodeNum, const int &size){
    if (size > 0) {
        if (GraphicsNode *node = nodeHash.value(nodeNum, nullptr)) {
            node->setLabelSize(size);
            return true;
        }
    }
    return false;
}





/**
 * @brief Changes the distance of the label of the given node
 *
 * @param nodeNum
 * @param distance
 */
bool GraphicsWidget::setNodeLabelDistance( const int &nodeNum, const int &distance ){
    if (distance >= 0) {
        if (GraphicsNode *node = nodeHash.value(nodeNum, nullptr)) {
            node->setLabelDistance(distance);
            return true;
        }
    }
    return false;
}





/**
 * @brief Selects all nodes in the given list
 *
 * @param list
 */
void GraphicsWidget::setSelectedNodes(const QList<int> &list){
    foreach ( int nodeNum, list) {
        if (GraphicsNode *node = nodeHash.value(nodeNum, nullptr))
            node->setSelected(true);
    }
}



/**
 * @brief Sets the label of an edge.
 *
 * Called when the user changes the label of an edge (right-clicking).
 *
 * @param source
 * @param target
 * @param label
 */
void GraphicsWidget::setEdgeLabel(const int &source,
                                  const int &target,
                                  const QString &label){

    m_edgeKey = edgeKey( source, target );

    if (GraphicsEdge *edge = edgesHash.value(m_edgeKey, nullptr))
        edge->setLabel(label);
}

/**
 * @brief Sets the color of an edge.
 *
 * Called when the user changes the color of an edge (right-clicking).
 * Also called from Graph when all edge colors need to be changed.
 *
 * @param source
 * @param target
 * @param color
 */
void GraphicsWidget::setEdgeColor(const int &source,
                                  const int &target,
                                  const QString &color){

    m_edgeKey =  edgeKey( source, target );

    if (GraphicsEdge *edge = edgesHash.value(m_edgeKey, nullptr))
        edge->setColor(color);
}




/**
 * @brief Changes the direction type of an existing edge
 *
 * @param source
 * @param target
 * @param dirType
 * @return
 */
bool GraphicsWidget::setEdgeDirectionType(const int &source,
                                          const int &target,
                                          const int &dirType){

    m_edgeKey = edgeKey( source, target );

    if (GraphicsEdge *edge = edgesHash.value(m_edgeKey, nullptr)) {
        edge->setDirectionType(dirType);
        return true;
    }
    return false;

}



/**
 * @brief Sets the weight of an edge.
 *
 * Called when the user changes the weight of an edge (right-clicking).
 *
 * @param source
 * @param target
 * @param weight
 * @return
 */
bool GraphicsWidget::setEdgeWeight(const int &source,
                                   const int &target,
                                   const qreal &weight){

    m_edgeKey = edgeKey( source, target );

    if (GraphicsEdge *edge = edgesHash.value(m_edgeKey, nullptr)) {
        edge->setWeight(weight);
        return true;
    }
    else {
        //check opposite edge. If it exists, then transform it to directed
        m_edgeKey = edgeKey(target, source);
        if (GraphicsEdge *edge = edgesHash.value(m_edgeKey, nullptr)) {
            edge->setWeight(weight);
            return true;
        }
    }

    return false;

}


/**
 * @brief Toggles the visibility of all edge arrows
 *
 * @param toggle
 */
void GraphicsWidget::setEdgeArrowsVisibility(const bool &toggle){
    viewport()->setUpdatesEnabled(false);
    foreach ( GraphicsEdge *m_edge, edgesHash) {
        m_edge->showArrows(toggle);
    }
    viewport()->setUpdatesEnabled(true);
}



/**
 * @brief Sets the arrow size for all edges and stores it as the default for
 * new edges.
 *
 * Each edge only recomputes its four cached arrow-corner QPointFs and
 * schedules a repaint — no full path rebuild is triggered.
 *
 * @param size  Arrow size in pixels (typically 2–20).
 */
void GraphicsWidget::setEdgeArrowSize(const int &size) {
    m_arrowSize = size;
    viewport()->setUpdatesEnabled(false);
    foreach (GraphicsEdge *edge, edgesHash)
        edge->setArrowSize(size);
    viewport()->setUpdatesEnabled(true);
}


/**
 * @brief Changes the offset of an edge (or all edges) from source and target nodes.
 *
 * @param source
 * @param target
 * @param offset
 */
void GraphicsWidget::setEdgeOffsetFromNode(const int &source,
                                           const int &target,
                                           const int &offset){

    if (source && target) {

        m_edgeKey = edgeKey(source, target);

        if (GraphicsEdge *edge = edgesHash.value(m_edgeKey, nullptr)) {
            edge->setMinimumOffsetFromNode(offset);
            return;
        }


    }
    // if source == target == 0, then we change all edges'offset.
    else {
        foreach (GraphicsEdge *edge, edgesHash)
            edge->setMinimumOffsetFromNode(offset);
    }


}

/**
 * @brief Toggles all edge weight numbers visibility
 * @param toggle
 */
void GraphicsWidget::setEdgeWeightNumbersVisibility (const bool &toggle){
    viewport()->setUpdatesEnabled(false);
    foreach ( GraphicsEdge *m_edge, edgesHash) {
        m_edge->setWeightNumberVisibility(toggle);
    }
    viewport()->setUpdatesEnabled(true);
}



/**
 * @brief Toggles all edge labels visibility
 *
 * Also sets whether edges drawn from now on get a label item: an edge has none while labels are off, so a
 * large network loads without creating one text item per edge.
 *
 * @param toggle
 */
void GraphicsWidget::setEdgeLabelsVisibility (const bool &toggle){
    m_edgeLabelsVisible = toggle;   // edges drawn from now on follow it
    viewport()->setUpdatesEnabled(false);
    foreach ( GraphicsEdge *m_edge, edgesHash) {
        m_edge->setLabelVisibility(toggle);
    }
    viewport()->setUpdatesEnabled(true);
}




/**
 * @brief Enables or disables edge highlighting.
 *
 * If enabled, an edge will be highlighted on mouse hover and edges
 * connected to a node will be highlighted when the user selects that node.
 *
 * @param toggle
 */
void GraphicsWidget::setEdgeHighlighting(const bool &toggle){
    viewport()->setUpdatesEnabled(false);
    foreach ( GraphicsNode *m_node, nodeHash) {
        m_node->setEdgeHighLighting(toggle);
    }
    foreach ( GraphicsEdge *m_edge, edgesHash) {
        m_edge->setHighlighting(toggle);
    }
    viewport()->setUpdatesEnabled(true);
    m_edgeHighlighting = toggle;
}


/**
 * @brief Selects the edges that form a shortest path, exactly as if the user
 *        had Shift-clicked each edge in turn.
 *
 * Uses QSignalBlocker so that scene()->selectionChanged fires only once
 * (via the explicit handleSelectionChanged() call at the end), not once per
 * edge.  MainWindow then receives a single userSelectedItems() emission with
 * the complete path edge set — same as any other multi-selection.
 *
 * For each hop (path[i] → path[i+1]) the forward key is tried first; if the
 * edge is not found (directed graph, path goes the "other way") the reverse
 * key is tried.
 *
 * @param path  Ordered list of vertex numbers returned by
 *              Graph::graphGeodesicShortestPath().
 */
void GraphicsWidget::selectPath(const QList<int> &path)
{
    if (path.size() < 2) return;

    {
        QSignalBlocker blocker(scene());
        scene()->clearSelection();
        for (int i = 0; i < path.size() - 1; ++i) {
            GraphicsEdge *e = edgesHash.value(edgeKey(path[i], path[i+1]), nullptr);
            if (!e)
                e = edgesHash.value(edgeKey(path[i+1], path[i]), nullptr);
            if (e)
                e->setSelected(true);
        }
    } // blocker destructor re-enables scene signals

    handleSelectionChanged(); // one emission to MainWindow with the full path set
}


/**
 * @brief Toggles bezier-curve rendering for all edges currently in the scene
 *
 * Also stores the toggle in m_edgesBezier so it applies to edges drawn afterwards.
 * Viewport updates are disabled for the duration of the loop to avoid a repaint per edge.
 *
 * @param toggle
 */
void GraphicsWidget::setEdgesBezier(const bool &toggle) {
    m_edgesBezier = toggle;
    viewport()->setUpdatesEnabled(false);
    foreach (GraphicsEdge *edge, edgesHash)
        edge->toggleBezier(toggle);
    viewport()->setUpdatesEnabled(true);
}



/**
 * @brief Toggles the visibility of the given edge
 *
 * @param relation
 * @param sourceNum
 * @param targetNum
 * @param visible
 * @param preserveReverseEdge
 */
void GraphicsWidget::setEdgeVisibility(const int &relation,
                                       const int &sourceNum,
                                       const int &targetNum,
                                       const bool &visible,
                                       const bool &preserveReverseEdge,
                                       const int &edgeWeight,
                                       const int &reverseEdgeWeight)
{
    quint64 reverseEdgeKey;
    m_edgeKey = edgeKey(sourceNum, targetNum, relation);

    // During network teardown/reset, Graph may still emit edge-visibility updates
    // after the corresponding GraphicsNodes have already been removed from nodeHash.
    // In that case, do not attempt to recreate/draw edges.
    const bool haveSourceNode = nodeHash.contains(sourceNum);
    const bool haveTargetNode = nodeHash.contains(targetNum);

    if (GraphicsEdge *edge = edgesHash.value(m_edgeKey, nullptr)) {
        // Edge does exist
        if (!visible && preserveReverseEdge) {
            // This edge must be disabled and the reverse must be preserved/created
            delete edge;
        }
        else {
            edge->setVisible(visible);
            edge->setEnabled(visible);
        }
    }
    else {
        // Edge does not exist yet
        if (visible) {
            // The reverse may exist. Check
            reverseEdgeKey = edgeKey(targetNum, sourceNum, relation);
            if (GraphicsEdge *reverseEdge = edgesHash.value(reverseEdgeKey, nullptr)) {
                reverseEdge->setVisible(true);
                reverseEdge->setEnabled(true);
                reverseEdge->setDirectionType(EdgeType::Reciprocated);
                return;
            }
            else {
                // Do not create an edge if either endpoint node is already gone
                if (!haveSourceNode || !haveTargetNode) {
                    return;
                }
                drawEdge(sourceNum, targetNum, edgeWeight, "", "black", EdgeType::Directed);
            }
        }
    }

    if (preserveReverseEdge) {
        // Reverse edge must be preserved (see #140)
        // Check if the reverse exists and if not create it
        reverseEdgeKey = edgeKey(targetNum, sourceNum, relation);
        if (GraphicsEdge *reverseEdge = edgesHash.value(reverseEdgeKey, nullptr)) {
            reverseEdge->setVisible(true);
            reverseEdge->setEnabled(true);
            reverseEdge->setDirectionType(EdgeType::Directed);
            return;
        }
        else {
            // Do not create the reverse edge if either endpoint node is already gone
            if (!haveSourceNode || !haveTargetNode) {
                return;
            }
            drawEdge(targetNum, sourceNum, reverseEdgeWeight, "", "black", EdgeType::Directed);
        }
    }
}

/**
 * @brief Applies a batch of edge visibility changes in one call (WS3 M2).
 *
 * Reuses setEdgeVisibility() per entry unchanged - the only difference from N separate
 * signal/slot dispatches is that this whole batch crosses from graphThread to the GUI
 * thread as a single queued call, not one per edge. See Graph::signalSetEdgesVisibilityBatch.
 *
 * @param changes
 */
void GraphicsWidget::setEdgesVisibilityBatch(const QList<EdgeVisibilityChange> &changes)
{
    for (const EdgeVisibilityChange &c : changes) {
        setEdgeVisibility(c.relation, c.source, c.target, c.visible,
                          c.preserveReverseEdge, c.edgeWeight, c.reverseEdgeWeight);
    }
}


/**
 * @brief Toggles the visibility of all items of the given type
 *
 * @param type
 * @param visible
 */
void GraphicsWidget::setAllItemsVisibility(int type, bool visible){
    if (type == TypeEdge) {
        foreach (GraphicsEdge *edge, edgesHash) {
            if (visible) edge->show();
            else         edge->hide();
        }
    } else if (type == TypeNode) {
        foreach (GraphicsNode *node, nodeHash) {
            if (visible) node->show();
            else         node->hide();
        }
    } else {
        foreach (QGraphicsItem *item, scene()->items()) {
            if (item->type() == type) {
                if (visible) item->show();
                else         item->hide();
            }
        }
    }
}



/**
 * @brief Adds a circular guideline
 * @param x0
 * @param y0
 * @param radius
 */
void GraphicsWidget::addGuideCircle( const double&x0,
                                     const double&y0,
                                     const double&radius){
    GraphicsGuide *circ=new GraphicsGuide (this, x0, y0, radius);
    circ->show();
    m_guides.append(circ);
}


/**
 * @brief Adds a horizonal guideline
 * @param y0
 */
void GraphicsWidget::addGuideHLine(const double &y0){
    GraphicsGuide *line=new GraphicsGuide (this, y0, width());
    line->show();
    m_guides.append(line);
}



/**
 * @brief Draws the item of a text note (#22), when the Graph has added a note.
 *
 * The item reports what the user does to it (move, edited text, color or size, delete, edit in a dialog) through
 * the user-note signals, which MainWindow passes to the Graph. A note with an id that is already drawn is updated.
 *
 * @param id       the note id
 * @param text     the text
 * @param pos      the position of the top-left corner, in canvas coordinates
 * @param fontSize the font size in points
 * @param color    the text color
 */
void GraphicsWidget::drawNote(const int &id, const QString &text, const QPointF &pos, const int &fontSize, const QString &color)
{
    if (m_noteItems.contains(id))
    {
        updateNote(id, text, pos, fontSize, color);
        return;
    }
    GraphicsNote *item = new GraphicsNote(id, text, pos, fontSize, color);
    scene()->addItem(item);
    m_noteItems.insert(id, item);
    connect(item, &GraphicsNote::moved, this, &GraphicsWidget::userNoteMoved);
    connect(item, &GraphicsNote::textCommitted, this, &GraphicsWidget::userNoteTextEdited);
    connect(item, &GraphicsNote::styleChanged, this, &GraphicsWidget::userNoteStyleChanged);
    connect(item, &GraphicsNote::editDialogRequested, this, &GraphicsWidget::userNoteEditDialogRequested);
    connect(item, &GraphicsNote::deleteRequested, this, &GraphicsWidget::userNoteDeleteRequested);
}

/**
 * @brief Changes the item of a text note (#22) to what the Graph holds. The item does not report this change back.
 *
 * @param id       the note id
 * @param text     the text
 * @param pos      the position of the top-left corner, in canvas coordinates
 * @param fontSize the font size in points
 * @param color    the text color
 */
void GraphicsWidget::updateNote(const int &id, const QString &text, const QPointF &pos, const int &fontSize, const QString &color)
{
    if (GraphicsNote *item = m_noteItems.value(id, nullptr))
        item->apply(text, pos, fontSize, color);
}

/**
 * @brief Erases the item of a text note (#22), when the Graph has removed the note.
 *
 * @param id the note id
 */
void GraphicsWidget::removeNote(const int &id)
{
    if (GraphicsNote *item = m_noteItems.take(id))
    {
        scene()->removeItem(item);
        item->deleteLater(); // it may be the sender of the signal that led here
    }
}

/**
 * @brief Removes and deletes all guide items previously added via
 * addGuideCircle()/addGuideHLine(), without scanning the scene.
 *
 * GraphicsGuide::die() only clears geometry/visibility bookkeeping — it does
 * not delete or schedule deletion — so a direct synchronous delete is safe.
 */
void GraphicsWidget::clearGuides(){
    for (GraphicsGuide *guide : m_guides) {
        guide->die();
        delete guide;
    }
    m_guides.clear();
}



/**
 * @brief Forces the scene to select all items. Also signals that no node is clicked.
 */
void GraphicsWidget::selectAll(){
    qCDebug(lcGW) << "Selecting all scene items... Scene dimensions: "
                  << scene()->width() << "x" << scene()->height();
    QPainterPath path;
    path.addRect(scene()->sceneRect());
    scene()->setSelectionArea(path);
    emit userClickedNode(0, QPointF(0,0));
    qCDebug(lcGW) << "Selected scene items now: " << selectedItems().size();
}



/**
 * @brief Clears any item selection from the scene. Also signals that no node is clicked.
 */
void GraphicsWidget::selectNone(){
    qCDebug(lcGW) << "Emptying user selection... scene dimensions: " << scene()->width()<<"x"<<scene()->height();
    emit userClickedNode(0,QPointF(0,0));
    scene()->clearSelection();

}


/**
 * @brief Handles the event of selection change in the scene.
 *
 * Queries scene()->selectedItems() once, populates m_selectedNodes and
 * m_selectedEdges from a single pass, then emits both lists to Graph.
 */
void GraphicsWidget::handleSelectionChanged() {
    m_selectedNodes.clear();
    m_selectedEdges.clear();
    const QList<QGraphicsItem *> items = scene()->selectedItems();
    for (QGraphicsItem *item : items) {
        if (GraphicsNode *node = qgraphicsitem_cast<GraphicsNode *>(item))
            m_selectedNodes.append(node->nodeNumber());
        else if (GraphicsEdge *edge = qgraphicsitem_cast<GraphicsEdge *>(item))
            m_selectedEdges << qMakePair(edge->sourceNodeNumber(), edge->targetNodeNumber());
    }
    emit userSelectedItems(m_selectedNodes, m_selectedEdges);
}



/**
 * @brief Returns a list of all selected QGraphicsItem(s)
 *
 * @return QList<QGraphicsItem*>
 */
QList<QGraphicsItem *> GraphicsWidget::selectedItems(){
    return scene()->selectedItems();
}


/**
 * @brief Returns a List of selected node numbers
 *
 * @return QList<int>
 */
QList<int> GraphicsWidget::selectedNodes() {

    m_selectedNodes.clear();
    foreach (QGraphicsItem *item, scene()->selectedItems()) {
        if (GraphicsNode *node = qgraphicsitem_cast<GraphicsNode *>(item) ) {
            m_selectedNodes.append(node->nodeNumber());
        }
    }
    return m_selectedNodes;
}


/**
 * @brief Returns a QList of selected directed edges structs in the form of v1,v2
 *
 * @return QList<SelectedEdge>
 */
QList<SelectedEdge> GraphicsWidget::selectedEdges() {

    m_selectedEdges.clear();
    foreach (QGraphicsItem *item, scene()->selectedItems()) {
        if (GraphicsEdge *edge= qgraphicsitem_cast<GraphicsEdge *>(item) ) {
            SelectedEdge selEdge = qMakePair( edge->sourceNodeNumber(), edge->targetNodeNumber());
            m_selectedEdges << selEdge;
        }
    }
    return m_selectedEdges;
}




/**
 * @brief Handles user double-clicks.
 *
 * If the double-click was on empty space, it initiates the new node creation process.
 * Otherwise, it the user double-clicks on a node, starts the new edge creation process.
 *
 * @param QMouseEvent
 */
void GraphicsWidget::mouseDoubleClickEvent ( QMouseEvent * e ) {

    if (this->dragMode() == QGraphicsView::RubberBandDrag ) {

        if ( QGraphicsItem *item= itemAt(e->pos() ) ) {
            if (GraphicsNode *node = qgraphicsitem_cast<GraphicsNode *>(item)) {
                qCDebug(lcGW) << "Double-click on a node. Starting new edge...";
                handleDoubleClickOnNode(node);
                QGraphicsView::mouseDoubleClickEvent(e);
                return;
            }
            else if ( (*item).type() == TypeLabel){
                QGraphicsView::mouseDoubleClickEvent(e);
                return;
            }
            else if ( (*item).type() == TypeNote){
                // a double-click on a text note edits it in place; it does not create a node
                QGraphicsView::mouseDoubleClickEvent(e);
                return;
            }
            qCDebug(lcGW) << "Double-click on something (not node)";
        }

        QPointF p = mapToScene(e->pos());
        qCDebug(lcGW) << "Double-click on empty space. Signalling to create a new vertex/node at:"
            << e->pos() << "~"<< p;
        emit userDoubleClickNewNode(p);
    }

    QGraphicsView::mouseDoubleClickEvent(e);

}



/**
 * @brief Handles the mouse press event
 * @param e
 */
void GraphicsWidget::mousePressEvent( QMouseEvent * e ) {

    if (this->dragMode() == QGraphicsView::RubberBandDrag ) {

        QPointF p = mapToScene(e->pos());

        if ( QGraphicsItem *item = itemAt(e->pos() )   ) {

            //
            // User clicked on some item
            //

            if (GraphicsNode *node = qgraphicsitem_cast<GraphicsNode *>(item)) {

                //
                // User clicked on a node
                //

                qCDebug(lcGW) << "Clicked on a node at:"  << e->pos() << "~"<< p << "Setting it as clicked node...";

                setNodeClicked(node);

                if ( e->button()==Qt::RightButton ) {
                    qCDebug(lcGW) << "This was a right-click on node. Signaling to open node menu";
                    if ( !node->isSelected() )
                        node->setSelected(true);
                    emit openNodeMenu();
                }
                else if ( e->button()==Qt::MiddleButton) {
                    qCDebug(lcGW) << "This was a middle-click on node. Calling to start or conclude a new edge...";
                    handleDoubleClickOnNode(node);
                }
                else if ( e->button()==Qt::LeftButton
                          && (e->modifiers() & Qt::ShiftModifier) ) {
                    // Shift+left-click: toggle this node in/out of the current
                    // selection without clearing other selected nodes.
                    // Qt's default item handler only treats Ctrl as additive;
                    // we intercept Shift here and return early to skip that path.
                    qCDebug(lcGW) << "Shift+left-click on node. Toggling selection.";
                    node->setSelected(!node->isSelected());
                    return;
                }
                QGraphicsView::mousePressEvent(e);
                return;
            }

            if (GraphicsEdge *edge = qgraphicsitem_cast<GraphicsEdge *>(item)) {
                //
                // User clicked on an edge
                //
                qCDebug(lcGW) << "Clicked on an edge at:" << e->pos() << "~"<< p;

                if ( e->button()==Qt::LeftButton ) {
                    qCDebug(lcGW) << "This was a left click on the edge. Setting clicked edge...";
                    setEdgeClicked(edge);
                }
                else if ( e->button()==Qt::RightButton ) {
                    qCDebug(lcGW) << "This was a right click on the edge. Signaling to open context menu...";
                    // Like a node: the right-clicked edge is part of the selection while its menu is open.
                    if (!edge->isSelected())
                        edge->setSelected(true);
                    setEdgeClicked(edge, true);
                }
                else {
                    setEdgeClicked(edge);
                }
                QGraphicsView::mousePressEvent(e);
                return;
            }
        }
        else {

            //
            // User clicked on empty space
            //

            if ( e->button() == Qt::RightButton   ) {
                //
                // User clicked on empty space, with right button
                // so we must open the context menu
                //
                qCDebug(lcGW) << "Right click on empty space at:" << e->pos() << "~"<< p << "Signalling to open context menu";
                emit openContextMenu(p);
            }
            else {
                //
                //  user clicked on empty space, with left button.
                //
                qCDebug(lcGW) << "Left click on empty space at:"
                     << e->pos() << "~"<< p << "Setting clickedEdge=0 and emitting signal...";
                clickedEdge=0;
                emit userClickOnEmptySpace(p);
            }
        }
    }

    QGraphicsView::mousePressEvent(e);


}



/**
 * @brief Handles the mouse release events.
 *
 * Called when the user releases a mouse button, after a click.
 * First sees what was in the position where the user clicked
 * If a node was underneath, it signals for every node
 * in scene selectedItems
 *
 * @param e
 */
void GraphicsWidget::mouseReleaseEvent( QMouseEvent * e ) {

    if (this->dragMode() == QGraphicsView::RubberBandDrag ) {

        QPointF p = mapToScene(e->pos());

        if ( QGraphicsItem *item= itemAt(e->pos() ) ) {
            if (GraphicsNode *node = qgraphicsitem_cast<GraphicsNode *>(item)) {
                qCDebug(lcGW) << "Mouse released at:" << e->pos() << "~"<< p
                     << "on a node. Signalling to move all selected nodes";
                Q_UNUSED(node);
                // m_selectedNodes is kept in sync by handleSelectionChanged() and does
                // not change mid-drag, so reuse it instead of re-querying the scene.
                for (int nodeNum : std::as_const(m_selectedNodes)) {
                    if (GraphicsNode *nodeSelected = nodeHash.value(nodeNum, nullptr)) {
                        emit userNodeMoved(nodeSelected->nodeNumber(),
                                           nodeSelected->x(),
                                           nodeSelected->y());
                    }
                }
                QGraphicsView::mouseReleaseEvent(e);
            }
            if (GraphicsEdge *edge= qgraphicsitem_cast<GraphicsEdge *>(item)) {
                Q_UNUSED(edge);
                qCDebug(lcGW) << "Mouse released at:" << e->pos() << "~"<< p << "on an edge.";
                QGraphicsView::mouseReleaseEvent(e);
                return;
            }
        }
        else{
            qCDebug(lcGW) << "Mouse released at:" << e->pos() << "~"<< p << "on empty space.";
        }

    }

    QGraphicsView::mouseReleaseEvent(e);
}





/**
 * @brief Handles the mouse wheel event. If CTRL is pressed, zooms in or out.
 *
 * @param e
 */
void GraphicsWidget::wheelEvent(QWheelEvent *e) {
    bool ctrlKey = (e->modifiers() == Qt::ControlModifier);
    QPoint numDegrees =  e->angleDelta() / 8;
    qCDebug(lcGW) << "Mouse wheel changeded by numDegrees = " << numDegrees;
    if (ctrlKey) {
        if ( numDegrees.x() > 0 || numDegrees.y() > 0)
            zoomIn(1);
        else if ( numDegrees.x() < 0 || numDegrees.y() < 0)
            zoomOut(1);
    }

}


/**
 * @brief Decreases the numerical zoom index of the scene by the given step
 *
 * Signals to MW to update the UI and do the rest.
 *
 * @param level
 */
void GraphicsWidget::zoomOut (const int step){

    qCDebug(lcGW) << "Zooming out from "<< m_zoomIndex << "-" << step ;
    m_zoomIndex-=step;
    if (m_zoomIndex <= 0) {
        m_zoomIndex = 0;
    }
    changeMatrixScale(m_zoomIndex);
    emit zoomChanged(m_zoomIndex);

}



/**
 * @brief Increases the numerical zoom index of the scene by the given step
 *
 * Signals to MW to update the UI and do the rest.
 *
 * @param level
 */
void GraphicsWidget::zoomIn(const int step){
    qCDebug(lcGW) << "Zooming in from "<< m_zoomIndex << "+" << step ;
    m_zoomIndex+=step;
    if (m_zoomIndex > m_zoomIndexMax) {
        m_zoomIndex=m_zoomIndexMax;
    }
    if (m_zoomIndex < 0) {
        m_zoomIndex = 0;
    }
    changeMatrixScale(m_zoomIndex);
    emit zoomChanged(m_zoomIndex);
}



/**
 * @brief Does the actual zoom in or out while preserving current rotation
 *
 * Scales the view transformation by the given value (0..m_zoomIndexMax)
 *
 * @param value
 */
void GraphicsWidget::changeMatrixScale(int value) {

    qCDebug(lcGW) << "Scaling the view transformation matrix by value" << value
               << " - GW dimensions: " << width() << "x" << height();

    // Raise a flag that a non-trivial transformation is applied on the view
    m_isTransformationActive = true;

    // For any m_zoomIndexMax value, the max scaleFactor will always be: 2 ^ 5 = 32
    m_currentScaleFactor = pow(qreal(2), (value - (m_zoomIndexInit )) / qreal(m_zoomIndexMax/10.0) );

    qCDebug(lcGW) << "Scaling view transformation by new scale factor:" << m_currentScaleFactor
              << "rotation unchanged:" << m_currentRotationAngle;

    // Anchor zoom to wherever the user last panned to (m_viewCenter), falling back to
    // content centre on first zoom after load or after reset().  m_isZooming blocks
    // scrollContentsBy() from updating m_viewCenter during the centerOn() call below.
    const QRectF contentBounds = scene()->itemsBoundingRect();
    if (!m_viewCenterValid) {
        m_viewCenter = contentBounds.isEmpty()
            ? scene()->sceneRect().center()
            : contentBounds.center();
        m_viewCenterValid = true;
    }

    m_isZooming = true;
    resetTransform();
    scale(m_currentScaleFactor, m_currentScaleFactor);
    rotate(m_currentRotationAngle);
    centerOn(m_viewCenter);
    m_isZooming = false;

    qCDebug(lcGW) << "Finished scaling the view."
               << " - GW dimensions: " << width() << "x" << height()
              << "  Scene dimensions:" << scene()->width() << "x" << scene()->height();


}


/**
 * @brief Tracks the user's pan position so zoom can anchor to it.
 *
 * Called by Qt whenever the scroll position changes — user scroll bars, mouse
 * wheel scroll, or programmatic centerOn().  The m_isZooming flag blocks
 * updates during our own centerOn() call in changeMatrixScale(), so only
 * genuine user pans update m_viewCenter.
 */
void GraphicsWidget::scrollContentsBy(int dx, int dy)
{
    QGraphicsView::scrollContentsBy(dx, dy);
    if (!m_isZooming)
        m_viewCenter = mapToScene(viewport()->rect().center());
}


/**
 * @brief Decreases the numerical rotation Rotates the view to the left, by a fixed angle
 */
void GraphicsWidget::rotateLeft(){
    m_currentRotationAngle-=5;
    // Apply the transform directly rather than relying on the rotationChanged->slider->
    // changeMatrixRotation chain: that chain is now display-only (QSignalBlocker'd in
    // MainWindow), so nothing else would ever apply the rotation.
    changeMatrixRotation(m_currentRotationAngle);
    emit rotationChanged(m_currentRotationAngle);
}


/**
 * @brief Rotates the view to the right, by a fixed angle
 */
void GraphicsWidget::rotateRight() {
    m_currentRotationAngle+=5;
    changeMatrixRotation(m_currentRotationAngle);
    emit rotationChanged(m_currentRotationAngle);
}


/**
 * @brief Rotates the view transformation by angle degrees clockwise, while preserving the current scale
 *
 * @param angle
 */
void GraphicsWidget::changeMatrixRotation(int angle){
    m_isTransformationActive = true;
    m_currentRotationAngle = angle;
    qCDebug(lcGW) << "Rotating clockwise by angle" <<  angle
              << " m_currentRotationAngle " << m_currentRotationAngle
              << " m_currentScaleFactor " << m_currentScaleFactor;
    resetTransform();
    scale(m_currentScaleFactor, m_currentScaleFactor);
    rotate(angle);

}



/**
 * @brief Scales and centres the view so that the full network is visible.
 *
 * Computes the scale factor needed to fit the scene's bounding rect inside the
 * viewport (with a 20 px margin on each side), maps it to the nearest discrete
 * zoom index, updates @c m_viewCenter to the content centre, and applies the
 * transform via @c changeMatrixScale().  @c zoomChanged() is also emitted to
 * keep the zoom slider in sync, but the transform is applied unconditionally —
 * not via the slider chain — so the view is always re-centred even when the
 * computed zoom index equals the slider's current value.
 *
 * Called automatically via a QueuedConnection on @c Graph::signalLayoutFinished,
 * which is emitted after every layout algorithm completes. The queued delivery
 * guarantees that all @c setNodePos signals (which move scene items to their
 * new positions) have been processed before this slot runs — so
 * @c itemsBoundingRect() reflects the finished layout.
 *
 * After this call, subsequent zoom or pan operations anchor normally to the
 * new view centre (the #248 behaviour is preserved).
 */
void GraphicsWidget::zoomToFit()
{
    const QRectF bounds = scene()->itemsBoundingRect();
    if (bounds.isEmpty())
        return;

    const QRectF vp = viewport()->rect();
    // Small margin so content doesn't touch the viewport edge on tiny networks.
    const qreal margin = 5.0;
    const qreal sx = (vp.width()  - margin * 2.0) / bounds.width();
    const qreal sy = (vp.height() - margin * 2.0) / bounds.height();
    const qreal fitScale = qMin(sx, sy);
    qCDebug(lcGW) << "zoomToFit() bounds:" << bounds
                  << "viewport rect:" << vp
                  << "sceneRect:" << scene()->sceneRect()
                  << "sx:" << sx << "sy:" << sy << "fitScale:" << fitScale;
    if (fitScale <= 0.0)
        return;

    // Content that's only somewhat larger than the viewport is left at the initial
    // 100% level rather than computing the "exact" fit-with-margin scale — matching
    // reset()'s tight, margin-free look instead of visibly shrinking for an overflow
    // that reset() tolerates just fine. Real-world networks routinely land in the
    // 0.85-0.95 range here (node/label overhang beyond the raw coordinate range);
    // only content that would need at least a quarter of its size cut actually
    // triggers a real zoom-out.
    int computedZoomIndex;
    if (fitScale >= 0.75) {
        computedZoomIndex = m_zoomIndexInit;
    } else {
        computedZoomIndex = qRound(m_zoomIndexInit + qLn(fitScale) / qLn(2.0) * (m_zoomIndexMax / 10.0));
    }
    m_zoomIndex = qBound(0, computedZoomIndex, m_zoomIndexInit);
    qCDebug(lcGW) << "zoomToFit() computedZoomIndex (pre-clamp):" << computedZoomIndex
                  << "m_zoomIndexInit:" << m_zoomIndexInit
                  << "m_zoomIndexMax:" << m_zoomIndexMax
                  << "final m_zoomIndex:" << m_zoomIndex;

    m_viewCenter    = bounds.center();
    m_viewCenterValid = true;

    // Apply the transform directly — don't rely on the zoomChanged→slider→
    // changeMatrixScale chain, which is a no-op when the index hasn't changed.
    changeMatrixScale(m_zoomIndex);
    // Update the slider separately; if valueChanged fires it re-calls
    // changeMatrixScale with the same values, which is idempotent.
    emit zoomChanged(m_zoomIndex);
}


/**
 * @brief Resets to default rotation, zoom and scale
 */
void GraphicsWidget::reset() {
    m_currentRotationAngle=0;
    m_currentScaleFactor = 1;
    m_zoomIndex=m_zoomIndexInit;
    m_viewCenterValid = false;  // next zoom re-centres on content
    // Apply the identity transform directly — don't rely on the
    // zoomChanged→slider→changeMatrixScale chain, which is a no-op when the
    // slider is already at m_zoomIndexInit.  changeMatrixScale calls
    // resetTransform()+scale()+rotate() using the zeroed rotation above.
    changeMatrixScale(m_zoomIndexInit);
    emit zoomChanged(m_zoomIndex);
    emit rotationChanged(m_currentRotationAngle);
}


/**
 * @brief Handles the canvas resize event
 *
 * Repositions guides then emits resized() signal to MW and eventually Graph
 * which does the node repositioning maintaining proportions
 *
 * @param e
 */
void GraphicsWidget::resizeEvent( QResizeEvent *e ) {

    qCDebug(lcGW) << "GW resized:" << e->oldSize().width() << "x" << e->oldSize().height()
            << "-->" << e->size().width() << "x" << e->size().height()
             << "widget dimensions:" << width() << "x"<<height();

    // Always update the scroll-area bookkeeping first so that viewport()->rect()
    // is current when zoomToFit() reads it later (via the timer).
    QGraphicsView::resizeEvent(e);

    // Suppress the spurious resize event that Qt fires when our own scale/rotate
    // calls cause scrollbars to appear or disappear (changing the viewport rect).
    if (m_isTransformationActive)  {
        m_isTransformationActive = false;
        return;
    }

    // Guard against 0-size events (window minimise on Windows).
    if (e->size().isEmpty())
        return;

    // Guides are positioned relative to the old canvas size; discard them now.
    // They will be recreated automatically when the next layout runs.
    clearGuides();

    // Debounce: emit resized() once, 150 ms after the last resize event fires.
    // The signal triggers canvasSizeSet() (proportional node rescaling) on the
    // graph thread, which then emits signalLayoutFinished → zoomToFit().
    m_resizeTimer.start(150);

    qCDebug(lcGW) << "Scene dimensions now:" << scene()->width() << "x" << scene()->height();
}




/**
 * @brief Destructor. Calls the method to clear the data.
 */
GraphicsWidget::~GraphicsWidget(){
    qCDebug(lcGW) << "Terminating. Calling clear()";
    clear();
}

