/**
 * @file graph.h
 * @brief Defines the Graph class and related algorithms for social network visualization.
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

#ifndef GRAPH_H
#define GRAPH_H

#include <QObject>
#include <QAtomicInteger>
#include <QList>
#include <QQueue>
#include <QHash>
#include <QSet>
#include <QMultiHash>
#include <QMultiMap>
#include <QTextStream>
#include <QThread>
#include <QStack>
#include <QVector>
#include <QLoggingCategory>
#include <atomic>
#include <functional>


#include "global.h"
#include "graph/filters/filter_condition.h"
#include "graph/filters/filter_spec.h"
#include "graph/filters/graph_query.h"
#include "graph/clustering/signed_frustration.h"
#include "graphvertex.h"
#include "graph/core/graph_note.h"
#include "matrix.h"
#include "parser.h"
#include "webcrawler.h"

// WS14: one logging category per src/graph/<domain>/ slice directory (centrality/, clustering/,
// distances/, layouts/, storage/, etc.), declared here since graph.h is already included by every
// slice .cpp, defined once in graph.cpp. Coarser than one-per-file (avoids ~60 near-empty categories
// for small files) but finer than one blanket category (keeps independent toggling per domain via
// QLoggingCategory::setFilterRules). lcGraph covers graph.cpp itself (the facade's own small file,
// distinct from the core/ slice). lcMatrix (src/matrix.cpp, unrelated file) is deliberately not
// reused here to avoid confusion with lcGraphMatrices (src/graph/matrices/).
Q_DECLARE_LOGGING_CATEGORY(lcGraph)
Q_DECLARE_LOGGING_CATEGORY(lcGraphCore)
Q_DECLARE_LOGGING_CATEGORY(lcStorage)
Q_DECLARE_LOGGING_CATEGORY(lcCentrality)
Q_DECLARE_LOGGING_CATEGORY(lcClustering)
Q_DECLARE_LOGGING_CATEGORY(lcDistances)
Q_DECLARE_LOGGING_CATEGORY(lcProminence)
Q_DECLARE_LOGGING_CATEGORY(lcReachability)
Q_DECLARE_LOGGING_CATEGORY(lcSimilarity)
Q_DECLARE_LOGGING_CATEGORY(lcLayouts)
Q_DECLARE_LOGGING_CATEGORY(lcGenerators)
Q_DECLARE_LOGGING_CATEGORY(lcGraphMatrices)
Q_DECLARE_LOGGING_CATEGORY(lcCohesion)
Q_DECLARE_LOGGING_CATEGORY(lcReporting)
Q_DECLARE_LOGGING_CATEGORY(lcFilters)
Q_DECLARE_LOGGING_CATEGORY(lcRelations)
Q_DECLARE_LOGGING_CATEGORY(lcGraphCrawler)
Q_DECLARE_LOGGING_CATEGORY(lcGraphUI)
Q_DECLARE_LOGGING_CATEGORY(lcGraphIO)

class QDateTime;
class QPointF;
class QNetworkReply;
class QUrl;
class QAbstractSeries;
class QAbstractAxis;

using namespace std;

SOCNETV_USE_NAMESPACE
class Chart;

typedef QList<GraphVertex *> VList;
typedef QHash<QString, int> H_StrToInt;
typedef QHash<int, int> H_Int;
typedef QHash<qreal, int> H_f_i;
typedef QPair<qreal, bool> pair_f_b;
typedef QPair<int, pair_f_b> pair_i_fb;
typedef QMultiHash<int, pair_i_fb> H_edges;
typedef QHash<QString, bool> H_StrToBool;
typedef QList<int> L_int;
typedef QList<int> V_int;
typedef QList<QString> V_str;

/// What an exporter (Graph::saveTo*Format()) may be asked for besides the file name. An exporter reads
/// the fields it uses and ignores the rest; the network name and the canvas size come from the graph.
struct ExportOptions
{
    bool saveEdgeWeights = true;      ///< Adjacency: write the weights, not 1 for every tie
    bool saveZeroWeightEdges = false; ///< GraphML: write the edges of weight 0
};

/**
 * @brief The Graph class
 * This is the main class for a Graph, used in conjuction with GraphVertex, Parser and Matrix objects.
 *   Graph class methods are the interface to various analysis algorithms
 *   GraphVertex class holds each vertex data (colors, strings, statistics, etc)
 *   Matrix class holds the adjacency matrix of the network.
 *   Parser class loads files of networks.
 */
class Graph : public QObject
{
    Q_OBJECT
    QThread file_parserThread;
    QThread webcrawlerThread;

    friend class DistanceEngine;

public slots:
    // ============================================================================
    // LEGACY/INTERNAL (UI / IO WIRING)
    // ----------------------------------------------------------------------------
    // NOTE (WS2/F0):
    // Slots are part of Graph's coordinator role (signals/threads/UI wiring).
    // Engines/services should not depend on these directly.
    // ============================================================================

    int relationCurrent();

    QString relationCurrentName() const;

    void relationCurrentRename(const QString &newName);
    void relationCurrentRename(const QString &newName, const bool &signalMW);

    /** Slots to signals from Parser */
    void vertexCreate(const int &number,
                      const int &size,
                      const QString &color,
                      const QString &numColor,
                      const int &numSize,
                      const QString &label,
                      const QString &labelColor,
                      const int &labelSize,
                      const QPointF &p,
                      const QString &shape,
                      const QString &iconPath = QString(),
                      const bool &signalMW = false,
                      const QHash<QString, QString> &customAttributes = QHash<QString, QString>());

    void graphFileLoaded(const int &fileType,
                         const QString &fName = QString(),
                         const QString &netName = QString(),
                         const int &totalNodes = 0,
                         const int &totalLinks = 0,
                         const int &edgeDirType = 0,
                         const qint64 &elapsedTime = 0,
                         const QString &message = QString());

    void vertexRemoveDummyNode(int);

    void graphLoadedTerminateParserThreads(QString reason);

    void setSelectionChanged(const QList<int> selectedVertices,
                             const QList<SelectedEdge> selectedEdges);

    void graphClickedEmptySpace(const QPointF &p);

    /** Slots to signals from GraphicsWidget and Parser*/
    bool edgeCreate(const int &v1, const int &v2, const qreal &weight,
                    const QString &color,
                    const int &type = 0,
                    const bool &drawArrows = true, const bool &bezier = false,
                    const QString &label = QString(),
                    const bool &signalMW = true,
                    const QHash<QString,QString> &edgeCustomAttributes =
                        QHash<QString,QString>());

    void edgeCreateWebCrawler(const int &source, const int &target);

    // helper vertexCreate functions
    void vertexCreateAtPos(const QPointF &p);

    void vertexCreateAtPosRandom(const bool &signalMW = false);

    void vertexCreateAtPosRandomWithLabel(const int &i,
                                          const QString &label,
                                          const bool &signalMW = false);

    /** Slots to signals from MainWindow */

    void relationSet(int relNum = RAND_MAX, const bool &updateUI = true);

    void relationNext();

    void relationPrev();

    void canvasSizeSet(const int &width, const int &height);
    void canvasSizeSetQuiet(const qreal &width, const qreal &height);

    double canvasMaxRadius() const;

    qreal canvasMinDimension() const;

    double canvasVisibleX(const double &x) const;

    double canvasVisibleY(const double &y) const;

    double canvasRandomX() const;

    double canvasRandomY() const;

    void vertexIsolatedAllToggle(const bool &toggle);

    void vertexClickedSet(const int &v, const QPointF &p);

    void edgeClickedSet(const int &v1, const int &v2, const bool &openMenu = false);

    void vertexFilterByCentrality(const float threshold,
                                  const bool overThreshold,
                                  const IndexType centralityIndex);

    void vertexFilterByEgoNetwork(const int v1, const int depth = 1);
    void vertexFilterBySelection(const QList<int> &selectedVertices);
    void vertexFilterByAttribute(const FilterCondition &cond);
    void edgeFilterByAttribute(const FilterCondition &cond);
    void vertexFilterRestoreAll();
    void vertexFilterRemoveAt(int stackIndex);
    QList<FilterSpec> filterSpecList() const;
    bool visibilityHistoryEmpty() const;

    void vertexFilterByQuery(const GraphQuery &query);
    void edgeFilterByQuery(const GraphQuery &query);

    void edgeFilterByWeight(const qreal, const bool);
    void edgeFilterReset();

    void edgeFilterUnilateral(const bool &toggle);

    Graph *subgraphExtract(const QString &name,
                           const bool &includeCustomAttributes = true);

    Graph *subgraphExtractFromSelection(const QString &name,
                                        const bool &includeCustomAttributes = true);

    void startWebCrawler(
        const QUrl &startUrl,
        const QStringList &urlPatternsIncluded,
        const QStringList &urlPatternsExcluded,
        const QStringList &linkClasses,
        const int &maxNodes,
        const int &maxLinksPerPage,
        const bool &intLinks,
        const bool &childLinks,
        const bool &parentLinks,
        const bool &selfLinks,
        const bool &extLinksIncluded,
        const bool &extLinksCrawl,
        const bool &socialLinks,
        const bool &delayedRequests);

    void slotHandleCrawlerRequestReply();
    void webSpider();

    void slotCancelComputation();

    QString htmlEscaped(QString str) const;

signals:

    void signalWebCrawlParse(QNetworkReply *reply);

    // ============================================================================
    // LEGACY/INTERNAL (UI SIGNAL SURFACE)
    // ----------------------------------------------------------------------------
    // NOTE (WS2/F0): Signals are a UI orchestration mechanism. Engines/services
    // must not emit/call UI-facing behavior directly.
    // ============================================================================

    /** Signals to MainWindow */

    void signalNetworkManagerRequest(const QUrl &currentUrl, const NetworkRequestType &type);

    void signalGraphSavedStatus(const int &status);

    void signalGraphModified(const bool &undirected,
                             const int &vertices,
                             const int &edges,
                             const qreal &density,
                             const bool &notSaved = true);

    void signalGraphLoaded(const int &fileType,
                           const QString &fileName = QString(),
                           const QString &netName = QString(),
                           const int &totalNodes = 0,
                           const int &totalLinks = 0,
                           const qreal &density = 0,
                           const qint64 &elapsedTime = 0,
                           const QString &message = QString());

    void statusMessage(const QString &message);

    void signalDatasetDescription(QString);

    void signalNodeClickedInfo(const int &number = 0,
                               const QPointF &p = QPointF(),
                               const QString &label = QString(),
                               const int &inDegree = 0,
                               const int &outDegree = 0);

    void signalEdgeClicked(const MyEdge &edge = MyEdge(), const bool &openMenu = false);

    void signalRelationAddToMW(const QString &newRelation);

    void signalRelationsClear();

    void signalRelationRenamedToMW(const QString &newRelName);

    void signalRelationChangedToGW(int);

    void signalRelationChangedToMW(const int &relIndex = RAND_MAX);

    void signalGraphDirectedChanged(const bool &directed);

    void signalSelectionChanged(const int &selectedVertices,
                                const int &selectedEdges);

    void signalPromininenceDistributionChartUpdate(QAbstractSeries *series,
                                                   QAbstractAxis *axisX = Q_NULLPTR,
                                                   const qreal &min = 0,
                                                   const qreal &max = 0,
                                                   QAbstractAxis *axisY = Q_NULLPTR,
                                                   const qreal &minF = 0,
                                                   const qreal &maxF = 0);

    /** Signals to GraphicsWidget */
    void signalDrawNode(const QPointF &p,
                        const int &num,
                        const int &size,
                        const QString &nodeShape,
                        const QString &nodeIconPath,
                        const QString &nodeColor,
                        const QString &numberColor, const int &numSize,
                        const int &numDistance,
                        const QString &label,
                        const QString &labelColor, const int &labelSize,
                        const int &labelDistance);

    // signal to GW to erase a node
    void signalRemoveNode(int);

    /** Text notes (#22): to GW to draw, change or erase one */
    void signalNoteDraw(const int &id, const QString &text, const QPointF &pos, const int &fontSize, const QString &color);
    void signalNoteUpdate(const int &id, const QString &text, const QPointF &pos, const int &fontSize, const QString &color);
    void signalNoteRemove(const int &id);
    /** A network with text notes was saved in a format that cannot hold them (#22): how many notes were left out */
    void signalNotesNotSaved(const int &count, const int &fileType);

    // signal GW to draw an edge
    void signalDrawEdge(const int &v1,
                        const int &v2,
                        const qreal &weight,
                        const QString &label = "",
                        const QString &color = "black",
                        const int &type = 0,
                        const bool &drawArrows = true,
                        const bool &bezier = false,
                        const bool &weightNumbers = false);

    // signal to GW
    void signalRemoveEdge(const int &v1, const int &v2, const bool &removeReverse);

    void signalSetEdgeVisibility(const int &relation,
                                 const int &source,
                                 const int &target,
                                 const bool &toggle,
                                 const bool &preserveReverseEdge = false,
                                 const int &edgeWeight = 1,
                                 const int &reverseEdgeWeight = 1); // The last two are used only if we need to draw the edge

    // Bulk counterpart of signalSetEdgeVisibility (WS3 M2): a whole-graph operation like a
    // relation switch crosses to the GUI thread as one queued dispatch instead of one per edge.
    void signalSetEdgesVisibilityBatch(const QList<EdgeVisibilityChange> &changes);

    void setVertexVisibility(const int &number, const bool &toggle);

    void setNodePos(const int &, const qreal &, const qreal &);

    void signalLayoutFinished();

    void signalNodesFound(const QList<int> foundList);

    void setNodeSize(const int &v, const int &size);

    void setNodeShape(const int &v, const QString &shape, const QString &iconPath = QString());

    void setNodeColor(const int &v, const QString &color);

    void setNodeLabel(const int &v, const QString &label);

    void setNodeNumberColor(const int &v, const QString &color);

    void setNodeNumberSize(const int &v, const int &size);

    void setNodeNumberDistance(const int &v, const int &distance);

    void setNodeLabelSize(const int &v, const int &size);

    void setNodeLabelColor(const int &v, const QString &color);

    void setNodeLabelDistance(const int &v, const int &distance);

    void setEdgeWeight(const int &v1, const int &v2, const qreal &weight);
    void signalEdgeType(const int &v1,
                        const int &v2,
                        const int &type);
    void setEdgeColor(const int &v1,
                      const int &v2,
                      const QString &color);
    void setEdgeLabel(const int &v1,
                      const int &v2,
                      const QString &label);
    void addGuideCircle(const double &, const double &, const double &);
    void addGuideHLine(const double &y0);

public:
    // ============================================================================
    // GRAPH FACADE CONTRACT (WS2 / F0)
    // ----------------------------------------------------------------------------
    // This section defines the *supported* API surface that UI and CLI code may
    // call going forward.
    //
    // Rules:
    // - New UI features MUST use only the "FACADE API (SUPPORTED)" surface.
    // - Engines/services MUST NOT call UI-oriented slots/signals.
    // - Anything explicitly marked LEGACY/INTERNAL is not allowed for new code,
    //   even if it remains public for historical reasons.
    //
    // ============================================================================

    enum ModStatus
    {
        NewNet = -1,
        SavedUnchanged = 0,
        MinorOptions = 1,
        VertexMetadata = 2,
        EdgeMetadata = 3,
        VertexPositions = 4,
        Notes = 5, ///< a text note was added, changed, moved or removed: unsaved, but no computation is invalidated
        MajorChanges = 10,
        VertexCount = 11,
        EdgeCount = 12,
        VertexEdgeCount = 13,
    };

    // Linkage methods for graphClusteringHierarchical() - how the distance from a newly
    // merged cluster to each remaining cluster is derived from the two prior distances.
    enum Clustering
    {
        // Single-link/"minimum"/"connectedness": distance to the nearest member of the
        // merged cluster, i.e. min(dist to old cluster A, dist to old cluster B).
        Single_Linkage = 0,
        // Complete-link/"maximum"/"diameter": distance to the farthest member of the
        // merged cluster, i.e. max(dist to old cluster A, dist to old cluster B).
        Complete_Linkage = 1,
        // Average-link, WPGMA (Weighted Pair Group Method with Arithmetic mean - the
        // "weighted" here refers to the algorithm's own historical name, not to weighting
        // by cluster size): unweighted mean of the two prior cluster distances, (dA+dB)/2.
        // Matches true UPGMA only when the two merging clusters happen to be equal-sized.
        Average_Linkage = 2,
        // Average-link, UPGMA (Unweighted Pair Group Method with Arithmetic mean - despite
        // the name, this is the one that size-weights): mean of the two prior cluster
        // distances weighted by each old cluster's member count, equivalent to averaging
        // every raw pairwise distance between the two merging clusters.
        Average_Linkage_UPGMA = 3,
    };

    // --------------------------------------------------------------------------
    // FACADE API (SUPPORTED): Visibility snapshot for non-destructive filtering.
    // Used by the filter system to save/restore vertex and edge visibility state.
    // Stored as a stack to support future undo/redo.
    // --------------------------------------------------------------------------
    struct GraphVisibilitySnapshot
    {
        QHash<int, bool> nodeVisible;            // vertex number  → was enabled
        QHash<QPair<int, int>, bool> arcVisible; // (source,target)→ was visible
        bool active = false;                     // true when this snapshot holds real data
        FilterSpec spec;                         // replay descriptor for arbitrary chip removal
    };

    /* INIT AND CLEAR*/
    // --------------------------------------------------------------------------
    // FACADE API (SUPPORTED): Lifecycle
    // --------------------------------------------------------------------------
    Graph(const int &reserveVerticesSize = 5000, const int &reserveEdgesPerVertexSize = 500);
    ~Graph();

    QThread *getThread() const;
    void moveToThreadFacade(QThread *thread);

    void clear(const QString &reason = "");

    /*FILES (READ AND WRITE)*/
    // --------------------------------------------------------------------------
    // FACADE API (SUPPORTED): File identity / load-save
    // --------------------------------------------------------------------------

    QString getFileName() const;

    void setFileName(const QString &fileName);

    QString getName() const;

    void setName(const QString &graphName);

    bool isSaved() const;

    bool isLoaded() const;

    int getFileFormat() const;

    void setFileFormat(const int &fileFormat);

    bool isFileFormatExportSupported(const int &fileFormat) const;

    /// The FileType of every format saveToFile() has an exporter for.
    static QList<int> exportableFileTypes();

    void setModStatus(const int &graphNewStatus, const bool &signalMW = true);

    bool isModified() const;

    /// Options and files for the next loadFile() of a FileType::GDELT_GKG network.
    void gdeltOptionsSet(const GdeltGkg::Options &options) { m_gdeltOptions = options; }
    /// Options and files for the next loadFile() of a FileType::GDELT_EVENTS network.
    void gdeltEventOptionsSet(const GdeltEvents::Options &options) { m_gdeltEventOptions = options; }
    /// Stops a running GDELT build after the file it is reading. Safe from any thread.
    void gdeltBuildCancel();

    void loadFile(const QString fileName,
                  const QString codecName,
                  const int format,
                  const QString delimiter = QString(),
                  const int sm_two_mode = 1,
                  const bool sm_has_labels = false);

    void saveToFile(const QString &fileName,
                    const int &fileType,
                    const bool &saveEdgeWeights = true,
                    const bool &saveZeroWeightEdges = false);

    // Every saveTo*Format() takes the same arguments, so saveToFile() can call them uniformly.
    using ExportFunction = bool (Graph::*)(const QString &, const ExportOptions &);
    static const QList<QPair<int, ExportFunction>> &exporterTable();
    static ExportFunction exporterFor(int fileType);
    bool saveToPajekFormat(const QString &fileName, const ExportOptions &options = ExportOptions());

    bool saveToAdjacencyFormat(const QString &fileName, const ExportOptions &options = ExportOptions());

    bool saveToGraphMLFormat(const QString &fileName, const ExportOptions &options = ExportOptions());

    bool saveToDotFormat(const QString &fileName, const ExportOptions &options = ExportOptions());

    bool saveToGMLFormat(const QString &fileName, const ExportOptions &options = ExportOptions());

    bool saveToUCINETDLFormat(const QString &fileName, const ExportOptions &options = ExportOptions());

    bool saveToEdgeListWeightedFormat(const QString &fileName, const ExportOptions &options = ExportOptions());

    bool saveToEdgeListSimpleFormat(const QString &fileName, const ExportOptions &options = ExportOptions());

    QString graphMatrixTypeToString(const int &matrixType) const;

    int graphMatrixStrToType(const QString &matrix) const;

    QString graphMetricTypeToString(const int &metricType) const;

    int graphMetricStrToType(const QString &metricStr) const;

    QString graphClusteringMethodTypeToString(const int &methodType) const;

    int graphClusteringMethodStrToType(const QString &method) const;

    /* RELATIONS */
    // --------------------------------------------------------------------------
    // FACADE API (SUPPORTED): Relations
    // --------------------------------------------------------------------------

    int relations();

    void relationsClear();

    void relationAdd(const QString &relName, const bool &changeRelation = false);

    /* VERTICES */
    // --------------------------------------------------------------------------
    // FACADE API (SUPPORTED): Vertex queries + edits
    // --------------------------------------------------------------------------

    int vertexIndexByNumber(int v) const;
    // LEGACY/INTERNAL (ENGINE SUPPORT):
    // Access a vertex by internal storage index (vpos result).
    // No bounds checks: preserves existing behavior of direct m_graph[idx] usage.
    GraphVertex *vertexAtIndex(int idx);
    const GraphVertex *vertexAtIndex(int idx) const;

    VList::const_iterator verticesBegin() const;
    VList::const_iterator verticesEnd() const;

    int vertexNumberMax();

    int vertexNumberMin();

    int vertexDegreeOut(int);

    int vertexDegreeIn(int);

    QList<int> vertexReciprocalNeighborsList(const int &v1);
    QSet<int> vertexReciprocalNeighborsSet(const int &v1);
    QSet<int> vertexOutNeighborsSet(const int &v1, const bool includeInEdges = false);
    
    bool vertexIsolated(const int &v1) const;

    bool vertexExists(const int &v1);
    int vertexIndexIfExists(const int &v1);

    bool vertexExists(const QString &label);
    int vertexIndexIfExists(const QString &label);

    bool vertexFindByNumber(const QStringList &numList);

    bool vertexFindByLabel(const QStringList &labelList);

    bool vertexFindByIndexScore(const int &index,
                                const QStringList &thresholds,
                                const bool &considerWeights,
                                const bool &inverseWeights = false,
                                const bool &dropIsolates = false);

    void vertexRemove(const int &v1);

    void vertexSizeInit(const int);

    void vertexSizeSet(const int &v, const int &newsize);

    int vertexSize(const int &v) const;

    void vertexShapeSetDefault(const QString, const QString &iconPath = QString());

    void vertexShapeSet(const int &v, const QString &shape, const QString &iconPath = QString());

    QString vertexShape(const int &v);

    QString vertexShapeIconPath(const int &v);

    bool graphHasVertexCustomIcons() const;

    QStringList graphHasVertexCustomAttributes() const;

    void vertexColorInit(const QString &color);

    void vertexColorSet(const int &v, const QString &color);

    QColor vertexColor(const int &v) const;

    void vertexNumberColorInit(const QString &color);

    void vertexNumberColorSet(const int &v = 0, const QString &color = "#000000");

    void vertexNumberSizeInit(const int &size);

    void vertexNumberSizeSet(const int &v, const int &newsize);

    void vertexNumberDistanceInit(const int &distance);

    void vertexNumberDistanceSet(const int &v, const int &newDistance);

    void vertexLabelSet(const int &v, const QString &label);

    QString vertexLabel(const int &v) const;

    void vertexLabelsVisibilitySet(bool toggle);

    void vertexLabelSizeInit(int newSize);

    void vertexLabelSizeSet(const int &v, const int &labelSize);

    void vertexLabelColorInit(QString color);

    void vertexLabelColorSet(const int &v1, const QString &color);

    void vertexLabelDistanceInit(const int &distance);

    void vertexLabelDistanceSet(const int &v, const int &newDistance);

    void vertexLabelDistanceAllSet(const int &newDistance);

    void vertexCustomAttributesSet(const int &v1, const QHash<QString, QString> &customAttributes);

    void vertexCustomAttributeSet(const int &v1, const QString &key, const QString &value);

    void vertexCustomAttributeRemove(const int &v1, const QString &key);

    QHash<QString, QString> vertexCustomAttributes(const int &v1) const;

    int vertexAttributesImport(const QStringList &headers,
                               const QVector<QStringList> &rows,
                               int idColumn,
                               bool matchByLabel);

    void vertexPosSet(const int &v, const int &x, const int &y);

    QPointF vertexPos(const int &v1) const;

    int vertexClicked() const;

    int vertices(const bool &dropIsolates = false, const bool &countAll = false, const bool &recount = false);

    int vertexEdgesOutbound(int i);

    int vertexEdgesInbound(int i);

    int verticesWithOutboundEdges();

    int verticesWithInboundEdges();

    int verticesWithReciprocalEdges();

    QList<int> verticesListIsolated();

    QList<int> verticesList();

    QSet<int> verticesSet();

    void verticesCreateSubgraph(QList<int> vList,
                                const int &type = SUBGRAPH_CLIQUE,
                                const int &center = 0);

    // Regression/testing helper: access a vertex object by its number.
    // Returns nullptr if not found.
    GraphVertex *vertexPtr(const int v);

    /* EDGES */
    // --------------------------------------------------------------------------
    // FACADE API (SUPPORTED): Edge queries + edits
    // --------------------------------------------------------------------------

    int edgesEnabled();

    MyEdge edgeClicked();

    qreal edgeExists(const int &v1,
                     const int &v2,
                     const bool &checkReciprocal = false);

    qreal edgeExistsVirtual(const int &v1, const int &v2);

    void edgeOutboundStatusSet(const int &source,
                               const int &target,
                               const bool &toggle = false);

    void edgeInboundStatusSet(const int &target,
                              const int &source,
                              const bool &toggle = false);

    // Plain (non-signal) relay points for GraphVertex, a QtCore-only value class holding a
    // Graph* rather than a QObject connection (WS3 M2). Each just emits the corresponding
    // signal below - this is what lets GraphVertex notify the UI layer without being a
    // QObject itself.
    void notifyEdgeVisibilityChanged(const int &relation, const int &source, const int &target,
                                     const bool &toggle, const bool &preserveReverseEdge = false,
                                     const int &edgeWeight = 1, const int &reverseEdgeWeight = 1);
    void notifyEdgesVisibilityBatch(const QList<EdgeVisibilityChange> &changes);

    void edgeRemove(const int &v1,
                    const int &v2,
                    const bool &removeReverse = false);

    void edgeRemoveSelected(SelectedEdge &selectedEdge,
                            const bool &removeReverse);

    void edgeRemoveSelectedAll();

    bool edgeSymmetric(const int &v1, const int &v2);

    void edgeTypeSet(const int &v1,
                     const int &v2,
                     const qreal &w,
                     const int &dirType = EdgeType::Directed);

    void edgeWeightSet(const int &v1,
                       const int &v2,
                       const qreal &w,
                       const bool &undirected = false);

    qreal edgeWeight(const int &v1, const int &v2) const;

    void edgeWeightNumbersVisibilitySet(const bool &toggle);

    void edgeLabelSet(const int &v1, const int &v2, const QString &label);

    QString edgeLabel(const int &v1, const int &v2) const;

    void edgeLabelsVisibilitySet(const bool &toggle);

    void edgeColorInit(const QString &);
    void edgeColorZeroInit(const QString &);  // #30: configurable zero-weight edge color
    void showZeroWeightEdgesSet(const bool &toggle); // #30: show/hide zero-weight edges

    void edgeColorSet(const int &v1, const int &v2, const QString &color);

    QString edgeColor(const int &v1, const int &v2);

    bool edgeColorAllSet(const QString &color, const int &threshold = RAND_MAX);

    void edgeCustomAttributesSet(const int &v1, const int &v2, const QHash<QString,QString> &attrs);

    QHash<QString,QString> edgeCustomAttributes(const int &v1, const int &v2) const;

    int edgeAttributesImport(const QStringList &headers,
                             const QVector<QStringList> &rows,
                             int srcColumn,
                             int tgtColumn);

    QStringList graphHasEdgeCustomAttributes() const;

    /* GRAPH methods */
    // --------------------------------------------------------------------------
    // FACADE API (SUPPORTED): Graph facts + settings used by UI/CLI
    // --------------------------------------------------------------------------

    bool isEmpty() const;

    QList<int> getSelectedVertices() const;

    int getSelectedVerticesCount() const;

    int getSelectedVerticesMin() const;

    int getSelectedVerticesMax() const;

    QList<SelectedEdge> getSelectedEdges() const;

    int getSelectedEdgesCount() const;

    int getGeodesicsCount();

    qreal graphDensity();

    bool isWeighted();
    bool isAnyRelationWeighted();
    bool hasNegativeWeight();

    void setWeighted(const bool &toggle = true);

    qreal graphReciprocity();

    // Cached alongside graphReciprocity() (a single call computes all of these); dyad reciprocity
    // is a distinct pair-level ratio from the tie-level arc ratio graphReciprocity() itself
    // returns - both are meaningful, independently reported quantities (see writeReciprocity()).
    qreal graphReciprocityDyad() const;
    int graphReciprocityTiesReciprocated() const;
    int graphReciprocityTiesTotal() const;
    int graphReciprocityPairsReciprocated() const;
    int graphReciprocityPairsTotal() const;

    bool isSymmetric();

    void setSymmetric();

    void addRelationSymmetricStrongTies(const bool &allRelations = false);

    void relationAddCocitation();

    void graphDichotomization(const qreal threshold);

    void setDirected(const bool &toggle = true, const bool &signalMW = true);

    void setUndirected(const bool &toggle = true, const bool &signalMW = true);

    bool isDirected();

    bool isUndirected();

    bool isConnected();

    bool isConnectedCached() const;

    int graphWeaklyConnectedComponents();

    int graphWeaklyConnectedComponentsCached() const;

    int graphStronglyConnectedComponents();

    int graphStronglyConnectedComponentsCached() const;

    const QHash<int,int> &vertexComponentId() const { return m_vertexComponentId; }

    // Strongly connected component id (1-based) per vertex number; filled by
    // graphStronglyConnectedComponents().
    const QHash<int,int> &vertexStrongComponentId() const { return m_vertexStrongComponentId; }

    // --------------------------------------------------------------------------
    // FACADE API (SUPPORTED): Vertex connectivity (Menger's theorem via max-flow, #7).
    // --------------------------------------------------------------------------
    enum class NodeConnectivityStatus
    {
        Ok,       // value holds the local vertex connectivity (>=0; 0 means unreachable)
        Adjacent, // source and target are directly connected by an edge - no finite vertex
                  // cut exists (Menger's theorem requires non-adjacency); value is meaningless
        Invalid   // source/target don't exist, or source == target
    };

    struct NodeConnectivityResult
    {
        NodeConnectivityStatus status = NodeConnectivityStatus::Invalid;
        int value = 0;
    };

    NodeConnectivityResult graphNodeConnectivity(int source, int target, bool respectDirection);

    enum class GraphConnectivityStatus
    {
        Ok,       // value holds kappa(G), the true minimum over every pair actually tested
        Canceled  // value holds the best (lowest) local connectivity found among pairs tested
                  // before cancellation - a valid upper bound on kappa(G), not necessarily exact
    };

    struct GraphConnectivityResult
    {
        GraphConnectivityStatus status = GraphConnectivityStatus::Ok;
        int value = 0;
    };

    GraphConnectivityResult graphConnectivity(bool respectDirection);
    GraphConnectivityResult graphConnectivityNaive(bool respectDirection);

    // WS6.7: read-only-by-convention accessors for kernel_matrix_v8's golden coverage.
    // Non-const because Matrix::item()/rows()/cols() are themselves non-const throughout.
    Matrix &matrixAdjacency() { return AM; }
    Matrix &matrixAdjacencyInverse() { return invAM; }
    Matrix &matrixDistances() { return DM; }
    Matrix &matrixShortestPaths() { return SIGMA; }
    Matrix &matrixReachability() { return XRM; }
    Matrix &matrixWalks() { return XM; }
    Matrix &matrixTotalWalks() { return XSM; }
    Matrix &matrixCliqueCoMembership() { return CLQM; }
    Matrix &matrixSignedPN() { return PNM; }

    void createMatrixAdjacency(const bool dropIsolates = false,
                               const bool considerWeights = true,
                               const bool inverseWeights = false,
                               const bool symmetrize = false);

    bool createMatrixAdjacencyInverse(const QString &method = "lu");

    void createMatrixSignedPN(const bool dropIsolates = false);

    void createMatrixSimilarityMatching(Matrix &AM,
                                        Matrix &SEM,
                                        const int &measure = METRIC_SIMPLE_MATCHING,
                                        const QString &varLocation = "Rows",
                                        const bool &diagonal = false,
                                        const bool &considerWeights = true);

    void createMatrixSimilarityPearson(Matrix &AM,
                                       Matrix &PCC,
                                       const QString &varLocation = "Rows",
                                       const bool &diagonal = false);

    void createMatrixDissimilarities(Matrix &INPUT_MATRIX,
                                     Matrix &DSM,
                                     const int &metric,
                                     const QString &varLocation,
                                     const bool &diagonal,
                                     const bool &considerWeights);

    /* REPORT EXPORTS */
    void setReportsDataDir(const QString &reportsDir);
    void setReportsRealNumberPrecision(const int &precision);
    void setReportsLabelLength(const int &length);
    void setReportsChartType(const int &type);
    void setReportsOutputFormat(const int &format);

    void writeDataSetToFile(const QString dir, const QString);

    void writeMatrixAdjacencyTo(QTextStream &os,
                                const bool &saveEdgeWeights = true);

    bool writeReciprocity(const QString fileName,
                          const bool considerWeights = false,
                          const int &format = ReportFormat::Html);

    bool writeMatrix(const QString &fileName,
                     const int &matrix = MATRIX_ADJACENCY,
                     const bool &considerWeights = true,
                     const bool &inverseWeights = false,
                     const bool &dropIsolates = false,
                     const QString &varLocation = "Rows",
                     const bool &simpler = false,
                     const int &format = ReportFormat::Html,
                     const bool &allowNegativeWeights = false);

    void writeMatrixHTMLTable(QTextStream &outText, Matrix &M,
                              const bool &markDiag = true,
                              const bool &plain = false,
                              const bool &printInfinity = true,
                              const bool &dropIsolates = false);

    void writeMatrixCSVTable(QTextStream &outText, Matrix &M,
                             const bool &printInfinity = true,
                             const bool &dropIsolates = false);

    bool writeMatrixAdjacency(const QString fileName,
                              const bool &markDiag = true,
                              const int &format = ReportFormat::Html);

    void writeMatrixAdjacencyPlot(const QString fileName,
                                  const bool &simpler = false);

    bool writeMatrixDissimilarities(const QString fileName,
                                    const QString &metricStr,
                                    const QString &varLocation,
                                    const bool &diagonal,
                                    const bool &considerWeights,
                                    const int &format = ReportFormat::Html);

    bool writeMatrixSimilarityMatching(const QString fileName,
                                       const QString &measure = "Simple",
                                       const QString &matrix = "adjacency",
                                       const QString &varLocation = "rows",
                                       const bool &diagonal = false,
                                       const bool &considerWeights = true,
                                       const int &format = ReportFormat::Html);

    bool writeMatrixSimilarityPearson(const QString fileName,
                                      const bool considerWeights,
                                      const QString &matrix = "adjacency",
                                      const QString &varLocation = "rows",
                                      const bool &diagonal = false,
                                      const int &format = ReportFormat::Html);

    bool writeEccentricity(const QString fileName,
                           const bool considerWeights = false,
                           const bool inverseWeights = false,
                           const bool dropIsolates = false,
                           const int &format = ReportFormat::Html);

    //   friend QTextStream& operator <<  (QTextStream& os, Graph& m);

    // Shared per-node score-table renderer for the centrality/prestige and (WS16 Step 3)
    // Reciprocity/Clustering Coefficient/Eccentricity report families. "Node" and "Label"
    // columns are fixed; dataColumnHeaders supplies the rest, in order. rowValues returns
    // that row's already-computed scores, in the same order as dataColumnHeaders - a value
    // equal to RAND_MAX renders as the infinity glyph, matching writeMatrixHTMLTable/
    // writeMatrixCSVTable's existing sentinel convention. isBlanked (optional; null means
    // "never blank", matching writeCentralityEigenvector's existing behaviour) decides
    // whether a row's data columns are replaced with a placeholder - e.g. dropped isolates -
    // preserving each report's current isolate-handling exactly rather than unifying it.
    // isSkipped (optional) omits the row entirely - distinct from isBlanked - matching
    // writeEccentricity()'s existing "don't print disabled nodes at all" behaviour.
    void writeScoreTableHTML(QTextStream &outText,
                             const QStringList &dataColumnHeaders,
                             const std::function<QVector<qreal>(GraphVertex *)> &rowValues,
                             const std::function<bool(GraphVertex *)> &isBlanked = nullptr,
                             const std::function<bool(GraphVertex *)> &isSkipped = nullptr);

    void writeScoreTableCSV(QTextStream &outText,
                            const QStringList &dataColumnHeaders,
                            const std::function<QVector<qreal>(GraphVertex *)> &rowValues,
                            const std::function<bool(GraphVertex *)> &isBlanked = nullptr,
                            const std::function<bool(GraphVertex *)> &isSkipped = nullptr);

    bool writeCentralityDegree(const QString,
                               const bool weights,
                               const bool dropIsolates,
                               const int &format = ReportFormat::Html);

    bool writeCentralitySignedDegree(const QString,
                                     const bool weights,
                                     const bool dropIsolates,
                                     const int &format = ReportFormat::Html);

    bool writeCentralityCloseness(const QString,
                                  const bool weights,
                                  const bool inverseWeights,
                                  const bool dropIsolates,
                                  const int &format = ReportFormat::Html);

    bool writeCentralityClosenessInfluenceRange(const QString,
                                                const bool weights,
                                                const bool inverseWeights,
                                                const bool dropIsolates,
                                                const int &format = ReportFormat::Html);

    bool writeCentralityBetweenness(const QString,
                                    const bool weights,
                                    const bool inverseWeights,
                                    const bool dropIsolates,
                                    const int &format = ReportFormat::Html);

    bool writeCentralityPower(const QString,
                              const bool weigths,
                              const bool inverseWeights,
                              const bool dropIsolates,
                              const int &format = ReportFormat::Html);

    bool writeCentralityStress(const QString,
                               const bool weigths,
                               const bool inverseWeights,
                               const bool dropIsolates,
                               const int &format = ReportFormat::Html);

    bool writeCentralityEccentricity(const QString,
                                     const bool weigths,
                                     const bool inverseWeights,
                                     const bool dropIsolates,
                                     const int &format = ReportFormat::Html);

    bool writeCentralityInformation(const QString,
                                    const bool weigths,
                                    const bool inverseWeights,
                                    const int &format = ReportFormat::Html);

    bool writeCentralityEigenvector(const QString,
                                    const bool &weigths = true,
                                    const bool &inverseWeights = false,
                                    const bool &dropIsolates = false,
                                    const int &format = ReportFormat::Html);

    bool writeCentralityKatz(const QString,
                             const qreal &alpha,
                             const bool &weigths = false,
                             const bool &inverseWeights = false,
                             const bool &dropIsolates = false,
                             const int &format = ReportFormat::Html);

    bool writeCentralityBonacich(const QString,
                                 const qreal &alpha,
                                 const qreal &beta,
                                 const bool &weigths = false,
                                 const bool &inverseWeights = false,
                                 const bool &dropIsolates = false,
                                 const int &format = ReportFormat::Html);

    bool writeCentralityPN(const QString,
                           const PNMode mode = PNMode::All,
                           const bool &dropIsolates = false,
                           const int &format = ReportFormat::Html);

    bool writePrestigeDegree(const QString, const bool weights,
                             const bool dropIsolates,
                             const int &format = ReportFormat::Html);

    bool writePrestigeProximity(const QString, const bool weights,
                                const bool inverseWeights,
                                const bool dropIsolates,
                                const int &format = ReportFormat::Html);

    bool writePrestigePageRank(const QString, const bool Isolates = false,
                               const int &format = ReportFormat::Html);

    // HTML-only, permanently (WS16 Step 3): produces an equivalence matrix plus a dendrogram,
    // neither of which is a single flat table.
    bool writeClusteringHierarchical(const QString &fileName,
                                     const QString &varLocation,
                                     const QString &matrix = "Adjacency",
                                     const QString &metric = "Manhattan",
                                     const QString &method = "Complete",
                                     const bool &diagonal = false,
                                     const bool &dendrogram = false,
                                     const bool &considerWeights = true,
                                     const bool &inverseWeights = false,
                                     const bool &dropIsolates = false);

    void writeClusteringHierarchicalResultsToStream(QTextStream &outText,
                                                    const int N,
                                                    const bool &dendrogram = false);

    void writeClusteringDendrogramSVG(QTextStream &outText,
                                      const int firstSeq,
                                      const int lastSeq);

    // HTML-only, permanently (WS16 Step 3): writeCliqueCensus() combines 4 heterogeneous
    // sub-tables (clique list, actor-by-clique matrix, actor-by-actor co-membership matrix,
    // and a full hierarchical-clustering dendrogram sub-report) that don't reduce to one
    // flat CSV table.
    bool writeCliqueCensus(const QString &fileName,
                           const bool considerWeights);

    bool writeClusteringCoefficient(const QString, const bool,
                                    const int &format = ReportFormat::Html);

    bool writeTriadCensus(const QString, const bool,
                          const int &format = ReportFormat::Html);

    bool writeStructuralBalance(const QString, const int &format = ReportFormat::Html);

    bool writeCommunities(const QString fileName,
                          const bool &considerWeights = true,
                          const qreal &resolution = 1.0,
                          const bool &storeAttribute = false,
                          const int &format = ReportFormat::Html);

    bool writeClusterizability(const QString, const int &format = ReportFormat::Html);
    bool writeFrustration(const QString, const int &format = ReportFormat::Html);

    /* DISTANCES, CENTRALITIES & PROMINENCE MEASURES */

    int graphConnectednessFull(const bool updateProgress = false);

    bool graphReachable(const int &v1, const int &v2);

    void createMatrixReachability();

    qreal graphDiameter(const bool considerWeights, const bool inverseWeights);

    qreal graphDiameterSigned(const bool inverseWeights);

    qreal graphDiameterCached() const;

    qreal graphSumDistanceCached() const;

    qreal graphGeodesicsCountCached() const;

    qreal graphDistanceGeodesic(const int &v1,
                                const int &v2,
                                const bool &considerWeights = false,
                                const bool &inverseWeights = true);

    qreal graphDistanceGeodesicSigned(const int &v1,
                                      const int &v2,
                                      const bool &inverseWeights = true);

    // WS5 A2: read-only accessors into m_apspDist/m_apspSigma (the flat-matrix APSP storage
    // DistanceEngine populates) for the current relation. Unlike graphDistanceGeodesic() above,
    // these never trigger a recompute - callers are expected to have already run
    // graphDistancesGeodesic() themselves. Returns RAND_MAX / 0 respectively if either vertex
    // number is unknown or nothing has been computed yet for the current relation.
    qreal apspDistance(const int &v1, const int &v2);
    int apspShortestPaths(const int &v1, const int &v2);

    QMap<int, int> graphGeodesicDistanceDistribution(const bool &considerWeights = false,
                                                     const bool &inverseWeights = false);

    bool writeGeodesicDistribution(const QString &fileName,
                                   const bool &considerWeights = false,
                                   const bool &inverseWeights = false);

    QList<int> graphGeodesicShortestPath(const int &v1,
                                         const int &v2,
                                         const bool &considerWeights = false,
                                         const bool &inverseWeights = false);

    qreal graphDistanceGeodesicAverage(const bool considerWeights,
                                       const bool inverseWeights,
                                       const bool dropIsolates);

    qreal graphDistanceGeodesicAverageSigned(const bool inverseWeights,
                                             const bool dropIsolates);

    qreal graphDistanceGeodesicAverageCached() const;

    void graphDistancesGeodesic(const bool &computeCentralities = false,
                                const bool &considerWeights = false,
                                const bool &inverseWeights = true,
                                const bool &dropIsolates = false);

    void graphDistancesGeodesicSigned(const bool &computeCentralities = false,
                                      const bool &inverseWeights = true,
                                      const bool &dropIsolates = false);

    bool graphBellmanFordPotentials(const bool inverseWeights, QVector<qreal> &outPotentials);

    // ============================================================================
    // --- Connectivity bookkeeping ---
    void notConnectedPairsClear();
    void notConnectedPairsInsert(int from, int to);
    int notConnectedPairsSize() const;

    // --- Distance centrality cache flags ---
    // CLI/benchmark helper: allows repeated runs by clearing the computed flags only.
    // Does not modify graph structure or results.
    void resetDistanceCentralityCacheFlags();

    // LEGACY/INTERNAL (ENGINE SUPPORT): cached results written by DistanceEngine
    void setSymmetricCached(bool v);
    bool symmetricCached() const;

    void setConnectedCached(bool v);
    void setDiameterCached(qreal v);

    void resetDistanceAggregates(); // sets avg/sum/geodesics/diameter to 0
    void addToDistanceSum(qreal delta);
    void incGeodesicsCount();
    // Bulk-add n to the geodesics count — used by the post-parallel-loop reduction
    // so each thread contributes its total in one call instead of n individual increments.
    void addGeodesicsCount(int n);
    void setAverageDistanceCached(qreal v);

    bool graphMatrixDistanceGeodesicCreate(const bool &considerWeights = false,
                                           const bool &inverseWeights = false,
                                           const bool &dropIsolates = false,
                                           const bool &allowNegativeWeights = false);

    void graphMatrixShortestPathsCreate(const bool &considerWeights = false,
                                        const bool &inverseWeights = true,
                                        const bool &dropIsolates = false);

    int getProminenceIndexByName(const QString &prominenceIndexName);

    void prominenceDistribution(const int &index,
                                const ChartType &type,
                                const QString &distImageFileName = QString());

    void prominenceDistributionBars(const H_StrToInt &discreteClasses,
                                    const QString &name,
                                    const QString &distImageFileName);

    void prominenceDistributionArea(const H_StrToInt &discreteClasses,
                                    const QString &name,
                                    const QString &distImageFileName);

    void prominenceDistributionSpline(const H_StrToInt &discreteClasses,
                                      const QString &seriesName,
                                      const QString &distImageFileName);

    void centralityDegree(const bool &considerWeights = true,
                          const bool &dropIsolates = false);

    void centralitySignedDegree(const bool &considerWeights = true,
                                const bool &dropIsolates = false);

    void centralityInformation(const bool considerWeights = false,
                               const bool inverseWeights = false);

    void centralityEigenvector(const bool &considerWeights = false,
                               const bool &inverseWeights = false,
                               const bool &dropIsolates = false);

    qreal estimateSpectralRadius(const bool &considerWeights = false,
                                 const bool &inverseWeights = false,
                                 const bool &dropIsolates = false);

    void centralityKatz(const qreal &alpha,
                        const bool &considerWeights = false,
                        const bool &inverseWeights = false,
                        const bool &dropIsolates = false);

    void centralityBonacich(const qreal &alpha,
                            const qreal &beta,
                            const bool &considerWeights = false,
                            const bool &inverseWeights = false,
                            const bool &dropIsolates = false);

    void centralityPN(const PNMode mode = PNMode::All,
                      const bool &dropIsolates = false);

    void centralityClosenessIR(const bool considerWeights = false,
                               const bool inverseWeights = false,
                               const bool dropIsolates = false);

    void prestigeDegree(const bool &considerWeights, const bool &dropIsolates = false);

    void prestigePageRank(const bool &dropIsolates = false);

    void prestigeProximity(const bool considerWeights = false,
                           const bool inverseWeights = false,
                           const bool dropIsolates = false);

    bool isCentralityIndexComputed(const IndexType index) const;

    /* REACHABILITY AND WALKS */

    int walksBetween(int v1, int v2, int length);

    void graphWalksMatrixCreate(const int &N = 0,
                                const int &length = 0,
                                const bool &dropIsolates = false,
                                const bool &considerWeights = false,
                                const bool &inverseWeights = false,
                                const bool &symmetrize = false);

    bool writeMatrixWalks(const QString &fn,
                          const int &length = 0,
                          const bool &simpler = false,
                          const int &format = ReportFormat::Html);

    qreal numberOfTriples(int v1);

    /* CLIQUES, CLUSTERING, TRIADS */
    bool graphCliques();

    void graphCliqueAdd(const QList<int> &clique);

    int graphCliquesOfSize(const int &size);

    bool graphClusteringHierarchical(Matrix &STR_EQUIV,
                                     const QString &varLocation,
                                     const int &metric,
                                     const int &method,
                                     const bool &diagonal = false,
                                     const bool &diagram = false,
                                     const bool &considerWeights = true,
                                     const bool &inverseWeights = false,
                                     const bool &dropIsolates = false);

    // --- Hierarchical clustering results (read-only access for CLI / reports) ---
    // Populated by graphClusteringHierarchical(); keyed by clustering stage/level sequence
    // number (1-based). m_clustersPerSequence[seq] is the full member list of the cluster
    // formed at that stage; m_clusteringLevel[seq-1] is the dissimilarity/distance value at
    // which that merge happened.
    const QMap<int, V_int> &graphClustersPerSequence() const { return m_clustersPerSequence; }
    const QList<qreal> &graphClusteringLevels() const { return m_clusteringLevel; }

    // --- Community detection (Louvain), graph_community_louvain.cpp ---
    bool graphCommunitiesLouvain(const bool &considerWeights = true,
                                 const qreal &resolution = 1.0);

    void graphCommunitiesToAttribute(const QString &key = QStringLiteral("community"));

    qreal graphModularity(const QHash<int, int> &partition,
                          const bool &considerWeights = true,
                          const qreal &resolution = 1.0);

    // Result of the last graphCommunitiesLouvain(): community id (1-based) per vertex number,
    // the number of communities and the modularity of the partition. Empty/0 until it has run,
    // and cleared when the network changes.
    const QHash<int, int> &vertexCommunity() const { return m_vertexCommunity; }
    int graphCommunityCount() const { return m_communityCount; }
    qreal graphCommunitiesModularity() const { return m_graphModularity; }

    // One entry per group of actors that graphClusteringHierarchical() clustered together.
    // A connected network gives one group holding every actor. When the input is a distances
    // matrix with unreachable pairs, each strongly connected group is clustered on its own
    // (distances between groups are infinite) and gets its own entry. firstSeq..lastSeq is the
    // range of merge sequence numbers the group owns; both are 0 for a single-actor group.
    struct ClusteringGroup
    {
        V_int members;
        int firstSeq = 0;
        int lastSeq = 0;
    };
    const QList<ClusteringGroup> &graphClusteringGroups() const { return m_clusteringGroups; }

    qreal clusteringCoefficientLocal(const int &v1, const bool &isSymmetric);

    qreal clusteringCoefficient();

    bool graphTriadCensus();

    void triadType_examine_MAN_label(int, int, int, GraphVertex *, GraphVertex *, GraphVertex *,
                                     QVector<QAtomicInteger<int>> &);
    // --- Triad census results (read-only access for CLI / reports) ---
    const QList<int> &graphTriadTypeFreqs() const { return triadTypeFreqs; }
    bool hasCalculatedTriadCensus() const { return calculatedTriad; }

    bool graphStructuralBalance();

    // --- Structural balance results (read-only access for CLI / reports) ---
    // Bucket order: 0="+++" 1="++-" 2="+--" 3="---" 4="open" (fewer than 3 dyads present)
    // 5="undefined" (all 3 dyads present, but one has ties of opposite sign in the two
    // directions, so it has no sign; directed networks only) - see graph_structural_balance.cpp's
    // own doc comment.
    const QList<int> &graphStructuralBalanceCounts() const { return structuralBalanceCounts; }
    bool hasCalculatedStructuralBalance() const { return calculatedStructuralBalance; }

    // Pairs of actors with a positive tie one way and a negative tie the other (vertex numbers,
    // smaller first), and the number of actors with a negative tie to themselves, as found by the
    // last graphStructuralBalance()/graphClusterizability() run. Neither kind can be balanced by
    // any split into factions. Always empty/0 on an undirected network.
    const QList<QPair<int, int>> &graphSignedConflictedPairs() const { return m_signedConflictedPairs; }

    /** Text notes (#22): free-floating text on the canvas. Not vertices: no count, measure or layout sees them. */
    int noteAdd(const QString &text, const QPointF &pos, const int &fontSize = 14,
                const QString &color = QStringLiteral("#000000"), const bool &markModified = true);
    bool noteSetText(const int &id, const QString &text);
    bool noteSetPos(const int &id, const QPointF &pos);
    bool noteSetStyle(const int &id, const int &fontSize, const QString &color);
    bool noteRemove(const int &id);
    void notesClear();
    int noteCount() const { return int(m_notes.size()); }
    const QList<GraphNote> &notes() const { return m_notes; }
    const GraphNote *noteById(const int &id) const;
    int graphSignedNegativeLoops() const { return m_signedNegativeLoops; }

    bool graphClusterizability();

    // --- Clusterizability results (read-only access for CLI / reports) ---
    // Per-vertex 0/1 faction lives on GraphVertex::faction(), same convention as
    // signedDegreePos() etc. - only meaningful when graphClusterizability() returned true.
    // No "already computed, skip" cache guard anywhere (unlike e.g. structuralBalanceCounts) -
    // graphClusterizability() is O(V+E) and cheap enough (about 1.5 ms optimized, 10 ms unoptimized, at 2000 nodes/14k edges)
    // that callers should just call it every time, not try to cache its bool result. A guard
    // that skipped recomputing without separately storing what the skipped run found was a real
    // bug here (found via manual GUI testing: second run on an unmodified graph silently
    // reported "not clusterizable" regardless of the graph's actual state) - don't reintroduce
    // one without also storing and correctly reading back the actual outcome.
    bool hasCalculatedClusterizability() const { return calculatedClusterizability; }

    // --- Frustration index (WS18): how far a signed network is from balance ---
    // Computes the smallest number of ties (and the smallest summed tie size) that disagree with a
    // split of the actors into two sides, and stores the best split on GraphVertex::bestSplit().
    // Exact up to kFrustrationExactLimit actors per component core, an upper bound beyond that
    // (see signed_frustration.h). Refuses (returns false) on a network with no negative tie, or
    // when canceled. Like graphClusterizability(), recompute on every call, never cache.
    bool graphFrustration();
    const FrustrationResult &graphFrustrationResult() const { return m_frustration; }

    //	void eccentr_JordanCenter();    // TODO

    /* LAYOUTS */

    void layoutRandom();

    void layoutRadialRandom(const bool &guides = true);

    void layoutEgoRadial(const int egoVertex);

    // Signed networks (WS18, #307): arrange or color the actors by the two sides of a best split
    // (graphFrustration(); the factions themselves when the network is balanced). Both return false,
    // changing nothing, if the network has no negative tie or the run was canceled.
    bool layoutFactionPositions();
    bool layoutFactionColors();
    bool layoutCommunityColors(const bool &considerWeights = true,
                               const qreal &resolution = 1.0,
                               const bool &storeAttribute = false);

    void layoutCircular(const double &x0,
                        const double &y0,
                        const double &newRadius,
                        const bool &guides = false);

    void layoutByProminenceIndex(int prominenceIndex,
                                 int layoutType,
                                 const bool &considerWeights = false,
                                 const bool &inverseWeights = false,
                                 const bool &dropIsolates = false);

    void layoutVertexSizeByIndegree();

    void layoutVertexSizeByOutdegree();

    void layoutForceDirectedSpringEmbedder(const int maxIterations);

    void layoutForceDirectedFruchtermanReingold(const int maxIterations);

    void layoutForceDirectedKamadaKawai(const int maxIterations = 500,
                                        const bool considerWeights = false,
                                        const bool inverseWeights = false,
                                        const bool dropIsolates = false,
                                        const QString &initialPositions = "current");

    qreal graphDistanceEuclidean(const QPointF &a, const QPointF &b);

    qreal graphDistanceEuclidean(const QPointF &a);

    int sign(const qreal &D);

    qreal layoutForceDirected_F_rep(const QString model,
                                    const qreal &dist,
                                    const qreal &optimalDistance);

    qreal layoutForceDirected_F_att(const QString model,
                                    const qreal &dist,
                                    const qreal &optimalDistance);

    qreal layoutForceDirected_Eades_moveNodes(const qreal &c4);

    qreal layoutForceDirected_FR_moveNodes(const qreal &temperature);

    qreal layoutForceDirected_FR_temperature(const int iteration) const;

    qreal computeOptimalDistance(const int &V);

    void compute_angles(const QPointF &Delta,
                        const qreal &dist,
                        qreal &angle1,
                        qreal &angle2,
                        qreal &degrees1,
                        qreal &degrees2);

    /* CRAWLER */
    void webCrawlTerminateThreads(QString reason);

    /**RANDOM NETWORKS*/
    void randomizeThings();

    bool randomNetErdosCreate(const int &N, const QString &model,
                              const int &m, const qreal &p,
                              const QString &mode, const bool &diag);

    bool randomNetScaleFreeCreate(const int &N, const int &power,
                                  const int &m0, const int &m,
                                  const qreal &alpha, const QString &mode);

    bool randomNetSmallWorldCreate(const int &N, const int &degree,
                                   const double &beta, const QString &mode);

    bool randomNetRingLatticeCreate(const int &N, const int &degree,
                                    const bool updateProgress = false);

    bool randomNetRegularCreate(const int &N, const int &degree,
                                const QString &mode, const bool &diag);

    bool randomNetLatticeCreate(const int &N, const int &length,
                                const int &dimension, const int &nei,
                                const QString &mode, const bool &circular);

    int factorial(int);

    // Progress cancellation query: readable by engines and sinks.
    bool progressCanceled() const;
    void resetProgressCanceled();

    // Set by DistanceEngine (via GraphDistanceProgressSink) when the default (Dijkstra) distance
    // computation refuses to run because the network contains a negative edge weight - Dijkstra
    // is undefined for those. See #277/WS18 P1. Does not fire for a negative-weight-safe
    // computation (see negativeCycleDetected() below for that path's own refusal). Same
    // read/reset shape as progressCanceled() above.
    bool negativeWeightsDetected() const;
    void resetNegativeWeightsDetected();
    void setNegativeWeightsDetected();

    // Set by DistanceEngine when a negative-weight-safe (Johnson's algorithm) computation finds
    // a reachable negative cycle, which makes shortest paths undefined. Distinct from
    // negativeWeightsDetected() above: that flag means "negative weight, wrong algorithm
    // (Dijkstra)"; this one means "no algorithm can answer this, the graph itself has no
    // well-defined shortest paths." Same read/reset shape as progressCanceled() above.
    bool negativeCycleDetected() const;
    void resetNegativeCycleDetected();
    void setNegativeCycleDetected();

    /**  vpos stores the real position of each vertex inside m_graph.
     *  It starts at zero (0).
     *   We need to know the place of a vertex inside m_graph after adding
     *   or removing many vertices
     */
    //
    // LEGACY/INTERNAL: storage bookkeeping.
    // Do not use from UI/engines. (Later WS2 will likely privatize this and
    // expose intent-revealing helpers if needed.)
    H_Int vpos;

    // --------------------------------------------------------------------------
    // INTERNAL PROGRESS FACADE (WS2/F4)
    // Algorithm slices must not emit signals directly.
    // --------------------------------------------------------------------------
protected:
    void progressStatus(const QString &msg);

    void runOnGuiThread(std::function<void()> fn);

    void uiProminenceDistributionSpline(const QVector<QPair<qreal, qreal>> &points,
                                        qreal min, qreal max,
                                        qreal minF, qreal maxF,
                                        const QString &seriesName,
                                        const QString &distImageFileName);
    void uiProminenceDistributionArea(const QVector<QPair<qreal, qreal>> &points,
                                      const qreal min,
                                      const qreal max,
                                      const qreal minF,
                                      const qreal maxF,
                                      const QString &name,
                                      const QString &distImageFileName);
    void uiProminenceDistributionBars(const QStringList &categories,
                                      const QVector<qreal> &frequencies,
                                      const qreal min,
                                      const qreal max,
                                      const qreal minF,
                                      const qreal maxF,
                                      const QString &name,
                                      const QString &distImageFileName);

private:
    /** private member functions */

    Graph *subgraphFromVertexList(const QList<int> &vertexNums,
                                   const QString &name,
                                   const bool &includeCustomAttributes = true);

    void applyVisibilitySnapshot(const GraphVisibilitySnapshot &snap);
    void vertexFilterReplaySpec(const FilterSpec &spec);

    void edgeAdd(const int &v1,
                 const int &v2,
                 const qreal &weight,
                 const int &type,
                 const QString &label,
                 const QString &color);

    /** methods used by graphDistancesGeodesic()  */
    void dijkstra(const int &s,
                  const int &si,
                  const bool &computeCentralities = false,
                  const bool &inverseWeights = false,
                  const bool &dropIsolates = false);

    void minmax(qreal C,
                GraphVertex *v,
                qreal &max,
                qreal &min,
                int &maxNode, int &minNode);

    void resolveClasses(qreal C,
                        H_StrToInt &discreteClasses,
                        int &classes);

    void resolveClasses(qreal C,
                        H_StrToInt &discreteClasses,
                        int &classes, int name);

    QVector<int> compactedMatrixIndex(const bool &dropIsolates) const;

    void layoutRandomInMemory();

    VList m_graph; // List of pointers to the vertices. Each vertex stores all info: links, colors, etc

    Parser *file_parser; // Our file loader threaded class.
    GdeltGkg::Options m_gdeltOptions;
    GdeltEvents::Options m_gdeltEventOptions;
    std::atomic<bool> m_gdeltCancel{false};

    WebCrawler *web_crawler; // Our web crawler threaded class. This will parse the downloaded HTML.

    QQueue<QUrl> *urlQueue; // A queue where the crawler will put urls for the network manager to download

    int m_crawler_max_urls;     // maximum urls we'll visit (max nodes in the resulted network)
    int m_crawler_visited_urls; // A counter of the urls visited.

    QList<QString> m_relationsList;
    QList<bool> m_relationsDirected;

    QList<int> triadTypeFreqs; // stores triad type frequencies
    QList<int> structuralBalanceCounts; // structural balance bucket counts (+++/++-/+--/---/open/undefined)
    QList<QPair<int, int>> m_signedConflictedPairs; // see graphSignedConflictedPairs()
    QList<GraphNote> m_notes;                       // text notes, apart from the vertices (#22)
    int m_noteNextId = 1;
    int m_signedNegativeLoops = 0;                   // see graphSignedNegativeLoops()
    FrustrationResult m_frustration;                 // see graphFrustration()

    QList<int> m_verticesList;
    QList<int> m_verticesIsolatedList;

    QList<int> m_verticesSelected;

    QSet<int> m_verticesSet;

    QList<SelectedEdge> m_selectedEdges;
    QStack<GraphVisibilitySnapshot> m_visibilityHistory; // filter undo stack

    QMultiHash<int, int> m_vertexPairsNotConnected;
    QHash<int, int> m_vertexPairsUnilaterallyConnected;

    QMultiMap<int, L_int> m_cliques;

    // Per-run state of the maximal-clique search (graph_cliques.cpp); lives on the stack of
    // graphCliques(), never on Graph.
    struct CliqueSearchContext;
    bool graphCliquesRecurse(CliqueSearchContext &ctx,
                             QSet<int> R, QSet<int> P, QSet<int> X,
                             int depth);

    QList<qreal> m_clusteringLevel;
    QMap<int, V_int> m_clustersPerSequence;

    QMap<QString, V_int> m_clustersByName;
    QMap<int, V_str> m_clusterPairNamesPerSeq;
    QList<ClusteringGroup> m_clusteringGroups;

    Matrix SIGMA, DM, invAM, AM, invM, WM;
    Matrix XM, XSM, XRM, CLQM;
    Matrix PNM;

    // WS5 A2: relation-keyed flat-matrix APSP storage, replacing GraphVertex's per-vertex
    // QHash<int, QPair<int,qreal>>. Row = source vertex position, column = target vertex
    // position (see Graph::vertexIndexByNumber()/vertexAtIndex()), not vertex number.
    QHash<int, Matrix> m_apspDist;
    QHash<int, Matrix> m_apspSigma;

    /** used in resolveClasses and graphDistancesGeodesic() */
    H_StrToInt discreteDPs, discreteSDCs, discreteCCs, discreteBCs, discreteSCs;
    H_StrToInt discreteIRCCs, discreteECs, discreteEccentricities;
    H_StrToInt discretePCs, discreteICs, discretePRPs, discretePPs, discreteEVCs;
    H_StrToInt discreteCLCs, discreteKCs, discreteBPCs;

    QString m_reportsDataDir;
    int m_reportsRealPrecision;
    int m_reportsLabelLength;
    ChartType m_reportsChartType;
    ReportFormat m_reportsOutputFormat;

    int m_fieldWidth, m_curRelation, m_fileFormat, m_vertexClicked;

    MyEdge m_clickedEdge;

    qreal meanSDC, varianceSDC;
    qreal meanSCC, varianceSCC;
    qreal meanIRCC, varianceIRCC;
    qreal meanSBC, varianceSBC;
    qreal meanSSC, varianceSSC;
    qreal meanEC, varianceEC;
    qreal meanSPC, varianceSPC;
    qreal meanIC, varianceIC;
    qreal meanEVC, varianceEVC;
    qreal meanKC, varianceKC;
    qreal meanBPC, varianceBPC;
    qreal meanSDP, varianceSDP;
    qreal meanPP, variancePP;
    qreal meanPRP, variancePRP;
    qreal minEccentricity, maxEccentricity;
    qreal minSDP, maxSDP, sumDP, sumSDP, groupDP;
    qreal minSDC, maxSDC, sumDC, sumSDC, groupDC;
    qreal minSCC, maxSCC, nomSCC, denomSCC, sumCC, sumSCC, groupCC, maxIndexCC;
    qreal minIRCC, maxIRCC, nomIRCC, denomIRCC, sumIRCC, groupIRCC;
    qreal minSBC, maxSBC, nomSBC, denomSBC, sumBC, sumSBC, groupSBC, maxIndexBC;
    qreal minSPC, maxSPC, nomSPC, denomSPC, t_sumIC, sumSPC, groupSPC, maxIndexPC;
    qreal minSSC, maxSSC, sumSC, sumSSC, groupSC, maxIndexSC;
    qreal minEC, maxEC, nomEC, denomEC, sumEC, groupEC, maxIndexEC;
    qreal minIC, maxIC, nomIC, denomIC, sumIC, maxIndexIC;
    qreal minEVC, maxEVC, nomEVC, denomEVC, sumEVC, sumSEVC, groupEVC;
    qreal minKC, maxKC, sumKC;
    qreal m_lastKatzAlpha = -1; ///< Cache of the last alpha used to compute Katz Centrality,
                                ///< read by layoutByProminenceIndex() (WS11, #10) since the
                                ///< generic layout-by-prominence dispatch has no parameter slot.
                                ///< -1 means "never computed this session".
    qreal minBPC, maxBPC, sumBPC;
    qreal m_lastBonacichAlpha = -1; ///< Same caching purpose as m_lastKatzAlpha (WS11, #39);
                                    ///< -1 means "never computed this session". Alpha is kept
                                    ///< positive-only by the dialog so this sentinel is safe -
                                    ///< beta (which can be negative) has no sentinel role.
    qreal m_lastBonacichBeta = 0;
    PNMode m_lastPNMode = PNMode::All; ///< Cache of the last mode used to compute PN Centrality
                                       ///< (WS18 P3) - same caching purpose as m_lastKatzAlpha,
                                       ///< read by isCentralityIndexComputed()-style callers to
                                       ///< know whether a mode switch needs a recompute.
    qreal minPRP, maxPRP, nomPRC, denomPRC, sumPC, t_sumPRP, sumPRP;
    qreal minPP, maxPP, nomPP, denomPP, sumPP, groupPP;

    qreal minCLC, maxCLC, averageCLC, varianceCLC, d_factor;
    int maxNodeCLC, minNodeCLC;
    int classesSDP, maxNodeDP, minNodeDP;
    int classesSDC, maxNodeSDC, minNodeSDC;
    int classesSCC, maxNodeSCC, minNodeSCC;
    int classesIRCC, maxNodeIRCC, minNodeIRCC;
    int classesSBC, maxNodeSBC, minNodeSBC;
    int classesSPC, maxNodeSPC, minNodeSPC;
    int classesSSC, maxNodeSSC, minNodeSSC;
    int classesEC, maxNodeEC, minNodeEC;
    int classesEccentricity, maxNodeEccentricity, minNodeEccentricity;
    int classesIC, maxNodeIC, minNodeIC;
    int classesPRP, maxNodePRP, minNodePRP;
    int classesPP, maxNodePP, minNodePP;
    int classesCLC;
    int classesEVC, maxNodeEVC, minNodeEVC;
    int classesKC, maxNodeKC, minNodeKC;
    int classesBPC, maxNodeBPC, minNodeBPC;
    /** General & initialisation variables */

    int m_graphModStatus;
    int m_reserveEdgesPerVertexSize;
    int m_totalVertices, m_totalEdges, initVertexSize;
    qreal m_graphDiameter;
    int initVertexLabelSize, initVertexNumberSize;
    int initVertexNumberDistance, initVertexLabelDistance;
    bool order;
    bool initEdgeWeightNumbers, initEdgeLabels;
    qreal m_graphAverageDistance, m_graphGeodesicsCount;
    qreal m_graphDensity;
    qreal m_graphSumDistance;
    qreal m_graphReciprocityArc, m_graphReciprocityDyad;
    int m_graphReciprocityTiesReciprocated;
    int m_graphReciprocityTiesNonSymmetric;
    int m_graphReciprocityTiesTotal;
    int m_graphReciprocityPairsReciprocated;
    int m_graphReciprocityPairsTotal;

    bool m_graphHasVertexCustomIcons;

    int outboundEdgesVert, inboundEdgesVert, reciprocalEdgesVert;

    qreal canvasWidth, canvasHeight;
    bool calculatedEdges;
    bool calculatedVertices, calculatedVerticesList, calculatedVerticesSet;
    bool m_verticesCacheDropIsolates = false, m_verticesCacheCountAll = false;
    bool calculatedAdjacencyMatrix, calculatedDistances, calculatedCentralities;
    // Which mode populated the calculatedDistances/calculatedCentralities cache above - a plain
    // negative-weight-unsafe Dijkstra/BFS result, or an allowNegativeWeights (Johnson's
    // algorithm) one. compute()'s early-return cache hit is only valid when the caller's
    // requested mode matches this - switching modes on the same graph must force a fresh
    // recompute, since the two modes can (and on a negative-weight graph, do) produce different
    // results and different negativeWeightsDetected()/negativeCycleDetected() outcomes.
    bool m_lastComputeWasNegativeWeightSafe = false;
    bool calculatedIsolates;
    bool calculatedEVC;
    bool calculatedKC;
    bool calculatedBPC;
    bool calculatedPN;
    bool calculatedDP, calculatedDC, calculatedPP;
    bool calculatedSignedDegree;
    bool calculatedIRCC, calculatedIC, calculatedPRP;
    bool calculatedTriad;
    bool calculatedStructuralBalance;
    bool calculatedClusterizability;
    bool calculatedGraphSymmetry, calculatedGraphReciprocity;
    bool calculatedGraphDensity, calculatedGraphWeighted;
    bool calculatedGraphHasNegativeWeight;
    // Written by slotCancelComputation() (GUI thread, via Qt::DirectConnection) and read by
    // progressCanceled() (graphThread, mid-computation) - see WS15's P1 for why a plain bool and a
    // queued connection can't deliver this in time.
    std::atomic<bool> m_progressCanceled;
    // Written by DistanceEngine::initRun() (graphThread) via GraphDistanceProgressSink, read by
    // negativeWeightsDetected() from whichever thread issued the computation - same cross-thread
    // shape as m_progressCanceled above, so same atomic-bool treatment.
    std::atomic<bool> m_negativeWeightsRefused;
    // Written by DistanceEngine::compute() (graphThread) when its negative-weight-safe path finds
    // a reachable negative cycle, read by negativeCycleDetected() - same cross-thread shape as
    // m_negativeWeightsRefused above.
    std::atomic<bool> m_negativeCycleDetected;
    bool m_graphIsDirected, m_graphIsSymmetric, m_graphIsWeighted, m_graphIsConnected;
    bool m_graphHasNegativeWeight;
    int m_graphWeaklyConnectedComponents;
    int m_graphStronglyConnectedComponents;
    QHash<int,int> m_vertexComponentId;
    QHash<int,int> m_vertexStrongComponentId;
    QHash<int,int> m_vertexCommunity;
    int m_communityCount;
    qreal m_graphModularity;

    QString m_fileName, m_graphName, initEdgeColor, initEdgeColorZero,
        initVertexColor, initVertexNumberColor, initVertexLabelColor;
    bool initShowZeroWeightEdges = false; ///< GUI sets it from the settings (default on); headless runs keep false unless a loader turns it on
    QString initVertexShape, initVertexIconPath;
    QString htmlHead, htmlHeadLight, htmlEnd;

    QDateTime actualDateTime;
};

#endif
