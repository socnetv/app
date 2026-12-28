/**
 * @file graph_io.cpp
 * @brief Implements graph file load/save wrapper methods for the Graph class
 *        (load pipeline coordination, parser thread termination, format writers).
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
#include <QFile>
#include <QFileInfo>
#include <QColor>
#include <algorithm>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTextStream>
#include <QDir>
#include <QStringEncoder>
#include "graph/io/graph_parse_sink_graph.h"
#include <memory>

/**
 * @brief Loads a graph from a given file.
 *
 * It creates a new Parser object, moves it to a another thread,
 * connects signals and slots and calls its run() method.
 *
 * @param fileName
 * @param codecName
 * @param m_showLabels
 * @param maxWidth
 * @param maxHeight
 * @param fileFormat
 * @param sm_two_mode
 * @return
 */
void Graph::loadFile(const QString fileName,
                     const QString codecName,
                     const int fileFormat,
                     const QString delimiter,
                     const int sm_two_mode,
                     const bool sm_has_labels)
{

    qCDebug(lcGraphIO) << "Loading the file:" << fileName;

    qCDebug(lcGraphIO) << "First, clearing current relations...";
    relationsClear();

    qCDebug(lcGraphIO) << "Next, creating new file_parser -- we are on thread:" << this->thread();
    file_parser = new Parser();
    m_gdeltCancel = false;
    file_parser->setGdeltOptions(m_gdeltOptions);
    file_parser->setGdeltEventOptions(m_gdeltEventOptions);
    file_parser->setCancelFlag(&m_gdeltCancel);

    qCDebug(lcGraphIO) << " moving parser to her own new thread...";
    file_parser->moveToThread(&file_parserThread);

    qCDebug(lcGraphIO) << "file_parser thread now: " << file_parser->thread();

    qCDebug(lcGraphIO) << "connecting file_parser signals...";

    connect(&file_parserThread, &QThread::finished,
            file_parser, &QObject::deleteLater);

    // NEW: GUI uses sink-backed mutation (Parser owns the sink for thread-safe lifetime)
    file_parser->setOwnedParseSink(
        std::make_unique<SocNetV::IO::GraphParseSinkGraph>(*this));

    connect(file_parser, &Parser::finished,
            this, &Graph::graphLoadedTerminateParserThreads);

    qCDebug(lcGraphIO) << "Starting parser thread...";
    file_parserThread.start();

    qCDebug(lcGraphIO) << "Calling the file_parser to load the file...";
    file_parser->load(
        fileName,
        codecName,
        initVertexSize,
        initVertexColor,
        initVertexShape,
        initVertexNumberColor,
        initVertexNumberSize,
        initVertexLabelColor,
        initVertexLabelSize,
        initEdgeColor,
        canvasWidth,
        canvasHeight,
        fileFormat,
        delimiter,
        sm_two_mode,
        sm_has_labels);
}

/**
 * @brief Asks a running GDELT build to stop after the file it is reading.
 *
 * Safe from any thread: it only sets a flag that the parser polls between files.
 */
void Graph::gdeltBuildCancel()
{
    m_gdeltCancel = true;
}

/**
 * @brief Graph::graphLoadedTerminateParserThreads
 * @param reason
 */
void Graph::graphLoadedTerminateParserThreads(QString reason)
{
    qCDebug(lcGraphIO) << "Terminating parser threads - reason " << reason
             << " Checking if file_parserThread is running...";
    if (file_parserThread.isRunning())
    {
        qCDebug(lcGraphIO) << "deleting file_parser pointer";
        delete file_parser;
        file_parser = 0; // see why here: https://goo.gl/tQxpGA

        qCDebug(lcGraphIO) << "file_parserThread running."
                    "Calling file_parserThread.quit();";
        file_parserThread.quit();
    }
}

/**
 * @brief Stores loaded file name, graph name, sets edge direction type and signals MW to update the UI
 *
 * Called from Parser when file parsing ends.
 *
 * @param fileType
 * @param fileName
 * @param netName
 * @param totalNodes
 * @param totalLinks
 * @param edgeDirType
 * @param elapsedTime
 * @param message
 */
void Graph::graphFileLoaded(const int &fileType,
                            const QString &fileName,
                            const QString &netName,
                            const int &totalNodes,
                            const int &totalLinks,
                            const int &edgeDirType,
                            const qint64 &elapsedTime,
                            const QString &message)
{
    if (fileType == FileType::UNRECOGNIZED)
    {
        emit signalGraphLoaded(fileType, QString(), QString(), 0, 0, 0, elapsedTime, message);
        return;
    }

    qCDebug(lcGraphIO) << "Loaded file OK."
             << "type:" << fileType
             << "filename:" << fileName
             << "nodes:" << totalNodes
             << "links (parser count):" << totalLinks
             << "edgeDirType:" << edgeDirType
             << "isDirected (currently):" << isDirected();

    // A GDELT network is built from downloaded files, not saved in one: no file name, GraphML as
    // its native format, and unsaved so the user is asked before it is closed.
    const bool derived = (fileType == FileType::GDELT_GKG || fileType == FileType::GDELT_EVENTS);
    setFileName(derived ? QString() : fileName);
    if (!netName.isEmpty())
        setName(netName);
    else
        setName((fileName.split("/").last()).split("/").first());

    if (edgeDirType == EdgeType::Directed)
        this->setDirected(true);
    else
        this->setDirected(false);

    setFileFormat(derived ? FileType::GRAPHML : fileType);
    setModStatus(derived ? ModStatus::MajorChanges : ModStatus::SavedUnchanged);

    qCDebug(lcGraphIO) << "graphFileLoaded: after setDirected/setUndirected:"
             << "isDirected" << isDirected()
             << "isUndirected" << isUndirected()
             << "m_totalEdges" << m_totalEdges
             << "calculatedEdges" << calculatedEdges;

    // Do not trust totalLinks from the parser.
    //
    // The parser accumulates totalLinks naively per section: each *Arcs line
    // adds 1, each *Edges line adds 2. In mixed Pajek files where the same
    // node pair appears in both *Arcs and *Edges sections, those pairs are
    // counted twice, inflating the total. (See issue #183.)
    //
    // edgesEnabled() counts from the actual adjacency (outEdgesCount() per
    // vertex) which is always correct regardless of file format or section
    // overlap. calculatedEdges is false at this point (invalidated by each
    // edgeCreate() call during parsing via setModStatus(EdgeCount)), so
    // edgesEnabled() will perform a fresh recount here.
    int actualLinks = edgesEnabled();

    if (actualLinks != totalLinks)
    {
        qCDebug(lcGraphIO) << "WARNING: Parser totalLinks" << totalLinks
                 << "differs from actual adjacency count" << actualLinks
                 << "- using actual count."
                 << "This typically indicates overlapping *Arcs/*Edges pairs"
                 << "in a mixed Pajek file (see issue #183).";
    }

    emit signalGraphLoaded(fileType,
                           fileName,
                           getName(),
                           totalNodes,
                           actualLinks,
                           graphDensity(),
                           elapsedTime,
                           message);
}

/**
 * @brief The dispatch table: one entry per format with an exporter, mapping its FileType to the
 *        saveTo*Format() function that writes it.
 */
const QList<QPair<int, Graph::ExportFunction>> &Graph::exporterTable()
{
    static const QList<QPair<int, ExportFunction>> table = {
        {FileType::GRAPHML, &Graph::saveToGraphMLFormat},
        {FileType::PAJEK, &Graph::saveToPajekFormat},
        {FileType::ADJACENCY, &Graph::saveToAdjacencyFormat},
        {FileType::GRAPHVIZ, &Graph::saveToDotFormat},
        {FileType::GML, &Graph::saveToGMLFormat},
        {FileType::UCINET, &Graph::saveToUCINETDLFormat},
        {FileType::EDGELIST_WEIGHTED, &Graph::saveToEdgeListWeightedFormat},
        {FileType::EDGELIST_SIMPLE, &Graph::saveToEdgeListSimpleFormat}};
    return table;
}

/**
 * @brief The exporter of a FileType, or nullptr if the format has none.
 */
Graph::ExportFunction Graph::exporterFor(int fileType)
{
    for (const auto &entry : exporterTable())
    {
        if (entry.first == fileType)
            return entry.second;
    }
    return nullptr;
}

/**
 * @brief The FileType of every format saveToFile() writes, in dispatch-table order.
 *
 * The format registry lists the same formats as canExport; --check-formats compares the two.
 */
QList<int> Graph::exportableFileTypes()
{
    QList<int> types;
    for (const auto &entry : exporterTable())
        types << entry.first;
    return types;
}

/**
 * @brief Saves the current graph to a file.
 *
 * Calls the exporter of the requested file type with the two options. A type without an exporter
 * saves nothing: the graph's file format becomes UNRECOGNIZED and signalGraphSavedStatus() reports it.
 *
 * @param fileName
 * @param fileType
 * @param saveEdgeWeights     Adjacency: write the tie weights
 * @param saveZeroWeightEdges GraphML: write the edges of weight 0
 *
 */
void Graph::saveToFile(const QString &fileName,
                       const int &fileType,
                       const bool &saveEdgeWeights,
                       const bool &saveZeroWeightEdges)
{
    qCDebug(lcGraphIO) << "Saving current graph to file named:" << fileName;
    bool saved = false;
    ExportOptions options;
    options.saveEdgeWeights = saveEdgeWeights;
    options.saveZeroWeightEdges = saveZeroWeightEdges;
    const ExportFunction save = exporterFor(fileType);
    if (save)
    {
        saved = (this->*save)(fileName, options);
    }
    else
    {
        setFileFormat(FileType::UNRECOGNIZED);
    }
    if (saved)
    {
        setModStatus(ModStatus::SavedUnchanged);
        if (fileType != FileType::GRAPHML && !m_notes.isEmpty())
            emit signalNotesNotSaved(m_notes.size(), fileType); // only GraphML holds the text notes
    }
    else
    {
        emit signalGraphSavedStatus(FileType::UNRECOGNIZED);
    }
}

/**
 * @brief Save the current graph to a Pajek (.paj) file.
 *
 * Writes:
 *  - `*Network <name>`
 *  - `*Vertices N` with labels, colors, positions, and shapes (as available)
 *  - Edges either as:
 *      - single-relation: `*Arcs` + `*Edges` sections (legacy behavior), or
 *      - multi-relation: one `*Matrix` block per relation.
 *
 * Relation header export (multi-relation):
 *  - Canonical matrix header syntax:
 *      - `*Matrix :k`
 *      - `*Matrix :k "Label"`
 *  - If the relation label is empty/unlabeled, no quotes are emitted.
 *  - Labels are normalized to avoid polluted forms like `9 'star'`:
 *      - strips wrapping quotes
 *      - strips a leading index token (e.g. `9`, `9:`)
 *      - escapes internal quotes per Pajek convention (`"` -> `""`)
 *
 * Notes:
 *  - Numeric output is written using the C locale for stable decimal formatting.
 *  - The current canvas width and height scale the vertex coordinates to Pajek's
 *    normalized coordinate space.
 *  - The active relation is restored before returning.
 *  - On success, updates the graph’s file name and file format metadata.
 *  - A single relation is written from the ties of each node, so the time is proportional to the number
 *    of ties; a network of 40,000 nodes and 175,000 ties used to take minutes, as every pair of nodes
 *    was looked at. A multirelational network is written as one N x N matrix per relation, as before.
 *
 * The network name is the graph's name, and the canvas size is the current one. If the name is
 * "unnamed", it is derived from the file name without extension.
 *
 * @param fileName Output file path (should end in .paj).
 * @param options  Not used by this format.
 *
 * @return true on success, false if the file cannot be opened/written.
 */
bool Graph::saveToPajekFormat(const QString &fileName, const ExportOptions &options)
{
    Q_UNUSED(options);
    qCDebug(lcGraphIO) << "Saving graph to Pajek-formatted file:" << fileName;

    QString networkName = getName();
    int maxWidth = canvasWidth;
    int maxHeight = canvasHeight;

    qreal weight = 0;
    QFileInfo fileInfo(fileName);
    QString fileNameNoPath = fileInfo.fileName();

    networkName = (networkName == "") ? getName().toHtmlEscaped() : networkName;
    networkName = (networkName == "unnamed")
                      ? fileNameNoPath.toHtmlEscaped().left(fileNameNoPath.lastIndexOf('.'))
                      : networkName;

    maxWidth = (maxWidth == 0) ? canvasWidth : maxWidth;
    maxHeight = (maxHeight == 0) ? canvasHeight : maxHeight;

    QFile f(fileName);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        qCDebug(lcGraphIO) << "Could not open (for writing) file:" << fileName;
        progressStatus(tr("Error. Could not write to ") + fileName);
        return false;
    }

    QTextStream t(&f);
    // Keep numeric output stable-ish across locales.
    t.setLocale(QLocale::c());
    t.setRealNumberNotation(QTextStream::SmartNotation);
    t.setRealNumberPrecision(12);

    t << "*Network " << networkName << "\n";

    // ---- Vertices (once) ----
    t << "*Vertices " << vertices() << "\n";
    for (VList::const_iterator it = m_graph.cbegin(); it != m_graph.cend(); ++it)
    {
        t << (*it)->number() << " " << "\"" << (*it)->label() << "\"";
        t << " ic " << (*it)->colorToPajek();
        t << "\t\t" << (*it)->x() / (maxWidth) << " \t" << (*it)->y() / (maxHeight);
        t << "\t" << (*it)->shape();
        t << "\n";
    }

    // ---- Relations ----
    const int relCount = relations();
    const int originalRel = relationCurrent();

    /**
     *  @brief Returns a canonical label for Pajek *Matrix headers (no surrounding quotes).
     *
     * Pajek *Matrix Header Export Contract
     *
     * EXPORT IS STRICT AND CANONICAL.
     *
     * Multirelational headers MUST be written in exactly one of these forms:
     *
     *   *Matrix :k
     *   *Matrix :k "Label"
     *
     * Where:
     *   - k is the 1-based relation index.
     *   - No leading index is embedded in the label.
     *   - No empty quotes are emitted.
     *   - No alternate forms like "*Matrix k:", "*Matrix k: """, etc.
     *
     * Relation labels are normalized before export:
     *   - Strip wrapping quotes.
     *   - Strip leading index pollution (e.g. "9 'star'" → "star").
     *   - Treat empty or index-only labels as unlabeled.
     *   - Escape internal double quotes as "" (Pajek rule).
     *
     * IMPORT remains tolerant. EXPORT remains canonical.
     */
    auto canonicalPajekRelationName = [](QString s, int k) -> QString
    {
        s = s.trimmed();
        const QString kStr = QString::number(k);

        auto stripWrapQuotes = [](QString x) -> QString
        {
            x = x.trimmed();
            if (x.size() >= 2)
            {
                const QChar a = x.front();
                const QChar b = x.back();
                if ((a == '"' && b == '"') || (a == '\'' && b == '\''))
                    x = x.mid(1, x.size() - 2).trimmed();
            }
            return x;
        };

        s = stripWrapQuotes(s);

        // Remove leading ":k"
        if (s.startsWith(':'))
            s = s.mid(1).trimmed();

        // Remove leading "k" or "k:"
        if (s.startsWith(kStr))
        {
            s = s.mid(kStr.size()).trimmed();
            if (s.startsWith(':'))
                s = s.mid(1).trimmed();
            s = stripWrapQuotes(s);
        }

        // Unlabeled cases
        if (s.isEmpty() || s == kStr)
            return QString();

        // Escape internal quotes per Pajek rules
        s.replace("\"", "\"\"");

        return s.trimmed();
    };

    // Multirelational: write Pajek *Matrix blocks per relation (like Padgett, etc.)
    if (relCount > 1)
    {
        for (int r = 0; r < relCount; ++r)
        {
            relationSet(r, false /*updateUI*/);

            const int k = r + 1;
            const QString relLabel = canonicalPajekRelationName(relationCurrentName(), k);

            // Canonical header:
            //   *Matrix :k
            //   *Matrix :k "label"
            t << "*Matrix :" << k;
            if (!relLabel.isEmpty())
                t << " \"" << relLabel << "\"";
            t << "\n";

            // Emit N x N matrix
            for (VList::const_iterator it = m_graph.cbegin(); it != m_graph.cend(); ++it)
            {
                const int i = (*it)->number();

                bool first = true;
                for (VList::const_iterator jt = m_graph.cbegin(); jt != m_graph.cend(); ++jt)
                {
                    const int j = (*jt)->number();

                    if (isDirected())
                        weight = edgeExists(i, j); // directed lookup
                    else
                        weight = edgeExists(i, j, true); // undirected lookup

                    // Pajek expects space-separated row entries
                    if (!first)
                        t << " ";
                    first = false;

                    // Print 0 for no edge. Otherwise print numeric weight.
                    // (Unweighted relations usually store 1.)
                    if (weight == 0)
                        t << "0";
                    else
                        t << weight;
                }
                t << "\n";
            }
        }
    }
    else
    {
        // Single relation: keep existing arcs/edges output to minimize behavior change.
        // Visits the ties of the current relation, not every pair of nodes: the work is proportional to the
        // number of ties. The neighbors of a node are put in the order of the vertex list, which is the
        // order a scan of all pairs would give, so the file is the same.
        const auto sortedOutNeighbors = [this](GraphVertex *v) {
            QList<QPair<int, int>> out; // position in the vertex list, neighbor number
            const QHash<int, qreal> enabled = v->outEdgesEnabledHash();
            out.reserve(enabled.size());
            for (auto e = enabled.cbegin(); e != enabled.cend(); ++e)
                if (e.value() != 0)
                    out.append({int(vpos.value(e.key())), e.key()});
            std::sort(out.begin(), out.end());
            return out;
        };

        t << "*Arcs \n";
        for (VList::const_iterator it = m_graph.cbegin(); it != m_graph.cend(); ++it)
        {
            const int i = (*it)->number();
            for (const QPair<int, int> &n : sortedOutNeighbors(*it))
            {
                const int j = n.second;
                weight = edgeExists(i, j);
                if (edgeExists(j, i) != weight)
                {
                    t << i << " " << j << " " << weight;
                    t << " c " << (*it)->outLinkColor(j);
                    t << "\n";
                }
            }
        }

        t << "*Edges \n";
        for (VList::const_iterator it = m_graph.cbegin(); it != m_graph.cend(); ++it)
        {
            const int i = (*it)->number();
            for (const QPair<int, int> &n : sortedOutNeighbors(*it))
            {
                const int j = n.second;
                if (i > j)
                    continue;
                if ((weight = edgeExists(i, j, true)) != 0)
                {
                    t << i << " " << j << " " << weight;
                    t << " c " << (*it)->outLinkColor(j);
                    t << "\n";
                }
            }
        }
    }

    // Restore original relation (important if caller expects it)
    if (originalRel >= 0 && originalRel < relCount)
        relationSet(originalRel, false);

    f.close();

    setFileName(fileName);
    setFileFormat(FileType::PAJEK);

    progressStatus(tr("File %1 saved").arg(fileNameNoPath));
    return true;
}

/**
 * @brief Saves the active graph to an adjacency-formatted file
 *
 * @param fileName Destination file path.
 * @param options  saveEdgeWeights: write the tie weights; if false, every tie is written as 1.
 *
 * @return true on success, false if the file cannot be opened.
 */
bool Graph::saveToAdjacencyFormat(const QString &fileName, const ExportOptions &options)
{
    const bool saveEdgeWeights = options.saveEdgeWeights;

    qCDebug(lcGraphIO) << "Saving graph to adjacency-formatted file:" << fileName;

    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        qCDebug(lcGraphIO) << "Could not open (for writing) file:" << fileName;
        progressStatus(tr("Error. Could not write to ") + fileName);
        return false;
    }
    QTextStream outText(&file);

    writeMatrixAdjacencyTo(outText, saveEdgeWeights);

    file.close();

    // Store the filename
    setFileName(fileName);

    // Store the file format
    setFileFormat(FileType::ADJACENCY);

    QString fileNameNoPath = fileName.split("/").last();
    progressStatus(QString(tr("Adjacency matrix-formatted network saved into file %1")).arg(fileNameNoPath));
    return true;
}

/**
 * @brief Saves the active graph (current relation) to a GraphViz DOT file.
 *
 * Produces a valid digraph or graph block. Node identifiers are n<num> to
 * avoid issues with labels that contain spaces or special characters. All
 * standard visual properties (label, color, shape) and custom node/edge
 * attributes are written as DOT attribute lists so the file round-trips
 * through parseAsDot() without data loss.
 *
 * Only the currently active relation is exported. If the graph has multiple
 * relations the caller is responsible for warning the user before invoking
 * this method.
 *
 * @param fileName  Destination file path.
 * @param options   Not used by this format.
 * @return true on success, false if the file could not be opened.
 */
bool Graph::saveToDotFormat(const QString &fileName, const ExportOptions &options)
{
    Q_UNUSED(options);
    qCDebug(lcGraphIO) << "Saving graph to GraphViz DOT file:" << fileName;

    QFile f(fileName);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        qCDebug(lcGraphIO) << "Could not open (for writing) file:" << fileName;
        progressStatus(tr("Error. Could not write to ") + fileName);
        return false;
    }

    QTextStream t(&f);
    t.setLocale(QLocale::c());
    t.setRealNumberNotation(QTextStream::SmartNotation);
    t.setRealNumberPrecision(6);

    const QString graphKeyword = isDirected() ? "digraph" : "graph";
    const QString edgeOp      = isDirected() ? " -> " : " -- ";

    QString netName = getName();
    netName.replace('"', '\'');

    t << graphKeyword << " \"" << netName << "\" {\n";
    t << "    graph [label=\"" << netName << "\"];\n\n";

    // Sanitise a custom attribute key to a valid DOT identifier.
    auto sanitiseKey = [](const QString &k) -> QString {
        QString s = k;
        s.replace(QRegularExpression("[^A-Za-z0-9_]"), "_");
        if (!s.isEmpty() && s[0].isDigit())
            s.prepend('_');
        return s;
    };

    // Escape a value string for DOT double-quoted literals.
    auto escapeVal = [](const QString &v) -> QString {
        QString s = v;
        s.replace('\\', "\\\\");
        s.replace('"', "\\\"");
        return s;
    };

    const bool hasVertexAttrs = !graphHasVertexCustomAttributes().isEmpty();
    const bool hasEdgeAttrs   = !graphHasEdgeCustomAttributes().isEmpty();
    const int  activeRel      = relationCurrent();

    // ---- Nodes ----------------------------------------------------------------
    for (VList::const_iterator it = m_graph.cbegin(); it != m_graph.cend(); ++it) {
        GraphVertex *v = *it;
        t << "    n" << v->number()
          << " [label=\""  << escapeVal(v->label())  << "\""
          << ", color=\""  << escapeVal(v->color())  << "\""
          << ", shape=\""  << escapeVal(v->shape())  << "\""
          << ", pos=\""    << v->x() << "," << v->y() << "\"";

        if (hasVertexAttrs) {
            const QHash<QString, QString> attrs = v->customAttributes();
            for (auto ai = attrs.constBegin(); ai != attrs.constEnd(); ++ai)
                t << ", " << sanitiseKey(ai.key()) << "=\"" << escapeVal(ai.value()) << "\"";
        }

        t << "];\n";
    }

    t << "\n";

    // ---- Edges (active relation only) -----------------------------------------
    for (VList::const_iterator it = m_graph.cbegin(); it != m_graph.cend(); ++it) {
        GraphVertex *sv = *it;
        const H_edges &oe = sv->outEdges();

        for (auto ei = oe.constBegin(); ei != oe.constEnd(); ++ei) {
            const int    tgt     = ei.key();
            const int    relIdx  = ei.value().first;
            const qreal  weight  = ei.value().second.first;
            const bool   enabled = ei.value().second.second;

            if (!enabled || relIdx != activeRel)
                continue;

            // For undirected graphs each edge is stored in both directions;
            // only emit the lower-numbered endpoint to avoid duplicates.
            if (!isDirected() && sv->number() > tgt)
                continue;

            t << "    n" << sv->number() << edgeOp << "n" << tgt
              << " [weight=" << weight
              << ", label=\""  << escapeVal(sv->outEdgeLabel(tgt))  << "\""
              << ", color=\""  << escapeVal(sv->outLinkColor(tgt))  << "\"";

            if (hasEdgeAttrs) {
                const QHash<QString, QString> eAttrs = sv->outEdgeCustomAttributes(tgt);
                for (auto ai = eAttrs.constBegin(); ai != eAttrs.constEnd(); ++ai)
                    t << ", " << sanitiseKey(ai.key()) << "=\"" << escapeVal(ai.value()) << "\"";
            }

            t << "];\n";
        }
    }

    t << "}\n";
    f.close();

    setFileName(fileName);
    setFileFormat(FileType::GRAPHVIZ);
    progressStatus(tr("File %1 saved").arg(QFileInfo(fileName).fileName()));
    return true;
}

/**
 * @brief Saves the active relation to a GML file.
 *
 * Writes `graph [ directed 0|1 ... ]` with one `node [ id label graphics ]` per node and one
 * `edge [ source target value ]` per tie of the active relation. The node id is the node number and
 * the tie weight is written as `value` (negative weights included). In an undirected network each
 * tie is written once, from the lower-numbered node.
 *
 * An edge label is written as `label` unless it is the default "source->target". Not written: node
 * positions, colours and shapes, edge colours, custom attributes, and the other relations of a
 * multi-relation network; the caller warns the user about the last.
 * Labels are written as GML strings: `&` and `"` become `&amp;` and `&quot;`, and a line break
 * becomes a space. parseAsGML() decodes them, so a label comes back unchanged.
 *
 * Each node has `graphics [ x y type fill ]` (the canvas position, the shape, and the colour unless it is the
 * default) and its custom attributes as `name "value"` pairs; an edge has `graphics [ fill ]` unless its colour is
 * the default, and its custom attributes. A space, bracket or quote in an attribute name becomes `_`.
 * parseAsGML() reads them back, scaling the positions to the canvas.
 *
 * Numbers are written in the C locale with up to 12 significant digits.
 *
 * @param fileName Destination file path.
 * @param options  Not used by this format.
 * @return true on success, false if the file cannot be opened.
 */
bool Graph::saveToGMLFormat(const QString &fileName, const ExportOptions &options)
{
    Q_UNUSED(options);
    qCDebug(lcGraphIO) << "Saving graph to GML file:" << fileName;

    QFile f(fileName);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        qCDebug(lcGraphIO) << "Could not open (for writing) file:" << fileName;
        progressStatus(tr("Error. Could not write to ") + fileName);
        return false;
    }

    QTextStream t(&f);
    t.setLocale(QLocale::c());
    t.setRealNumberNotation(QTextStream::SmartNotation);
    t.setRealNumberPrecision(12);

    // A GML string: the characters it reserves become entities.
    auto gmlString = [](const QString &value) -> QString
    {
        QString s = value;
        s.replace('&', QStringLiteral("&amp;"));
        s.replace('"', QStringLiteral("&quot;"));
        s.replace(QLatin1Char('\n'), QLatin1Char(' '));
        s.replace(QLatin1Char('\r'), QLatin1Char(' '));
        return QLatin1Char('"') + s + QLatin1Char('"');
    };

    // A GML key holds no space, bracket or quote; the attribute names of a network may. A name the reader
    // takes for structure (node: id, label, graphics; edge: also source, target, weight, value, directed)
    // gets an underscore, so that it stays an attribute.
    auto gmlKey = [](const QString &name, bool edge) -> QString
    {
        QString k = name;
        k.replace(QRegularExpression(QStringLiteral("[\\s\\[\\]\"]")), QStringLiteral("_"));
        if (k.isEmpty())
            return QStringLiteral("attribute");
        static const QStringList nodeReserved = {QStringLiteral("id"), QStringLiteral("label"), QStringLiteral("graphics"),
                                                 QStringLiteral("labelgraphics")};
        static const QStringList edgeReserved = nodeReserved + QStringList{QStringLiteral("source"), QStringLiteral("target"),
                                                                           QStringLiteral("weight"), QStringLiteral("value"),
                                                                           QStringLiteral("directed")};
        return (edge ? edgeReserved : nodeReserved).contains(k.toLower()) ? k + QLatin1Char('_') : k;
    };
    // The node shapes of the canvas, as GML names them.
    auto gmlType = [](const QString &shape) -> QString
    { return shape == QLatin1String("box") ? QStringLiteral("rectangle") : shape; };

    const int activeRel = relationCurrent();

    t << "graph [\n";
    t << "  directed " << (isDirected() ? 1 : 0) << "\n";

    for (VList::const_iterator it = m_graph.cbegin(); it != m_graph.cend(); ++it)
    {
        t << "  node [ id " << (*it)->number() << " label " << gmlString((*it)->label());
        t << " graphics [ x " << (*it)->x() << " y " << (*it)->y() << " type " << gmlString(gmlType((*it)->shape()));
        const QColor fill((*it)->color());
        if (fill.isValid() && QString::compare(initVertexColor, (*it)->color(), Qt::CaseInsensitive) != 0)
            t << " fill " << gmlString(fill.name());
        t << " ]";
        const QHash<QString, QString> attrs = (*it)->customAttributes();
        const QStringList names = attrs.keys();
        for (const QString &name : names)
            t << " " << gmlKey(name, false) << " " << gmlString(attrs.value(name));
        t << " ]\n";
    }

    for (VList::const_iterator it = m_graph.cbegin(); it != m_graph.cend(); ++it)
    {
        GraphVertex *sv = *it;
        const H_edges &oe = sv->outEdges();
        for (auto ei = oe.constBegin(); ei != oe.constEnd(); ++ei)
        {
            const int tgt = ei.key();
            const int relIdx = ei.value().first;
            const qreal weight = ei.value().second.first;
            const bool enabled = ei.value().second.second;

            if (!enabled || relIdx != activeRel)
                continue;
            // An undirected tie is stored in both directions: write it once.
            if (!isDirected() && sv->number() > tgt)
                continue;

            // The reader names a tie without a label "source->target"; that name is not written.
            const QString edgeLabel = sv->outEdgeLabel(tgt);
            const bool hasLabel = !edgeLabel.isEmpty() &&
                                  edgeLabel != QStringLiteral("%1->%2").arg(sv->number()).arg(tgt);

            t << "  edge [ source " << sv->number() << " target " << tgt << " value " << weight;
            if (hasLabel)
                t << " label " << gmlString(edgeLabel);
            const QString edgeColor = sv->outLinkColor(tgt);
            const QColor stroke(edgeColor);
            if (stroke.isValid() && QString::compare(initEdgeColor, edgeColor, Qt::CaseInsensitive) != 0)
                t << " graphics [ fill " << gmlString(stroke.name()) << " ]";
            const QHash<QString, QString> edgeAttrs = sv->outEdgeCustomAttributes(tgt);
            const QStringList edgeAttrNames = edgeAttrs.keys();
            for (const QString &name : edgeAttrNames)
                t << " " << gmlKey(name, true) << " " << gmlString(edgeAttrs.value(name));
            t << " ]\n";
        }
    }

    t << "]\n";
    f.close();

    setFileName(fileName);
    setFileFormat(FileType::GML);
    progressStatus(tr("File %1 saved").arg(QFileInfo(fileName).fileName()));
    return true;
}

/**
 * @brief Saves the current graph to a GraphML-formatted file
 *
 * The network name is the graph's name and the canvas size is the current one. The text notes (#22) are
 * written as `<data key="d60">` elements, one JSON object each (text, relative x and y, size, color), in
 * the first `<graph>` element, under a key declared `for="graph"`.
 *
 * @param fileName Destination file path.
 * @param options  saveZeroWeightEdges: also write the edges of weight 0.
 *
 * @return true on success, false if the file cannot be opened.
 */
bool Graph::saveToGraphMLFormat(const QString &fileName, const ExportOptions &options)
{
    const bool saveZeroWeightEdges = options.saveZeroWeightEdges;
    QString networkName;
    int maxWidth = 0;
    int maxHeight = 0;

    qCDebug(lcGraphIO) << "Saving graph to GraphML-formatted file:" << fileName;

    qreal weight = 0;
    int source = 0, target = 0, edgeCount = 0, m_size = 1, m_labelSize;
    QString m_color, m_labelColor, m_label;
    bool openToken;

    QFileInfo fileInfo(fileName);
    QString fileNameNoPath = fileInfo.fileName();

    QString saveDirPath = fileInfo.canonicalPath();

    QString iconsSubDir = fileInfo.baseName() + "_" + fileInfo.suffix() + "_images";
    QString iconsDirPath = saveDirPath + "/" + iconsSubDir;

    QDir saveDir(saveDirPath);
    qreal rel_coord_x = 0;
    qreal rel_coord_y = 0;

    // Check if there are nodes with custom icons in the network
    if (graphHasVertexCustomIcons())
    {
        qCDebug(lcGraphIO) << "Custom node icons exist."
                 << "Creating images subdir" << iconsDirPath;
        // There are custom node icons in this net.
        // We need to save these custom icons to a folder
        // Create a subdir inside the directory where the actual network file
        // is about to be saved. All custom icons will be copied one-by-one there.
        if (saveDir.mkpath(iconsDirPath))
        {
            qCDebug(lcGraphIO) << "created icons subdir"
                     << iconsDirPath;
        }
        else
        {
            qCDebug(lcGraphIO) << "ERROR creating subdir!";
        }
    }
    else
    {
        qCDebug(lcGraphIO) << "No custom node icons. Nothing to do";
    }

    QString iconPath = QString();
    QString iconFileName = QString();
    QString copyIconFileNamePath = QString();

    // Init custom attributes lists and temp hashes
    QStringList vertexCustomAttributesList = graphHasVertexCustomAttributes();
    QHash<QString, QString> m_vertexCustomAttributes = QHash<QString, QString>();
    QStringList edgeCustomAttributesList = graphHasEdgeCustomAttributes();
    QHash<QString, QString> m_edgeCustomAttributes = QHash<QString, QString>();

    networkName = (networkName == "") ? getName().toHtmlEscaped() : networkName;
    networkName = (networkName == "unnamed") ? fileNameNoPath.toHtmlEscaped().left(fileNameNoPath.lastIndexOf('.')) : networkName;
    qCDebug(lcGraphIO) << "file:" << fileName.toUtf8() << "networkName" << networkName;

    maxWidth = (maxWidth == 0) ? (int)canvasWidth : maxWidth;
    maxHeight = (maxHeight == 0) ? (int)canvasHeight : maxHeight;

    QFile f(fileName);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        qCDebug(lcGraphIO) << "Could not open (for writing) file:" << fileName;
        progressStatus(tr("Error. Could not write to ") + fileName);
        return false;
    }
    QTextStream outText(&f);
    QString outTextEncoding = QStringEncoder(outText.encoding()).name();

    qCDebug(lcGraphIO) << "Using default codec for saving stream:" << outTextEncoding;

    qCDebug(lcGraphIO) << " writing xml version...";
    outText << "<?xml version=\"1.0\" encoding=\"" << outTextEncoding << "\"?> \n";
    outText << " <!-- Created by SocNetV " << VERSION << " -->\n";
    outText << "<graphml xmlns=\"http://graphml.graphdrawing.org/xmlns\" "
               "      xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance \" "
               "      xsi:schemaLocation=\"http://graphml.graphdrawing.org/xmlns "
               "      http://graphml.graphdrawing.org/xmlns/1.0/graphml.xsd\">"
               "\n";

    qCDebug(lcGraphIO) << "writing keys...";

    outText << "  <key id=\"d0\" for=\"node\" attr.name=\"label\" attr.type=\"string\"> \n"
               "    <default>"
               "</default> \n"
               "  </key> \n";

    outText << "  <key id=\"d1\" for=\"node\" attr.name=\"x_coordinate\" attr.type=\"double\"> \n"
               "    <default>"
            << "0.0" << "</default> \n"
                        "  </key> \n";

    outText << "  <key id=\"d2\" for=\"node\" attr.name=\"y_coordinate\" attr.type=\"double\"> \n"
               "    <default>"
            << "0.0" << "</default> \n"
                        "  </key> \n";
    outText << "  <key id=\"d3\" for=\"node\" attr.name=\"size\" attr.type=\"double\"> \n"
               "    <default>"
            << initVertexSize << "</default> \n"
                                 "  </key> \n";

    outText << "  <key id=\"d4\" for=\"node\" attr.name=\"color\" attr.type=\"string\"> \n"
               "    <default>"
            << initVertexColor << "</default> \n"
                                  "  </key> \n";

    outText << "  <key id=\"d5\" for=\"node\" attr.name=\"shape\" attr.type=\"string\"> \n"
               "    <default>"
            << initVertexShape << "</default> \n"
                                  "  </key> \n";

    // Check if there are nodes with custom icons in this network
    if (graphHasVertexCustomIcons())
    {
        // There are custom icons, so we will copy the default custom icon
        // to the subdir we created earlier
        iconPath = initVertexIconPath;
        iconFileName = QFileInfo(iconPath).fileName();
        copyIconFileNamePath = iconsDirPath + "/" + iconFileName;
        if (!QFile(copyIconFileNamePath).exists())
        {
            if (QFile::copy(iconPath, copyIconFileNamePath))
            {
                qCDebug(lcGraphIO) << "default iconFile saved to:" << copyIconFileNamePath;
            }
            else
            {
                qCDebug(lcGraphIO) << "ERROR saving default iconFile to:" << copyIconFileNamePath;
            }
        }
        else
        {
            qCDebug(lcGraphIO) << "default iconFile already exists in:" << copyIconFileNamePath;
        }
        // And we write a new key (id 51) in our graphml for this default custom icon
        outText << "  <key id=\"d51\" for=\"node\" attr.name=\"custom-icon\" attr.type=\"string\"> \n"
                   "    <default>"
                << iconsSubDir + "/" + iconFileName << "</default> \n"
                                                       "  </key> \n";
    } // end check if custom icons exist

    outText << "  <key id=\"d6\" for=\"node\" attr.name=\"label.color\" attr.type=\"string\"> \n"
               "    <default>"
            << initVertexLabelColor << "</default> \n"
                                       "  </key> \n";
    outText << "  <key id=\"d7\" for=\"node\" attr.name=\"label.size\" attr.type=\"string\"> \n"
               "    <default>"
            << initVertexLabelSize << "</default> \n"
                                      "  </key> \n";
    outText << "  <key id=\"d8\" for=\"edge\" attr.name=\"weight\" attr.type=\"double\"> \n"
               "    <default>1.0</default> \n"
               "  </key> \n";

    outText << "  <key id=\"d9\" for=\"edge\" attr.name=\"color\" attr.type=\"string\"> \n"
               "    <default>"
            << initEdgeColor << "</default> \n"
                                "  </key> \n";

    outText << "  <key id=\"d10\" for=\"edge\" attr.name=\"label\" attr.type=\"string\"> \n"
               "    <default>"
            << "" << "</default> \n"
                     "  </key> \n";

    // Save custom node attribute key definitions, if any.
    if (!vertexCustomAttributesList.isEmpty())
    {
        qCDebug(lcGraphIO) << "saving defaults for vertexCustomAttributesList:" << vertexCustomAttributesList;
        QString customVertexAttrId;
        for (qsizetype i = 0; i < vertexCustomAttributesList.size(); ++i)
        {
            customVertexAttrId = 'd' + QString::number(1000 + i);
            qCDebug(lcGraphIO) << "customVertexAttrId:" << customVertexAttrId
                     << "customVertexAttr" << vertexCustomAttributesList.at(i);
            outText << "  <key id=\"" + customVertexAttrId + "\" for=\"node\" attr.name=\"" + vertexCustomAttributesList.at(i) + "\" attr.type=\"string\"> \n"
                       "    <default></default> \n"
                       "  </key> \n";
        }
    }

    // Save custom edge attribute key definitions, if any (IDs: d2000+).
    if (!edgeCustomAttributesList.isEmpty())
    {
        qCDebug(lcGraphIO) << "saving defaults for edgeCustomAttributesList:" << edgeCustomAttributesList;
        QString customEdgeAttrId;
        for (qsizetype i = 0; i < edgeCustomAttributesList.size(); ++i)
        {
            customEdgeAttrId = 'd' + QString::number(2000 + i);
            qCDebug(lcGraphIO) << "customEdgeAttrId:" << customEdgeAttrId
                     << "customEdgeAttr" << edgeCustomAttributesList.at(i);
            outText << "  <key id=\"" + customEdgeAttrId + "\" for=\"edge\" attr.name=\"" + edgeCustomAttributesList.at(i) + "\" attr.type=\"string\"> \n"
                       "    <default></default> \n"
                       "  </key> \n";
        }
    }

    // The text notes of the network (#22): one graph-level key; each note is a data element with a JSON object.
    if (!m_notes.isEmpty())
    {
        outText << "  <key id=\"d60\" for=\"graph\" attr.name=\"note\" attr.type=\"string\"> \n"
                   "    <default></default> \n"
                   "  </key> \n";
    }

    VList::const_iterator it;
    VList::const_iterator jt;
    QString relationName;
    int relationPrevious = relationCurrent();
    for (int i = 0; i < relations(); ++i)
    {
        relationName = (m_relationsList.at(i).simplified()).remove("\"");
        relationSet(i, false);
        qCDebug(lcGraphIO) << "writing graph tag. Relation:" << relationName;

        if (isUndirected())
            outText << "  <graph id=\""
                    << ((relations() == 1) ? networkName : relationName)
                    << "\" edgedefault=\"undirected\"> \n";
        else
            outText << "  <graph id=\""
                    << ((relations() == 1) ? networkName : relationName)
                    << "\" edgedefault=\"directed\"> \n";

        // The notes belong to the network, not to a relation: they are written once, in the first graph element.
        if (i == 0)
        {
            for (const GraphNote &note : m_notes)
            {
                QJsonObject o;
                o.insert(QStringLiteral("text"), note.text);
                o.insert(QStringLiteral("x"), note.pos.x() / maxWidth);
                o.insert(QStringLiteral("y"), note.pos.y() / maxHeight);
                o.insert(QStringLiteral("size"), note.fontSize);
                o.insert(QStringLiteral("color"), note.color);
                outText << "    <data key=\"d60\">"
                        << htmlEscaped(QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact)))
                        << "</data>\n";
            }
        }

        qCDebug(lcGraphIO) << "writing nodes data...";
        for (it = m_graph.cbegin(); it != m_graph.cend(); ++it)
        {
            if (!(*it)->isEnabled())
                continue;
            qCDebug(lcGraphIO) << "Node id:" << (*it)->number();
            outText << "    <node id=\"" << (*it)->number() << "\"> \n";
            m_color = (*it)->color();
            m_size = (*it)->size();
            m_labelSize = (*it)->labelSize();
            m_labelColor = (*it)->labelColor();
            m_label = (*it)->label();
            m_label = htmlEscaped(m_label);
            m_vertexCustomAttributes = (*it)->customAttributes();
            outText << "      <data key=\"d0\">" << m_label << "</data>\n";

            rel_coord_x = (*it)->x() / (maxWidth);
            rel_coord_y = (*it)->y() / (maxHeight);


            outText << "      <data key=\"d1\">" << rel_coord_x << "</data>\n";
            outText << "      <data key=\"d2\">" << rel_coord_y << "</data>\n";

            if (initVertexSize != m_size)
            {
                outText << "      <data key=\"d3\">" << m_size << "</data>\n";
            }

            if (QString::compare(initVertexColor, m_color, Qt::CaseInsensitive) != 0)
            {
                outText << "      <data key=\"d4\">" << m_color << "</data>\n";
            }

            outText << "      <data key=\"d5\">" << (*it)->shape() << "</data>\n";

            if ((*it)->shape() == "custom")
            {
                iconPath = (*it)->shapeIconPath();
                iconFileName = QFileInfo(iconPath).fileName();
                copyIconFileNamePath = iconsDirPath + "/" + iconFileName;
                if (!QFile(copyIconFileNamePath).exists())
                {
                    if (QFile::copy(iconPath, copyIconFileNamePath))
                    {
                        qCDebug(lcGraphIO) << "iconFile for node:" << (*it)->number()
                                 << "saved to:" << copyIconFileNamePath;
                    }
                    else
                    {
                        qCDebug(lcGraphIO) << "ERROR saving iconFile for" << (*it)->number()
                                 << "saved to: " << copyIconFileNamePath;
                    }
                }
                else
                {
                    qCDebug(lcGraphIO) << "iconFile for node:" << (*it)->number()
                             << "already exists in:" << copyIconFileNamePath;
                }
                outText << "      <data key=\"d51\">" << iconsSubDir + "/" + iconFileName << "</data>\n";
            }

            if (QString::compare(initVertexLabelColor, m_labelColor, Qt::CaseInsensitive) != 0)
            {
                outText << "      <data key=\"d6\">" << m_labelColor << "</data>\n";
            }

            if (initVertexLabelSize != m_labelSize)
            {
                outText << "      <data key=\"d7\">" << m_labelSize << "</data>\n";
            }

            qCDebug(lcGraphIO) << "m_vertexCustomAttributes:" << m_vertexCustomAttributes;
            if (!m_vertexCustomAttributes.isEmpty())
            {
                QString customVertexAttrId;
                for (auto cit = m_vertexCustomAttributes.cbegin(), end = m_vertexCustomAttributes.cend(); cit != end; ++cit)
                {
                    int attrIndex = vertexCustomAttributesList.indexOf(cit.key());
                    if (attrIndex < 0)
                        continue; // key not in global list, skip
                    customVertexAttrId = 'd' + QString::number(1000 + attrIndex);
                    outText << "      <data key=\"" + customVertexAttrId + "\">" << cit.value() << "</data>\n";
                }
            }

            outText << "    </node>\n";
        }

        qCDebug(lcGraphIO) << "writing edges data...";
        edgeCount = 0;
        if (isDirected())
        {
            for (it = m_graph.cbegin(); it != m_graph.cend(); ++it)
            {
                for (jt = m_graph.cbegin(); jt != m_graph.cend(); jt++)
                {
                    source = (*it)->number();
                    target = (*jt)->number();
                    m_label = "";

                    // Check if user opted to save zero-weight edges
                    if (saveZeroWeightEdges)
                    {
                        weight = this->edgeExistsVirtual(source, target);
                    }
                    else
                    {
                        weight = this->edgeExists(source, target);
                    }

                    if ((!saveZeroWeightEdges && weight != 0) || (saveZeroWeightEdges && weight != RAND_MAX))
                    {
                        ++edgeCount;
                        m_color = (*it)->outLinkColor(target);
                        m_label = edgeLabel(source, target);
                        m_label = htmlEscaped(m_label);
                        outText << "    <edge id=\"" << "e" + QString::number(edgeCount)
                                << "\" directed=\"" << "true" << "\" source=\"" << source
                                << "\" target=\"" << target << "\"";

                        openToken = true;
                        if (weight != 0 || (saveZeroWeightEdges && weight != RAND_MAX))
                        {
                            outText << "> \n";
                            outText << "      <data key=\"d8\">" << weight << "</data>" << " \n";
                            openToken = false;
                        }
                        if (QString::compare(initEdgeColor, m_color, Qt::CaseInsensitive) != 0)
                        {
                            if (openToken)
                                outText << "> \n";
                            outText << "      <data key=\"d9\">" << m_color << "</data>" << " \n";
                            openToken = false;
                        }
                        if (!m_label.isEmpty())
                        {
                            if (openToken)
                                outText << "> \n";
                            outText << "      <data key=\"d10\">" << m_label << "</data>" << " \n";
                            openToken = false;
                        }
                        if (!edgeCustomAttributesList.isEmpty())
                        {
                            m_edgeCustomAttributes = edgeCustomAttributes(source, target);
                            if (!m_edgeCustomAttributes.isEmpty())
                            {
                                if (openToken)
                                    outText << "> \n";
                                openToken = false;
                                QString customEdgeAttrId;
                                for (auto cit = m_edgeCustomAttributes.cbegin(); cit != m_edgeCustomAttributes.cend(); ++cit)
                                {
                                    int attrIndex = edgeCustomAttributesList.indexOf(cit.key());
                                    if (attrIndex < 0)
                                        continue;
                                    customEdgeAttrId = 'd' + QString::number(2000 + attrIndex);
                                    outText << "      <data key=\"" + customEdgeAttrId + "\">" << cit.value() << "</data>\n";
                                }
                            }
                        }

                        if (openToken)
                            outText << "/> \n";
                        else
                            outText << "    </edge>\n";
                    }
                }
            }
        }
        else
        {
            for (it = m_graph.cbegin(); it != m_graph.cend(); ++it)
            {
                for (jt = it; jt != m_graph.end(); jt++)
                {
                    source = (*it)->number();
                    target = (*jt)->number();
                    m_label = "";

                    // Check if user opted to save zero-weight edges
                    if (saveZeroWeightEdges)
                    {
                        weight = this->edgeExistsVirtual(source, target);
                    }
                    else
                    {
                        weight = this->edgeExists(source, target);
                    }

                    if ((!saveZeroWeightEdges && weight != 0) || (saveZeroWeightEdges && weight != RAND_MAX))
                    {
                        ++edgeCount;
                        m_color = (*it)->outLinkColor(target);
                        m_label = edgeLabel(source, target);
                        m_label = htmlEscaped(m_label);
                        outText << "    <edge id=\"" << "e" + QString::number(edgeCount)
                                << "\" directed=\"" << "false" << "\" source=\"" << source
                                << "\" target=\"" << target << "\"";

                        openToken = true;
                        if (weight != 0 || (saveZeroWeightEdges && weight != RAND_MAX))
                        {
                            outText << "> \n";
                            outText << "      <data key=\"d8\">" << weight << "</data>" << " \n";
                            openToken = false;
                        }
                        if (QString::compare(initEdgeColor, m_color, Qt::CaseInsensitive) != 0)
                        {
                            if (openToken)
                                outText << "> \n";
                            outText << "      <data key=\"d9\">" << m_color << "</data>" << " \n";
                            openToken = false;
                        }
                        if (!m_label.isEmpty())
                        {
                            if (openToken)
                                outText << "> \n";
                            outText << "      <data key=\"d10\">" << m_label << "</data>" << " \n";
                            openToken = false;
                        }
                        if (!edgeCustomAttributesList.isEmpty())
                        {
                            m_edgeCustomAttributes = edgeCustomAttributes(source, target);
                            if (!m_edgeCustomAttributes.isEmpty())
                            {
                                if (openToken)
                                    outText << "> \n";
                                openToken = false;
                                QString customEdgeAttrId;
                                for (auto cit = m_edgeCustomAttributes.cbegin(); cit != m_edgeCustomAttributes.cend(); ++cit)
                                {
                                    int attrIndex = edgeCustomAttributesList.indexOf(cit.key());
                                    if (attrIndex < 0)
                                        continue;
                                    customEdgeAttrId = 'd' + QString::number(2000 + attrIndex);
                                    outText << "      <data key=\"" + customEdgeAttrId + "\">" << cit.value() << "</data>\n";
                                }
                            }
                        }
                        if (openToken)
                            outText << "/> \n";
                        else
                            outText << "    </edge>\n";
                    }
                }
            }
        }

        outText << "  </graph>\n";
    }
    outText << "</graphml>\n";

    f.close();
    relationSet(relationPrevious, false);

    // Store the filename
    setFileName(fileName);

    // Store the file format
    setFileFormat(FileType::GRAPHML);

    progressStatus(tr("File %1 saved").arg(fileNameNoPath));

    return true;
}

/**
 * @brief Saves the current graph to a UCINET DL file (FULLMATRIX format).
 *
 * Emits one header block followed by all relation matrices back-to-back in the
 * DATA section.  The parser advances its relation counter whenever the source
 * row counter exceeds N, so no separator is needed between matrices.
 *
 * Single relation: N=<n>, no NM or LEVEL LABELS.
 * Multi-relation:  N=<n> NM=<m>, LEVEL LABELS block with relation names.
 *
 * Node labels are always written in ROW LABELS / COLUMN LABELS sections.
 * Edge weights are written as-is (0 for absent edges).
 *
 * @param fileName  Destination file path.
 * @param options   Not used by this format.
 * @return true on success, false if the file cannot be opened.
 */
bool Graph::saveToUCINETDLFormat(const QString &fileName, const ExportOptions &options)
{
    Q_UNUSED(options);
    qCDebug(lcGraphIO) << "Saving graph to UCINET DL file:" << fileName;

    QFile f(fileName);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        qCDebug(lcGraphIO) << "Could not open (for writing) file:" << fileName;
        progressStatus(tr("Error. Could not write to ") + fileName);
        return false;
    }

    QTextStream t(&f);
    t.setLocale(QLocale::c());
    t.setRealNumberNotation(QTextStream::SmartNotation);
    t.setRealNumberPrecision(12);

    const int n    = vertices();
    const int nm   = relations();
    const int orig = relationCurrent();

    t << "DL\n";
    if (nm > 1)
        t << "N=" << n << " NM=" << nm << "\n";
    else
        t << "N=" << n << "\n";

    t << "FORMAT = FULLMATRIX DIAGONAL PRESENT\n";

    // LEVEL LABELS (relation names) — only for multi-relation
    if (nm > 1) {
        t << "LEVEL LABELS:\n";
        for (int r = 0; r < nm; ++r) {
            relationSet(r, false);
            t << relationCurrentName() << "\n";
        }
        relationSet(orig, false);
    }

    // ROW LABELS (node labels)
    t << "ROW LABELS:\n";
    for (VList::const_iterator it = m_graph.cbegin(); it != m_graph.cend(); ++it)
        t << (*it)->label() << "\n";

    // COLUMN LABELS (same as row for square matrices)
    t << "COLUMN LABELS:\n";
    for (VList::const_iterator it = m_graph.cbegin(); it != m_graph.cend(); ++it)
        t << (*it)->label() << "\n";

    // DATA: all NM matrices back-to-back
    t << "DATA:\n";
    for (int r = 0; r < nm; ++r) {
        relationSet(r, false);
        for (VList::const_iterator it = m_graph.cbegin(); it != m_graph.cend(); ++it) {
            const int i = (*it)->number();
            bool first = true;
            for (VList::const_iterator jt = m_graph.cbegin(); jt != m_graph.cend(); ++jt) {
                const int j = (*jt)->number();
                qreal w = 0;
                if (isDirected())
                    w = edgeExists(i, j);
                else
                    w = edgeExists(i, j, true);
                if (!first)
                    t << " ";
                first = false;
                if (w == 0)
                    t << "0";
                else
                    t << w;
            }
            t << "\n";
        }
    }

    f.close();

    if (orig >= 0 && orig < nm)
        relationSet(orig, false);

    setFileName(fileName);
    setFileFormat(FileType::UCINET);
    progressStatus(tr("File %1 saved").arg(QFileInfo(fileName).fileName()));
    return true;
}

/**
 * @brief Saves the active relation to a weighted edge list file.
 *
 * Format: one edge per line — "source target weight" — using the node label
 * as identifier (spaces in labels replaced with underscores).  A comment
 * header line describes the columns.
 *
 * Only the currently active relation is exported.
 *
 * @param fileName  Destination file path.
 * @param options   Not used by this format.
 * @return true on success, false if the file cannot be opened.
 */
bool Graph::saveToEdgeListWeightedFormat(const QString &fileName, const ExportOptions &options)
{
    Q_UNUSED(options);
    qCDebug(lcGraphIO) << "Saving graph to weighted edge list file:" << fileName;

    QFile f(fileName);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        qCDebug(lcGraphIO) << "Could not open (for writing) file:" << fileName;
        progressStatus(tr("Error. Could not write to ") + fileName);
        return false;
    }

    QTextStream t(&f);
    t.setLocale(QLocale::c());
    t.setRealNumberNotation(QTextStream::SmartNotation);
    t.setRealNumberPrecision(12);

    // Sanitise a node label for use as an edge-list identifier.
    auto sanitiseLabel = [](const QString &lbl) -> QString {
        QString s = lbl.trimmed();
        s.replace(' ', '_');
        return s;
    };

    t << "# source target weight\n";

    const int activeRel = relationCurrent();

    for (VList::const_iterator it = m_graph.cbegin(); it != m_graph.cend(); ++it) {
        GraphVertex *sv = *it;
        const H_edges &oe = sv->outEdges();
        for (auto ei = oe.constBegin(); ei != oe.constEnd(); ++ei) {
            const int   tgt     = ei.key();
            const int   relIdx  = ei.value().first;
            const qreal weight  = ei.value().second.first;
            const bool  enabled = ei.value().second.second;

            if (!enabled || relIdx != activeRel)
                continue;
            if (!isDirected() && sv->number() > tgt)
                continue;

            t << sanitiseLabel(sv->label()) << " "
              << sanitiseLabel(vertexLabel(tgt)) << " "
              << weight << "\n";
        }
    }

    f.close();

    setFileName(fileName);
    setFileFormat(FileType::EDGELIST_WEIGHTED);
    progressStatus(tr("File %1 saved").arg(QFileInfo(fileName).fileName()));
    return true;
}

/**
 * @brief Saves the active relation to a simple (unweighted) edge list file.
 *
 * Format: one edge per line — "source target" — using the node label as
 * identifier (spaces in labels replaced with underscores).  A comment header
 * line describes the columns.
 *
 * Only the currently active relation is exported.
 *
 * @param fileName  Destination file path.
 * @param options   Not used by this format.
 * @return true on success, false if the file cannot be opened.
 */
bool Graph::saveToEdgeListSimpleFormat(const QString &fileName, const ExportOptions &options)
{
    Q_UNUSED(options);
    qCDebug(lcGraphIO) << "Saving graph to simple edge list file:" << fileName;

    QFile f(fileName);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        qCDebug(lcGraphIO) << "Could not open (for writing) file:" << fileName;
        progressStatus(tr("Error. Could not write to ") + fileName);
        return false;
    }

    QTextStream t(&f);

    auto sanitiseLabel = [](const QString &lbl) -> QString {
        QString s = lbl.trimmed();
        s.replace(' ', '_');
        return s;
    };

    t << "# source target\n";

    const int activeRel = relationCurrent();

    for (VList::const_iterator it = m_graph.cbegin(); it != m_graph.cend(); ++it) {
        GraphVertex *sv = *it;
        const H_edges &oe = sv->outEdges();
        for (auto ei = oe.constBegin(); ei != oe.constEnd(); ++ei) {
            const int  tgt     = ei.key();
            const int  relIdx  = ei.value().first;
            const bool enabled = ei.value().second.second;

            if (!enabled || relIdx != activeRel)
                continue;
            if (!isDirected() && sv->number() > tgt)
                continue;

            t << sanitiseLabel(sv->label()) << " "
              << sanitiseLabel(vertexLabel(tgt)) << "\n";
        }
    }

    f.close();

    setFileName(fileName);
    setFileFormat(FileType::EDGELIST_SIMPLE);
    progressStatus(tr("File %1 saved").arg(QFileInfo(fileName).fileName()));
    return true;
}
