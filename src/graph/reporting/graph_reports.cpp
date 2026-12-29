/**
 * @file graph_reports.cpp
 * @brief Implements reporting, export, and analytical output generation
 *        for the Graph class.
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
#include "graph/io/table_export.h"

#include <QFile>
#include <QTextStream>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QDir>
#include <QDebug>

/**
 * @brief Writes reciprocity report to filename
 * @param fileName
 * @param considerWeights
 */
bool Graph::writeReciprocity(const QString fileName, const bool considerWeights, const int &format)
{
    qCDebug(lcReporting) << "Writing reciprocity report to file:" << fileName;

    Q_UNUSED(considerWeights);

    QElapsedTimer computationTimer;
    computationTimer.start();

    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        qCDebug(lcReporting) << "Could not open file for writing. Abort.";
        progressStatus(tr("Error. Could not write to ") + fileName);
        return false;
    }

    QTextStream outText(&file);

    m_graphReciprocityArc = graphReciprocity();

    int N = vertices();

    // Shared by both the CSV and HTML branches below - single source of truth for the per-actor
    // ratios (previously duplicated separately in each branch).
    //
    // Bug fix: tiesSym used to divide by (outEdgesCount() + inEdgesCount()) with no zero-guard,
    // unlike every other ratio here. A node with zero total ties (in the directed sense - no
    // inbound or outbound edges at all) hit 0/0, producing a literal "nan" in both the HTML and
    // CSV output. Guarded the same way as the other four ratios: no ties means 0, not NaN.
    auto rowValues = [](GraphVertex *v) -> QVector<qreal> {
        const qreal totalTies = v->outEdgesCount() + v->inEdgesCount();
        const qreal tiesSym = (totalTies != 0) ? (qreal)v->outEdgesReciprocated() / totalTies : 0;
        const qreal tiesNonSym = (totalTies != 0) ? 1 - tiesSym : 0;
        const qreal tiesOutNonSym = (v->outEdgesNonSym() || v->inEdgesNonSym())
            ? (qreal)v->outEdgesNonSym() / (qreal)(v->outEdgesNonSym() + v->inEdgesNonSym())
            : 0;
        const qreal tiesInNonSym = (v->outEdgesNonSym() || v->inEdgesNonSym())
            ? (qreal)v->inEdgesNonSym() / (qreal)(v->outEdgesNonSym() + v->inEdgesNonSym())
            : 0;
        const qreal tiesOutNonSymTotalOut = (v->outEdgesCount() != 0)
            ? (qreal)v->outEdgesNonSym() / (qreal)v->outEdgesCount() : 0;
        const qreal tiesInNonSymTotalIn = (v->inEdgesCount() != 0)
            ? (qreal)v->inEdgesNonSym() / (qreal)v->inEdgesCount() : 0;
        return {tiesSym, tiesNonSym, tiesOutNonSym, tiesInNonSym,
                tiesOutNonSymTotalOut, tiesInNonSymTotalIn};
    };
    const QStringList dataColumnHeaders = {"Symmetric", "nonSymmetric", "nsym out/nsym",
                                           "nsym in/nsym", "nsym out/out", "nsym in/in"};

    if (format == ReportFormat::Csv)
    {
        writeScoreTableCSV(outText, dataColumnHeaders, rowValues);
        file.close();
        return true;
    }

    QString pMsg = tr("Writing Reciprocity to file. \nPlease wait...");
    progressStatus(pMsg);

    outText << htmlHead;

    outText.setRealNumberPrecision(m_reportsRealPrecision);

    outText << "<h1>";
    outText << tr("RECIPROCITY (r) REPORT");
    outText << "</h1>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Network name: ")
            << "</span>"
            << getName()
            << "<br />"
            << "<span class=\"info\">"
            << tr("Actors: ")
            << "</span>"
            << N
            << "</p>";

    outText << "<p class=\"description\">"
            << tr("Reciprocity, <b>r</b>, is a measure of the likelihood of vertices "
                  "in a directed network to be mutually linked. <br />"
                  "SocNetV supports two different methods to index the degree of "
                  "reciprocity in a social network: <br />"
                  "- The arc reciprocity, which is the fraction of "
                  "reciprocated ties over all actual ties in the network. <br />"
                  "- The dyad reciprocity which is the fraction of "
                  "actor pairs that have reciprocated ties over all "
                  "pairs of actors that have any connection. <br />"
                  "In a directed network, the arc reciprocity measures the proportion "
                  "of directed edges that are bidirectional. If the reciprocity is 1, "
                  "then the adjacency matrix is structurally symmetric. <br />"
                  "Likewise, in a directed network, the dyad reciprocity measures "
                  "the proportion of connected actor dyads that have bidirectional ties "
                  "between them. <br />"
                  "In an undirected graph, all edges are reciprocal. Thus the "
                  "reciprocity of the graph is always 1. <br />"
                  "Reciprocity can be computed on undirected, directed, and weighted graphs.")

            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("r range: ")
            << "</span>"
            << tr("0 &le; r &le; 1")
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Arc reciprocity: ")
            << "</span>"
            << tr("%1 / %2 = %3").arg(m_graphReciprocityTiesReciprocated).arg(m_graphReciprocityTiesTotal).arg(m_graphReciprocityArc)
            << "<br />"
            << tr("Of all actual ties in the network, %1% are reciprocated.").arg(m_graphReciprocityArc * 100)
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Dyad reciprocity: ")
            << "</span>"
            << tr("%1 / %2 = %3").arg(m_graphReciprocityPairsReciprocated).arg(m_graphReciprocityPairsTotal).arg(m_graphReciprocityDyad)
            << "<br />"
            << tr("Of all pairs of actors that have any ties, %1% have a reciprocated connection.").arg(m_graphReciprocityDyad * 100)
            << "</p>";

    outText << "<p>"
            << "<br />"
            << "<span class=\"info\">"
            << tr("Reciprocity proportions per actor: ")
            << "</span>"
            << "</p>";

    writeScoreTableHTML(outText, dataColumnHeaders, rowValues);

    outText << "<p class=\"description\">";
    outText << "<span class=\"info\">"
            << tr("Symmetric ")
            << "</span>"
            << tr("Proportion of reciprocated ties involving the actor to the total incoming and outgoing ties.")
            << "<br/>"
            << "<span class=\"info\">"
            << tr("nonSymmetric ")
            << "</span>"
            << tr("One minus symmetric")
            << "<br />"
            << "<span class=\"info\">"
            << tr("nonSym Out/NonSym ")
            << "</span>"
            << tr("Proportion of non-symmetric outgoing ties to the total non-symmetric ties.")
            << "<br/>"
            << "<span class=\"info\">"
            << tr("nonSym In/NonSym ")
            << "</span>"
            << tr("Proportion of non-symmetric incoming ties to the total non-symmetric ties.")
            << "<br/>"
            << "<span class=\"info\">"
            << tr("nonSym Out/Out ")
            << "</span>"
            << tr("Proportion of non-symmetric outgoing ties to the total outgoing ties.")
            << "<br/>"
            << "<span class=\"info\">"
            << tr("nonSym In/In ")
            << "</span>"
            << tr("Proportion of non-symmetric incoming ties to the total incoming ties")
            << "<br/>";
    outText << "</p>";

    outText << "<p>&nbsp;</p>";
    outText << "<p class=\"small\">";
    outText << tr("Reciprocity Report, <br />");
    outText << tr("Created by <a href=\"https://socnetv.org\" target=\"_blank\">Social Network Visualizer</a> v%1: %2")
                   .arg(VERSION)
                   .arg(actualDateTime.currentDateTime().toString(QString("ddd, dd.MMM.yyyy hh:mm:ss")));
    outText << "<br />";
    outText << tr("Computation time: %1 msecs").arg(computationTimer.elapsed());
    outText << "</p>";

    outText << htmlEnd;

    file.close();

    return true;
}


/**
 * @brief Writes the Eccentricity report to file
 * @param fileName
 * @param considerWeights
 * @param inverseWeights
 * @param dropIsolates
 */
bool Graph::writeEccentricity(const QString fileName, const bool considerWeights,
                              const bool inverseWeights, const bool dropIsolates,
                              const int &format)
{

    qCDebug(lcReporting) << "Writing Eccentricity report to file:" << fileName;

    QElapsedTimer computationTimer;
    computationTimer.start();

    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        qCDebug(lcReporting) << "Could not open file for writing. Abort.";
        progressStatus(tr("Error. Could not write to ") + fileName);
        return false;
    }
    QTextStream outText(&file);

    if (!calculatedCentralities)
    {
        graphDistancesGeodesic(true, considerWeights,
                               inverseWeights, dropIsolates);
    }
    if (progressCanceled())
    {
        file.close();
        progressStatus(tr("Computation canceled."));
        return false;
    }
    if (negativeWeightsDetected())
    {
        file.close();
        progressStatus(tr("Computation refused: the network contains negative edge weight(s), "
                          "which this measure does not support."));
        return false;
    }

    if (format == ReportFormat::Csv)
    {
        writeScoreTableCSV(outText, {"e"},
                           [](GraphVertex *v) -> QVector<qreal> {
                               const qreal e = v->eccentricity();
                               return {(e == 0) ? (qreal)RAND_MAX : e};
                           },
                           nullptr,
                           [](GraphVertex *v) {
                               return !v->isEnabled();
                           });
        file.close();
        return true;
    }

    int N = vertices();

    QString pMsg = tr("Writing Eccentricity scores to file. \nPlease wait...");
    progressStatus(pMsg);

    outText << htmlHead;

    outText.setRealNumberPrecision(m_reportsRealPrecision);

    outText << "<h1>";
    outText << tr("ECCENTRICITY (e) REPORT");
    outText << "</h1>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Network name: ")
            << "</span>"
            << getName()
            << "<br />"
            << "<span class=\"info\">"
            << tr("Actors: ")
            << "</span>"
            << N
            << "</p>";

    outText << "<p class=\"description\">"
            << tr("The eccentricity <em>e</em> measures how far, at most, is each "
                  " node from every other node. <br />"
                  "In a connected graph, the eccentricity <em>e</em> of a vertex "
                  "is the maximum geodesic distance between that vertex and all other vertices. <br />"
                  "In a disconnected graph, the eccentricity <em>e</em> of all vertices "
                  "is considered to be infinite.")
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("e range: ")
            << "</span>"
            << tr("1 &le; e &le; \xE2\x88\x9E")
            << "</p>";

    writeScoreTableHTML(outText, {"e"},
                        [](GraphVertex *v) -> QVector<qreal> {
                            const qreal e = v->eccentricity();
                            return {(e == 0) ? (qreal)RAND_MAX : e};
                        },
                        nullptr,
                        [](GraphVertex *v) {
                            return !v->isEnabled();
                        });

    if (minEccentricity == maxEccentricity)
    {
        outText << "<p>"
                << tr("All nodes have the same eccentricity.")
                << "</p>";
    }
    else
    {
        outText << "<p>";
        outText << "<span class=\"info\">"
                << tr("Max e (Graph Diameter) = ")
                << "</span>"
                << maxEccentricity << " (node " << maxNodeEccentricity << ")"
                << "<br />"
                << "<span class=\"info\">"
                << tr("Min e (Graph Radius) = ")
                << "</span>"
                << minEccentricity << " (node " << minNodeEccentricity << ")"
                << "<br />"
                << "<span class=\"info\">"
                << tr("e classes = ")
                << "</span>"
                << classesEccentricity
                << "</p>";
    }

    outText << "<p class=\"description\">";
    outText << "<span class=\"info\">"
            << tr("e = 1 ")
            << "</span>"
            << tr("when the node is connected to all others (star node).")
            << "<br/>"
            << "<span class=\"info\">"
            << tr("e > 1 ")
            << "</span>"
            << tr("when the node is not directly connected to all others. "
                  "Larger eccentricity means the actor is farther from others.")
            << "<br />"
            << "<span class=\"info\">"
            << tr("e = \xE2\x88\x9E ")
            << "</span>"
            << tr("there is no path from that node to one or more other nodes.")
            << "<br/>";
    outText << "</p>";

    outText << "<p>&nbsp;</p>";
    outText << "<p class=\"small\">";
    outText << tr("Eccentricity Report, <br />");
    outText << tr("Created by <a href=\"https://socnetv.org\" target=\"_blank\">Social Network Visualizer</a> v%1: %2")
                   .arg(VERSION)
                   .arg(actualDateTime.currentDateTime().toString(QString("ddd, dd.MMM.yyyy hh:mm:ss")));
    outText << "<br />";
    outText << tr("Computation time: %1 msecs").arg(computationTimer.elapsed());
    outText << "</p>";

    outText << htmlEnd;

    file.close();

    return true;
}

/**
 * @brief Renders a per-node score table as a sortable HTML <table>, shared by every
 *        centrality/prestige report writer (WS16 Step 2) plus Reciprocity/Clustering
 *        Coefficient/Eccentricity (WS16 Step 3). "Node" and "Label" are always the
 *        first two columns; @p dataColumnHeaders supplies the rest, in order, and
 *        @p rowValues must return that many values per row, in the same order - a
 *        value equal to RAND_MAX renders as the infinity glyph, matching
 *        writeMatrixHTMLTable()'s sentinel convention. @p isBlanked (optional) lets
 *        each report keep its own existing isolate-handling: rows for which it
 *        returns true get "--" placeholders instead of @p rowValues's output.
 * @param outText
 * @param dataColumnHeaders
 * @param rowValues
 * @param isBlanked
 */
void Graph::writeScoreTableHTML(QTextStream &outText,
                                const QStringList &dataColumnHeaders,
                                const std::function<QVector<qreal>(GraphVertex *)> &rowValues,
                                const std::function<bool(GraphVertex *)> &isBlanked,
                                const std::function<bool(GraphVertex *)> &isSkipped)
{
    const int dataCols = dataColumnHeaders.size();
    const int totalCols = dataCols + 2;

    outText << "<table class=\"stripes sortable\">";

    outText << "<thead>" << "<tr>";
    for (int c = 0; c < totalCols; ++c)
    {
        outText << "<th id=\"col" << (c + 1) << "\" onclick=\"tableSort(results, " << c << ", asc" << (c + 1) << "); ";
        for (int r = 0; r < totalCols; ++r)
        {
            outText << "asc" << (r + 1) << (r == c ? " *= -1; " : " = 1;");
        }
        outText << "\">"
                << (c == 0 ? tr("Node") : c == 1 ? tr("Label") : dataColumnHeaders.at(c - 2))
                << "</th>";
    }
    outText << "</tr>" << "</thead>" << "<tbody id=\"results\">";

    int rowCount = 0;
    VList::const_iterator it;
    for (it = m_graph.cbegin(); it != m_graph.cend(); ++it)
    {
        GraphVertex *v = *it;

        if (isSkipped && isSkipped(v))
            continue;

        rowCount++;

        outText << Qt::fixed;

        outText << "<tr class=" << ((rowCount % 2 == 0) ? "even" : "odd") << ">"
                << "<td>" << v->number() << "</td><td>"
                << ((!(v->label().simplified()).isEmpty()) ? v->label().simplified().left(m_reportsLabelLength) : "-")
                << "</td>";

        if (isBlanked && isBlanked(v))
        {
            for (int c = 0; c < dataCols; ++c)
                outText << "<td>--</td>";
        }
        else
        {
            const QVector<qreal> values = rowValues(v);
            for (int c = 0; c < dataCols; ++c)
            {
                outText << "<td>";
                if (values.at(c) == RAND_MAX)
                    outText << infinity;
                else
                    outText << values.at(c);
                outText << "</td>";
            }
        }

        outText << "</tr>";
    }

    outText << "</tbody></table>";
}

/**
 * @brief CSV sibling of writeScoreTableHTML() - same column shape and semantics,
 *        comma-delimited, no HTML markup, same RAND_MAX-as-infinity convention.
 *        Reuses TableExport::csvQuote() for the Label column, the only free-text
 *        field (Node numbers and scores are always numeric, so they never need
 *        escaping).
 * @param outText
 * @param dataColumnHeaders
 * @param rowValues
 * @param isBlanked
 * @param isSkipped
 */
void Graph::writeScoreTableCSV(QTextStream &outText,
                               const QStringList &dataColumnHeaders,
                               const std::function<QVector<qreal>(GraphVertex *)> &rowValues,
                               const std::function<bool(GraphVertex *)> &isBlanked,
                               const std::function<bool(GraphVertex *)> &isSkipped)
{
    QStringList header;
    header << tr("Node") << tr("Label") << dataColumnHeaders;
    outText << header.join(",") << "\n";

    VList::const_iterator it;
    for (it = m_graph.cbegin(); it != m_graph.cend(); ++it)
    {
        GraphVertex *v = *it;

        if (isSkipped && isSkipped(v))
            continue;

        QStringList row;
        row << QString::number(v->number())
            << TableExport::csvQuote(v->label().simplified());

        if (isBlanked && isBlanked(v))
        {
            for (int c = 0; c < dataColumnHeaders.size(); ++c)
                row << QString();
        }
        else
        {
            const QVector<qreal> values = rowValues(v);
            for (const qreal &val : values)
                row << ((val == RAND_MAX) ? infinity : QString::number(val, 'f', m_reportsRealPrecision));
        }

        outText << row.join(",") << "\n";
    }
}

/**
 * @brief Writes the information centralities to file
 * @param fileName
 * @param considerWeights
 * @param inverseWeights
 */
bool Graph::writeCentralityInformation(const QString fileName,
                                       const bool considerWeights,
                                       const bool inverseWeights,
                                       const int &format)
{

    qCDebug(lcReporting) << "Writing Information Centrality report to file:" << fileName;

    QElapsedTimer computationTimer;
    computationTimer.start();

    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        qCDebug(lcReporting) << "Could not open file for writing. Abort.";
        progressStatus(tr("Error. Could not write to ") + fileName);
        return false;
    }

    QTextStream outText(&file);

    centralityInformation(considerWeights, inverseWeights);
    if (progressCanceled())
    {
        file.close();
        progressStatus(tr("Computation canceled."));
        return false;
    }

    if (format == ReportFormat::Csv)
    {
        writeScoreTableCSV(outText, {"IC", "IC'", "%IC"},
                           [](GraphVertex *v) -> QVector<qreal> {
                               return {v->IC(), v->SIC(), 100 * v->SIC()};
                           },
                           [](GraphVertex *v) {
                               return v->isIsolated();
                           });
        file.close();
        return true;
    }

    QString distImageFileName;

    if (m_reportsChartType != ChartType::None)
    {

        distImageFileName = QFileInfo(fileName).canonicalPath() +
                            QDir::separator() + QFileInfo(fileName).completeBaseName() + ".png";
    }

    prominenceDistribution(IndexType::IC, m_reportsChartType, distImageFileName);

    bool dropIsolates = true; // by default IC needs to exclude isolates

    int N = vertices(dropIsolates, false, true);

    QString pMsg = tr("Writing Information Centralities to file. \nPlease wait...");
    progressStatus(pMsg);

    outText.setRealNumberPrecision(m_reportsRealPrecision);

    outText << htmlHead;

    outText << "<h1>";
    outText << tr("INFORMATION CENTRALITY (IC)");
    outText << "</h1>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Network name: ")
            << "</span>"
            << getName()
            << "<br />"
            << "<span class=\"info\">"
            << tr("Actors: ")
            << "</span>"
            << N
            << "</p>";

    outText << "<p class=\"description\">"
            << tr("The IC index, introduced by Stephenson and Zelen (1991), measures the "
                  "information flow through all paths between actors weighted by "
                  "strength of tie and distance.")
            << "<br />"
            << tr("IC' is the standardized index (IC divided by the sumIC).")
            << "<br />"
            << tr("Warning: To compute this index, SocNetV drops all isolated "
                  "nodes and symmetrizes (if needed) the adjacency matrix. <br />"
                  "Read the Manual for more.")
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("IC range: ")
            << "</span>"
            << tr("0 &le; IC &le; \xE2\x88\x9E")
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("IC' range: ")
            << "</span>"
            << tr("0 &le; IC' &le; 1")
            << "</p>";

    writeScoreTableHTML(outText, {"IC", "IC'", "%IC"},
                        [](GraphVertex *v) -> QVector<qreal> {
                            return {v->IC(), v->SIC(), 100 * v->SIC()};
                        },
                        [](GraphVertex *v) {
                            return v->isIsolated();
                        });

    if (minIC == maxIC)
    {
        outText << "<p>"
                << tr("All nodes have the same IC score.")
                << "</p>";
    }
    else
    {
        outText << "<p>";
        outText << "<span class=\"info\">"
                << tr("Max IC' = ")
                << "</span>"
                << maxIC << " (node " << maxNodeIC << ")"
                << "<br />"
                << "<span class=\"info\">"
                << tr("Min IC' = ")
                << "</span>"
                << minIC << " (node " << minNodeIC << ")"
                << "<br />"
                << "<span class=\"info\">"
                << tr("IC classes = ")
                << "</span>"
                << classesIC
                << "</p>";
    }

    outText << "<p>";
    outText << "<span class=\"info\">"
            << tr("IC' Sum = ")
            << "</span>"
            << sumIC
            << "<br/>"
            << "<span class=\"info\">"
            << tr("IC' Mean = ")
            << "</span>"
            << meanIC
            << "<br/>"
            << "<span class=\"info\">"
            << tr("IC' Variance = ")
            << "</span>"
            << varianceIC
            << "<br/>";
    outText << "</p>";

    if (m_reportsChartType != ChartType::None)
    {
        outText << "<h2>";
        outText << tr("IC' DISTRIBUTION")
                << "</h2>";
        outText << "<p>";
        outText << "<img style=\"width:100%;\" src=\""
                << distImageFileName
                << "\" />";
    }

    outText << "<h2>";
    outText << tr("GROUP INFORMATION CENTRALIZATION (GIC)")
            << "</h2>";

    outText << "<p>"
            << tr("Since there is no way to compute Group Information Centralization, <br />"
                  "you can use Variance as a general centralization index. <br /><br />")
            << "<span class=\"info\">"
            << tr("Variance = ")
            << "</span>"
            << varianceIC
            << "</p>";

    outText << "<p class=\"description\">"
            << tr("Variance = 0, when all nodes have the same IC value, i.e. a "
                  "complete or a circle graph). <br />")
            << tr("Larger values of variance suggest larger variability between the "
                  "IC' values. <br />")
            << "(Wasserman & Faust, formula 5.20, p. 197)\n\n"
            << "</p>";

    outText << "<p>&nbsp;</p>";
    outText << "<p class=\"small\">";
    outText << tr("Information Centrality report, <br />");
    outText << tr("Created by <a href=\"https://socnetv.org\" target=\"_blank\">Social Network Visualizer</a> v%1: %2")
                   .arg(VERSION)
                   .arg(actualDateTime.currentDateTime().toString(QString("ddd, dd.MMM.yyyy hh:mm:ss")));
    outText << "<br />";
    outText << tr("Computation time: %1 msecs").arg(computationTimer.elapsed());
    outText << "</p>";

    outText << htmlEnd;

    file.close();

    return true;
}

/**
 * @brief Writes the eigenvector centralities to a file
 * @param fileName
 * @param considerWeights
 * @param inverseWeights
 * @param dropIsolates
 */
bool Graph::writeCentralityEigenvector(const QString fileName,
                                       const bool &considerWeights,
                                       const bool &inverseWeights,
                                       const bool &dropIsolates,
                                       const int &format)
{

    qCDebug(lcReporting) << "Writing Eigenvector Centrality report to file:" << fileName;

    QElapsedTimer computationTimer;
    computationTimer.start();

    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        qCDebug(lcReporting) << "Could not open file for writing. Abort.";
        progressStatus(tr("Error. Could not write to ") + fileName);
        return false;
    }
    QTextStream outText(&file);

    centralityEigenvector(considerWeights, inverseWeights, dropIsolates);
    if (progressCanceled())
    {
        file.close();
        progressStatus(tr("Computation canceled."));
        return false;
    }

    if (format == ReportFormat::Csv)
    {
        // No isolate-blanking here, matching this report's existing HTML behaviour -
        // unlike its siblings, Eigenvector never blanked isolate rows even though it
        // takes a dropIsolates parameter.
        writeScoreTableCSV(outText, {"EVC", "EVC'", "EVC''", "%EVC'"},
                           [this](GraphVertex *v) -> QVector<qreal> {
                               return {v->EVC(), v->SEVC(), v->EVC() / (sumEVC ? sumEVC : 1), 100 * v->SEVC()};
                           });
        file.close();
        return true;
    }

    QString distImageFileName;

    if (m_reportsChartType != ChartType::None)
    {

        distImageFileName = QFileInfo(fileName).canonicalPath() +
                            QDir::separator() + QFileInfo(fileName).completeBaseName() + ".png";
    }

    prominenceDistribution(IndexType::EVC, m_reportsChartType, distImageFileName);

    int N = vertices();

    QString pMsg = tr("Writing Eigenvector Centrality scores to file. \nPlease wait...");
    progressStatus(pMsg);

    outText.setRealNumberPrecision(m_reportsRealPrecision);

    outText << htmlHead;

    outText << "<h1>";
    outText << tr("EIGENVECTOR CENTRALITY (EVC)");
    outText << "</h1>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Network name: ")
            << "</span>"
            << getName()
            << "<br />"
            << "<span class=\"info\">"
            << tr("Actors: ")
            << "</span>"
            << N
            << "</p>";

    outText << "<p class=\"description\">"
            << tr("The Eigenvector Centrality of each node is the i<sub>th</sub> element of "
                  "the leading eigenvector of the adjacency matrix, that is the "
                  "eigenvector corresponding to the largest positive eigenvalue. <br />"
                  "Proposed by Bonacich (1972), the Eigenvector Centrality is "
                  "an extension of the simpler Degree Centrality because it gives "
                  "each actor a score proportional to the scores of its neighbors. "
                  "Thus, a node may have high EVC score if it has lots of ties or "
                  "it has ties to other nodes with high EVC. <br />"
                  "The eigenvector centralities are also known as Gould indices.")
            << "<br />"
            << tr("EVC' is the scaled EVC (EVC divided by max EVC).")
            << "<br />"
            << tr("EVC'' is the standardized index (EVC divided by the sum of all EVCs).")
            << "<br />"
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("EVC range: ")
            << "</span>"
            << tr("0 &le; EVC &lt; 1 (The eigenvector has unit euclidean length) ")
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("EVC' range: ")
            << "</span>"
            << tr("0 &le; EVC' &le; 1")
            << "</p>";

    writeScoreTableHTML(outText, {"EVC", "EVC'", "EVC''", "%EVC'"},
                        [this](GraphVertex *v) -> QVector<qreal> {
                            return {v->EVC(), v->SEVC(), v->EVC() / (sumEVC ? sumEVC : 1), 100 * v->SEVC()};
                        });

    if (minEVC == maxEVC)
    {
        outText << "<p>"
                << tr("All nodes have the same EVC score.")
                << "</p>";
    }
    else
    {
        outText << "<p>";
        outText << "<span class=\"info\">"
                << tr("Max EVC = ")
                << "</span>"
                << maxEVC << " (node " << maxNodeEVC << ")"
                << "<br />"
                << "<span class=\"info\">"
                << tr("Min EVC = ")
                << "</span>"
                << minEVC << " (node " << minNodeEVC << ")"
                << "<br />"
                << "<span class=\"info\">"
                << tr("EVC classes = ")
                << "</span>"
                << classesEVC
                << "</p>";
    }

    outText << "<p>";
    outText << "<span class=\"info\">"
            << tr("EVC Sum = ")
            << "</span>"
            << sumEVC
            << "<br/>"
            << "<span class=\"info\">"
            << tr("EVC Mean = ")
            << "</span>"
            << meanEVC
            << "<br/>"
            << "<span class=\"info\">"
            << tr("EVC Variance = ")
            << "</span>"
            << varianceEVC
            << "<br/>";
    outText << "</p>";

    if (m_reportsChartType != ChartType::None)
    {
        outText << "<h2>";
        outText << tr("EVC' DISTRIBUTION")
                << "</h2>";
        outText << "<p>";
        outText << "<img style=\"width:100%;\" src=\""
                << distImageFileName
                << "\" />";
    }

    outText << "<h2>";
    outText << tr("GROUP EIGENVECTOR CENTRALIZATION (GEC)")
            << "</h2>";

    outText << "<p>"
            << tr("Since there is no way to compute Group Eigenvector Centralization, <br />"
                  "you can use Variance as a general centralization index. <br /><br />")
            << "<span class=\"info\">"
            << tr("Variance = ")
            << "</span>"
            << varianceEVC
            << "</p>";

    outText << "<p class=\"description\">"
            << tr("Variance = 0, when all nodes have the same EVC value, i.e. a "
                  "complete or a circle graph). <br />")
            << tr("Larger values of variance suggest larger variability between the "
                  "EVC' values. <br />")
            << "</p>";

    outText << "<p>&nbsp;</p>";
    outText << "<p class=\"small\">";
    outText << tr("Eigenvector Centrality report, <br />");
    outText << tr("Created by <a href=\"https://socnetv.org\" target=\"_blank\">Social Network Visualizer</a> v%1: %2")
                   .arg(VERSION)
                   .arg(actualDateTime.currentDateTime().toString(QString("ddd, dd.MMM.yyyy hh:mm:ss")));
    outText << "<br />";
    outText << tr("Computation time: %1 msecs").arg(computationTimer.elapsed());
    outText << "</p>";

    outText << htmlEnd;

    file.close();

    return true;
}

/**
 * @brief Writes the Katz Centrality report to a file, then displays it.
 * @param fileName
 * @param alpha
 * @param considerWeights
 * @param inverseWeights
 * @param dropIsolates
 * @param format
 */
bool Graph::writeCentralityKatz(const QString fileName,
                                const qreal &alpha,
                                const bool &considerWeights,
                                const bool &inverseWeights,
                                const bool &dropIsolates,
                                const int &format)
{

    qCDebug(lcReporting) << "Writing Katz Centrality report to file:" << fileName;

    QElapsedTimer computationTimer;
    computationTimer.start();

    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        qCDebug(lcReporting) << "Could not open file for writing. Abort.";
        progressStatus(tr("Error. Could not write to ") + fileName);
        return false;
    }
    QTextStream outText(&file);

    centralityKatz(alpha, considerWeights, inverseWeights, dropIsolates);
    if (progressCanceled())
    {
        file.close();
        progressStatus(tr("Computation canceled."));
        return false;
    }

    if (format == ReportFormat::Csv)
    {
        writeScoreTableCSV(outText, {"KC", "KC'", "KC''", "%KC'"},
                           [this](GraphVertex *v) -> QVector<qreal> {
                               return {v->KC(), v->SKC(), v->KC() / (sumKC ? sumKC : 1), 100 * v->SKC()};
                           });
        file.close();
        return true;
    }

    QString distImageFileName;

    if (m_reportsChartType != ChartType::None)
    {

        distImageFileName = QFileInfo(fileName).canonicalPath() +
                            QDir::separator() + QFileInfo(fileName).completeBaseName() + ".png";
    }

    prominenceDistribution(IndexType::KATZ, m_reportsChartType, distImageFileName);

    int N = vertices();

    QString pMsg = tr("Writing Katz Centrality scores to file. \nPlease wait...");
    progressStatus(pMsg);

    outText.setRealNumberPrecision(m_reportsRealPrecision);

    outText << htmlHead;

    outText << "<h1>";
    outText << tr("KATZ CENTRALITY (KC)");
    outText << "</h1>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Network name: ")
            << "</span>"
            << getName()
            << "<br />"
            << "<span class=\"info\">"
            << tr("Actors: ")
            << "</span>"
            << N
            << "<br />"
            << "<span class=\"info\">"
            << tr("Alpha: ")
            << "</span>"
            << alpha
            << "</p>";

    outText << "<p class=\"description\">"
            << tr("Katz Centrality gives each actor credit for indirect connections, not just "
                  "direct ones, discounted the further away they are: a direct tie counts full "
                  "price, a 2-hop tie counts alpha times as much, a 3-hop tie counts "
                  "alpha<sup>2</sup> times as much, and so on. <br />"
                  "Proposed by Katz (1953), it generalizes Degree Centrality by counting "
                  "walks of every length, not just length 1.")
            << "<br />"
            << tr("KC' is the scaled KC (KC divided by max KC).")
            << "<br />"
            << tr("KC'' is the standardized index (KC divided by the sum of all KCs).")
            << "<br />"
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("KC' range: ")
            << "</span>"
            << tr("0 &le; KC' &le; 1")
            << "</p>";

    writeScoreTableHTML(outText, {"KC", "KC'", "KC''", "%KC'"},
                        [this](GraphVertex *v) -> QVector<qreal> {
                            return {v->KC(), v->SKC(), v->KC() / (sumKC ? sumKC : 1), 100 * v->SKC()};
                        });

    if (minKC == maxKC)
    {
        outText << "<p>"
                << tr("All nodes have the same KC score.")
                << "</p>";
    }
    else
    {
        outText << "<p>";
        outText << "<span class=\"info\">"
                << tr("Max KC = ")
                << "</span>"
                << maxKC << " (node " << maxNodeKC << ")"
                << "<br />"
                << "<span class=\"info\">"
                << tr("Min KC = ")
                << "</span>"
                << minKC << " (node " << minNodeKC << ")"
                << "<br />"
                << "<span class=\"info\">"
                << tr("KC classes = ")
                << "</span>"
                << classesKC
                << "</p>";
    }

    outText << "<p>";
    outText << "<span class=\"info\">"
            << tr("KC Sum = ")
            << "</span>"
            << sumKC
            << "<br/>"
            << "<span class=\"info\">"
            << tr("KC Mean = ")
            << "</span>"
            << meanKC
            << "<br/>"
            << "<span class=\"info\">"
            << tr("KC Variance = ")
            << "</span>"
            << varianceKC
            << "<br/>";
    outText << "</p>";

    if (m_reportsChartType != ChartType::None)
    {
        outText << "<h2>";
        outText << tr("KC' DISTRIBUTION")
                << "</h2>";
        outText << "<p>";
        outText << "<img style=\"width:100%;\" src=\""
                << distImageFileName
                << "\" />";
    }

    outText << "<p>&nbsp;</p>";
    outText << "<p class=\"small\">";
    outText << tr("Katz Centrality report, <br />");
    outText << tr("Created by <a href=\"https://socnetv.org\" target=\"_blank\">Social Network Visualizer</a> v%1: %2")
                   .arg(VERSION)
                   .arg(actualDateTime.currentDateTime().toString(QString("ddd, dd.MMM.yyyy hh:mm:ss")));
    outText << "<br />";
    outText << tr("Computation time: %1 msecs").arg(computationTimer.elapsed());
    outText << "</p>";

    outText << htmlEnd;

    file.close();

    return true;
}

bool Graph::writeCentralityBonacich(const QString fileName,
                                    const qreal &alpha,
                                    const qreal &beta,
                                    const bool &considerWeights,
                                    const bool &inverseWeights,
                                    const bool &dropIsolates,
                                    const int &format)
{

    qCDebug(lcReporting) << "Writing Bonacich Power Centrality report to file:" << fileName;

    QElapsedTimer computationTimer;
    computationTimer.start();

    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        qCDebug(lcReporting) << "Could not open file for writing. Abort.";
        progressStatus(tr("Error. Could not write to ") + fileName);
        return false;
    }
    QTextStream outText(&file);

    centralityBonacich(alpha, beta, considerWeights, inverseWeights, dropIsolates);
    if (progressCanceled())
    {
        file.close();
        progressStatus(tr("Computation canceled."));
        return false;
    }

    if (format == ReportFormat::Csv)
    {
        writeScoreTableCSV(outText, {"BPC", "BPC'", "BPC''", "%BPC'"},
                           [this](GraphVertex *v) -> QVector<qreal> {
                               return {v->BPC(), v->SBPC(), v->BPC() / (sumBPC ? sumBPC : 1), 100 * v->SBPC()};
                           });
        file.close();
        return true;
    }

    QString distImageFileName;

    if (m_reportsChartType != ChartType::None)
    {

        distImageFileName = QFileInfo(fileName).canonicalPath() +
                            QDir::separator() + QFileInfo(fileName).completeBaseName() + ".png";
    }

    prominenceDistribution(IndexType::BPC, m_reportsChartType, distImageFileName);

    int N = vertices();

    QString pMsg = tr("Writing Bonacich Power Centrality scores to file. \nPlease wait...");
    progressStatus(pMsg);

    outText.setRealNumberPrecision(m_reportsRealPrecision);

    outText << htmlHead;

    outText << "<h1>";
    outText << tr("BONACICH POWER CENTRALITY (BPC)");
    outText << "</h1>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Network name: ")
            << "</span>"
            << getName()
            << "<br />"
            << "<span class=\"info\">"
            << tr("Actors: ")
            << "</span>"
            << N
            << "<br />"
            << "<span class=\"info\">"
            << tr("Alpha: ")
            << "</span>"
            << alpha
            << "<br />"
            << "<span class=\"info\">"
            << tr("Beta: ")
            << "</span>"
            << beta
            << "</p>";

    outText << "<p class=\"description\">"
            << tr("Bonacich Power Centrality is like Katz Centrality - credit for indirect "
                  "connections, discounted the further away they are - but beta can be "
                  "negative, in which case being tied to well-connected others "
                  "<i>hurts</i> rather than helps a node's score (e.g. a buyer connected to "
                  "powerful sellers has less bargaining power the more powerful those sellers "
                  "are). alpha is a free overall scale factor that does not change the ranking, "
                  "only the numbers' size.")
            << "<br />"
            << tr("BPC' is the scaled BPC (BPC divided by max BPC).")
            << "<br />"
            << tr("BPC'' is the standardized index (BPC divided by the sum of all BPCs).")
            << "<br />"
            << "</p>";

    if (beta < 0)
    {
        outText << "<p>"
                << "<span class=\"info\">"
                << tr("Note: ")
                << "</span>"
                << tr("beta is negative, so BPC scores may be negative and BPC' is not "
                      "guaranteed to fall within [0, 1].")
                << "</p>";
    }
    else
    {
        outText << "<p>"
                << "<span class=\"info\">"
                << tr("BPC' range: ")
                << "</span>"
                << tr("0 &le; BPC' &le; 1")
                << "</p>";
    }

    writeScoreTableHTML(outText, {"BPC", "BPC'", "BPC''", "%BPC'"},
                        [this](GraphVertex *v) -> QVector<qreal> {
                            return {v->BPC(), v->SBPC(), v->BPC() / (sumBPC ? sumBPC : 1), 100 * v->SBPC()};
                        });

    if (minBPC == maxBPC)
    {
        outText << "<p>"
                << tr("All nodes have the same BPC score.")
                << "</p>";
    }
    else
    {
        outText << "<p>";
        outText << "<span class=\"info\">"
                << tr("Max BPC = ")
                << "</span>"
                << maxBPC << " (node " << maxNodeBPC << ")"
                << "<br />"
                << "<span class=\"info\">"
                << tr("Min BPC = ")
                << "</span>"
                << minBPC << " (node " << minNodeBPC << ")"
                << "<br />"
                << "<span class=\"info\">"
                << tr("BPC classes = ")
                << "</span>"
                << classesBPC
                << "</p>";
    }

    outText << "<p>";
    outText << "<span class=\"info\">"
            << tr("BPC Sum = ")
            << "</span>"
            << sumBPC
            << "<br/>"
            << "<span class=\"info\">"
            << tr("BPC Mean = ")
            << "</span>"
            << meanBPC
            << "<br/>"
            << "<span class=\"info\">"
            << tr("BPC Variance = ")
            << "</span>"
            << varianceBPC
            << "<br/>";
    outText << "</p>";

    if (m_reportsChartType != ChartType::None)
    {
        outText << "<h2>";
        outText << tr("BPC' DISTRIBUTION")
                << "</h2>";
        outText << "<p>";
        outText << "<img style=\"width:100%;\" src=\""
                << distImageFileName
                << "\" />";
    }

    outText << "<p>&nbsp;</p>";
    outText << "<p class=\"small\">";
    outText << tr("Bonacich Power Centrality report, <br />");
    outText << tr("Created by <a href=\"https://socnetv.org\" target=\"_blank\">Social Network Visualizer</a> v%1: %2")
                   .arg(VERSION)
                   .arg(actualDateTime.currentDateTime().toString(QString("ddd, dd.MMM.yyyy hh:mm:ss")));
    outText << "<br />";
    outText << tr("Computation time: %1 msecs").arg(computationTimer.elapsed());
    outText << "</p>";

    outText << htmlEnd;

    file.close();

    return true;
}

/**
 * @brief Writes the Degree Centrality to a file
 * @param fileName
 * @param considerWeights
 * @param dropIsolates
 */
bool Graph::writeCentralityDegree(const QString fileName,
                                  const bool considerWeights,
                                  const bool dropIsolates,
                                  const int &format)
{

    qCDebug(lcReporting) << "Writing Degree Centrality report to file:" << fileName
             << "considerWeights:" << considerWeights
             << "dropIsolates:" << dropIsolates;

    QElapsedTimer computationTimer;
    computationTimer.start();

    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        qCDebug(lcReporting) << "Could not open file for writing. Abort.";
        progressStatus(tr("Error. Could not write to ") + fileName);
        return false; 
    }
    QTextStream outText(&file);

    centralityDegree(considerWeights, dropIsolates);
    if (progressCanceled())
    {
        file.close();
        progressStatus(tr("Computation canceled."));
        return false;
    }

    if (format == ReportFormat::Csv)
    {
        writeScoreTableCSV(outText, {"DC", "DC'", "%DC'"},
                           [](GraphVertex *v) -> QVector<qreal> {
                               return {v->DC(), v->SDC(), 100 * v->SDC()};
                           },
                           [dropIsolates](GraphVertex *v) {
                               return dropIsolates && v->isIsolated();
                           });
        file.close();
        return true;
    }

    QString distImageFileName;

    if (m_reportsChartType != ChartType::None)
    {

        distImageFileName = QFileInfo(fileName).canonicalPath() +
                            QDir::separator() + QFileInfo(fileName).completeBaseName() + ".png";
    }

    prominenceDistribution(IndexType::DC, m_reportsChartType, distImageFileName);

    qreal maxIndexDC = vertices(dropIsolates) - 1.0;

    int N = vertices();

    outText << htmlHead;

    outText.setRealNumberPrecision(m_reportsRealPrecision);

    QString pMsg = tr("Writing out-Degree Centralities. \nPlease wait...");
    progressStatus(pMsg);

    outText << "<h1>";
    outText << tr("DEGREE CENTRALITY (DC) REPORT");
    outText << "</h1>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Network name: ")
            << "</span>"
            << getName()
            << "<br />"
            << "<span class=\"info\">"
            << tr("Actors: ")
            << "</span>"
            << N
            << "</p>";

    outText << "<p class=\"description\">"
            << tr("In undirected networks, the DC index is the sum of edges attached to a node u. <br />"
                  "In directed networks, the index is the sum of outbound arcs from node u "
                  "to all adjacent nodes (also called \"outDegree Centrality\"). <br />"
                  "If the network is weighted, the DC score is the sum of weights of outbound "
                  "edges from node u to all adjacent nodes.<br />"
                  "Note: To compute inDegree Centrality, use the Degree Prestige measure.")
            << "<br />"
            << tr("DC' is the standardized index (DC divided by N-1 (non-valued nets) or by sumDC (valued nets).")
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("DC range: ")
            << "</span>"
            << tr("0 &le; DC &le; ");
    if (considerWeights)
        outText << infinity;
    else
        outText << maxIndexDC;
    outText << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("DC' range: ")
            << "</span>"
            << tr("0 &le; DC' &le; 1")
            << "</p>";

    writeScoreTableHTML(outText, {"DC", "DC'", "%DC'"},
                        [](GraphVertex *v) -> QVector<qreal> {
                            return {v->DC(), v->SDC(), 100 * v->SDC()};
                        },
                        [dropIsolates](GraphVertex *v) {
                            return dropIsolates && v->isIsolated();
                        });

    if (minSDC == maxSDC)
    {
        outText << "<p>"
                << tr("All nodes have the same DC score.")
                << "</p>";
    }
    else
    {
        outText << "<p>";
        outText << "<span class=\"info\">"
                << tr("DC Sum = ")
                << "</span>"
                << sumDC
                << "</p>";

        outText << "<p>";
        outText << "<span class=\"info\">"
                << tr("Max DC' = ")
                << "</span>"
                << maxSDC << " (node " << maxNodeSDC << ")"
                << "<br />"
                << "<span class=\"info\">"
                << tr("Min DC' = ")
                << "</span>"
                << minSDC << " (node " << minNodeSDC << ")"
                << "<br />"
                << "<span class=\"info\">"
                << tr("DC' classes = ")
                << "</span>"
                << classesSDC
                << "</p>";
    }

    outText << "<p>";
    outText << "<span class=\"info\">"
            << tr("DC' Sum = ")
            << "</span>"
            << sumSDC
            << "<br/>"
            << "<span class=\"info\">"
            << tr("DC' Mean = ")
            << "</span>"
            << meanSDC
            << "<br/>"
            << "<span class=\"info\">"
            << tr("DC' Variance = ")
            << "</span>"
            << varianceSDC
            << "<br/>";
    outText << "</p>";

    if (m_reportsChartType != ChartType::None)
    {
        outText << "<h2>";
        outText << tr("DC' DISTRIBUTION")
                << "</h2>";
        outText << "<p>";
        outText << "<img style=\"width:100%;\" src=\""
                << distImageFileName
                << "\" />";
    }

    if (!considerWeights)
    {
        outText << "<h2>";
        outText << tr("GROUP DEGREE CENTRALIZATION (GDC)")
                << "</h2>";
        outText << "<p>";
        outText << "<span class=\"info\">"
                << tr("GDC = ")
                << "</span>"
                << groupDC
                << "</p>";

        outText << "<p>"
                << "<span class=\"info\">"
                << tr("GDC range: ")
                << "</span>"
                << " 0 &le; GDC &le; 1"
                << "</p>";

        outText << "<p class=\"description\">"
                << tr("GDC = 0, when all out-degrees are equal (i.e. regular lattice).")
                << "<br />"
                << tr("GDC = 1, when one node completely dominates or overshadows the other nodes.")
                << "<br />"
                << "(Wasserman & Faust, formula 5.5, p. 177)"
                << "<br />"
                << "(Wasserman & Faust, p. 101)"
                << "</p>";
    }
    else
        outText << "<p class=\"description\">"
                << tr("Because this graph is weighted, we cannot compute Group Centralization")
                << "<br />"
                << tr("You can use variance as a group-level centralization measure.")
                << "</p>";

    outText << "<p>&nbsp;</p>";
    outText << "<p class=\"small\">";
    outText << tr("Degree Centrality report, <br />");
    outText << tr("Created by <a href=\"https://socnetv.org\" target=\"_blank\">Social Network Visualizer</a> v%1: %2")
                   .arg(VERSION)
                   .arg(actualDateTime.currentDateTime().toString(QString("ddd, dd.MMM.yyyy hh:mm:ss")));
    outText << "<br />";
    outText << tr("Computation time: %1 msecs").arg(computationTimer.elapsed());
    outText << "</p>";

    outText << htmlEnd;

    file.close();

    return true;
}

/**
 * @brief Writes the Signed Degree Centrality (WS18 P3) to a file
 *
 * Unlike writeCentralityDegree(), this is a minimal report: just the per-node score table for
 * the four pos/neg/ratio/net variants. No distribution chart, no sum/mean/variance/classes
 * section, no group centralization - centralitySignedDegree() deliberately doesn't compute any
 * graph-wide/standardized statistics (see its own doc comment), so there is nothing to report
 * beyond the raw per-vertex values.
 *
 * @param fileName
 * @param considerWeights
 * @param dropIsolates
 */
bool Graph::writeCentralitySignedDegree(const QString fileName,
                                        const bool considerWeights,
                                        const bool dropIsolates,
                                        const int &format)
{
    qCDebug(lcReporting) << "Writing Signed Degree Centrality report to file:" << fileName
             << "considerWeights:" << considerWeights
             << "dropIsolates:" << dropIsolates;

    QElapsedTimer computationTimer;
    computationTimer.start();

    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        qCDebug(lcReporting) << "Could not open file for writing. Abort.";
        progressStatus(tr("Error. Could not write to ") + fileName);
        return false;
    }
    QTextStream outText(&file);

    centralitySignedDegree(considerWeights, dropIsolates);
    if (progressCanceled())
    {
        file.close();
        progressStatus(tr("Computation canceled."));
        return false;
    }

    auto rowValues = [](GraphVertex *v) -> QVector<qreal> {
        return {v->signedDegreePos(), v->signedDegreeNeg(), v->signedDegreeRatio(), v->signedDegreeNet()};
    };
    auto isBlanked = [dropIsolates](GraphVertex *v) {
        return dropIsolates && v->isIsolated();
    };

    if (format == ReportFormat::Csv)
    {
        writeScoreTableCSV(outText, {"pos", "neg", "ratio", "net"}, rowValues, isBlanked);
        file.close();
        return true;
    }

    int N = vertices();

    outText << htmlHead;

    outText.setRealNumberPrecision(m_reportsRealPrecision);

    progressStatus(tr("Writing Signed Degree Centralities. \nPlease wait..."));

    outText << "<h1>";
    outText << tr("SIGNED DEGREE CENTRALITY REPORT");
    outText << "</h1>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Network name: ")
            << "</span>"
            << getName()
            << "<br />"
            << "<span class=\"info\">"
            << tr("Actors: ")
            << "</span>"
            << N
            << "</p>";

    outText << "<p class=\"description\">"
            << tr("Out-degree split by tie sign, for signed networks. "
                  "pos is how many positive ties a node sends (or their summed strength, if "
                  "weights are considered); neg is the same for negative ties; "
                  "ratio = pos / (pos+neg), the fraction of a node's ties that are positive "
                  "(0 for a node with no ties either way); net = pos - neg, a single signed "
                  "balance score.<br />"
                  "Out-degree only: to compute in-degree, use the Degree Prestige measure.<br />"
                  "If this network has no negative ties, neg will be 0 and ratio 1.0 for every "
                  "node - a valid result, showing the network has no negative ties to report.")
            << "</p>";

    writeScoreTableHTML(outText, {"pos", "neg", "ratio", "net"}, rowValues, isBlanked);

    outText << "<p>&nbsp;</p>";
    outText << "<p class=\"small\">";
    outText << tr("Signed Degree Centrality report, <br />");
    outText << tr("Created by <a href=\"https://socnetv.org\" target=\"_blank\">Social Network Visualizer</a> v%1: %2")
                   .arg(VERSION)
                   .arg(actualDateTime.currentDateTime().toString(QString("ddd, dd.MMM.yyyy hh:mm:ss")));
    outText << "<br />";
    outText << tr("Computation time: %1 msecs").arg(computationTimer.elapsed());
    outText << "</p>";

    outText << htmlEnd;

    file.close();

    return true;
}

/**
 * @brief Writes PN Centrality (WS18 P3, Everett & Borgatti 2014) to a file
 *
 * Minimal report, same shape as writeCentralitySignedDegree(): just the per-node score table -
 * no distribution chart, no sum/mean/variance/classes section. centralityPN() computes a single
 * raw score with no standardized variant (the reference formula doesn't define one), so there is
 * nothing to report beyond that.
 *
 * @param fileName
 * @param mode
 * @param dropIsolates
 */
bool Graph::writeCentralityPN(const QString fileName,
                              const PNMode mode,
                              const bool &dropIsolates,
                              const int &format)
{
    qCDebug(lcReporting) << "Writing PN Centrality report to file:" << fileName
             << "mode:" << static_cast<int>(mode)
             << "dropIsolates:" << dropIsolates;

    QElapsedTimer computationTimer;
    computationTimer.start();

    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        qCDebug(lcReporting) << "Could not open file for writing. Abort.";
        progressStatus(tr("Error. Could not write to ") + fileName);
        return false;
    }
    QTextStream outText(&file);

    centralityPN(mode, dropIsolates);
    if (progressCanceled())
    {
        file.close();
        progressStatus(tr("Computation canceled."));
        return false;
    }

    auto rowValues = [](GraphVertex *v) -> QVector<qreal> {
        return {v->PN()};
    };
    auto isBlanked = [dropIsolates](GraphVertex *v) {
        return dropIsolates && v->isIsolated();
    };

    if (format == ReportFormat::Csv)
    {
        writeScoreTableCSV(outText, {"PN"}, rowValues, isBlanked);
        file.close();
        return true;
    }

    int N = vertices();

    outText << htmlHead;

    outText.setRealNumberPrecision(m_reportsRealPrecision);

    progressStatus(tr("Writing PN Centrality scores. \nPlease wait..."));

    outText << "<h1>";
    outText << tr("PN CENTRALITY REPORT");
    outText << "</h1>";

    const QString modeStr = (mode == PNMode::Out) ? tr("Out") : (mode == PNMode::In) ? tr("In") : tr("All");

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Network name: ")
            << "</span>"
            << getName()
            << "<br />"
            << "<span class=\"info\">"
            << tr("Actors: ")
            << "</span>"
            << N
            << "<br />"
            << "<span class=\"info\">"
            << tr("Mode: ")
            << "</span>"
            << modeStr
            << "</p>";

    outText << "<p class=\"description\">"
            << tr("A centrality measure built for signed networks: a negative tie from someone "
                  "who is themselves highly (positively) prominent hurts more than one from "
                  "someone marginalized - a negative tie from someone universally disliked can "
                  "even read as a positive signal. Considers tie sign only (positive/negative); "
                  "tie strength is not used.<br />"
                  "If this network has no negative ties, PN still produces a real, meaningful "
                  "score (not an error) - it uses the same walk-counting formula as Katz "
                  "Centrality but with a fixed decay parameter, so the numbers won't match a "
                  "Katz run unless its Alpha happens to equal PN's fixed value.<br />"
                  "Everett, M. and Borgatti, S. (2014). Networks containing negative ties. "
                  "Social Networks 38, 111-120.")
            << "</p>";

    writeScoreTableHTML(outText, {"PN"}, rowValues, isBlanked);

    outText << "<p>&nbsp;</p>";
    outText << "<p class=\"small\">";
    outText << tr("PN Centrality report, <br />");
    outText << tr("Created by <a href=\"https://socnetv.org\" target=\"_blank\">Social Network Visualizer</a> v%1: %2")
                   .arg(VERSION)
                   .arg(actualDateTime.currentDateTime().toString(QString("ddd, dd.MMM.yyyy hh:mm:ss")));
    outText << "<br />";
    outText << tr("Computation time: %1 msecs").arg(computationTimer.elapsed());
    outText << "</p>";

    outText << htmlEnd;

    file.close();

    return true;
}

/**
 * @brief Writes the closeness centralities to a file
 * @param fileName
 * @param considerWeights
 * @param inverseWeights
 * @param dropIsolates
 */
bool Graph::writeCentralityCloseness(const QString fileName,
                                     const bool considerWeights,
                                     const bool inverseWeights,
                                     const bool dropIsolates,
                                     const int &format)
{

    QElapsedTimer computationTimer;
    computationTimer.start();

    qCDebug(lcReporting) << "Writing closeness Centrality report to file:" << fileName
             << "considerWeights" << considerWeights
             << "inverseWeights" << inverseWeights
             << "dropIsolates" << dropIsolates
             << "m_reportsLabelLength" << m_reportsLabelLength;

    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        qCDebug(lcReporting) << "Could not open file for writing. Abort.";
        progressStatus(tr("Error. Could not write to ") + fileName);
        return false;
    }
    QTextStream outText(&file);

    graphDistancesGeodesic(true, considerWeights, inverseWeights, dropIsolates);
    if (progressCanceled())
    {
        file.close();
        progressStatus(tr("Computation canceled."));
        return false;
    }
    if (negativeWeightsDetected())
    {
        file.close();
        progressStatus(tr("Computation refused: the network contains negative edge weight(s), "
                          "which this measure does not support."));
        return false;
    }

    if (format == ReportFormat::Csv)
    {
        writeScoreTableCSV(outText, {"CC", "CC'", "%CC'"},
                           [](GraphVertex *v) -> QVector<qreal> {
                               return {v->CC(), v->SCC(), 100 * v->SCC()};
                           },
                           [dropIsolates](GraphVertex *v) {
                               return dropIsolates && v->isIsolated();
                           });
        file.close();
        return true;
    }

    QString distImageFileName;

    if (m_reportsChartType != ChartType::None)
    {
        distImageFileName = QFileInfo(fileName).canonicalPath() +
                            QDir::separator() + QFileInfo(fileName).completeBaseName() + ".png";
    }

    prominenceDistribution(IndexType::CC, m_reportsChartType, distImageFileName);

    int N = vertices();

    QString pMsg = tr("Writing Closeness Centrality scores to file. \nPlease wait ...");
    progressStatus(pMsg);

    outText << htmlHead;

    outText.setRealNumberPrecision(m_reportsRealPrecision);

    outText << "<h1>";
    outText << tr("CLOSENESS CENTRALITY (CC) REPORT");
    outText << "</h1>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Network name: ")
            << "</span>"
            << getName()
            << "<br />"
            << "<span class=\"info\">"
            << tr("Actors: ")
            << "</span>"
            << N
            << "</p>";

    outText << "<p class=\"description\">"
            << tr("The CC index is the inverted sum of geodesic distances "
                  "from each node u to all other nodes. ")
            << "<br />"
            << tr("Note: The CC index considers outbound arcs only and "
                  "isolate nodes are dropped by default. ")
            << "<br />"
            << tr("Read the Manual for more.")
            << "<br />"
            << tr("CC' is the standardized index (CC multiplied by (N-1 minus isolates)).")
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("CC range: ")
            << "</span>"
            << tr("0 &le; CC &le; ") << 1.0 / maxIndexCC
            << tr(" ( 1 / Number of node pairs excluding u)")
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("CC' range: ")
            << "</span>"
            << tr("0 &le; CC' &le; 1  (CC'=1 when a node is the center of a star graph)")
            << "</p>";

    writeScoreTableHTML(outText, {"CC", "CC'", "%CC'"},
                        [](GraphVertex *v) -> QVector<qreal> {
                            return {v->CC(), v->SCC(), 100 * v->SCC()};
                        },
                        [dropIsolates](GraphVertex *v) {
                            return dropIsolates && v->isIsolated();
                        });

    if (minSCC == maxSCC)
    {
        outText << "<p>"
                << tr("All nodes have the same CC score.")
                << "</p>";
    }
    else
    {
        outText << "<p>";
        outText << "<span class=\"info\">"
                << tr("CC Sum = ")
                << "</span>"
                << sumCC
                << "</p>";

        outText << "<p>";
        outText << "<span class=\"info\">"
                << tr("Max CC' = ")
                << "</span>"
                << maxSCC << " (node " << maxNodeSCC << ")"
                << "<br />"
                << "<span class=\"info\">"
                << tr("Min CC' = ")
                << "</span>"
                << minSCC << " (node " << minNodeSCC << ")"
                << "<br />"
                << "<span class=\"info\">"
                << tr("CC' classes = ")
                << "</span>"
                << classesSCC
                << "</p>";
    }

    outText << "<p>";
    outText << "<span class=\"info\">"
            << tr("CC' Sum = ")
            << "</span>"
            << sumSCC
            << "<br/>"
            << "<span class=\"info\">"
            << tr("CC' Mean = ")
            << "</span>"
            << meanSCC
            << "<br/>"
            << "<span class=\"info\">"
            << tr("CC' Variance = ")
            << "</span>"
            << varianceSCC
            << "<br/>";
    outText << "</p>";

    if (m_reportsChartType != ChartType::None)
    {
        outText << "<h2>";
        outText << tr("CC' DISTRIBUTION")
                << "</h2>";
        outText << "<p>";
        outText << "<img style=\"width:100%;\" src=\""
                << distImageFileName
                << "\" />";
    }

    if (!considerWeights)
    {
        outText << "<h2>";
        outText << tr("GROUP CLOSENESS CENTRALIZATION (GCC)")
                << "</h2>";
        outText << "<p>";
        outText << "<span class=\"info\">"
                << tr("GCC = ")
                << "</span>"
                << groupCC
                << "</p>";

        outText << "<p>"
                << "<span class=\"info\">"
                << tr("GCC range: ")
                << "</span>"
                << " 0 &le; GCC &le; 1"
                << "</p>";

        outText << "<p class=\"description\">"
                << tr("GCC = 0, when the lengths of the geodesics are all equal, "
                      "i.e. a complete or a circle graph.")
                << "<br />"
                << tr("GCC = 1, when one node has geodesics of length 1 to all the "
                      "other nodes, and the other nodes have geodesics of length 2. "
                      "to the remaining (N-2) nodes.")
                << "<br />"
                << tr("This is exactly the situation realised by a star graph.")
                << "<br />"
                << "(Wasserman & Faust, formula 5.9, p. 186-187)"
                << "</p>";
    }
    else
        outText << "<p class=\"description\">"
                << tr("Because this graph is weighted, we cannot compute Group Centralization")
                << "<br />"
                << tr("You can use variance as a group-level centralization measure.")
                << "</p>";

    outText << "<p>&nbsp;</p>";
    outText << "<p class=\"small\">";
    outText << tr("Closeness Centrality report, <br />");
    outText << tr("Created by <a href=\"https://socnetv.org\" target=\"_blank\">Social Network Visualizer</a> v%1: %2")
                   .arg(VERSION)
                   .arg(actualDateTime.currentDateTime().toString(QString("ddd, dd.MMM.yyyy hh:mm:ss")));
    outText << "<br />";
    outText << tr("Computation time: %1 msecs").arg(computationTimer.elapsed());
    outText << "</p>";

    outText << htmlEnd;

    file.close();

    return true;
}

/**
 * @brief Writes the "improved" closeness centrality indices to a file
 * @param fileName
 * @param considerWeights
 * @param inverseWeights
 * @param dropIsolates
 */
bool Graph::writeCentralityClosenessInfluenceRange(const QString fileName,
                                                   const bool considerWeights,
                                                   const bool inverseWeights,
                                                   const bool dropIsolates,
                                                   const int &format)
{

    qCDebug(lcReporting) << "Writing IR Closeness Centrality report to file:" << fileName;

    QElapsedTimer computationTimer;
    computationTimer.start();

    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        qCDebug(lcReporting) << "Could not open file for writing. Abort.";
        progressStatus(tr("Error. Could not write to ") + fileName);
        return false;
    }
    QTextStream outText(&file);

    centralityClosenessIR(considerWeights, inverseWeights, dropIsolates);
    if (progressCanceled())
    {
        file.close();
        progressStatus(tr("Computation canceled."));
        return false;
    }

    if (format == ReportFormat::Csv)
    {
        writeScoreTableCSV(outText, {"IRCC", "%IRCC'"},
                           [](GraphVertex *v) -> QVector<qreal> {
                               return {v->IRCC(), 100 * v->SIRCC()};
                           },
                           [dropIsolates](GraphVertex *v) {
                               return dropIsolates && v->isIsolated();
                           });
        file.close();
        return true;
    }

    QString distImageFileName;

    if (m_reportsChartType != ChartType::None)
    {

        distImageFileName = QFileInfo(fileName).canonicalPath() +
                            QDir::separator() + QFileInfo(fileName).completeBaseName() + ".png";
    }

    prominenceDistribution(IndexType::IRCC, m_reportsChartType, distImageFileName);

    int N = vertices();

    QString pMsg = tr("Writing Influence Range Centrality scores. \n"
                      "Please wait");
    progressStatus(pMsg);

    outText << htmlHead;

    outText.setRealNumberPrecision(m_reportsRealPrecision);

    outText << "<h1>";
    outText << tr("INFLUENCE RANGE CLOSENESS CENTRALITY (IRCC)");
    outText << "</h1>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Network name: ")
            << "</span>"
            << getName()
            << "<br />"
            << "<span class=\"info\">"
            << tr("Actors: ")
            << "</span>"
            << N
            << "</p>";

    outText << "<p class=\"description\">"
            << tr("The IRCC index of a node u is the ratio of the fraction of nodes "
                  "reachable by node u to the average distance of these nodes from u  "
                  "(Wasserman & Faust, formula 5.22, p. 201)<br />"
                  "Thus, this measure is similar to Closeness Centrality "
                  "but it counts only outbound distances from each actor to other reachable nodes. <br />"
                  "This measure is useful for directed networks which are "
                  "not strongly connected (thus the ordinary CC index cannot be computed).<br />"
                  "In undirected networks, the IRCC has the same properties and yields "
                  "the same results as the ordinary Closeness Centrality.<br />"
                  "Read the Manual for more. ")

            << "<br />"
            << tr("IRCC is standardized.")
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("IRCC range: ")
            << "</span>"
            << tr("0 &le; IRCC &le; 1  (IRCC is a ratio)")
            << "</p>";

    writeScoreTableHTML(outText, {"IRCC", "%IRCC'"},
                        [](GraphVertex *v) -> QVector<qreal> {
                            return {v->IRCC(), 100 * v->SIRCC()};
                        },
                        [dropIsolates](GraphVertex *v) {
                            return dropIsolates && v->isIsolated();
                        });

    if (minIRCC == maxIRCC)
    {
        outText << "<p>"
                << tr("All nodes have the same IRCC score.")
                << "</p>";
    }
    else
    {
        outText << "<p>";
        outText << "<span class=\"info\">"
                << tr("Max IRCC = ")
                << "</span>"
                << maxIRCC << " (node " << maxNodeIRCC << ")"
                << "<br />"
                << "<span class=\"info\">"
                << tr("Min IRCC = ")
                << "</span>"
                << minIRCC << " (node " << minNodeIRCC << ")"
                << "<br />"
                << "<span class=\"info\">"
                << tr("IRCC classes = ")
                << "</span>"
                << classesIRCC
                << "</p>";
    }

    outText << "<p>";
    outText << "<span class=\"info\">"
            << tr("IRCC Sum = ")
            << "</span>"
            << sumIRCC
            << "<br/>"
            << "<span class=\"info\">"
            << tr("IRCC Mean = ")
            << "</span>"
            << meanIRCC
            << "<br/>"
            << "<span class=\"info\">"
            << tr("IRCC Variance = ")
            << "</span>"
            << varianceIRCC
            << "<br/>";
    outText << "</p>";

    if (m_reportsChartType != ChartType::None)
    {
        outText << "<h2>";
        outText << tr("IRCC DISTRIBUTION")
                << "</h2>";
        outText << "<p>";
        outText << "<img style=\"width:100%;\" src=\""
                << distImageFileName
                << "\" />";
    }

    outText << "<p>&nbsp;</p>";
    outText << "<p class=\"small\">";
    outText << tr("Influence Range Closeness Centrality report, <br />");
    outText << tr("Created by <a href=\"https://socnetv.org\" target=\"_blank\">Social Network Visualizer</a> v%1: %2")
                   .arg(VERSION)
                   .arg(actualDateTime.currentDateTime().toString(QString("ddd, dd.MMM.yyyy hh:mm:ss")));
    outText << "<br />";
    outText << tr("Computation time: %1 msecs").arg(computationTimer.elapsed());
    outText << "</p>";

    outText << htmlEnd;

    file.close();

    return true;
}

/**
 * @brief Writes Betweenness centralities to file
 * @param fileName
 * @param considerWeights
 * @param inverseWeights
 * @param dropIsolates
 */
bool Graph::writeCentralityBetweenness(const QString fileName,
                                       const bool considerWeights,
                                       const bool inverseWeights,
                                       const bool dropIsolates,
                                       const int &format)
{

    qCDebug(lcReporting) << "Writing Betweenness Centrality report to file:" << fileName;

    QElapsedTimer computationTimer;
    computationTimer.start();

    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        qCDebug(lcReporting) << "Could not open file for writing. Abort.";
        progressStatus(tr("Error. Could not write to ") + fileName);
        return false;
    }
    QTextStream outText(&file);

    graphDistancesGeodesic(true, considerWeights, inverseWeights, dropIsolates);
    if (progressCanceled())
    {
        file.close();
        progressStatus(tr("Computation canceled."));
        return false;
    }
    if (negativeWeightsDetected())
    {
        file.close();
        progressStatus(tr("Computation refused: the network contains negative edge weight(s), "
                          "which this measure does not support."));
        return false;
    }

    if (format == ReportFormat::Csv)
    {
        writeScoreTableCSV(outText, {"BC", "BC'", "%BC'"},
                           [](GraphVertex *v) -> QVector<qreal> {
                               return {v->BC(), v->SBC(), 100 * v->SBC()};
                           },
                           [dropIsolates](GraphVertex *v) {
                               return dropIsolates && v->isIsolated();
                           });
        file.close();
        return true;
    }

    QString distImageFileName;

    if (m_reportsChartType != ChartType::None)
    {

        distImageFileName = QFileInfo(fileName).canonicalPath() +
                            QDir::separator() + QFileInfo(fileName).completeBaseName() + ".png";
    }

    prominenceDistribution(IndexType::BC, m_reportsChartType, distImageFileName);

    int N = vertices();

    QString pMsg = tr("Writing Betweenness Centrality scores to file. \nPlease wait...");
    progressStatus(pMsg);

    outText << htmlHead;

    outText.setRealNumberPrecision(m_reportsRealPrecision);

    outText << "<h1>";
    outText << tr("BETWEENNESS CENTRALITY (BC)");
    outText << "</h1>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Network name: ")
            << "</span>"
            << getName()
            << "<br />"
            << "<span class=\"info\">"
            << tr("Actors: ")
            << "</span>"
            << N
            << "</p>";

    outText << "<p class=\"description\">"
            << tr("The BC index of a node u is the sum of &delta;<sub>(s,t,u)</sub> for all s,t &isin; V ")
            << tr("where &delta;<sub>(s,t,u)</sub> is the ratio of all geodesics between "
                  "s and t which run through u. ")
            << "<br />"
            << tr("Read the Manual for more.")
            << "<br />"
            << tr("BC' is the standardized index (BC divided by (N-1)(N-2)/2 in symmetric nets or (N-1)(N-2) otherwise.")
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("BC range: ")
            << "</span>"
            << tr("0 &le; BC &le; ") << maxIndexBC
            << tr(" (Number of pairs of nodes excluding u)")
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("BC' range: ")
            << "</span>"
            << tr("0 &le; BC' &le; 1  (BC'=1 when the node falls on all geodesics)")
            << "</p>";

    writeScoreTableHTML(outText, {"BC", "BC'", "%BC'"},
                        [](GraphVertex *v) -> QVector<qreal> {
                            return {v->BC(), v->SBC(), 100 * v->SBC()};
                        },
                        [dropIsolates](GraphVertex *v) {
                            return dropIsolates && v->isIsolated();
                        });

    if (minSBC == maxSBC)
    {
        outText << "<p>"
                << tr("All nodes have the same BC score.")
                << "</p>";
    }
    else
    {
        outText << "<p>";
        outText << "<span class=\"info\">"
                << tr("BC Sum = ")
                << "</span>"
                << sumBC
                << "</p>";

        outText << "<p>";
        outText << "<span class=\"info\">"
                << tr("Max BC' = ")
                << "</span>"
                << maxSBC << " (node " << maxNodeSBC << ")"
                << "<br />"
                << "<span class=\"info\">"
                << tr("Min BC' = ")
                << "</span>"
                << minSBC << " (node " << minNodeSBC << ")"
                << "<br />"
                << "<span class=\"info\">"
                << tr("BC' classes = ")
                << "</span>"
                << classesSBC
                << "</p>";
    }

    outText << "<p>";
    outText << "<span class=\"info\">"
            << tr("BC' Sum = ")
            << "</span>"
            << sumSBC
            << "<br/>"
            << "<span class=\"info\">"
            << tr("BC' Mean = ")
            << "</span>"
            << meanSBC
            << "<br/>"
            << "<span class=\"info\">"
            << tr("BC' Variance = ")
            << "</span>"
            << varianceSBC
            << "<br/>";
    outText << "</p>";

    if (m_reportsChartType != ChartType::None)
    {
        outText << "<h2>";
        outText << tr("BC' DISTRIBUTION")
                << "</h2>";
        outText << "<p>";
        outText << "<img style=\"width:100%;\" src=\""
                << distImageFileName
                << "\" />";
    }

    if (!considerWeights)
    {
        outText << "<h2>";
        outText << tr("GROUP BETWEENNESS CENTRALIZATION (GBC)")
                << "</h2>";
        outText << "<p>";
        outText << "<span class=\"info\">"
                << tr("GBC = ")
                << "</span>"
                << groupSBC
                << "</p>";

        outText << "<p>"
                << "<span class=\"info\">"
                << tr("GBC range: ")
                << "</span>"
                << " 0 &le; GBC &le; 1"
                << "</p>";

        outText << "<p class=\"description\">"
                << tr("GBC = 0, when all the nodes have exactly the same betweenness index.")
                << "<br />"
                << tr("GBC = 1, when one node falls on all other geodesics between "
                      "all the remaining (N-1) nodes. ")
                << "<br />"
                << tr("This is exactly the situation realised by a star graph.")
                << "<br />"
                << "(Wasserman & Faust, formula 5.13, p. 192)"
                << "</p>";
    }
    else
        outText << "<p class=\"description\">"
                << tr("Because this graph is weighted, we cannot compute Group Centralization")
                << "<br />"
                << tr("You can use variance as a group-level centralization measure.")
                << "</p>";

    outText << "<p>&nbsp;</p>";
    outText << "<p class=\"small\">";
    outText << tr("Betweenness Centrality report, <br />");
    outText << tr("Created by <a href=\"https://socnetv.org\" target=\"_blank\">Social Network Visualizer</a> v%1: %2")
                   .arg(VERSION)
                   .arg(actualDateTime.currentDateTime().toString(QString("ddd, dd.MMM.yyyy hh:mm:ss")));
    outText << "<br />";
    outText << tr("Computation time: %1 msecs").arg(computationTimer.elapsed());
    outText << "</p>";

    outText << htmlEnd;

    file.close();

    return true;
}

/**
 * @brief Writes the Stress centralities to a file
 * @param fileName
 * @param considerWeights
 * @param inverseWeights
 * @param dropIsolates
 */
bool Graph::writeCentralityStress(const QString fileName,
                                  const bool considerWeights,
                                  const bool inverseWeights,
                                  const bool dropIsolates,
                                  const int &format)
{

    qCDebug(lcReporting) << "Writing Stress Centrality report to file:" << fileName;

    QElapsedTimer computationTimer;
    computationTimer.start();

    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        qCDebug(lcReporting) << "Could not open file for writing. Abort.";
        progressStatus(tr("Error. Could not write to ") + fileName);
        return false;
    }
    QTextStream outText(&file);

    graphDistancesGeodesic(true, considerWeights, inverseWeights, dropIsolates);
    if (progressCanceled())
    {
        file.close();
        progressStatus(tr("Computation canceled."));
        return false;
    }
    if (negativeWeightsDetected())
    {
        file.close();
        progressStatus(tr("Computation refused: the network contains negative edge weight(s), "
                          "which this measure does not support."));
        return false;
    }

    if (format == ReportFormat::Csv)
    {
        writeScoreTableCSV(outText, {"SC", "SC'", "%SC'"},
                           [](GraphVertex *v) -> QVector<qreal> {
                               return {v->SC(), v->SSC(), 100 * v->SSC()};
                           },
                           [dropIsolates](GraphVertex *v) {
                               return dropIsolates && v->isIsolated();
                           });
        file.close();
        return true;
    }

    QString distImageFileName;

    if (m_reportsChartType != ChartType::None)
    {

        distImageFileName = QFileInfo(fileName).canonicalPath() +
                            QDir::separator() + QFileInfo(fileName).completeBaseName() + ".png";
    }

    prominenceDistribution(IndexType::SC, m_reportsChartType, distImageFileName);

    int N = vertices();

    QString pMsg = tr("Writing Stress Centralities. \nPlease wait...");
    progressStatus(pMsg);

    outText << htmlHead;

    outText.setRealNumberPrecision(m_reportsRealPrecision);

    outText << "<h1>";
    outText << tr("STRESS CENTRALITY (SC)");
    outText << "</h1>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Network name: ")
            << "</span>"
            << getName()
            << "<br />"
            << "<span class=\"info\">"
            << tr("Actors: ")
            << "</span>"
            << N
            << "</p>";

    outText << "<p class=\"description\">"
            << tr("The SC index of each node u is the sum of &sigma;<sub>(s,t,u)</sub>): <br />"
                  "the number of geodesics from s to t through u.")
            << "<br />"
            << tr("SC' is the standardized index (SC divided by sumSC).")
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("SC range: ")
            << "</span>"
            << tr("0 &le; SC &le; ") << maxIndexSC
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("SC' range: ")
            << "</span>"
            << tr("0 &le; SC' &le; 1  (SC'=1 when the node falls on all geodesics)")
            << "</p>";

    writeScoreTableHTML(outText, {"SC", "SC'", "%SC'"},
                        [](GraphVertex *v) -> QVector<qreal> {
                            return {v->SC(), v->SSC(), 100 * v->SSC()};
                        },
                        [dropIsolates](GraphVertex *v) {
                            return dropIsolates && v->isIsolated();
                        });

    if (minSSC == maxSSC)
    {
        outText << "<p>"
                << tr("All nodes have the same SC score.")
                << "</p>";
    }
    else
    {
        outText << "<p>";
        outText << "<span class=\"info\">"
                << tr("SC Sum = ")
                << "</span>"
                << sumSC
                << "</p>";

        outText << "<p>";
        outText << "<span class=\"info\">"
                << tr("Max SC' = ")
                << "</span>"
                << maxSSC << " (node " << maxNodeSSC << ")"
                << "<br />"
                << "<span class=\"info\">"
                << tr("Min SC' = ")
                << "</span>"
                << minSSC << " (node " << minNodeSSC << ")"
                << "<br />"
                << "<span class=\"info\">"
                << tr("BC classes = ")
                << "</span>"
                << classesSSC
                << "</p>";
    }

    outText << "<p>";
    outText << "<span class=\"info\">"
            << tr("SC' Sum = ")
            << "</span>"
            << sumSSC
            << "<br/>"
            << "<span class=\"info\">"
            << tr("SC' Mean = ")
            << "</span>"
            << meanSSC
            << "<br/>"
            << "<span class=\"info\">"
            << tr("SC' Variance = ")
            << "</span>"
            << varianceSSC
            << "<br/>";
    outText << "</p>";

    if (m_reportsChartType != ChartType::None)
    {
        outText << "<h2>";
        outText << tr("SC' DISTRIBUTION")
                << "</h2>";
        outText << "<p>";
        outText << "<img style=\"width:100%;\" src=\""
                << distImageFileName
                << "\" />";
    }

    outText << "<p class=\"small\">";
    outText << tr("Stress Centrality report, <br />");
    outText << tr("Created by <a href=\"https://socnetv.org\" target=\"_blank\">Social Network Visualizer</a> v%1: %2")
                   .arg(VERSION)
                   .arg(actualDateTime.currentDateTime().toString(QString("ddd, dd.MMM.yyyy hh:mm:ss")));
    outText << "<br />";
    outText << tr("Computation time: %1 msecs").arg(computationTimer.elapsed());
    outText << "</p>";

    outText << htmlEnd;

    file.close();

    return true;
}

/**
 * @brief Writes the Eccentricity centralities (aka Harary Graph Centrality) to a file
 * @param fileName
 * @param considerWeights
 * @param inverseWeights
 * @param dropIsolates
 */
bool Graph::writeCentralityEccentricity(const QString fileName,
                                        const bool considerWeights,
                                        const bool inverseWeights,
                                        const bool dropIsolates,
                                        const int &format)
{

    qCDebug(lcReporting) << "Writing Eccentricity Centrality report to file:" << fileName;

    QElapsedTimer computationTimer;
    computationTimer.start();

    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        qCDebug(lcReporting) << "Could not open file for writing. Abort.";
        progressStatus(tr("Error. Could not write to ") + fileName);
        return false;
    }
    QTextStream outText(&file);

    graphDistancesGeodesic(true, considerWeights, inverseWeights, dropIsolates);
    if (progressCanceled())
    {
        file.close();
        progressStatus(tr("Computation canceled."));
        return false;
    }
    if (negativeWeightsDetected())
    {
        file.close();
        progressStatus(tr("Computation refused: the network contains negative edge weight(s), "
                          "which this measure does not support."));
        return false;
    }

    if (format == ReportFormat::Csv)
    {
        writeScoreTableCSV(outText, {"EC=EC'", "%EC'"},
                           [](GraphVertex *v) -> QVector<qreal> {
                               return {v->EC(), 100 * v->SEC()};
                           },
                           [dropIsolates](GraphVertex *v) {
                               return dropIsolates && v->isIsolated();
                           });
        file.close();
        return true;
    }

    QString distImageFileName;

    if (m_reportsChartType != ChartType::None)
    {

        distImageFileName = QFileInfo(fileName).canonicalPath() +
                            QDir::separator() + QFileInfo(fileName).completeBaseName() + ".png";
    }

    prominenceDistribution(IndexType::EC, m_reportsChartType, distImageFileName);

    int N = vertices();

    QString pMsg = tr("Writing Eccentricity Centralities to file. \nPlease wait...");
    progressStatus(pMsg);

    outText << htmlHead;

    outText.setRealNumberPrecision(m_reportsRealPrecision);

    outText << "<h1>";
    outText << tr("ECCENTRICITY CENTRALITY (EC)");
    outText << "</h1>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Network name: ")
            << "</span>"
            << getName()
            << "<br />"
            << "<span class=\"info\">"
            << tr("Actors: ")
            << "</span>"
            << N
            << "</p>";

    outText << "<p class=\"description\">"
            << tr("The EC score of a node u is the inverse maximum geodesic distance "
                  "from u to all other nodes in the network.")
            << "<br />"
            << tr("This index is also known as <em>Harary Graph Centrality</em>. ")
            << tr("EC is standardized.")
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("EC range: ")
            << "</span>"
            << tr("0 &le; EC &le; 1 ")
            << tr(" (EC=1 when the actor has ties to all other nodes)")
            << "</p>";

    writeScoreTableHTML(outText, {"EC=EC'", "%EC'"},
                        [](GraphVertex *v) -> QVector<qreal> {
                            return {v->EC(), 100 * v->SEC()};
                        },
                        [dropIsolates](GraphVertex *v) {
                            return dropIsolates && v->isIsolated();
                        });

    if (minEC == maxEC)
    {
        outText << "<p>"
                << tr("All nodes have the same EC score.")
                << "</p>";
    }
    else
    {
        outText << "<p>";
        outText << "<span class=\"info\">"
                << tr("Max EC = ")
                << "</span>"
                << maxEC << " (node " << maxNodeEC << ")"
                << "<br />"
                << "<span class=\"info\">"
                << tr("Min EC = ")
                << "</span>"
                << minEC << " (node " << minNodeEC << ")"
                << "<br />"
                << "<span class=\"info\">"
                << tr("EC classes = ")
                << "</span>"
                << classesEC
                << "</p>";
    }

    outText << "<p>";
    outText << "<span class=\"info\">"
            << tr("EC Sum = ")
            << "</span>"
            << sumEC
            << "<br/>"
            << "<span class=\"info\">"
            << tr("EC Mean = ")
            << "</span>"
            << meanEC
            << "<br/>"
            << "<span class=\"info\">"
            << tr("EC Variance = ")
            << "</span>"
            << varianceEC
            << "<br/>";
    outText << "</p>";

    if (m_reportsChartType != ChartType::None)
    {
        outText << "<h2>";
        outText << tr("EC DISTRIBUTION")
                << "</h2>";
        outText << "<p>";
        outText << "<img style=\"width:100%;\" src=\""
                << distImageFileName
                << "\" />";
    }

    outText << "<p>&nbsp;</p>";
    outText << "<p class=\"small\">";
    outText << tr("Eccentricity Centrality report, <br />");
    outText << tr("Created by <a href=\"https://socnetv.org\" target=\"_blank\">Social Network Visualizer</a> v%1: %2")
                   .arg(VERSION)
                   .arg(actualDateTime.currentDateTime().toString(QString("ddd, dd.MMM.yyyy hh:mm:ss")));
    outText << "<br />";
    outText << tr("Computation time: %1 msecs").arg(computationTimer.elapsed());
    outText << "</p>";

    outText << htmlEnd;

    file.close();

    return true;
}

/**
 * @brief Writes Power Centralities to a file
 * @param fileName
 * @param considerWeights
 * @param inverseWeights
 * @param dropIsolates
 */
bool Graph::writeCentralityPower(const QString fileName,
                                 const bool considerWeights,
                                 const bool inverseWeights,
                                 const bool dropIsolates,
                                 const int &format)
{

    qCDebug(lcReporting) << "Writing Power Centrality report to file:" << fileName;

    QElapsedTimer computationTimer;
    computationTimer.start();

    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        qCDebug(lcReporting) << "Could not open file for writing. Abort.";
        progressStatus(tr("Error. Could not write to ") + fileName);
        return false;
    }
    QTextStream outText(&file);

    graphDistancesGeodesic(true, considerWeights, inverseWeights, dropIsolates);
    if (progressCanceled())
    {
        file.close();
        progressStatus(tr("Computation canceled."));
        return false;
    }
    if (negativeWeightsDetected())
    {
        file.close();
        progressStatus(tr("Computation refused: the network contains negative edge weight(s), "
                          "which this measure does not support."));
        return false;
    }

    if (format == ReportFormat::Csv)
    {
        writeScoreTableCSV(outText, {"PC", "PC'", "%PC'"},
                           [](GraphVertex *v) -> QVector<qreal> {
                               return {v->PC(), v->SPC(), 100 * v->SPC()};
                           },
                           [dropIsolates](GraphVertex *v) {
                               return dropIsolates && v->isIsolated();
                           });
        file.close();
        return true;
    }

    QString distImageFileName;

    if (m_reportsChartType != ChartType::None)
    {
        distImageFileName = QFileInfo(fileName).canonicalPath() +
                            QDir::separator() + QFileInfo(fileName).completeBaseName() + ".png";
    }

    prominenceDistribution(IndexType::PC, m_reportsChartType, distImageFileName);

    int N = vertices();

    QString pMsg = tr("Writing Gil-Schmidt Power Centralities to file. \nPlease wait...");
    progressStatus(pMsg);

    outText << htmlHead;

    outText.setRealNumberPrecision(m_reportsRealPrecision);

    outText << "<h1>";
    outText << tr("POWER CENTRALITY (PC)");
    outText << "</h1>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Network name: ")
            << "</span>"
            << getName()
            << "<br />"
            << "<span class=\"info\">"
            << tr("Actors: ")
            << "</span>"
            << N
            << "</p>";

    outText << "<p class=\"description\">"
            << tr("The PC index, introduced by Gil and Schmidt, of a node u is the sum of the sizes of all Nth-order "
                  "neighbourhoods with weight 1/n.")
            << "<br />"
            << tr("PC' is the standardized index: The PC score divided by the total number "
                  "of nodes in the same component minus 1")
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("PC range: ")
            << "</span>"
            << tr("0 &le; PC &le; ") << maxIndexPC
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("PC' range: ")
            << "</span>"
            << tr("0 &le; PC' &le; 1  (PC'=1 when the node is connected to all (star).)")
            << "</p>";

    writeScoreTableHTML(outText, {"PC", "PC'", "%PC'"},
                        [](GraphVertex *v) -> QVector<qreal> {
                            return {v->PC(), v->SPC(), 100 * v->SPC()};
                        },
                        [dropIsolates](GraphVertex *v) {
                            return dropIsolates && v->isIsolated();
                        });

    if (minSPC == maxSPC)
    {
        outText << "<p>"
                << tr("All nodes have the same PC score.")
                << "</p>";
    }
    else
    {
        outText << "<p>";
        outText << "<span class=\"info\">"
                << tr("PC Sum = ")
                << "</span>"
                << sumPC
                << "</p>";

        outText << "<p>";
        outText << "<span class=\"info\">"
                << tr("Max PC' = ")
                << "</span>"
                << maxSPC << " (node " << maxNodeSPC << ")"
                << "<br />"
                << "<span class=\"info\">"
                << tr("Min PC' = ")
                << "</span>"
                << minSPC << " (node " << minNodeSPC << ")"
                << "<br />"
                << "<span class=\"info\">"
                << tr("PC classes = ")
                << "</span>"
                << classesSPC
                << "</p>";
    }

    outText << "<p>";
    outText << "<span class=\"info\">"
            << tr("PC' Sum = ")
            << "</span>"
            << sumSPC
            << "<br/>"
            << "<span class=\"info\">"
            << tr("PC' Mean = ")
            << "</span>"
            << meanSPC
            << "<br/>"
            << "<span class=\"info\">"
            << tr("PC' Variance = ")
            << "</span>"
            << varianceSPC
            << "<br/>";
    outText << "</p>";

    if (m_reportsChartType != ChartType::None)
    {
        outText << "<h2>";
        outText << tr("PC' DISTRIBUTION")
                << "</h2>";
        outText << "<p>";
        outText << "<img style=\"width:100%;\" src=\""
                << distImageFileName
                << "\" />";
    }

    if (!considerWeights)
    {
        outText << "<h2>";
        outText << tr("GROUP POWER CENTRALIZATION (GPC)")
                << "</h2>";
        outText << "<p>";
        outText << "<span class=\"info\">"
                << tr("GPC = ")
                << "</span>"
                << groupSPC
                << "</p>";

        outText << "<p>"
                << "<span class=\"info\">"
                << tr("GPC range: ")
                << "</span>"
                << " 0 &le; GPC &le; 1"
                << "</p>";

        outText << "<p class=\"description\">"
                << tr("GPC = 0, when all in-degrees are equal (i.e. regular lattice).")
                << "<br />"
                << tr("GPC = 1, when one node is linked to all other nodes (i.e. star). ")
                << "<br />"
                << "</p>";
    }
    else
        outText << "<p class=\"description\">"
                << tr("Because this graph is weighted, we cannot compute Group Centralization")
                << "<br />"
                << tr("Use mean or variance instead.")
                << "</p>";

    outText << "<p>&nbsp;</p>";
    outText << "<p class=\"small\">";
    outText << tr("Power Centrality report, <br />");
    outText << tr("Created by <a href=\"https://socnetv.org\" target=\"_blank\">Social Network Visualizer</a> v%1: %2")
                   .arg(VERSION)
                   .arg(actualDateTime.currentDateTime().toString(QString("ddd, dd.MMM.yyyy hh:mm:ss")));
    outText << "<br />";
    outText << tr("Computation time: %1 msecs").arg(computationTimer.elapsed());
    outText << "</p>";

    outText << htmlEnd;

    file.close();

    return true;
}

/**
 * @brief Writes the Degree Prestige of each node to a file
 * @param fileName
 * @param considerWeights
 * @param dropIsolates
 */
bool Graph::writePrestigeDegree(const QString fileName,
                                const bool considerWeights,
                                const bool dropIsolates,
                                const int &format)
{

    qCDebug(lcReporting) << "Writing Degree Prestige report to file:" << fileName;

    QElapsedTimer computationTimer;
    computationTimer.start();

    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        qCDebug(lcReporting) << "Could not open file for writing. Abort.";
        progressStatus(tr("Error. Could not write to ") + fileName);
        return false;
    }
    QTextStream outText(&file);

    prestigeDegree(considerWeights, dropIsolates);
    if (progressCanceled())
    {
        file.close();
        progressStatus(tr("Computation canceled."));
        return false;
    }

    if (format == ReportFormat::Csv)
    {
        writeScoreTableCSV(outText, {"DP", "DP'", "%DP'"},
                           [](GraphVertex *v) -> QVector<qreal> {
                               return {v->DP(), v->SDP(), 100 * v->SDP()};
                           },
                           [dropIsolates](GraphVertex *v) {
                               return dropIsolates && v->isIsolated();
                           });
        file.close();
        return true;
    }

    QString distImageFileName;

    if (m_reportsChartType != ChartType::None)
    {

        distImageFileName = QFileInfo(fileName).canonicalPath() +
                            QDir::separator() + QFileInfo(fileName).completeBaseName() + ".png";
    }

    prominenceDistribution(IndexType::DP, m_reportsChartType, distImageFileName);

    int N = vertices();

    qreal maxIndexDP = N - 1.0;

    QString pMsg = tr("Writing Degree Prestige (in-Degree) scores to file. \nPlease wait ...");
    progressStatus(pMsg);

    outText << htmlHead;

    outText.setRealNumberPrecision(m_reportsRealPrecision);

    outText << "<h1>";
    outText << tr("DEGREE PRESTIGE (DP)");
    outText << "</h1>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Network name: ")
            << "</span>"
            << getName()
            << "<br />"
            << "<span class=\"info\">"
            << tr("Actors: ")
            << "</span>"
            << N
            << "</p>";

    outText << "<p class=\"description\">"
            << tr("The DP index, also known as InDegree Centrality, of a node u "
                  "is the sum of inbound edges to that node from all adjacent nodes. <br />"
                  "If the network is weighted, DP is the sum of inbound arc "
                  "weights (Indegree) to node u from all adjacent nodes. ")
            << "<br />"
            << tr("DP' is the standardized index (DP divided by N-1).")
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("DP range: ")
            << "</span>"
            << tr("0 &le; DP &le; ");
    if (considerWeights)
        outText << infinity;
    else
        outText << maxIndexDP;
    outText << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("DP' range: ")
            << "</span>"
            << tr("0 &le; DP' &le; 1")
            << "</p>";

    writeScoreTableHTML(outText, {"DP", "DP'", "%DP'"},
                        [](GraphVertex *v) -> QVector<qreal> {
                            return {v->DP(), v->SDP(), 100 * v->SDP()};
                        },
                        [dropIsolates](GraphVertex *v) {
                            return dropIsolates && v->isIsolated();
                        });

    if (minSDP == maxSDP)
    {
        outText << "<p>"
                << tr("All nodes have the same DP score.")
                << "</p>";
    }
    else
    {
        outText << "<p>";
        outText << "<span class=\"info\">"
                << tr("DP Sum = ")
                << "</span>"
                << sumDP
                << "</p>";

        outText << "<p>"
                << "<span class=\"info\">"
                << tr("Max DP' = ")
                << "</span>"
                << maxSDP << " (node " << maxNodeDP << ")"
                << "<br />"
                << "<span class=\"info\">"
                << tr("Min DP' = ")
                << "</span>"
                << minSDP << " (node " << minNodeDP << ")"
                << "<br />"
                << "<span class=\"info\">"
                << tr("DP' classes = ")
                << "</span>"
                << classesSDP
                << "</p>";
    }

    outText << "<p>";
    outText << "<span class=\"info\">"
            << tr("DP' Sum = ")
            << "</span>"
            << sumSDP
            << "<br/>"
            << "<span class=\"info\">"
            << tr("DP' Mean = ")
            << "</span>"
            << meanSDP
            << "<br/>"
            << "<span class=\"info\">"
            << tr("DP' Variance = ")
            << "</span>"
            << varianceSDP
            << "<br/>";
    outText << "</p>";

    if (m_reportsChartType != ChartType::None)
    {
        outText << "<h2>";
        outText << tr("DP' DISTRIBUTION")
                << "</h2>";
        outText << "<p>";
        outText << "<img style=\"width:100%;\" src=\""
                << distImageFileName
                << "\" />";
    }

    if (!considerWeights)
    {
        outText << "<h2>";
        outText << tr("GROUP DEGREE PRESTIGE (GDP)")
                << "</h2>";
        outText << "<p>";
        outText << "<span class=\"info\">"
                << tr("GDP = ")
                << "</span>"
                << groupDP
                << "</p>";

        outText << "<p>"
                << "<span class=\"info\">"
                << tr("GDP range: ")
                << "</span>"
                << " 0 &le; GDP &le; 1"
                << "</p>";

        outText << "<p class=\"description\">"
                << tr("GDP = 0, when all in-degrees are equal (i.e. regular lattice).")
                << "<br />"
                << tr("GDP = 1, when one node is chosen by all other nodes (i.e. star). ")
                << "<br />"
                << tr("This is exactly the situation realised by a star graph.")
                << "<br />"
                << "(Wasserman & Faust, p. 203)"
                << "</p>";
    }
    else
        outText << "<p class=\"description\">"
                << tr("Because this graph is weighted, we cannot compute Group Centralization")
                << "<br />"
                << tr("You can use variance as a group-level centralization measure.")
                << "</p>";

    outText << "<p>&nbsp;</p>";
    outText << "<p class=\"small\">";
    outText << tr("Degree Prestige report, <br />");
    outText << tr("Created by <a href=\"https://socnetv.org\" target=\"_blank\">Social Network Visualizer</a> v%1: %2")
                   .arg(VERSION)
                   .arg(actualDateTime.currentDateTime().toString(QString("ddd, dd.MMM.yyyy hh:mm:ss")));
    outText << "<br />";
    outText << tr("Computation time: %1 msecs").arg(computationTimer.elapsed());
    outText << "</p>";

    outText << htmlEnd;

    file.close();

    return true;
}

/**
 * @brief
 * Writes the proximity prestige indices to a file
 * @param fileName
 * @param considerWeights
 * @param inverseWeights
 * @param dropIsolates
 */
bool Graph::writePrestigeProximity(const QString fileName,
                                   const bool considerWeights,
                                   const bool inverseWeights,
                                   const bool dropIsolates,
                                   const int &format)
{

    qCDebug(lcReporting) << "Writing Proximity Prestige report to file:" << fileName;

    QElapsedTimer computationTimer;
    computationTimer.start();

    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        qCDebug(lcReporting) << "Could not open file for writing. Abort.";
        progressStatus(tr("Error. Could not write to ") + fileName);
        return false;
    }
    QTextStream outText(&file);

    prestigeProximity(considerWeights, inverseWeights, dropIsolates);
    if (progressCanceled())
    {
        file.close();
        progressStatus(tr("Computation canceled."));
        return false;
    }

    if (format == ReportFormat::Csv)
    {
        writeScoreTableCSV(outText, {"PP=PP'", "%PP"},
                           [](GraphVertex *v) -> QVector<qreal> {
                               return {v->PP(), 100 * v->SPP()};
                           },
                           [dropIsolates](GraphVertex *v) {
                               return dropIsolates && v->isIsolated();
                           });
        file.close();
        return true;
    }

    QString distImageFileName;

    if (m_reportsChartType != ChartType::None)
    {

        distImageFileName = QFileInfo(fileName).canonicalPath() +
                            QDir::separator() + QFileInfo(fileName).completeBaseName() + ".png";
    }

    prominenceDistribution(IndexType::PP, m_reportsChartType, distImageFileName);

    int N = vertices();

    QString pMsg = tr("Writing Proximity Prestige scores to file. \nPlease wait ...");
    progressStatus(pMsg);

    outText << htmlHead;

    outText.setRealNumberPrecision(m_reportsRealPrecision);

    outText << "<h1>";
    outText << tr("PROXIMITY PRESTIGE (PP)");
    outText << "</h1>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Network name: ")
            << "</span>"
            << getName()
            << "<br />"
            << "<span class=\"info\">"
            << tr("Actors: ")
            << "</span>"
            << N
            << "</p>";

    outText << "<p class=\"description\">"
            << tr("The PP index of a node u is the ratio of the proportion of "
                  "nodes who can reach u to the average distance these nodes are from u "
                  "(Wasserman & Faust, formula 5.25, p. 204)<br />"
                  "Thus, it is similar to Closeness Centrality but it counts "
                  "only inbound distances to each actor, thus it is a measure of actor prestige. <br />"
                  "This metric is useful for directed networks which are "
                  "not strongly connected (thus the ordinary CC index cannot be computed).<br />"
                  "In undirected networks, the PP has the same properties and yields "
                  "the same results as Closeness Centrality.<br />"
                  "Read the Manual for more. <br />")
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("PP range: ")
            << "</span>"
            << tr("0 &le; PP &le; 1 (PP is a ratio)")
            << "</p>";

    writeScoreTableHTML(outText, {"PP=PP'", "%PP"},
                        [](GraphVertex *v) -> QVector<qreal> {
                            return {v->PP(), 100 * v->SPP()};
                        },
                        [dropIsolates](GraphVertex *v) {
                            return dropIsolates && v->isIsolated();
                        });

    if (minPP == maxPP)
    {
        outText << "<p>"
                << tr("All nodes have the same PP score.")
                << "</p>";
    }
    else
    {
        outText << "<p>";
        outText << "<span class=\"info\">"
                << tr("Max PP = ")
                << "</span>"
                << maxPP << " (node " << maxNodePP << ")"
                << "<br />"
                << "<span class=\"info\">"
                << tr("Min PP = ")
                << "</span>"
                << minPP << " (node " << minNodePP << ")"
                << "<br />"
                << "<span class=\"info\">"
                << tr("PP classes = ")
                << "</span>"
                << classesPP
                << "</p>";
    }

    outText << "<p>";
    outText << "<span class=\"info\">"
            << tr("PP Sum = ")
            << "</span>"
            << sumPP
            << "<br/>"
            << "<span class=\"info\">"
            << tr("PP Mean = ")
            << "</span>"
            << meanPP
            << "<br/>"
            << "<span class=\"info\">"
            << tr("PP Variance = ")
            << "</span>"
            << variancePP
            << "<br/>";
    outText << "</p>";

    if (m_reportsChartType != ChartType::None)
    {
        outText << "<h2>";
        outText << tr("PP DISTRIBUTION")
                << "</h2>";
        outText << "<p>";
        outText << "<img style=\"width:100%;\" src=\""
                << distImageFileName
                << "\" />";
    }

    outText << "<p>&nbsp;</p>";
    outText << "<p class=\"small\">";
    outText << tr("Proximity Prestige report, <br />");
    outText << tr("Created by <a href=\"https://socnetv.org\" target=\"_blank\">Social Network Visualizer</a> v%1: %2")
                   .arg(VERSION)
                   .arg(actualDateTime.currentDateTime().toString(QString("ddd, dd.MMM.yyyy hh:mm:ss")));
    outText << "<br />";
    outText << tr("Computation time: %1 msecs").arg(computationTimer.elapsed());
    outText << "</p>";

    outText << htmlEnd;

    file.close();

    return true;
}

/**
 * @brief Writes the PageRank scores of vertices to a file
 * @param fileName
 * @param dropIsolates
 */
bool Graph::writePrestigePageRank(const QString fileName,
                                  const bool dropIsolates,
                                  const int &format)
{

    qCDebug(lcReporting) << "Writing PageRank Prestige report to file:" << fileName;

    QElapsedTimer computationTimer;
    computationTimer.start();

    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        qCDebug(lcReporting) << "Could not open file for writing. Abort.";
        progressStatus(tr("Error. Could not write to ") + fileName);
        return false;
    }
    QTextStream outText(&file);

    prestigePageRank(dropIsolates);
    if (progressCanceled())
    {
        file.close();
        progressStatus(tr("Computation canceled."));
        return false;
    }

    if (format == ReportFormat::Csv)
    {
        writeScoreTableCSV(outText, {"PRP", "PRP'", "%PRP'"},
                           [](GraphVertex *v) -> QVector<qreal> {
                               return {v->PRP(), v->SPRP(), 100 * v->SPRP()};
                           },
                           [dropIsolates](GraphVertex *v) {
                               return dropIsolates && v->isIsolated();
                           });
        file.close();
        return true;
    }

    QString distImageFileName;

    if (m_reportsChartType != ChartType::None)
    {

        distImageFileName = QFileInfo(fileName).canonicalPath() +
                            QDir::separator() + QFileInfo(fileName).completeBaseName() + ".png";
    }

    prominenceDistribution(IndexType::PRP, m_reportsChartType, distImageFileName);

    int N = vertices();

    QString pMsg = tr("Writing PageRank scores to file. \nPlease wait ...");
    progressStatus(pMsg);

    outText.setRealNumberPrecision(m_reportsRealPrecision);

    outText << htmlHead;

    outText << "<h1>";
    outText << tr("PAGERANK PRESTIGE (PRP)");
    outText << "</h1>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Network name: ")
            << "</span>"
            << getName()
            << "<br />"
            << "<span class=\"info\">"
            << tr("Actors: ")
            << "</span>"
            << N
            << "</p>";

    outText << "<p class=\"description\">"
            << tr("The PRP is an importance ranking index for each node based on the structure "
                  "of its incoming links/edges and the rank of the nodes linking to it. <br />"

                  "For each node u the algorithm counts all inbound links (edges) to it, but it "
                  "normalizes each inbound link from a node v by the outDegree of v. <br />"

                  "The PR values correspond to the principal eigenvector of the normalized link matrix.<br />"

                  "Note: In weighted relations, each backlink to a node u from another node v is considered "
                  "to have weight=1 but it is normalized by the sum of outbound edge weights of v. "
                  "Therefore, nodes with high outLink weights give smaller percentage of their PR to node u.")
            << "<br />"
            << tr("PRP' is the scaled PRP (PRP divided by max PRP).")
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("PRP range: ")
            << "</span>"
            << tr("(1-d)/N = ") << ((1 - d_factor) / N) << tr(" &le; PRP  ")
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("PRP' range: ")
            << "</span>"
            << tr("0 &le; PRP' &le; 1")
            << "</p>";

    writeScoreTableHTML(outText, {"PRP", "PRP'", "%PRP'"},
                        [](GraphVertex *v) -> QVector<qreal> {
                            return {v->PRP(), v->SPRP(), 100 * v->SPRP()};
                        },
                        [dropIsolates](GraphVertex *v) {
                            return dropIsolates && v->isIsolated();
                        });

    if (minPRP == maxPRP)
    {
        outText << "<p>"
                << tr("All nodes have the same PRP score.")
                << "</p>";
    }
    else
    {
        outText << "<p>";
        outText << "<span class=\"info\">"
                << tr("Max PRP = ")
                << "</span>"
                << maxPRP << " (node " << maxNodePRP << ")"
                << "<br />"
                << "<span class=\"info\">"
                << tr("Min PRP = ")
                << "</span>"
                << minPRP << " (node " << minNodePRP << ")"
                << "<br />"
                << "<span class=\"info\">"
                << tr("PRP classes = ")
                << "</span>"
                << classesPRP
                << "</p>";
    }

    outText << "<p>";
    outText << "<span class=\"info\">"
            << tr("PRP Sum = ")
            << "</span>"
            << sumPRP
            << "<br/>"
            << "<span class=\"info\">"
            << tr("PRP Mean = ")
            << "</span>"
            << meanPRP
            << "<br/>"
            << "<span class=\"info\">"
            << tr("PRP Variance = ")
            << "</span>"
            << variancePRP
            << "<br/>";
    outText << "</p>";

    if (m_reportsChartType != ChartType::None)
    {
        outText << "<h2>";
        outText << tr("PRP' DISTRIBUTION")
                << "</h2>";
        outText << "<p>";
        outText << "<img style=\"width:100%;\" src=\""
                << distImageFileName
                << "\" />";
    }

    outText << "<p>&nbsp;</p>";
    outText << "<p class=\"small\">";
    outText << tr("PageRank Prestige report, <br />");
    outText << tr("Created by <a href=\"https://socnetv.org\" target=\"_blank\">Social Network Visualizer</a> v%1: %2")
                   .arg(VERSION)
                   .arg(actualDateTime.currentDateTime().toString(QString("ddd, dd.MMM.yyyy hh:mm:ss")));
    outText << "<br />";
    outText << tr("Computation time: %1 msecs").arg(computationTimer.elapsed());
    outText << "</p>";

    outText << htmlEnd;

    file.close();

    return true;
}



/**
 * @brief Writes the walks of given length matrix to a file in HTML.
 * If length = 0, it writes the Total Walks matrix.
 * @param fn
 * @param length
 * @param simpler
 */
bool Graph::writeMatrixWalks(const QString &fn,
                             const int &length,
                             const bool &simpler,
                             const int &format)
{

    qCDebug(lcReporting) << "I will write walks of length:" << length
             << "to file:" << fn;

    QElapsedTimer computationTimer;
    computationTimer.start();

    Q_UNUSED(simpler);

    QFile file(fn);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        qCDebug(lcReporting) << "Could not open file for writing. Abort.";
        progressStatus(tr("Error. Could not write to ") + fn);
        return false;
    }

    int N = vertices();

    progressStatus(tr("Computing Walks..."));
    graphWalksMatrixCreate(N, length);
    if (progressCanceled())
    {
        file.close();
        progressStatus(tr("Computation canceled."));
        return false;
    }
    QTextStream outText(&file);

    if (format == ReportFormat::Csv)
    {
        writeMatrixCSVTable(outText, (length > 0) ? XM : XSM, true);
        file.close();
        return true;
    }

    outText << htmlHead;

    outText << "<h1>";

    if (length > 0)
    {
        outText << tr("WALKS OF LENGTH %1 MATRIX").arg(length);
    }
    else
    {
        outText << tr("TOTAL WALKS MATRIX");
    }

    outText << "</h1>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Network name: ")
            << "</span>"
            << getName()
            << "<br />"
            << "<span class=\"info\">"
            << tr("Actors: ")
            << "</span>"
            << N
            << "</p>";

    if (length > 0)
    {
        outText << "<p class=\"description\">"
                << tr("The Walks of length %1 matrix is a NxN matrix "
                      "where each element (i,j) is the number of walks of "
                      "length %1 between actor i and actor j, "
                      "or 0 if no walk exists. <br />"
                      "A walk is a sequence of edges and vertices, where each edge's "
                      "endpoints are the two vertices adjacent to it. In a walk, "
                      "vertices and edges may repeat. <br />"
                      "Warning: Walks count unordered pairs of nodes. ")
                       .arg(length)
                << "</p>";
    }
    else
    {
        outText << "<p class=\"description\">"
                << tr("The Total Walks matrix of a social network is a NxN matrix "
                      "where each element (i,j) is the total number of walks of any "
                      "length (less than or equal to %1) between actor i and actor j, "
                      "or 0 if no walk exists. <br />"
                      "A walk is a sequence of edges and vertices, where each edge's "
                      "endpoints are the two vertices adjacent to it. In a walk, "
                      "vertices and edges may repeat. <br />"
                      "Warning: Walks count unordered pairs of nodes. ")
                       .arg(N - 1)
                << "</p>";
    }

    progressStatus(tr("Writing Walks matrix to file:") + fn);
    qCDebug(lcReporting) << "Graph::writeMatrixWalks() - Writing XM to file";

    if (length > 0)
    {
        writeMatrixHTMLTable(outText, XM, true);
    }
    else
    {
        writeMatrixHTMLTable(outText, XSM, true);
    }

    outText << "<p>&nbsp;</p>";
    outText << "<p class=\"small\">";
    outText << tr("Walks report, <br />");
    outText << tr("Created by <a href=\"https://socnetv.org\" target=\"_blank\">Social Network Visualizer</a> v%1: %2")
                   .arg(VERSION)
                   .arg(actualDateTime.currentDateTime().toString(QString("ddd, dd.MMM.yyyy hh:mm:ss")));
    outText << "<br />";
    outText << tr("Computation time: %1 msecs").arg(computationTimer.elapsed());
    outText << "</p>";

    outText << htmlEnd;

    file.close();
    return true;
}

/**
 * @brief Writes the clustering coefficients to a file
 * @param fileName
 * @param considerWeights
 */
bool Graph::writeClusteringCoefficient(const QString fileName,
                                       const bool considerWeights,
                                       const int &format)
{

    QElapsedTimer computationTimer;
    computationTimer.start();

    Q_UNUSED(considerWeights);
    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        qCDebug(lcReporting) << "Could not open file for writing. Abort.";
        progressStatus(tr("Error. Could not write to ") + fileName);
        return false;
    }
    QTextStream outText(&file);

    int N = vertices();

    averageCLC = clusteringCoefficient();
    if (progressCanceled())
    {
        file.close();
        progressStatus(tr("Computation canceled."));
        return false;
    }

    if (format == ReportFormat::Csv)
    {
        writeScoreTableCSV(outText, {"CLC", "CLC'", "%CLC'"},
                           [this](GraphVertex *v) -> QVector<qreal> {
                               return {v->CLC(), v->CLC() / maxCLC, 100 * v->CLC() / maxCLC};
                           });
        file.close();
        return true;
    }

    QString pMsg = tr("Writing Clustering Coefficients to file. \nPlease wait...");
    progressStatus(pMsg);

    outText.setRealNumberPrecision(m_reportsRealPrecision);

    outText << htmlHead;

    outText << "<h1>";
    outText << tr("CLUSTERING COEFFICIENT (CLC) REPORT");
    outText << "</h1>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Network name: ")
            << "</span>"
            << getName()
            << "<br />"
            << "<span class=\"info\">"
            << tr("Actors: ")
            << "</span>"
            << N
            << "</p>";

    outText << "<p class=\"description\">"
            << tr("The local Clustering Coefficient, introduced by Watts and Strogatz (1998) "
                  "quantifies how close each node and its neighbors are to being a complete subgraph (clique).")
            << "<br />"
            << tr("For each node <em>u</em>, the local CLC score is the proportion of actual links between "
                  "its neighbors divided by the number of links that could possibly exist between them. <br />"
                  "The CLC index is used to characterize the transitivity of a network. A value close to one "
                  "indicates that the node is involved in many transitive relations. "
                  "CLC' is the normalized CLC, divided by maximum CLC found in this network.")
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("CLC range: ")
            << "</span>"
            << tr("0 &le; CLC &le; 1 ")
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("CLC range: ")
            << "</span>"
            << tr("0 &le; CLC' &le; 1 ")
            << "</p>";

    writeScoreTableHTML(outText, {"CLC", "CLC'", "%CLC'"},
                        [this](GraphVertex *v) -> QVector<qreal> {
                            return {v->CLC(), v->CLC() / maxCLC, 100 * v->CLC() / maxCLC};
                        });

    if (minCLC == maxCLC)
    {
        outText << "<p>"
                << tr("All nodes have the same local CLC score.")
                << "</p>";
    }
    else
    {
        outText << "<p>";
        outText << "<span class=\"info\">"
                << tr("Max CLC = ")
                << "</span>"
                << maxCLC << " (node " << maxNodeCLC << ")"
                << "<br />"
                << "<span class=\"info\">"
                << tr("Min CLC = ")
                << "</span>"
                << minCLC << " (node " << minNodeCLC << ")"
                << "<br />"
                << "</p>";
    }

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("CLC Mean = ")
            << "</span>"
            << averageCLC
            << "<br/>"
            << "<span class=\"info\">"
            << tr("CLC Variance = ")
            << "</span>"
            << varianceCLC
            << "<br/>";
    outText << "</p>";

    outText << "<h2>";
    outText << tr("GROUP / NETWORK AVERAGE CLUSTERING COEFFICIENT (GCLC)")
            << "</h2>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("GCLC = ")
            << "</span>"
            << averageCLC
            << "</p>";

    outText << "<p class=\"description\">"
            << tr("Range: 0 < GCLC < 1 <br/ >")
            << tr("GCLC = 0, when there are no cliques (i.e. acyclic tree). <br />")
            << tr("GCLC = 1, when every node and its neighborhood are complete cliques.")
            << "</p>";

    outText << "<p>&nbsp;</p>";
    outText << "<p class=\"small\">";
    outText << tr("Clustering Coefficient report, <br />");
    outText << tr("Created by <a href=\"https://socnetv.org\" target=\"_blank\">Social Network Visualizer</a> v%1: %2")
                   .arg(VERSION)
                   .arg(actualDateTime.currentDateTime().toString(QString("ddd, dd.MMM.yyyy hh:mm:ss")));
    outText << "<br />";
    outText << tr("Computation time: %1 msecs").arg(computationTimer.elapsed());
    outText << "</p>";

    outText << htmlEnd;

    file.close();

    return true;
}

// Writes the triad census to a file
bool Graph::writeTriadCensus(const QString fileName,
                             const bool considerWeights,
                             const int &format)
{

    qCDebug(lcReporting) << "Graph::writeTriadCensus()";

    QElapsedTimer computationTimer;
    computationTimer.start();

    Q_UNUSED(considerWeights);
    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        qCDebug(lcReporting) << "Could not open file for writing. Abort.";
        progressStatus(tr("Error. Could not write to ") + fileName);
        return false;
    }

    QTextStream outText(&file);

    progressStatus((tr("Computing triad census. Please wait....")));

    if (!calculatedTriad)
    {
        if (!graphTriadCensus())
        {
            qCDebug(lcReporting) << "Error in graphTriadCensus(). Exiting...";
            file.close();
            return false;
        }
        if (progressCanceled())
        {
            file.close();
            progressStatus(tr("Computation canceled."));
            return false;
        }
    }

    int rowCount = 0;
    int N = vertices();

    QList<QString> triadTypes;
    triadTypes << "003";
    triadTypes << "012";
    triadTypes << "102";
    triadTypes << "021D";
    triadTypes << "021U";
    triadTypes << "021C";
    triadTypes << "111D";
    triadTypes << "111U";
    triadTypes << "030T";
    triadTypes << "030C";
    triadTypes << "201";
    triadTypes << "120D";
    triadTypes << "120U";
    triadTypes << "120C";
    triadTypes << "210";
    triadTypes << "300";

    if (format == ReportFormat::Csv)
    {
        // Small fixed-shape table (16 triad types x Census count) - not per-node, so this
        // doesn't go through writeScoreTableCSV(). Type strings are fixed known values with
        // no commas/quotes, so no escaping is needed.
        outText << tr("Type") << "," << tr("Census") << "\n";
        for (int i = 0; i <= 15; i++)
        {
            outText << triadTypes[i] << "," << triadTypeFreqs[i] << "\n";
        }
        file.close();
        return true;
    }

    QString pMsg = tr("Writing Triad Census to file. \nPlease wait...");
    progressStatus(pMsg);

    outText << htmlHead;

    outText << "<h1>";
    outText << tr("TRIAD CENSUS (TRC) REPORT");
    outText << "</h1>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Network name: ")
            << "</span>"
            << getName()
            << "<br />"
            << "<span class=\"info\">"
            << tr("Actors: ")
            << "</span>"
            << N
            << "</p>";

    outText << "<p class=\"description\">"
            << tr("A Triad Census counts all the different types (classes) of observed triads within a network. <br />"
                  "The triad types are coded and labeled according to their number of mutual, asymmetric and non-existent (null) dyads. <br />"
                  "SocNetV follows the M-A-N labeling scheme, as described by Holland, Leinhardt and Davis in their studies. <br />"
                  "In the M-A-N scheme, each triad type has a label with four characters: <br />")
            << tr("- The first character is the number of mutual (M) dyads in the triad. Possible values: 0, 1, 2, 3.<br />"
                  "- The second character is the number of asymmetric (A) dyads in the triad. Possible values: 0, 1, 2, 3.<br />"
                  "- The third character is the number of null (N) dyads in the triad. Possible values: 0, 1, 2, 3.<br />"
                  "- The fourth character is inferred from features or the nature of the triad, i.e. presence of cycle or transitivity. "
                  "Possible values: none, D (\"Down\"), U (\"Up\"), C (\"Cyclic\"), T (\"Transitive\")")
            << "<br /></p>";

    outText << "<table class=\"stripes\">";

    outText << "<thead>"
            << "<tr>"
            << "<th>"
            << tr("Type")
            << "</th><th>"
            << tr("Census")
            //            << "</th><th>"
            //            << tr("Expected Value")
            << "</th>"
            << "</tr>"
            << "</thead>"
            << "<tbody>";

    for (int i = 0; i <= 15; i++)
    {

        rowCount = i + 1;
        outText << "<tr class=" << ((rowCount % 2 == 0) ? "even" : "odd") << ">"
                << "<td>"
                << triadTypes[i]
                << "</td><td>"
                << triadTypeFreqs[i]
                << "</td>"
                << "</tr>";
    }

    outText << "</tbody></table>";

    outText << "<p>&nbsp;</p>";
    outText << "<p class=\"small\">";
    outText << tr("Triad Census report, <br />");
    outText << tr("Created by <a href=\"https://socnetv.org\" target=\"_blank\">Social Network Visualizer</a> v%1: %2")
                   .arg(VERSION)
                   .arg(actualDateTime.currentDateTime().toString(QString("ddd, dd.MMM.yyyy hh:mm:ss")));
    outText << "<br />";
    outText << tr("Computation time: %1 msecs").arg(computationTimer.elapsed());
    outText << "</p>";

    outText << htmlEnd;

    file.close();

    return true;
}

/**
 * @brief Writes structural balance (Heider/Cartwright-Harary, WS18 P4) to a file.
 *
 * Small fixed-shape table, same shape as writeTriadCensus(): 4 sign sub-types of closed triads
 * (+++/++-/+--/---), plus the open-triad count, plus the collapsed balanced/unbalanced totals
 * and balance ratio. Signed graphs only - see graphStructuralBalance()'s own doc comment for the
 * refusal condition. Directed networks (#303) are read on their semicycles; the report then
 * explains that, adds the "undefined" row (triads with a pair whose two ties have opposite
 * signs) and lists those pairs. The undirected report is unchanged.
 *
 * Always recomputes: the result of an earlier run is stale as soon as a tie changes, and nothing
 * invalidates it.
 *
 * This function's bool return doesn't distinguish a write failure from a refusal; callers that
 * need to show the user a precise reason should pre-check hasNegativeWeight() themselves before
 * calling this (see MainWindow::slotAnalyzeCommunitiesStructuralBalance()).
 *
 * @param fileName
 * @param format
 */
bool Graph::writeStructuralBalance(const QString fileName, const int &format)
{
    qCDebug(lcReporting) << "Graph::writeStructuralBalance()";

    QElapsedTimer computationTimer;
    computationTimer.start();

    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        qCDebug(lcReporting) << "Could not open file for writing. Abort.";
        progressStatus(tr("Error. Could not write to ") + fileName);
        return false;
    }

    QTextStream outText(&file);

    progressStatus(tr("Computing structural balance. Please wait...."));

    if (!graphStructuralBalance())
    {
        qCDebug(lcReporting) << "Error in graphStructuralBalance() - the graph may be unsigned "
                                 "or the run canceled. Exiting...";
        file.close();
        return false;
    }
    if (progressCanceled())
    {
        file.close();
        progressStatus(tr("Computation canceled."));
        return false;
    }

    int N = vertices();

    const QList<int> &c = structuralBalanceCounts;
    const int cPPP = c.size() > 0 ? c[0] : 0;
    const int cPPM = c.size() > 1 ? c[1] : 0;
    const int cPMM = c.size() > 2 ? c[2] : 0;
    const int cMMM = c.size() > 3 ? c[3] : 0;
    const int cOpen = c.size() > 4 ? c[4] : 0;
    const int cUndefined = c.size() > 5 ? c[5] : 0;
    const int balanced = cPPP + cPMM;
    const int unbalanced = cPPM + cMMM;
    const int closed = balanced + unbalanced;
    const qreal balanceRatio = (closed > 0) ? (qreal(balanced) / qreal(closed)) : 0.0;
    const bool directed = isDirected();

    if (format == ReportFormat::Csv)
    {
        // Small fixed-shape table - not per-node, so this doesn't go through
        // writeScoreTableCSV(). Type strings are fixed known values with no commas/quotes, so
        // no escaping is needed.
        outText << tr("Type") << "," << tr("Count") << "\n";
        outText << "+++" << "," << cPPP << "\n";
        outText << "++-" << "," << cPPM << "\n";
        outText << "+--" << "," << cPMM << "\n";
        outText << "---" << "," << cMMM << "\n";
        outText << tr("open") << "," << cOpen << "\n";
        if (directed)
            outText << tr("undefined") << "," << cUndefined << "\n";
        outText << tr("balanced") << "," << balanced << "\n";
        outText << tr("unbalanced") << "," << unbalanced << "\n";
        outText << tr("balance_ratio") << "," << balanceRatio << "\n";
        file.close();
        return true;
    }

    QString pMsg = tr("Writing Structural Balance to file. \nPlease wait...");
    progressStatus(pMsg);

    outText << htmlHead;

    outText.setRealNumberPrecision(m_reportsRealPrecision);

    outText << "<h1>";
    outText << tr("STRUCTURAL BALANCE REPORT");
    outText << "</h1>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Network name: ")
            << "</span>"
            << getName()
            << "<br />"
            << "<span class=\"info\">"
            << tr("Actors: ")
            << "</span>"
            << N
            << "</p>";

    outText << "<p class=\"description\">"
            << tr("Classifies every closed triad (all 3 pairs of actors tied) of a signed "
                  "network as balanced or unbalanced, following Heider/Cartwright-Harary "
                  "structural balance theory: a triad is balanced if the product of its 3 tie "
                  "signs is positive (0 or 2 negative ties), unbalanced if negative (1 or 3 "
                  "negative ties). Triads with fewer than 3 pairs tied (\"open\") are not "
                  "classifiable and excluded from the balance ratio below.<br />")
            << "</p>";

    if (directed)
    {
        outText << "<p class=\"description\">"
                << tr("<b>Directed network.</b> Balance is read on the semicycles, as Cartwright "
                      "and Harary defined it for signed digraphs: the direction of a tie is "
                      "ignored, and each pair of actors has one sign. A tie in one direction, or "
                      "ties in both directions with the same sign, give the pair that sign. If "
                      "one actor likes the other and is disliked back (a positive tie one way, a "
                      "negative tie the other), the pair has no sign: triads containing it are "
                      "counted as \"undefined\" and left out of the balance ratio.")
                << "</p>";
    }

    outText << "<table class=\"stripes\">";

    outText << "<thead>"
            << "<tr>"
            << "<th>"
            << tr("Type")
            << "</th><th>"
            << tr("Count")
            << "</th>"
            << "</tr>"
            << "</thead>"
            << "<tbody>";

    const QList<QPair<QString, int>> rows = {
        {"+++", cPPP}, {"++-", cPPM}, {"+--", cPMM}, {"---", cMMM},
        {tr("open"), cOpen}, {tr("balanced"), balanced}, {tr("unbalanced"), unbalanced}
    };
    QList<QPair<QString, int>> allRows = rows;
    if (directed)
        allRows.insert(5, {tr("undefined"), cUndefined});
    int rowCount = 0;
    for (const auto &row : allRows)
    {
        ++rowCount;
        outText << "<tr class=" << ((rowCount % 2 == 0) ? "even" : "odd") << ">"
                << "<td>" << row.first << "</td><td>" << row.second << "</td>"
                << "</tr>";
    }

    outText << "</tbody></table>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Balance ratio: ")
            << "</span>"
            << balanceRatio
            << tr(" (fraction of closed triads that are balanced)")
            << "</p>";

    if (directed && !m_signedConflictedPairs.isEmpty())
    {
        QStringList pairsText;
        for (const QPair<int, int> &cp : m_signedConflictedPairs)
            pairsText << QString("%1 &#8644; %2").arg(cp.first).arg(cp.second);
        outText << "<p>"
                << "<span class=\"info\">"
                << tr("Pairs with ties of opposite sign in the two directions (%1): ")
                       .arg(m_signedConflictedPairs.size())
                << "</span>"
                << pairsText.join(", ")
                << "</p>";
    }

    outText << "<p>&nbsp;</p>";
    outText << "<p class=\"small\">";
    outText << tr("Structural Balance report, <br />");
    outText << tr("Created by <a href=\"https://socnetv.org\" target=\"_blank\">Social Network Visualizer</a> v%1: %2")
                   .arg(VERSION)
                   .arg(actualDateTime.currentDateTime().toString(QString("ddd, dd.MMM.yyyy hh:mm:ss")));
    outText << "<br />";
    outText << tr("Computation time: %1 msecs").arg(computationTimer.elapsed());
    outText << "</p>";

    outText << htmlEnd;

    file.close();

    return true;
}

/**
 * @brief Finds the communities of the network (Louvain, see graphCommunitiesLouvain()) and writes
 * them to a file: the number of communities, the modularity of the partition, and each community
 * with its size and members, the largest first. The CSV form has one row per actor: its number,
 * label, community and the size of that community.
 *
 * Always recomputes: a result of an earlier run is stale as soon as a tie changes. Optionally also
 * stores each actor's community as its custom attribute "community" (see
 * graphCommunitiesToAttribute()).
 *
 * The bool return does not tell a refusal from a write failure; callers that need a precise
 * reason should pre-check hasNegativeWeight() (see MainWindow::slotAnalyzeCommunitiesLouvain()).
 *
 * @param fileName The file to write.
 * @param considerWeights Use the tie weights; false counts every tie as 1.
 * @param resolution The resolution of the method, above 0 (1 is the usual modularity).
 * @param storeAttribute Also store the community of each actor as an attribute.
 * @param format ReportFormat::Html or ReportFormat::Csv.
 * @return true if the communities were found and the file was written
 */
bool Graph::writeCommunities(const QString fileName,
                             const bool &considerWeights,
                             const qreal &resolution,
                             const bool &storeAttribute,
                             const int &format)
{
    qCDebug(lcReporting) << "Graph::writeCommunities()";

    QElapsedTimer computationTimer;
    computationTimer.start();

    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        qCDebug(lcReporting) << "Could not open file for writing. Abort.";
        progressStatus(tr("Error. Could not write to ") + fileName);
        return false;
    }

    QTextStream outText(&file);

    progressStatus(tr("Finding communities. Please wait...."));

    if (!graphCommunitiesLouvain(considerWeights, resolution))
    {
        qCDebug(lcReporting) << "graphCommunitiesLouvain() failed: a negative weight, no actors or the run canceled.";
        file.close();
        return false;
    }
    if (progressCanceled())
    {
        file.close();
        progressStatus(tr("Computation canceled."));
        return false;
    }

    if (storeAttribute)
        graphCommunitiesToAttribute();

    // the members of each community, in vertex order
    QMap<int, V_int> members;
    for (VList::const_iterator it = m_graph.cbegin(); it != m_graph.cend(); ++it)
    {
        if (!(*it)->isEnabled())
            continue;
        members[m_vertexCommunity.value((*it)->number())].append((*it)->number());
    }
    // the communities, the largest first (the lower number first among equals)
    QList<int> order = members.keys();
    std::stable_sort(order.begin(), order.end(), [&members](int a, int b)
                     { return members.value(a).size() > members.value(b).size(); });

    if (format == ReportFormat::Csv)
    {
        outText << tr("Node") << "," << tr("Label") << "," << tr("Community") << "," << tr("Community size") << "\n";
        for (VList::const_iterator it = m_graph.cbegin(); it != m_graph.cend(); ++it)
        {
            if (!(*it)->isEnabled())
                continue;
            const int c = m_vertexCommunity.value((*it)->number());
            outText << (*it)->number() << ","
                    << TableExport::csvQuote((*it)->label().simplified()) << ","
                    << c << ","
                    << members.value(c).size() << "\n";
        }
        file.close();
        return true;
    }

    progressStatus(tr("Writing the communities to file. \nPlease wait..."));

    outText << htmlHead;
    outText.setRealNumberPrecision(m_reportsRealPrecision);

    outText << "<h1>" << tr("COMMUNITY DETECTION (LOUVAIN)") << "</h1>";

    outText << "<p>"
            << "<span class=\"info\">" << tr("Network name: ") << "</span>" << getName()
            << "<br />"
            << "<span class=\"info\">" << tr("Actors: ") << "</span>" << m_vertexCommunity.size()
            << "<br />"
            << "<span class=\"info\">" << tr("Tie weights: ") << "</span>"
            << (considerWeights ? tr("used") : tr("not used (every tie counts 1)"))
            << "<br />"
            << "<span class=\"info\">" << tr("Resolution: ") << "</span>" << resolution
            << "</p>";

    outText << "<p class=\"description\">"
            << tr("Finds groups of actors with more ties inside the group than would be expected "
                  "if the ties were placed at random, by optimizing modularity with the Louvain "
                  "method (Blondel, Guillaume, Lambiotte and Lefebvre, 2008). Every actor is in "
                  "exactly one community. The modularity Q of the partition is the fraction of "
                  "the ties that fall inside communities minus the fraction expected by chance "
                  "for the same actor degrees. It is below 1; values from about 0.3 to 0.7 are "
                  "usual for networks with a clear community structure. A resolution above 1 "
                  "gives more, smaller communities, and one below 1 fewer, larger ones. The "
                  "actors are visited in the order of their numbers, so the same network gives "
                  "the same communities every time; another order can give other communities of "
                  "a similar modularity.")
            << "</p>";

    if (isDirected())
    {
        outText << "<p class=\"description\">"
                << tr("<b>Directed network.</b> The direction of the ties is ignored: the weights "
                      "of the ties in the two directions between a pair of actors are added.")
                << "</p>";
    }

    outText << "<p>"
            << "<span class=\"info\">" << tr("Communities: ") << "</span>" << m_communityCount
            << "<br />"
            << "<span class=\"info\">" << tr("Modularity Q: ") << "</span>" << m_graphModularity
            << "</p>";

    outText << "<table class=\"stripes\">"
            << "<thead><tr><th>" << tr("Community") << "</th><th>" << tr("Size") << "</th><th>"
            << tr("Actors") << "</th></tr></thead><tbody>";
    int rowCount = 0;
    for (int c : std::as_const(order))
    {
        ++rowCount;
        QStringList names;
        for (int v : members.value(c))
            names << QString::number(v);
        outText << "<tr class=" << ((rowCount % 2 == 0) ? "even" : "odd") << ">"
                << "<td>" << c << "</td><td>" << members.value(c).size() << "</td><td>"
                << names.join(", ") << "</td></tr>";
    }
    outText << "</tbody></table>";

    if (storeAttribute)
    {
        outText << "<p>"
                << tr("The community of each actor was stored as its attribute \"community\".")
                << "</p>";
    }

    outText << "<p>&nbsp;</p>";
    outText << "<p class=\"small\">";
    outText << tr("Community Detection report, <br />");
    outText << tr("Created by <a href=\"https://socnetv.org\" target=\"_blank\">Social Network Visualizer</a> v%1: %2")
                   .arg(VERSION)
                   .arg(actualDateTime.currentDateTime().toString(QString("ddd, dd.MMM.yyyy hh:mm:ss")));
    outText << "<br />";
    outText << tr("Computation time: %1 msecs").arg(computationTimer.elapsed());
    outText << "</p>";

    outText << htmlEnd;

    file.close();
    return true;
}

/**
 * @brief Writes structural balance's clusterizability / two-faction test (Cartwright-Harary
 * strong theorem, WS18 #304) to a file.
 *
 * Unlike writeStructuralBalance()'s triad ratio, this is a whole-graph yes/no question: can
 * every vertex be assigned to one of exactly two factions such that every positive tie stays
 * inside a faction and every negative tie crosses between them? If yes, shows the per-vertex
 * faction assignment as a score table (GraphVertex::faction(), 0 or 1 - see
 * Graph::graphClusterizability()'s own doc comment for the algorithm). If no, or if the graph is
 * unsigned (same guard as writeStructuralBalance()), states that plainly instead of a
 * table - this function's bool return doesn't distinguish "refused" from "not clusterizable"
 * from "write failed", callers needing to show the user a precise reason should pre-check
 * hasNegativeWeight() themselves first (see
 * MainWindow::slotAnalyzeCommunitiesClusterizability()). On a directed network (#303) the
 * direction of the ties is ignored, and the report says why a network with a pair of opposite
 * signs, or a negative tie of an actor to itself, cannot be split.
 *
 * @param fileName
 * @param format
 */
bool Graph::writeClusterizability(const QString fileName, const int &format)
{
    qCDebug(lcReporting) << "Graph::writeClusterizability()";

    QElapsedTimer computationTimer;
    computationTimer.start();

    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        qCDebug(lcReporting) << "Could not open file for writing. Abort.";
        progressStatus(tr("Error. Could not write to ") + fileName);
        return false;
    }

    QTextStream outText(&file);

    progressStatus(tr("Testing clusterizability. Please wait...."));

    bool clusterizable = false;
    bool refused = false;

    // No "already computed, skip" guard: graphClusterizability() is O(V+E), cheap enough to
    // just call every time - see its own doc comment for why a skip-guard here was a real bug.
    if (!hasNegativeWeight())
    {
        refused = true;
    }
    else
    {
        clusterizable = graphClusterizability();
        if (progressCanceled())
        {
            file.close();
            progressStatus(tr("Computation canceled."));
            return false;
        }
    }

    int N = vertices();

    if (format == ReportFormat::Csv)
    {
        if (refused)
        {
            outText << tr("Clusterizability requires a signed network.") << "\n";
            file.close();
            return true;
        }
        if (!clusterizable)
        {
            outText << tr("Not clusterizable into two factions.") << "\n";
            file.close();
            return true;
        }
        auto rowValues = [](GraphVertex *v) -> QVector<qreal> {
            return {qreal(v->faction())};
        };
        writeScoreTableCSV(outText, {"faction"}, rowValues);
        file.close();
        return true;
    }

    outText << htmlHead;

    outText << "<h1>";
    outText << tr("CLUSTERIZABILITY REPORT");
    outText << "</h1>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Network name: ")
            << "</span>"
            << getName()
            << "<br />"
            << "<span class=\"info\">"
            << tr("Actors: ")
            << "</span>"
            << N
            << "</p>";

    outText << "<p class=\"description\">"
            << tr("Tests structural balance's strong theorem (Cartwright-Harary): a signed "
                  "network is fully balanced if and only if its actors can be split into "
                  "exactly two mutually-hostile, internally-friendly factions - every positive "
                  "tie stays inside a faction, every negative tie crosses between them. "
                  "Distinct from the Structural Balance report's per-triad ratio: a network can "
                  "have no closed triads at all and still fail this test, since full balance is "
                  "a property of every cycle in the network, not just 3-actor ones.")
            << "</p>";

    if (isDirected())
    {
        outText << "<p class=\"description\">"
                << tr("<b>Directed network.</b> The direction of a tie is ignored: each pair of "
                      "actors has one sign, the sign of its tie, or of its two ties if they agree. "
                      "If a pair has a positive tie one way and a negative tie the other, it has "
                      "no sign, no split into factions can satisfy it, and the network is not "
                      "clusterizable. The same holds for an actor with a negative tie to itself.")
                << "</p>";
    }

    if (refused)
    {
        outText << "<p><span class=\"info\">"
                << tr("Result: ")
                << "</span>"
                << tr("Not applicable - requires a signed network (at least one negative tie).")
                << "</p>";
    }
    else if (!clusterizable)
    {
        outText << "<p><span class=\"info\">"
                << tr("Result: ")
                << "</span>"
                << tr("Not clusterizable into two factions.")
                << "</p>";
        if (!m_signedConflictedPairs.isEmpty())
        {
            QStringList pairsText;
            for (const QPair<int, int> &cp : m_signedConflictedPairs)
                pairsText << QString("%1 &#8644; %2").arg(cp.first).arg(cp.second);
            outText << "<p>"
                    << "<span class=\"info\">"
                    << tr("Pairs with ties of opposite sign in the two directions (%1): ")
                           .arg(m_signedConflictedPairs.size())
                    << "</span>"
                    << pairsText.join(", ")
                    << "</p>";
        }
        if (m_signedNegativeLoops > 0)
        {
            outText << "<p>"
                    << "<span class=\"info\">"
                    << tr("Actors with a negative tie to themselves: ")
                    << "</span>"
                    << m_signedNegativeLoops
                    << "</p>";
        }
    }
    else
    {
        outText << "<p><span class=\"info\">"
                << tr("Result: ")
                << "</span>"
                << tr("Clusterizable - see the faction assigned to each actor below (0 or 1).")
                << "</p>";

        auto rowValues = [](GraphVertex *v) -> QVector<qreal> {
            return {qreal(v->faction())};
        };
        writeScoreTableHTML(outText, {"faction"}, rowValues);
    }

    outText << "<p>&nbsp;</p>";
    outText << "<p class=\"small\">";
    outText << tr("Clusterizability report, <br />");
    outText << tr("Created by <a href=\"https://socnetv.org\" target=\"_blank\">Social Network Visualizer</a> v%1: %2")
                   .arg(VERSION)
                   .arg(actualDateTime.currentDateTime().toString(QString("ddd, dd.MMM.yyyy hh:mm:ss")));
    outText << "<br />";
    outText << tr("Computation time: %1 msecs").arg(computationTimer.elapsed());
    outText << "</p>";

    outText << htmlEnd;

    file.close();

    return true;
}

/**
 * @brief Writes the frustration index of a signed network (WS18) to a file.
 *
 * Runs graphFrustration() (always: nothing invalidates an earlier result when a tie changes). The
 * HTML report explains what the index is, then gives a summary (the index, the degree of balance,
 * the weighted counterparts, whether they are exact or upper bounds), one row per connected
 * component, the pairs and loops no split can satisfy (directed networks, see SignedSemigraph), and
 * a table with the side (0 or 1) of every actor in a best split. The CSV report is the summary only.
 * Signed networks only: this function's bool return doesn't distinguish a refusal from a write
 * failure, callers that need a precise message pre-check hasNegativeWeight() themselves (see
 * MainWindow::slotAnalyzeCommunitiesFrustration()).
 *
 * @param fileName
 * @param format
 */
bool Graph::writeFrustration(const QString fileName, const int &format)
{
    qCDebug(lcReporting) << "Graph::writeFrustration()";

    QElapsedTimer computationTimer;
    computationTimer.start();

    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        qCDebug(lcReporting) << "Could not open file for writing. Abort.";
        progressStatus(tr("Error. Could not write to ") + fileName);
        return false;
    }

    QTextStream outText(&file);

    progressStatus(tr("Computing the frustration index. Please wait...."));

    if (!graphFrustration())
    {
        file.close();
        if (progressCanceled())
            progressStatus(tr("Computation canceled."));
        return false;
    }

    const FrustrationResult &r = m_frustration;
    const int N = vertices();
    const QString quality = r.exact ? tr("exact") : tr("upper bound (heuristic)");

    if (format == ReportFormat::Csv)
    {
        // Small fixed-shape table, like writeStructuralBalance(): not per-node.
        outText << tr("Measure") << "," << tr("Value") << "\n";
        outText << "frustration_index," << r.frustratedTies << "\n";
        outText << "signed_ties," << r.signedPairs << "\n";
        outText << "degree_of_balance," << r.degreeOfBalance() << "\n";
        outText << "frustration_weighted," << r.frustratedWeight << "\n";
        outText << "total_weight," << r.totalWeight << "\n";
        outText << "degree_of_balance_weighted," << r.degreeOfBalanceWeighted() << "\n";
        outText << "exact," << (r.exact ? 1 : 0) << "\n";
        outText << "conflicted_pairs," << r.conflictedPairs << "\n";
        outText << "negative_loops," << r.negativeLoops << "\n";
        file.close();
        return true;
    }

    outText << htmlHead;
    outText.setRealNumberPrecision(m_reportsRealPrecision);

    outText << "<h1>" << tr("FRUSTRATION INDEX REPORT") << "</h1>";

    outText << "<p>"
            << "<span class=\"info\">" << tr("Network name: ") << "</span>" << getName()
            << "<br />"
            << "<span class=\"info\">" << tr("Actors: ") << "</span>" << N
            << "</p>";

    outText << "<p class=\"description\">"
            << tr("A signed network is <b>balanced</b> when its actors can be split into two sides, "
                  "friendly inside each side and hostile between them. Most real networks are not. "
                  "The <b>frustration index</b> says how far a network is from balance: it is the "
                  "smallest number of ties that disagree with some split, that is, positive ties "
                  "across the split or negative ties inside a side. Equivalently, it is the fewest "
                  "ties you would have to remove, or whose sign you would have to change, to make "
                  "the network balanced. It is 0 exactly when the network is balanced. The "
                  "<b>degree of balance</b> is 1 minus the index divided by the number of ties, "
                  "so 1 means balanced. The <b>weighted</b> index adds up the strength |w| of the "
                  "disagreeing ties instead of counting them.")
            << "</p>";

    if (isDirected())
    {
        outText << "<p class=\"description\">"
                << tr("<b>Directed network.</b> The direction of a tie is ignored, and each pair of "
                      "actors counts once, with the sign of its tie or of its two ties if they "
                      "agree (see the Structural Balance report). A pair with a positive tie one "
                      "way and a negative tie the other has no sign: it is left out of the index "
                      "and listed below.")
                << "</p>";
    }

    outText << "<table class=\"stripes\">"
            << "<thead><tr><th>" << tr("Measure") << "</th><th>" << tr("Value") << "</th></tr></thead>"
            << "<tbody>";
    const QList<QPair<QString, QString>> rows = {
        {tr("Frustration index"), QString::number(r.frustratedTies)},
        {tr("Ties with a sign"), QString::number(r.signedPairs)},
        {tr("Degree of balance"), QString::number(r.degreeOfBalance(), 'g', m_reportsRealPrecision)},
        {tr("Weighted frustration index"), QString::number(r.frustratedWeight, 'g', m_reportsRealPrecision)},
        {tr("Total tie strength"), QString::number(r.totalWeight, 'g', m_reportsRealPrecision)},
        {tr("Weighted degree of balance"), QString::number(r.degreeOfBalanceWeighted(), 'g', m_reportsRealPrecision)},
        {tr("Result"), quality}};
    int rowCount = 0;
    for (const auto &row : rows)
    {
        ++rowCount;
        outText << "<tr class=" << ((rowCount % 2 == 0) ? "even" : "odd") << ">"
                << "<td>" << row.first << "</td><td>" << row.second << "</td></tr>";
    }
    outText << "</tbody></table>";

    if (!r.exact)
    {
        outText << "<p class=\"description\">"
                << tr("At least one part of this network has more than %1 actors that lie on "
                      "cycles, too many to try every split. The values above are upper bounds found "
                      "by a repeatable search (simulated annealing): the true index is not larger, "
                      "and is very often equal.")
                       .arg(kFrustrationExactLimit)
                << "</p>";
    }

    if (r.frustratedTies == 0 && r.conflictedPairs == 0 && r.negativeLoops == 0)
    {
        outText << "<p><span class=\"info\">" << tr("Result: ") << "</span>"
                << tr("The network is balanced: it splits into two factions with no disagreeing tie.")
                << "</p>";
    }

    if (!m_signedConflictedPairs.isEmpty())
    {
        QStringList pairsText;
        for (const QPair<int, int> &cp : m_signedConflictedPairs)
            pairsText << QString("%1 &#8644; %2").arg(cp.first).arg(cp.second);
        outText << "<p><span class=\"info\">"
                << tr("Pairs with ties of opposite sign in the two directions (%1, not in the index): ")
                       .arg(m_signedConflictedPairs.size())
                << "</span>" << pairsText.join(", ") << "</p>";
    }
    if (m_signedNegativeLoops > 0)
    {
        outText << "<p><span class=\"info\">"
                << tr("Actors with a negative tie to themselves (not in the index): ")
                << "</span>" << m_signedNegativeLoops << "</p>";
    }

    if (r.components.size() > 1)
    {
        outText << "<h2>" << tr("Parts of the network") << "</h2>"
                << "<table class=\"stripes\"><thead><tr><th>" << tr("Part") << "</th><th>" << tr("Actors")
                << "</th><th>" << tr("Ties") << "</th><th>" << tr("Frustration index") << "</th><th>"
                << tr("Weighted") << "</th><th>" << tr("Result") << "</th></tr></thead><tbody>";
        int part = 0;
        for (const FrustrationResult::Component &c : r.components)
        {
            ++part;
            outText << "<tr class=" << ((part % 2 == 0) ? "even" : "odd") << ">"
                    << "<td>" << part << "</td><td>" << c.size << "</td><td>" << c.ties << "</td><td>"
                    << c.frustrated << "</td><td>" << QString::number(c.frustratedWeight, 'g', m_reportsRealPrecision)
                    << "</td><td>" << (c.exact ? tr("exact") : tr("upper bound")) << "</td></tr>";
        }
        outText << "</tbody></table>";
    }

    outText << "<h2>" << tr("A best split") << "</h2>"
            << "<p class=\"description\">"
            << tr("The side (0 or 1) of each actor in a split that disagrees with the fewest ties. "
                  "Where several splits do equally well, one of them is shown.")
            << "</p>";
    auto rowValues = [](GraphVertex *v) -> QVector<qreal> {
        return {qreal(v->bestSplit())};
    };
    writeScoreTableHTML(outText, {"side"}, rowValues);

    outText << "<p>&nbsp;</p>";
    outText << "<p class=\"small\">";
    outText << tr("Frustration index report, <br />");
    outText << tr("Created by <a href=\"https://socnetv.org\" target=\"_blank\">Social Network Visualizer</a> v%1: %2")
                   .arg(VERSION)
                   .arg(actualDateTime.currentDateTime().toString(QString("ddd, dd.MMM.yyyy hh:mm:ss")));
    outText << "<br />";
    outText << tr("Computation time: %1 msecs").arg(computationTimer.elapsed());
    outText << "</p>";

    outText << htmlEnd;

    file.close();

    return true;
}

/**
 * @brief Calls graphCliques() to compute all cliques (maximal connected subgraphs) of the network.
 * Then writes the results into a file, along with the Actor by clique analysis,
 * the Co-membership matrix and the Hierarchical clustering of overlap matrix
 * @param fileName
 * @param considerWeights
 */
bool Graph::writeCliqueCensus(const QString &fileName,
                              const bool considerWeights)
{

    QElapsedTimer computationTimer;
    computationTimer.start();

    qCDebug(lcReporting) << "Graph::writeCliqueCensus() ";

    Q_UNUSED(considerWeights);

    QString varLocation = "Both";
    bool dendrogram = true;

    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        qCDebug(lcReporting) << "Could not open file for writing. Abort.";
        progressStatus(tr("Error. Could not write to ") + fileName);
        return false;
    }

    int N = vertices();
    int cliqueCounter = 0;
    int rowCounter = 0;
    int cliqueSize = 0;
    int actor2 = 0, actor1 = 0, index1 = 0, index2 = 0;
    qreal numerator = 0;
    QString listString;

    VList::const_iterator it, it2;

    QString pMsg = tr("Computing Clique Census and writing it to a file. \nPlease wait...");
    progressStatus(pMsg);

    // compute clique census
    pMsg = tr("Computing Clique Census. Please wait..");
    progressStatus(pMsg);
    qCDebug(lcReporting) << "Graph::writeCliqueCensus() - calling graphCliques";

    // Call graphCliques() to compute all cliques (maximal connected subgraphs) of the network.
    if (!graphCliques())
    {
        file.close();
        // graphCliques() reports its own failure; only a user cancel needs a message here.
        if (progressCanceled())
        {
            progressStatus(tr("Computation canceled."));
        }
        return false;
    }
    pMsg = tr("Writing Clique Census to file. Please wait..");
    progressStatus(pMsg);

    QTextStream outText(&file);

    outText << htmlHead;
    outText.setRealNumberPrecision(m_reportsRealPrecision);

    outText << "<h1>";
    outText << tr("CLIQUE CENSUS (CLQs) REPORT");
    outText << "</h1>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Network name: ")
            << "</span>"
            << getName()
            << "<br />"
            << "<span class=\"info\">"
            << tr("Actors: ")
            << "</span>"
            << N
            << "</p>";

    outText << "<p class=\"description\">"
            << tr("A clique is the largest subgroup of actors in the social network who are all "
                  "directly connected to each other (maximal complete subgraph). <br />"
                  "SocNetV applies the Bron–Kerbosch algorithm to produce a census of all maximal cliques "
                  "in the network and reports some useful statistics such as disaggregation by vertex "
                  "and co-membership information. <br />")
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Maximal Cliques found: ")
            << "</span>"
            << m_cliques.size()
            << "</p>";

    outText << "<table class=\"stripes\">";
    outText << "<thead>"
            << "<tr>"
            << "<th>"
            << tr("Clique No")
            << "</th><th>"
            << tr("Clique members")
            << "</th>"
            << "</tr>"
            << "</thead>"
            << "<tbody>";

    foreach (QList<int> clique, m_cliques)
    {

        ++cliqueCounter;

        outText << "<tr class=" << ((cliqueCounter % 2 == 0) ? "even" : "odd") << ">";

        listString.truncate(0);

        while (!clique.empty())
        {
            listString += QString::number(clique.takeFirst());
            if (!clique.empty())
                listString += " ";
        }
        outText << "<td>"
                << cliqueCounter
                << "</td><td>"
                << listString
                << "</td>"
                << "</tr>";
    }
    outText << "</tbody></table>";

    /**
     * Write the actor by clique analysis matrix.
     * For each actor-clique pair, we compute the proportion of clique members adjacent
     */
    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Actor by clique analysis: ")
            << "</span>"
            << tr("Proportion of clique members adjacent")
            << "</p>";

    outText << "<table class=\"stripes\">";
    outText << "<thead>"
            << "<tr>"
            << "<th>"
            << tr("<sub>Actor</sub>/<sup>Clique</sup>")
            << "</th>";

    for (int listIndex = 0; listIndex < cliqueCounter; listIndex++)
    {
        outText << "<th>"
                << listIndex + 1
                << "</th>";
    }

    outText << "</tr>"
            << "</thead>"
            << "<tbody>";

    rowCounter = 0;
    for (it = m_graph.cbegin(); it != m_graph.cend(); ++it)
    {
        rowCounter++;
        actor1 = (*it)->number();
        outText << "<tr class=" << ((rowCounter % 2 == 0) ? "even" : "odd") << ">"
                << "<td class=\"header\">"
                << actor1
                << "</td>";

        foreach (QList<int> clique, m_cliques)
        {
            numerator = 0;

            if (clique.contains(actor1))
            {
                outText << "<td>"
                        << "1.000"
                        << "</td>";
            }
            else
            {
                cliqueSize = clique.size();
                while (!clique.empty())
                {
                    actor2 = clique.takeFirst();
                    if (edgeExists(actor1, actor2))
                    {
                        numerator++;
                    }
                }
                outText << "<td>"
                        << Qt::fixed << (numerator / (qreal)cliqueSize)
                        << "</td>";
            }
        }
        outText << "</tr>";
    }
    outText << "</tbody></table>";

    /**
     * Write the actor by actor analysis matrix.
     * For each pair, we compute their clique co-membership
     */

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Actor by actor analysis: ")
            << "</span>"
            << tr(" Co-membership matrix")
            << "</p>";

    outText << "<table class=\"stripes\">";
    outText << "<thead>"
            << "<tr>"
            << "<th>"
            << tr("<sub>Actor</sub>/<sup>Actor</sup>")
            << "</th>";

    for (it = m_graph.cbegin(); it != m_graph.cend(); ++it)
    {
        actor1 = (*it)->number();
        outText << "<th>"
                << actor1
                << "</th>";
    }

    outText << "</tr>"
            << "</thead>"
            << "<tbody>";

    rowCounter = 0;
    for (it = m_graph.cbegin(); it != m_graph.cend(); ++it)
    {
        actor1 = (*it)->number();
        index1 = vpos[actor1];
        rowCounter++;
        outText << "<tr class=" << ((rowCounter % 2 == 0) ? "even" : "odd") << ">"
                << "<td class=\"header\">"
                << actor1
                << "</td>";

        for (it2 = m_graph.cbegin(); it2 != m_graph.cend(); ++it2)
        {
            actor2 = (*it2)->number();
            index2 = vpos[actor2];
            outText << "<td>"
                    << qSetRealNumberPrecision(0) << CLQM.item(index1, index2)
                    << "</td>";
        }
        outText << "</tr>";
    }

    outText << "</tbody></table>";

    /**
     * Write the Hierarchical clustering of overlap matrix
     */

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Hierarchical clustering of overlap matrix: ")
            << "</span>"
            << tr("Actors")
            << "</p>";

    pMsg = tr("Computing HCA for Cliques. Please wait..");
    progressStatus(pMsg);
    if (!graphClusteringHierarchical(CLQM,
                                     varLocation,
                                     graphMetricStrToType("Euclidean"),
                                     Clustering::Complete_Linkage,
                                     false,
                                     true,
                                     true,
                                     false,
                                     false))
    {
        file.close();
        progressStatus("Error completing HCA analysis");
        return false;
    }

    pMsg = tr("Writing HCA for Cliques. Please wait..");
    progressStatus(pMsg);

    writeClusteringHierarchicalResultsToStream(outText, N, dendrogram);

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Clique by clique analysis: ")
            << "</span>"
            << tr("Co-membership matrix")
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Hierarchical clustering of overlap matrix: ")
            << "</span>"
            << tr("Clique")
            << "</p>";

    outText << "<p>&nbsp;</p>";
    outText << "<p class=\"small\">";
    outText << tr("Clique Census Report, <br />");
    outText << tr("Created by <a href=\"https://socnetv.org\" target=\"_blank\">Social Network Visualizer</a> v%1: %2")
                   .arg(VERSION)
                   .arg(actualDateTime.currentDateTime().toString(QString("ddd, dd.MMM.yyyy hh:mm:ss")));
    outText << "<br />";
    outText << tr("Computation time: %1 msecs").arg(computationTimer.elapsed());
    outText << "</p>";

    outText << htmlEnd;

    file.close();

    return true;
}

/**
 * @brief Performs Hierarchical Cluster Analysis (HCA) and writes the results to an HTML report file.
 *
 * The analysis proceeds in three phases:
 * 1. Build the structural equivalence matrix (adjacency or geodesic distances).
 * 2. Run the hierarchical clustering algorithm on the equivalence matrix.
 * 3. Write the HTML report including the equivalence matrix and dendrogram.
 *
 * @param fileName        Path to the output HTML report file.
 * @param varLocation     Whether variables are in rows or columns ("rows"/"cols").
 * @param matrix          Input matrix type: "adjacency" or "distances".
 * @param metric          Distance/dissimilarity metric (e.g., "euclidean", "manhattan").
 * @param method          Clustering linkage method (e.g., "single", "complete", "average").
 * @param diagonal        If true, include the diagonal of the matrix in computations.
 * @param dendrogram      If true, include dendrogram output in the report.
 * @param considerWeights If true, edge weights are used in distance computations.
 * @param inverseWeights  If true, edge weights are inverted before use.
 * @param dropIsolates    If true, isolate nodes are excluded from the analysis.
 * @return true on success, false if the computation was cancelled or an error occurred.
 */
bool Graph::writeClusteringHierarchical(const QString &fileName,
                                        const QString &varLocation,
                                        const QString &matrix,
                                        const QString &metric,
                                        const QString &method,
                                        const bool &diagonal,
                                        const bool &dendrogram,
                                        const bool &considerWeights,
                                        const bool &inverseWeights,
                                        const bool &dropIsolates)
{

    QElapsedTimer computationTimer;
    computationTimer.start();

    qCDebug(lcReporting) << "Graph::writeClusteringHierarchical() - matrix:"
             << matrix
             << "varLocation" << varLocation
             << "metric" << metric
             << "method" << method
             << "considerWeights:" << considerWeights
             << "inverseWeights:" << inverseWeights
             << "dropIsolates:" << dropIsolates;

    int N = vertices(dropIsolates, false, true);

    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        qCDebug(lcReporting) << "Could not open file for writing. Abort.";
        progressStatus(tr("Error. Could not write to ") + fileName);
        return false;
    }

    progressStatus(tr("Computing hierarchical clustering. Please wait... "));

    Matrix STR_EQUIV;

    switch (graphMatrixStrToType(matrix))
    {
    case MATRIX_ADJACENCY:
        createMatrixAdjacency(dropIsolates);
        if (progressCanceled())
        {
            file.close();
            progressStatus(tr("Computation canceled."));
            return false;
        }
        STR_EQUIV = AM;
        break;
    case MATRIX_DISTANCES:
        if (!graphMatrixDistanceGeodesicCreate(considerWeights, inverseWeights, dropIsolates))
        {
            file.close();
            progressStatus(tr("Computation canceled."));
            return false;
        }
        STR_EQUIV = DM;
        break;
    default:
        file.close();
        progressStatus(tr("Error: unsupported matrix type."));
        return false;
    }

    if (!graphClusteringHierarchical(STR_EQUIV,
                                     varLocation,
                                     graphMetricStrToType(metric),
                                     graphClusteringMethodStrToType(method),
                                     diagonal,
                                     dendrogram,
                                     considerWeights,
                                     inverseWeights,
                                     dropIsolates))
    {
        qCDebug(lcReporting) << "Graph::writeClusteringHierarchical() - HCA failed. Returning...";
        file.close();
        progressStatus("Error completing HCA analysis");
        return false;
    }

    QTextStream outText(&file);

    QString pMsg = tr("Writing Hierarchical Cluster Analysis to file. \nPlease wait... ");
    progressStatus(pMsg);

    outText.setRealNumberPrecision(m_reportsRealPrecision);
    outText.reset();

    outText << htmlHead;

    outText << "<h1>";
    outText << tr("HIERARCHICAL CLUSTERING (HCA)");
    outText << "</h1>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Network name: ")
            << "</span>"
            << getName()
            << "<br />"
            << "<span class=\"info\">"
            << tr("Actors: ")
            << "</span>"
            << N
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Input matrix: ")
            << "</span>"
            << matrix
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Distance/dissimilarity metric: ")
            << "</span>"
            << metric
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Clustering method/criterion: ")
            << "</span>"
            << method
            << "</p>";

    outText << "<p>&nbsp;</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Analysis results")
            << "</span>"
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Structural Equivalence Matrix: ")
            << "</span>"
            << "</p>";

    if (progressCanceled())
    {
        file.close();
        progressStatus(tr("Computation canceled."));
        return false;
    }
    writeMatrixHTMLTable(outText, STR_EQUIV, true, false, false, dropIsolates);

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Hierarchical Clustering of Equivalence Matrix: ")
            << "</span>"
            << "</p>";

    if (progressCanceled())
    {
        file.close();
        progressStatus(tr("Computation canceled."));
        return false;
    }
    writeClusteringHierarchicalResultsToStream(outText, N, dendrogram);

    outText << "<p>&nbsp;</p>";
    outText << "<p class=\"small\">";
    outText << tr("Hierarchical Cluster Analysis report, <br />");
    outText << tr("Created by <a href=\"https://socnetv.org\" target=\"_blank\">Social Network Visualizer</a> v%1: %2")
                   .arg(VERSION)
                   .arg(actualDateTime.currentDateTime().toString(QString("ddd, dd.MMM.yyyy hh:mm:ss")));
    outText << "<br />";
    outText << tr("Computation time: %1 msecs").arg(computationTimer.elapsed());
    outText << "</p>";

    outText << htmlEnd;

    file.close();
    qCDebug(lcReporting) << "Graph::writeClusteringHierarchical() - finished";

    return true;
}

/**
 * @brief Writes Hierarchical Clustering results to given output stream
 * Before running this method, the method Graph::graphClusteringHierarchical()
 * must execute and return true. Otherwise, the result is unpredictable...
 *
 * Writes the merge table and, if requested, the SVG dendrogram of each group clustered by
 * graphClusteringHierarchical() (see graphClusteringGroups()). A network clustered as one
 * group is written as a single table and dendrogram. When the input distances had unreachable
 * pairs, a note explains that each strongly connected group is clustered separately, each group
 * gets its own table and dendrogram, and the actors alone in their group are listed at the end.
 * @param outText Output stream.
 * @param N Not used; kept for the callers.
 * @param dendrogram If true, also write the SVG dendrograms.
 */
void Graph::writeClusteringHierarchicalResultsToStream(QTextStream &outText,
                                                       const int N,
                                                       const bool &dendrogram)
{
    Q_UNUSED(N);

    qCDebug(lcReporting) << "Writing Hierarchical Clustering results to stream. "
                         << "groups" << m_clusteringGroups.size()
                         << "dendrogram" << dendrogram;

    const int groupCount = m_clusteringGroups.size();
    V_int aloneActors;

    // Each table ends with Qt::reset, which clears the number format of the report; every
    // table is written in the format the stream had on entry.
    const QTextStream::RealNumberNotation notation = outText.realNumberNotation();
    const int precision = outText.realNumberPrecision();

    if (groupCount > 1)
    {
        outText << "<p>"
                << tr("The distances matrix has unreachable pairs of actors, whose distance is infinite. "
                      "No finite value can stand in for an infinite distance, so the actors are split into "
                      "%1 groups of actors that can reach each other (strongly connected components; in an "
                      "undirected network, connected components) and each group is clustered separately. "
                      "No clusters are formed across groups.")
                       .arg(groupCount)
                << "</p>";
    }

    int groupNumber = 0;
    for (const ClusteringGroup &group : std::as_const(m_clusteringGroups))
    {
        if (group.lastSeq == 0)
        {
            if (groupCount > 1)
            {
                aloneActors << group.members;
            }
            continue;
        }

        ++groupNumber;

        if (groupCount > 1)
        {
            outText << "<p>"
                    << "<span class=\"info\">"
                    << tr("Group %1 (%2 actors)").arg(groupNumber).arg(group.members.size())
                    << "</span>"
                    << "</p>";
        }

        outText.setRealNumberNotation(notation);
        outText.setRealNumberPrecision(precision);

        outText << "<pre>";
        outText << "Seq" << "\t" << "Level" << "\t" << "Actors" << "\n";

        for (int seq = group.firstSeq; seq <= group.lastSeq; ++seq)
        {
            outText << seq << "\t"
                    << m_clusteringLevel.at(seq - 1) << "\t";

            foreach (int item, m_clustersPerSequence.value(seq))
            {
                outText << item << " ";
            }
            outText << "\n";
        }
        outText << Qt::reset << "</pre>";

        if (dendrogram)
        {
            writeClusteringDendrogramSVG(outText, group.firstSeq, group.lastSeq);
        }
    }

    if (!aloneActors.isEmpty())
    {
        QStringList names;
        for (int actor : std::as_const(aloneActors))
        {
            names << QString::number(actor);
        }
        outText << "<p>"
                << tr("Actors alone in their group (no merges): ")
                << names.join(", ")
                << "</p>";
    }
}

/**
 * @brief Writes the SVG dendrogram of one clustering tree to the given stream: the merges
 * firstSeq..lastSeq of the last graphClusteringHierarchical() run. The last merge holds every
 * actor of the tree, which sets the rows; its level sets the horizontal scale, so each tree
 * of a clustering of several groups is scaled on its own. Needs the run to have been made with
 * the diagram flag. Writes nothing if the tree has no merges.
 * @param outText Output stream.
 * @param firstSeq First merge sequence number of the tree.
 * @param lastSeq Last merge sequence number of the tree.
 */
void Graph::writeClusteringDendrogramSVG(QTextStream &outText,
                                         const int firstSeq,
                                         const int lastSeq)
{
    if (lastSeq < firstSeq || firstSeq < 1 || !m_clustersPerSequence.contains(lastSeq))
    {
        return;
    }

    qCDebug(lcReporting) << "Writing SVG dendrogram for merges" << firstSeq << "to" << lastSeq;

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Clustering Dendrogram (SVG)")
            << "</span>"
            << "</p>";

    int diagramMaxWidth = 1000;
    int diagramPaddingLeft = 30;
    int diagramPaddingTop = 30;
    int rowHeight = 15;
    int rowPaddingLeft = 5;

    int headerHeight = 10;
    int headerTextSize = 9;
    int actorTextSize = 12;
    int legendTextSize = 7;

    QMap<QString, QPoint> clusterEndPoint;
    QPoint endPoint1, endPoint2, endPointLevel;

    QMap<int, V_str>::const_iterator pit; // cluster names pair iterator

    int actorNumber;

    QString clusterName;
    QList<qreal> legendLevelsDone;
    qreal level;

    // the last merge of the tree holds every actor of it, and is its highest level
    const QMap<int, V_int>::const_iterator it = m_clustersPerSequence.constFind(lastSeq);
    const int N = it.value().size();
    qreal maxLevelValue = m_clusteringLevel.at(lastSeq - 1);
    if (maxLevelValue <= 0)
    {
        maxLevelValue = 1; // all merges at distance 0: keep the scale finite
    }

    int maxSVGWidth = diagramMaxWidth + diagramPaddingLeft + rowPaddingLeft;
    int maxSVGHeight = 2 * diagramPaddingTop + (rowHeight * N);

    qCDebug(lcReporting) << "m_clustersPerSequence" << m_clustersPerSequence
             << "\n"
             << "maxLevelValue" << maxLevelValue
             << "\n"
             << "m_clusterPairNamesPerSeq" << m_clusterPairNamesPerSeq << "\n"
             << "m_clustersByName" << m_clustersByName;

    outText << "<div class=\"dendrogram\">";

    outText << "<svg class=\"dendrosvg SocNetV-v" << VERSION
            << "\" width=\"" << maxSVGWidth
            << "\" height=\"" << maxSVGHeight
            << "\" xmlns=\"http://www.w3.org/2000/svg\" version=\"1.1\">";

    // print a legend on top
    outText << "<text font-size=\"" << headerTextSize
            << "\" class=\"header\" x=\"" << 0
            << "\" y=\"" << headerHeight
            << "\">" << "Actor"
            << "</text>";
    outText << "<text font-size=\"" << headerTextSize
            << "\" class=\"header\" x=\"" << diagramMaxWidth / 2
            << "\" y=\"" << headerHeight
            << "\">" << "Clusterings"
            << "</text>";

    // print actor numbers
    // and compute initial cluster end points for them.
    for (int i = 0; i < it.value().size(); ++i)
    {

        actorNumber = it.value().at(i);
        clusterEndPoint[QString::number(actorNumber)] = QPoint(diagramPaddingLeft, diagramPaddingTop + rowHeight * (i));

        outText << "<g class=\"row row-" << i << "\">";
        outText << "<text class=\"actor\" font-size=\"" << actorTextSize
                << "\" x=\"" << rowPaddingLeft
                << "\" y=\"" << diagramPaddingTop + (rowHeight * (i)) + actorTextSize / 3
                << "\">" << actorNumber
                << "</text>";

        outText << "</g>"; // end actor name

    } // end for rows

    // begin drawing clustering paths/lines
    for (pit = m_clusterPairNamesPerSeq.constFind(firstSeq); pit != m_clusterPairNamesPerSeq.constEnd() && pit.key() <= lastSeq; ++pit)
    {
        level = m_clusteringLevel.at(pit.key() - 1);
        qCDebug(lcReporting) << "seq" << pit.key()
                 << "level" << level
                 << "cluster pair" << pit.value();

        for (int i = 0; i < pit.value().size(); ++i)
        {

            clusterName = pit.value().at(i);
            qCDebug(lcReporting) << "clusterName" << clusterName;

            if (i == 0)
            {
                endPoint1 = clusterEndPoint.value(clusterName, QPoint());
                qCDebug(lcReporting) << "endPoint1" << endPoint1;
            }
            else
            {
                endPoint2 = clusterEndPoint.value(clusterName, QPoint());
                qCDebug(lcReporting) << "endPoint2" << endPoint2;
            }
        }

        if (endPoint1.isNull() || endPoint2.isNull())
        {
            continue;
        }

        // compute and save new endPoint
        endPointLevel = QPoint(ceil(diagramPaddingLeft + diagramMaxWidth * (level / maxLevelValue)),
                               ceil(endPoint1.y() + endPoint2.y()) / 2);

        clusterEndPoint.insert("c" + QString::number(pit.key()), endPointLevel);

        qCDebug(lcReporting) << "(pit.key() / maxLevelValue)" << (diagramPaddingLeft + level / maxLevelValue)
                 << "endPointLevel" << endPointLevel;

        // print path
        outText << "<path d=\"M "
                << endPoint1.x()
                << " " << endPoint1.y()
                << " L "
                << endPointLevel.x()
                << " "
                << endPoint1.y()
                << " L "
                << endPointLevel.x()
                << " "
                << endPoint2.y()
                << " L "
                << endPoint2.x()
                << " "
                << endPoint2.y()
                << "\" stroke=\"red\" "
                   "stroke-linecap=\"round\" stroke-width=\"1\" fill=\"none\"/>"; // stroke-dasharray=\"5,5\"

        // print level vertical dashed line
        outText << "<path d=\"M "
                << endPointLevel.x()
                << " "
                << diagramPaddingTop - 10
                << " L "
                << endPointLevel.x()
                << " "
                << diagramPaddingTop + rowHeight * (N)-10
                << "\" stroke=\"#999\" "
                   "stroke-linecap=\"round\" stroke-dasharray=\"1,2\" stroke-width=\"0.4\" fill=\"none\"/>";

        // print legend
        if (!legendLevelsDone.contains(level))
        {
            outText << "<text class=\"legend\"  writing-mode=\"tb-rl\" "
                       "glyph-orientation-vertical=\"90\" "
                       "font-size=\""
                    << legendTextSize
                    << "\" x=\"" << diagramPaddingLeft + diagramMaxWidth * (level / maxLevelValue) - 5
                    << "\" y=\""
                    << diagramPaddingTop + rowHeight * (N)
                    << "\" >" << Qt::fixed << level << "</text>";
            legendLevelsDone.append(level);
        }
    }

    outText << "</svg>"; // end dendrogram svg

    outText << "</div>"; // end dendrogram div
}

/**
 * @brief Writes dissimilarity matrix based on a metric/measure to given html file
 * @param fileName
 * @param measure
 * @param varLocation
 * @param diagonal
 * @param considerWeights
 */
bool Graph::writeMatrixDissimilarities(const QString fileName,
                                       const QString &metricStr,
                                       const QString &varLocation,
                                       const bool &diagonal,
                                       const bool &considerWeights,
                                       const int &format)
{

    qCDebug(lcReporting) << "Graph::writeMatrixDissimilarities()"
             << "metric" << metricStr
             << "varLocation" << varLocation
             << "diagonal" << diagonal;

    QElapsedTimer computationTimer;
    computationTimer.start();

    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        qCDebug(lcReporting) << "Could not open file for writing. Abort.";
        progressStatus(tr("Error. Could not write to ") + fileName);
        return false;
    }
    QTextStream outText(&file);

    Matrix DSM;
    int N = vertices();

    createMatrixAdjacency();
    if (progressCanceled())
    {
        file.close();
        return false;
    }

    progressStatus((tr("Examining pair-wise tie profile dissimilarities of actors...")));

    int metric = graphMetricStrToType(metricStr);
    createMatrixDissimilarities(AM, DSM, metric, varLocation, diagonal, considerWeights);
    if (progressCanceled())
    {
        file.close();
        return false;
    }

    progressStatus(tr("Writing tie profile dissimilarities to file: ") + fileName);

    if (format == ReportFormat::Csv)
    {
        outText.setRealNumberPrecision(m_reportsRealPrecision);
        writeMatrixCSVTable(outText, DSM, true);
        file.close();
        return true;
    }

    outText.setRealNumberPrecision(m_reportsRealPrecision);

    outText << htmlHead;

    outText << "<h1>";
    outText << tr("DISSIMILARITIES MATRIX");
    outText << "</h1>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Network name: ")
            << "</span>"
            << getName()
            << "<br />"
            << "<span class=\"info\">"
            << tr("Actors: ")
            << "</span>"
            << N
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Variables in: ")
            << "</span>"
            << ((varLocation != "Rows" && varLocation != "Columns") ? "Concatenated rows + columns " : varLocation)
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Metric: ")
            << "</span>"
            << metricStr
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Diagonal: ")
            << "</span>"
            << ((diagonal) ? "Included" : "Not included")
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Range: ")
            << "</span>";

    if (metric == METRIC_JACCARD_INDEX)
        outText << tr("0 &lt; C &lt; 1");
    else
        outText << tr("0 &lt; C ");
    outText << "</p>";

    outText << "<p>"
            << "<br />"
            << "<span class=\"info\">"
            << tr("Analysis results ")
            << "</span>"
            << "</p>";

    writeMatrixHTMLTable(outText, DSM, true);
    outText << "<p class=\"description\">";
    outText << "<span class=\"info\">"
            << tr("DSM = 0 ")
            << "</span>"
            << tr("when two actors have no tie profile dissimilarities. The actors have the same ties to all others.")
            << "<br/>"
            << "<span class=\"info\">"
            << tr("DSM &gt; 0 ")
            << "</span>"
            << tr("when the two actors have differences in their ties to other actors.");
    outText << "</p>";

    outText << "<p>&nbsp;</p>";
    outText << "<p class=\"small\">";
    outText << tr("Dissimilarity Matrix Report, <br />");
    outText << tr("Created by <a href=\"https://socnetv.org\" target=\"_blank\">Social Network Visualizer</a> v%1: %2")
                   .arg(VERSION)
                   .arg(actualDateTime.currentDateTime().toString(QString("ddd, dd.MMM.yyyy hh:mm:ss")));
    outText << "<br />";
    outText << tr("Computation time: %1 msecs").arg(computationTimer.elapsed());
    outText << "</p>";

    outText << htmlEnd;

    file.close();
    return true;
}

/**
 * @brief Writes similarity matrix based on a matching measure to given html file
 * @param fileName
 * @param measure
 * @param matrix
 * @param varLocation
 * @param diagonal
 * @param considerWeights
 */
bool Graph::writeMatrixSimilarityMatching(const QString fileName,
                                          const QString &measure,
                                          const QString &matrix,
                                          const QString &varLocation,
                                          const bool &diagonal,
                                          const bool &considerWeights,
                                          const int &format)
{

    qCDebug(lcReporting) << "Writing similarity matrix to file:" << fileName;

    QElapsedTimer computationTimer;
    computationTimer.start();

    int measureInt = graphMetricStrToType(measure);

    Q_UNUSED(considerWeights);

    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        qCDebug(lcReporting) << "Could not open (for writing) file:" << fileName;
        progressStatus(tr("Error. Could not write to ") + fileName);
        return false;
    }
    QTextStream outText(&file);

    progressStatus((tr("Examining pair-wise similarity of actors...")));

    Matrix SCM;
    int N = vertices();

    if (matrix == "Adjacency")
    {
        createMatrixAdjacency();
        if (progressCanceled())
        {
            file.close();
            return false;
        }        
        createMatrixSimilarityMatching(AM, SCM, measureInt,
                                       varLocation, diagonal, considerWeights);
    }
    else if (matrix == "Distances")
    {
        graphDistancesGeodesic();
        createMatrixSimilarityMatching(DM, SCM, measureInt,
                                       varLocation, diagonal, considerWeights);
    }
    else
    {
        file.close();
        return false;
    }
    if (progressCanceled())
    {
        file.close();
        return false;
    }

    QString pMsg = tr("Writing Similarity coefficients to file. \nPlease wait...");
    progressStatus(pMsg);

    if (format == ReportFormat::Csv)
    {
        outText.setRealNumberPrecision(m_reportsRealPrecision);
        writeMatrixCSVTable(outText, SCM, true);
        file.close();
        return true;
    }

    outText.setRealNumberPrecision(m_reportsRealPrecision);

    outText << htmlHead;

    outText << "<h1>";
    outText << tr("SIMILARITY MATRIX: MATCHING COEFFICIENTS (SMMC)");
    outText << "</h1>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Network name: ")
            << "</span>"
            << getName()
            << "<br />"
            << "<span class=\"info\">"
            << tr("Actors: ")
            << "</span>"
            << N
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Input matrix: ")
            << "</span>"
            << matrix
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Variables in: ")
            << "</span>"
            << ((varLocation != "Rows" && varLocation != "Columns") ? "Concatenated rows + columns " : varLocation)
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Matching measure: ")
            << "</span>"
            << measure
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Diagonal: ")
            << "</span>"
            << ((diagonal) ? "Included" : "Not included")
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("SMMC range: ")
            << "</span>";

    if (measureInt == METRIC_HAMMING_DISTANCE)
        outText << tr("0 &lt; C");
    else
        outText << tr("0 &lt; C &lt; 1");
    outText << "</p>";

    outText << "<p>"
            << "<br />"
            << "<span class=\"info\">"
            << tr("Analysis results ")
            << "</span>"
            << "</p>";

    writeMatrixHTMLTable(outText, SCM, true);

    outText << "<p class=\"description\">";
    if (measureInt == METRIC_HAMMING_DISTANCE)
    {
        outText << "<span class=\"info\">"
                << tr("SMMC = 0 ")
                << "</span>"
                << tr("when two actors are absolutely similar (no tie/distance differences).")
                << "<br/>"
                << "<span class=\"info\">"
                << tr("SMMC &gt; 0 ")
                << "</span>"
                << tr("when two actors have some differences in their ties/distances, "
                      "i.e. SMMC = 3 means the two actors have 3 differences in their tie/distance profiles to other actors.");
    }
    else
    {
        outText << "<span class=\"info\">"
                << tr("SMMC = 0 ")
                << "</span>"
                << tr("when there is no tie profile similarity at all.")
                << "<br/>"
                << "<span class=\"info\">"
                << tr("SMMC &gt; 0 ")
                << "</span>"
                << tr("when two actors have some matches in their ties/distances, "
                      "i.e. SMMC = 1 means the two actors have their ties to other actors exactly the same all the time.");
    }
    outText << "</p>";

    outText << "<p>&nbsp;</p>";
    outText << "<p class=\"small\">";
    outText << tr("Similarity Matrix by Matching Measure Report, <br />");
    outText << tr("Created by <a href=\"https://socnetv.org\" target=\"_blank\">Social Network Visualizer</a> v%1: %2")
                   .arg(VERSION)
                   .arg(actualDateTime.currentDateTime().toString(QString("ddd, dd.MMM.yyyy hh:mm:ss")));
    outText << "<br />";
    outText << tr("Computation time: %1 msecs").arg(computationTimer.elapsed());
    outText << "</p>";

    outText << htmlEnd;

    file.close();

    return true;
}

/**
 * @brief Calls Graph::createMatrixSimilarityPearson() and
 * writes Pearson Correlation Coefficients to given file
 * @param fileName
 * @param considerWeights
 */
bool Graph::writeMatrixSimilarityPearson(const QString fileName,
                                         const bool considerWeights,
                                         const QString &matrix,
                                         const QString &varLocation,
                                         const bool &diagonal,
                                         const int &format)
{

    qCDebug(lcReporting) << "Writing Pearson Correlation coefficients to file:" << fileName;

    QElapsedTimer computationTimer;
    computationTimer.start();

    Q_UNUSED(considerWeights);
    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        qCDebug(lcReporting) << "Could not open (for writing) file:" << fileName;
        progressStatus(tr("Error. Could not write to ") + fileName);
        return false;
    }
    QTextStream outText(&file);

    progressStatus((tr("Calculating Pearson Correlations...")));

    Matrix PCC;
    int N = vertices();

    if (matrix == "Adjacency")
    {
        createMatrixAdjacency();
        if (progressCanceled())
        {
            file.close();
            return false;
        }        
        createMatrixSimilarityPearson(AM, PCC, varLocation, diagonal);
    }
    else if (matrix == "Distances")
    {
        graphDistancesGeodesic();
        if (progressCanceled())
        {
            file.close();
            return false;
        }
        createMatrixSimilarityPearson(DM, PCC, varLocation, diagonal);
    }
    else
    {
        file.close();
        return false;
    }
    if (progressCanceled())
    {
        file.close();
        return false;
    }

    progressStatus(tr("Writing Pearson coefficients to file: ") + fileName);

    if (format == ReportFormat::Csv)
    {
        outText.setRealNumberPrecision(m_reportsRealPrecision);
        writeMatrixCSVTable(outText, PCC, true);
        file.close();
        return true;
    }

    outText.setRealNumberPrecision(m_reportsRealPrecision);

    outText << htmlHead;

    outText << "<h1>";
    outText << tr("PEARSON CORRELATION COEFFICIENTS (PCC) MATRIX");
    outText << "</h1>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Network name: ")
            << "</span>"
            << getName()
            << "<br />"
            << "<span class=\"info\">"
            << tr("Actors: ")
            << "</span>"
            << N
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Input matrix: ")
            << "</span>"
            << matrix
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Variables in: ")
            << "</span>"
            << ((varLocation != "Rows" && varLocation != "Columns") ? "Concatenated rows + columns " : varLocation)
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Diagonal: ")
            << "</span>"
            << ((diagonal) ? "Included" : "Not included")
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("PCC range: ")
            << "</span>"
            << "-1 &lt; C &lt; 1"
            << "</p>";

    outText << "<p>"
            << "<span class=\"info\">"
            << "<br />"
            << tr("Analysis results ")
            << "</span>"
            << "</p>";

    writeMatrixHTMLTable(outText, PCC, true);

    outText << "<p class=\"description\">";
    outText << "<span class=\"info\">"
            << tr("PCC = 0 ")
            << "</span>"
            << tr("when there is no correlation at all.")
            << "<br/>"
            << "<span class=\"info\">"
            << tr("PCC &gt; 0 ")
            << "</span>"
            << tr("when there is positive correlation, "
                  "i.e. +1 means actors with same patterns of ties/distances.")
            << "<br />"
            << "<span class=\"info\">"
            << tr("PCC &lt; 0 ")
            << "</span>"
            << tr("when there is negative correlation, "
                  "i.e. -1 for actors with exactly opposite patterns of ties.")
            << "<br/>";
    outText << "</p>";

    outText << "<p>&nbsp;</p>";
    outText << "<p class=\"small\">";
    outText << tr("Pearson Correlation Coefficients Report, <br />");
    outText << tr("Created by <a href=\"https://socnetv.org\" target=\"_blank\">Social Network Visualizer</a> v%1: %2")
                   .arg(VERSION)
                   .arg(actualDateTime.currentDateTime().toString(QString("ddd, dd.MMM.yyyy hh:mm:ss")));
    outText << "<br />";
    outText << tr("Computation time: %1 msecs").arg(computationTimer.elapsed());
    outText << "</p>";

    outText << htmlEnd;

    file.close();

    return true;
}

/**
 * @brief Writes a "famous" dataset to the given file
 * Datasets are hardcoded! They are exported in the given fileName...
 *
 * TODO: Move all these datasets to a separate class
 *
 * @param fileName
 */
void Graph::writeDataSetToFile(const QString dir, const QString fileName)
{

    qCDebug(lcReporting) << "Writing famous dataset to file:" << dir + fileName;

    QFile file(dir + fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        qCDebug(lcReporting) << "Could not open (for writing) file:" << fileName;
        progressStatus(tr("Error. Could not write to ") + fileName);
        return;
    }
    QTextStream outText(&file);

    QString datasetDescription = QString();

    QFile virtualFile(":/data/" + fileName);
    if (virtualFile.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        outText << virtualFile.readAll();
    }
    else
    {
        qWarning() << "Could not load resource: " << fileName;
        return;
    }
    virtualFile.close();

    qCDebug(lcReporting) << "		... writing dataset ";
    if (fileName == "Campnet.paj")
    {
        qCDebug(lcReporting) << "		... to  " << fileName;
        datasetDescription = tr("Campnet dataset\n\n"
                                "The dataset is the interactions among 18 people, "
                                "including 4 instructors, "
                                "participating in a 3-week workshop. \n"
                                "Each person was asked to rank everyone else in terms of "
                                "how much time they spent with them.\n"
                                "This dataset shows only top 3 choices for each respondent"
                                "(week 2 and week 3). Thus, there is a 1 for xij "
                                "if person i listed person j as one of their top 3 interactors.\n\n"

                                "The Camp data were collected by Steve Borgatti, "
                                "Russ Bernard and Bert Pelto in 1992 at the NSF Summer "
                                "Institute for Ethnographic Research Methods.\n "
                                "During the 3-week workshop, all the participants and "
                                "instructors were housed at the same motel and spent "
                                "a great deal of time together. \n"
                                "The participants were all faculty in Anthropology "
                                "except Holly, who was a PhD student. ");
    }
    if (fileName == "Herschel_Graph.paj")
    {
        qCDebug(lcReporting) << "		... to  " << fileName;
        datasetDescription = tr("Herschel graph \n\n"
                                "The Herschel graph is the smallest nonhamiltonian "
                                "polyhedral graph. \n"
                                "It is the unique such graph on 11 nodes, "
                                "and has 18 edges.");
    }
    else if (fileName == "Krackhardt_High-tech_managers.paj")
    {
        qCDebug(lcReporting) << "		... to  " << fileName;
        datasetDescription = tr("High-tech Managers\n\n"
                                "Krackhardt's High-tech Managers is a famous social network "
                                "of 21 managers of a high-tech US company. \n\n"
                                "The company manufactured high-tech equipment "
                                "and had just over 100 employees with 21 managers. "
                                "David Krackhardt collected the data to assess the effects "
                                "of a recent management intervention program. \n\n"
                                "The network consists of 3 relations:\n"
                                "- Advice\n"
                                "- Friendship\n"
                                "- Reports To\n"
                                "Each manager was asked to whom do you go to for advice and who is your friend. "
                                "Data for the \"whom do you report\" relation was taken from company documents. \n\n"
                                "This data is used by Wasserman and Faust in their seminal network analysis book.\n\n"
                                "Krackhardt D. (1987). Cognitive social structures. Social Networks, 9, 104-134.");
    }

    else if (fileName == "Padgett_Florentine_Families.paj")
    {
        datasetDescription = tr("Padgett's Florentine_Families\n\n"
                                "This famous data set includes 16 families who were fighting "
                                "each other to gain political control of the city of Florence "
                                "circa 1430. Among the 16 families, the Medicis and the Strozzis "
                                "were the two most prominent with factions formed around them.\n\n"

                                "The data set is actually a subset of the original data on social "
                                "relations among 116 Renaissance Florentine Families collected "
                                "by John Padgett. This subset was used by Breiger & Pattison (1986) "
                                "in their paper about local role analysis.\n\n"

                                "Padgett researched historical documents to code two relations: "
                                "Business ties (loans, credits, partnerships)\n"
                                "Marrital ties (marriage alliances).\n\n"

                                "Breiger R. and Pattison P. (1986). Cumulated social roles: The "
                                "duality of persons and their algebras. Social Networks, 8, 215-256. ");
    }
    else if (fileName == "Zachary_Karate_Club.dl")
    {
        datasetDescription = tr("Zachary Karate Club \n\n"
                                "The Zachary Karate Club is a well-known social network of 34 members"
                                " of a university karate club studied by Wayne W. Zachary from 1970 to 1972.\n\n"
                                "During the study, disputes among two members led to club splitting into two groups. "
                                "Zachary documented 78 ties between members who interacted outside the club and "
                                "used the collected data and an information flow model to explain the split-up. \n\n"
                                "There are two relations (matrices) in this network:"
                                "The ZACHE relation represents the presence or absence of ties among the actors. "
                                "The ZACHC relation indicates the relative strength of their associations "
                                "(number of situations in and outside the club in which interactions occurred).\n\n"
                                "Zachary W. (1977). An information flow model for conflict and fission in small groups. "
                                "Journal of Anthropological Research, 33, 452-473. ");
    }
    else if (fileName == "Galaskiewicz_CEOs_and_clubs_affiliation_network_data.2sm")
    {
        datasetDescription = tr("Galaskiewicz's CEOs and Clubs\n\n"
                                "The affiliation network of the chief executive officers "
                                "and their spouses from 26 corporations and banks in 15 clubs, "
                                "corporate and cultural boards. "
                                "Membership was during the period 1978-1981\n\n"
                                "This is a 26x15 affiliation matrix, where the rows "
                                "correspond to the 26 CEOs and the columns to the 15 clubs. \n\n"
                                "This data  was originally collected by Galaskiewicz (1985) "
                                "and is used by Wasserman and Faust in Social Network Analysis: Methods and Applications (1994).\n\n"
                                "Galaskiewicz, J. (1985). Social Organization of an Urban Grants Economy. New York: Academic Press. ");
    }
    else if (fileName == "Thurman_Office_Networks_Coalitions.dl")
    {
        datasetDescription = tr("Thurman's Office Networks and Coalitions\n\n"
                                "In the late 70s, B. Thurman spent 16 months "
                                "observing the interactions among employees in "
                                "the overseas office of a large international "
                                "corporation. \n"
                                "During this time, two major disputes erupted "
                                "in a subgroup of fifteen people. \n"
                                "Thurman analyzed the outcome of these disputes "
                                "in terms of the network of formal and informal "
                                "associations among those involved.\n"
                                "\n"
                                "This labeled dataset contains two relations (15x15 matrices): \n"
                                "THURA is a 15x15 non-symmetric, binary matrix showing "
                                "the formal organizational chart of the employees.\n\n"
                                "THURM is a 15x15 symmetric binary matrix which "
                                "shows the actors linked by multiplex ties. \n\n"
                                "Thurman B. (1979). In the office: Networks and coalitions. Social Networks, 2, 47-63");
    }
    else if (fileName == "Stokman_Ziegler_Corporate_Interlocks_Netherlands.dl")
    {
        datasetDescription = tr("Corporate Interlocks in Netherlands\n\n"
                                "A 16x16 symmetric, binary matrix."
                                "This data represent corporate interlocks among "
                                "the major business entities in the Netherlands. "
                                "The data were gathered during a 6-year research "
                                "project which was concluded in 1976 in nine "
                                "European countries and the USA \n\n"
                                "Stokman F., Wasseur F. and Elsas D. (1985). "
                                "The Dutch network: "
                                "Types of interlocks and network structure. "
                                "In F. Stokman, R. Ziegler & J. Scott (eds), "
                                "Networks of corporate power. Cambridge: Polity Press, 1985");
    }

    else if (fileName == "Stokman_Ziegler_Corporate_Interlocks_West_Germany.dl")
    {
        datasetDescription = tr("Corporate Interlocks in West Germany\n\n"
                                "A 15x15 symmetric, binary matrix."
                                "This data represent corporate interlocks among "
                                "the major business entities in the West Germany. "
                                "The data were gathered during a 6-year research "
                                "project which was concluded in 1976 in nine "
                                "European countries and the USA \n\n"
                                "Ziegler R., Bender R. and Biehler H. (1985). "
                                "Industry and banking in the German corporate "
                                "network. "
                                "In F. Stokman, R. Ziegler & J. Scott (eds), "
                                "Networks of corporate  power. Cambridge: Polity Press, 1985. ");
    }

    else if (fileName == "Bernard_Killworth_Fraternity.dl")
    {
        datasetDescription =
            tr("Bernard and Killworth Fraternity\n\n"
               "Bernard & Killworth recorded the interactions among students living in a fraternity at "
               "a West Virginia college. Subjects had been residents in the fraternity from 3 months to 3 years. "
               "This network dataset contains two relations: \n\n"
               "The BKFRAB relation is symmetric and valued. It counts the number of times a pair of subjects were "
               "seen in conversation by an unobtrusive observer (observation time: 21 hours a day, for five days). \n\n"
               "The BKFRAC relation is non-symmetric and valued. Contains rankings made by the subjects themselves of "
               "how frequently they interacted with other subjects in the observation week. \n\n"
               "Knoke D. and Wood J. (1981). Organized for action: Commitment in voluntary associations. "
               "New Brunswick, NJ: Rutgers University Press. Knoke D. and Kuklinski J. (1982). "
               "Network analysis, Beverly Hills, CA: Sage");
    }
    else if (fileName == "Freeman_EIES_networks_32actors.dl")
    {
        qCDebug(lcReporting) << "		... to  " << fileName;
        datasetDescription = tr(
            "Freeman's EIES Networks\n\n"
            "This data comes from an early experiment on computer mediated communication. \n"
            "Fifty academics were allowed to contact each other via an "
            "Electronic Information Exchange System (EIES). "
            "The data collected consisted of all messages sent plus acquaintance "
            "relationships at two time periods.\n\n"

            "The data includes the 32 actors who completed the study and \n"
            "the following three 32x32 relations: \n\n"
            "TIME_1 non-symmetric, valued\n"
            "TIME_2 non-symmetric, valued\n"
            "NUMBER_OF_MESSAGES non-symmetric, valued\n\n"

            "TIME_1 and TIME_2 give the acquaintance information at the beginning "
            "and end of the study. This is coded as follows: \n"
            "4 = close personal fiend, \n"
            "3 = friend, \n"
            "2= person I've met, \n"
            "1 = person I've heard of but not met, and \n"
            "0 = person unknown to me (or no reply). \n\n"
            "NUMBER_OF MESSAGES is the total number of messages person i \n"
            "sent to j over the entire period of the study. ");
    }
    else if (fileName == "Freeman_EIES_network_48actors_Acquaintanceship_at_time_1.dl")
    {
        qCDebug(lcReporting) << "		... to  " << fileName;
        datasetDescription = tr("Freeman's EIES network (Acquaintanceship) at time 1");
    }
    else if (fileName == "Freeman_EIES_network_48actors_Acquaintanceship_at_time_2.dl")
    {
        qCDebug(lcReporting) << "		... to  " << fileName;
        datasetDescription = tr("Freeman's EIES network (Acquaintanceship) at time 2");
    }
    else if (fileName == "Freeman_EIES_network_48actors_Messages.dl")
    {
        datasetDescription = tr("Freeman's EIES network (Messages)");
        qCDebug(lcReporting) << "		... to  " << fileName;
    }
    else if (fileName == "Freeman_34_possible_graphs_with_N_5_multirelational.paj")
    {
        datasetDescription = tr("Freeman's 34 possible graphs of N=5\n\n"
                                "This data comes from Freeman's (1979) seminal paper "
                                "\"Centrality in social networks\".\n"
                                "It illustrates all 34 possible graphs of five nodes. \n"
                                "Freeman used them to calculate and compare the three measures "
                                "of Centrality: Degree, Betweenness and Closeness. \n"
                                "Use Relation buttons on the toolbar to move between the graphs.");
    }
    else if (fileName == "Mexican_Power_Network_1940s.lst")
    {
        datasetDescription = tr("Mexican Power Network in the 1940s\n\n");
    }
    else if (fileName == "Knoke_Bureaucracies_Network.pajek")
    {
        datasetDescription = tr("Knoke Bureaucracies\n\n"
                                "In 1978, Knoke & Wood collected data from workers at 95 organizations in Indianapolis. "
                                "Respondents indicated with which other organizations their own organization had any "
                                "of 13 different types of relationships. \n"
                                "Knoke and Kuklinski (1982) selected a subset of 10 organizations and two relationships: "
                                "information exchange and money exchange.\n"
                                "This dataset is directed and not symmetric.\n"
                                "Information exchange is recorded in KNOKI relation while money exchange in KNOKM .");
    }
    else if (fileName == "Stephenson_Zelen_40_AIDS_patients_sex_contact.paj")
    {
        qCDebug(lcReporting) << "Stephenson_Zelen_40_AIDS_patiens";
        datasetDescription = tr("Stephenson & Zelen's AIDS patients network (sex contact)\n\n"
                                "The data described by Auerbach et al. (1984) and Klovdahl (1985) consists of information on 40 homosexual men diagnosed with AIDS. "
                                "Initially, 19 men residing in the Los Angeles and Orange County area were interviewed about their previous sexual contacts. "
                                "This information led to the subsequent identification of an additional 21 sexual partners in San Francisco, New York and other parts of the United States. "
                                "All 40 homosexual men were linked to each other through sexual contact.");
    }
    else if (fileName == "Stephenson_Zelen_5actors_6edges_IC_test_dataset.paj")
    {
        qCDebug(lcReporting) << "Stephenson_Zelen_5actors_6edges_IC_test_dataset.paj";
    }

    else if (fileName == "Stephenson_Zelen_Dunbar_Dunbar_Gelada_baboon_colony_H22a_IC.paj")
    {
        datasetDescription = tr("Galada baboon colony network (H22a) \n\n"
                                "A network of the Galada baboon colony, as described by Dunbar and Dunbar (1975). This is the first set of observations (H22a) and was made on 12 baboons.\n\n"
                                "The lines connecting two points (baboons) represent nonagonistic interactions (generally grooming behavior) and the frequency of such interactions is recorded by the edge weight. "
                                "Data derived from Stephenson & Zelen seminal 1989 paper where they introduced Information Centrality.");
    }
    else if (fileName == "Wasserman_Faust_7actors_star_circle_line_graphs.paj")
    {
        qCDebug(lcReporting) << "Wasserman_Faust_7actors_star_circle_line_graphs.paj";
        datasetDescription = tr("Wasserman & Faust's 7 actors graphs\n\n");
    }
    else if (fileName == "Wasserman_Faust_Countries_Trade_Data_Basic_Manufactured_Goods.pajek")
    {
        datasetDescription = tr("Wasserman & Faust's Countries Trade Data (manufactured goods)\n\n");
        qCDebug(lcReporting) << "		Wasserman_Faust_Countries_Trade_Data_Basic_Manufactured_Goods.pajek written... ";
    }
    else if (fileName == "Knuth_Les_Miserables_Coappearances.gml")
    {
        datasetDescription = tr("Les Miserables: coappearances of characters\n\n"
                                "The weighted network of coappearances of the 77 characters in Victor Hugo's novel "
                                "\"Les Miserables\". Nodes are characters; two characters are connected if they appear in "
                                "the same chapter of the book, and the value of a tie is the number of such chapters.\n\n"
                                "Knuth D. E. (1993). The Stanford GraphBase: A Platform for Combinatorial Computing. "
                                "Reading, MA: Addison-Wesley.");
    }
    else if (fileName == "Lusseau_Dolphins_Doubtful_Sound.gml")
    {
        datasetDescription = tr("Bottlenose dolphins of Doubtful Sound\n\n"
                                "An undirected social network of frequent associations between 62 bottlenose dolphins "
                                "living in a community off Doubtful Sound, New Zealand.\n\n"
                                "Lusseau D., Schneider K., Boisseau O. J., Haase P., Slooten E. and Dawson S. M. (2003). "
                                "The bottlenose dolphin community of Doubtful Sound features a large proportion of "
                                "long-lasting associations. Behavioral Ecology and Sociobiology, 54, 396-405.");
    }
    else if (fileName == "Krebs_Political_Books_Copurchasing.gml")
    {
        datasetDescription = tr("Books about US politics\n\n"
                                "Nodes are 105 books about US politics sold by the online bookseller Amazon.com. "
                                "Edges connect books that were frequently co-purchased by the same buyers, as shown by "
                                "the \"customers who bought this book also bought\" feature of the site. "
                                "The node value is the political alignment of the book: l (liberal), n (neutral) or "
                                "c (conservative), assigned by M. E. J. Newman from the descriptions and reviews on Amazon.\n\n"
                                "Compiled by V. Krebs, unpublished, http://www.orgnet.com/");
    }
    else if (fileName == "Girvan_Newman_American_College_Football.gml")
    {
        datasetDescription = tr("American college football, Fall 2000\n\n"
                                "The network of games between 115 Division IA colleges during the regular season of "
                                "Fall 2000. Two teams are connected if they played each other. The node value is the "
                                "conference of the team: 0 Atlantic Coast, 1 Big East, 2 Big Ten, 3 Big Twelve, "
                                "4 Conference USA, 5 Independents, 6 Mid-American, 7 Mountain West, 8 Pacific Ten, "
                                "9 Southeastern, 10 Sun Belt, 11 Western Athletic.\n\n"
                                "Girvan M. and Newman M. E. J. (2002). Community structure in social and biological "
                                "networks. Proceedings of the National Academy of Sciences USA, 99, 7821-7826.");
    }
    else if (fileName == "Newman_Adjectives_Nouns_David_Copperfield.gml")
    {
        datasetDescription = tr("Adjective and noun adjacencies in David Copperfield\n\n"
                                "Nodes are the 112 most commonly occurring adjectives and nouns in the novel \"David "
                                "Copperfield\" by Charles Dickens (node value 0 for an adjective, 1 for a noun). "
                                "Two words are connected if they occur next to each other in the text.\n\n"
                                "Newman M. E. J. (2006). Finding community structure in networks using the eigenvectors "
                                "of matrices. Physical Review E, 74, 036104 (preprint physics/0605087).");
    }
    else if (fileName == "Watts_Strogatz_CElegans_Neural_Network.gml")
    {
        datasetDescription = tr("Neural network of the nematode C. elegans\n\n"
                                "A directed, weighted network of the 297 neurons of C. elegans and their connections, "
                                "compiled by D. Watts and S. Strogatz from the experimental data of White et al. "
                                "The node labels are the neuron numbers of the original data; the weights are "
                                "those of the original data. Where the original lists a connection more than once, "
                                "one tie is kept.\n\n"
                                "White J. G., Southgate E., Thompson J. N. and Brenner S. (1986). The structure of the "
                                "nervous system of the nematode C. elegans. Philosophical Transactions of the Royal "
                                "Society of London, 314, 1-340.\n"
                                "Watts D. J. and Strogatz S. H. (1998). Collective dynamics of 'small-world' networks. "
                                "Nature, 393, 440-442.");
    }
    else if (fileName == "Newman_Network_Scientists_Coauthorship.gml")
    {
        datasetDescription = tr("Coauthorship network of network scientists\n\n"
                                "A weighted coauthorship network of 1589 scientists working on network theory and "
                                "experiment, compiled by M. E. J. Newman in May 2006 from the bibliographies of two "
                                "review articles on networks, with a few references added by hand. It holds all "
                                "components of the network, not only the largest one (379 scientists). The weights "
                                "are assigned as described in Newman (2001).\n\n"
                                "Newman M. E. J. (2006). Finding community structure in networks using the eigenvectors "
                                "of matrices. Physical Review E, 74, 036104 (preprint physics/0605087).\n"
                                "Newman M. E. J. (2001). Scientific collaboration networks. II. Shortest paths, weighted "
                                "networks, and centrality. Physical Review E, 64, 016132.");
    }
    else if (fileName == "Watts_Strogatz_Western_US_Power_Grid.gml")
    {
        datasetDescription = tr("Western States Power Grid\n\n"
                                "An undirected, unweighted network of the topology of the power grid of the western "
                                "United States: 4941 nodes (generators, transformers and substations) and 6594 "
                                "transmission lines. Compiled by D. Watts and S. Strogatz.\n\n"
                                "Watts D. J. and Strogatz S. H. (1998). Collective dynamics of 'small-world' networks. "
                                "Nature, 393, 440-442.");
    }
    else if (fileName == "Petersen_Graph.paj")
    {
        qCDebug(lcReporting) << "		Petersen_Graph.paj written... ";
        datasetDescription = tr("This data set is just a famous non-planar mathematical graph, \n"
                                "named after Julius Petersen, who constructed it in 1898.\n"
                                "The Petersen graph is undirected with 10 vertices and 15 edges \n"
                                "and the smallest bridgeless cubic graph with no three-edge-coloring.\n"
                                "This small graph serves as a useful example and counterexample \n"
                                "for many problems in graph theory. ");
    }
    file.close();
    if (!datasetDescription.isEmpty())
    {
        emit signalDatasetDescription(datasetDescription);
    }
}


/**
 * @brief Computes and writes the specified matrix of the social network to an HTML report file.
 *
 * Supported matrix types: adjacency, laplacian, degree, geodesic distances,
 * shortest paths (geodesics), inverse adjacency, reachability, transpose,
 * cocitation, and tie-profile distance matrices (Euclidean, Hamming, Jaccard,
 * Manhattan, Chebyshev).
 *
 * @param fn              Path to the output HTML report file.
 * @param matrix          Matrix type constant (e.g., MATRIX_ADJACENCY, MATRIX_DISTANCES).
 * @param considerWeights If true, edge weights are used in distance computations.
 * @param inverseWeights  If true, edge weights are inverted before use.
 * @param dropIsolates    If true, isolate nodes are excluded from the analysis.
 * @param varLocation     Whether variables are in rows or columns ("rows"/"cols"),
 *                        used for tie-profile distance matrices.
 * @param simpler         Reserved for future use.
 * @return true on success, false if the computation was cancelled or an error occurred.
 */
bool Graph::writeMatrix(const QString &fn,
                        const int &matrix,
                        const bool &considerWeights,
                        const bool &inverseWeights,
                        const bool &dropIsolates,
                        const QString &varLocation,
                        const bool &simpler,
                        const int &format,
                        const bool &allowNegativeWeights)
{

    qCDebug(lcReporting) << "Writing specified matrix:" << matrix << "to file:" << fn << " -- dropIsolates:" << dropIsolates;

    QElapsedTimer computationTimer;
    computationTimer.start();

    Q_UNUSED(simpler);

    QFile file(fn);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        qCDebug(lcReporting) << "Could not open (for writing) file:" << fn;
        progressStatus(tr("Error. Could not write to ") + fn);
        return false;
    }

    bool inverseResult = false;
    int N = vertices();

    switch (matrix)
    {
    case MATRIX_ADJACENCY:
        createMatrixAdjacency();
        if (progressCanceled())
        {
            file.close();
            progressStatus(tr("Computation canceled."));
            return false;
        }
        progressStatus(tr("Adjacency recomputed. Writing Adjacency Matrix..."));
        break;
    case MATRIX_LAPLACIAN:
        progressStatus(tr("Need to recompute Adjacency Matrix. Please wait..."));
        createMatrixAdjacency();
        if (progressCanceled())
        {
            file.close();
            progressStatus(tr("Computation canceled."));
            return false;
        }
        progressStatus(tr("Adjacency recomputed. Writing Laplacian Matrix..."));
        break;
    case MATRIX_DEGREE:
        progressStatus(tr("Need to recompute Adjacency Matrix. Please wait..."));
        createMatrixAdjacency();
        if (progressCanceled())
        {
            file.close();
            progressStatus(tr("Computation canceled."));
            return false;
        }
        progressStatus(tr("Adjacency recomputed. Writing Degree Matrix..."));
        break;
    case MATRIX_DISTANCES:
        if (!graphMatrixDistanceGeodesicCreate(considerWeights, inverseWeights, dropIsolates,
                                               allowNegativeWeights))
        {
            file.close();
            progressStatus(tr("Computation canceled."));
            return false;
        }
        progressStatus(tr("Distances recomputed. Writing Distances Matrix..."));
        break;
    case MATRIX_GEODESICS:
        graphMatrixShortestPathsCreate(considerWeights, inverseWeights, false);
        if (progressCanceled())
        {
            file.close();
            progressStatus(tr("Computation canceled."));
            return false;
        }
        progressStatus(tr("Distances recomputed. Writing Shortest Paths Matrix..."));
        break;
    case MATRIX_ADJACENCY_INVERSE:
        progressStatus(tr("Computing Inverse Adjacency Matrix. Please wait..."));
        inverseResult = createMatrixAdjacencyInverse(QString("lu"));
        if (progressCanceled())
        {
            file.close();
            progressStatus(tr("Computation canceled."));
            return false;
        }
        progressStatus(tr("Inverse Adjacency Matrix computed. Writing Matrix..."));
        break;
    case MATRIX_REACHABILITY:
        createMatrixReachability();
        if (progressCanceled())
        {
            file.close();
            progressStatus(tr("Computation canceled."));
            return false;
        }
        progressStatus(tr("Writing Reachability Matrix..."));
        break;

    case MATRIX_ADJACENCY_TRANSPOSE:
        progressStatus(tr("Need to recompute Adjacency Matrix. Please wait..."));
        createMatrixAdjacency();
        if (progressCanceled())
        {
            file.close();
            progressStatus(tr("Computation canceled."));
            return false;
        }
        progressStatus(tr("Adjacency recomputed. Writing Adjacency Matrix..."));
        break;
    case MATRIX_COCITATION:
        progressStatus(tr("Need to recompute Adjacency Matrix. Please wait..."));
        createMatrixAdjacency();
        if (progressCanceled())
        {
            file.close();
            progressStatus(tr("Computation canceled."));
            return false;
        }
        progressStatus(tr("Adjacency recomputed. Writing Adjacency Matrix..."));
        break;
    case MATRIX_DISTANCES_HAMMING:
    case MATRIX_DISTANCES_JACCARD:
    case MATRIX_DISTANCES_MANHATTAN:
    case MATRIX_DISTANCES_EUCLIDEAN:
    case MATRIX_DISTANCES_CHEBYSHEV:
        progressStatus(tr("Need to recompute tie profile distances. Please wait..."));
        createMatrixAdjacency();
        if (progressCanceled())
        {
            file.close();
            progressStatus(tr("Computation canceled."));
            return false;
        }
        progressStatus(tr("Tie profile distances recomputed. Writing matrix..."));
        break;

    default:
        file.close();
        progressStatus(tr("Error: unsupported matrix type."));
        return false;
    }

    QTextStream outText(&file);

    if (format == ReportFormat::Csv)
    {
        // Lean CSV branch: same Matrix& reference and printInfinity flag per case as the HTML
        // branch below, just no htmlHead/title/description/footer prose - a CSV consumer has no
        // use for it. Kept as its own self-contained switch (rather than interleaved with the
        // HTML switches below) so the existing HTML path stays completely untouched.
        switch (matrix)
        {
        case MATRIX_ADJACENCY:
            writeMatrixCSVTable(outText, AM, false);
            break;
        case MATRIX_LAPLACIAN:
            writeMatrixCSVTable(outText, AM.laplacianMatrix(), false);
            break;
        case MATRIX_DEGREE:
            writeMatrixCSVTable(outText, AM.degreeMatrix(), false);
            break;
        case MATRIX_DISTANCES:
            writeMatrixCSVTable(outText, DM, true);
            break;
        case MATRIX_GEODESICS:
            writeMatrixCSVTable(outText, SIGMA, true);
            break;
        case MATRIX_ADJACENCY_INVERSE:
            if (inverseResult)
            {
                writeMatrixCSVTable(outText, invAM, true);
            }
            break;
        case MATRIX_REACHABILITY:
            writeMatrixCSVTable(outText, XRM, true);
            break;
        case MATRIX_ADJACENCY_TRANSPOSE:
            writeMatrixCSVTable(outText, AM.transpose(), true);
            break;
        case MATRIX_COCITATION:
            writeMatrixCSVTable(outText, AM.cocitationMatrix(), true);
            break;
        case MATRIX_DISTANCES_EUCLIDEAN:
            writeMatrixCSVTable(outText,
                                AM.distancesMatrix(METRIC_EUCLIDEAN_DISTANCE, varLocation, false, true),
                                false);
            break;
        case MATRIX_DISTANCES_HAMMING:
            writeMatrixCSVTable(outText,
                                AM.distancesMatrix(METRIC_HAMMING_DISTANCE, varLocation, false, true),
                                false);
            break;
        case MATRIX_DISTANCES_JACCARD:
            writeMatrixCSVTable(outText,
                                AM.distancesMatrix(METRIC_JACCARD_INDEX, "Rows", false, true),
                                false);
            break;
        case MATRIX_DISTANCES_MANHATTAN:
            writeMatrixCSVTable(outText,
                                AM.distancesMatrix(METRIC_MANHATTAN_DISTANCE, varLocation, false, true),
                                false);
            break;
        case MATRIX_DISTANCES_CHEBYSHEV:
            writeMatrixCSVTable(outText,
                                AM.distancesMatrix(METRIC_CHEBYSHEV_MAXIMUM, varLocation, false, true),
                                false);
            break;
        default:
            break;
        }

        file.close();
        return true;
    }

    outText << htmlHead;

    outText << "<h1>";

    switch (matrix)
    {
    case MATRIX_ADJACENCY:
        outText << tr("ADJACENCY MATRIX REPORT");
        break;
    case MATRIX_LAPLACIAN:
        outText << tr("LAPLACIAN MATRIX REPORT");
        break;
    case MATRIX_DEGREE:
        outText << tr("DEGREE MATRIX REPORT");
        break;
    case MATRIX_DISTANCES:
        outText << tr("DISTANCES MATRIX REPORT");
        break;
    case MATRIX_GEODESICS:
        outText << tr("SHORTEST PATHS (GEODESICS) MATRIX REPORT");
        break;
    case MATRIX_ADJACENCY_INVERSE:
        outText << tr("INVERSE ADJACENCY MATRIX REPORT");
        break;
    case MATRIX_REACHABILITY:
        outText << tr("REACHABILITY MATRIX REPORT");
        break;
    case MATRIX_ADJACENCY_TRANSPOSE:
        outText << tr("TRANSPOSE OF ADJACENCY MATRIX REPORT");
        break;
    case MATRIX_COCITATION:
        outText << tr("COCITATION MATRIX REPORT");
        break;
    case MATRIX_DISTANCES_EUCLIDEAN:
        outText << tr("EUCLIDEAN DISTANCE MATRIX REPORT");
        break;
    case MATRIX_DISTANCES_HAMMING:
        outText << tr("HAMMING DISTANCE MATRIX REPORT");
        break;
    case MATRIX_DISTANCES_JACCARD:
        outText << tr("JACCARD DISTANCE MATRIX REPORT");
        break;
    case MATRIX_DISTANCES_MANHATTAN:
        outText << tr("MANHATTAN DISTANCE MATRIX REPORT");
        break;
    default:
        break;
    }

    outText << "</h1>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Network name: ")
            << "</span>"
            << getName()
            << "<br />"
            << "<span class=\"info\">"
            << tr("Actors: ")
            << "</span>"
            << N
            << "</p>";

    switch (matrix)
    {
    case MATRIX_ADJACENCY:
        outText << "<p class=\"description\">"
                << tr("The adjacency matrix, AM, of a social network is a NxN matrix ")
                << tr("where each element (i,j) is the value of the edge from "
                      "actor i to actor j, or 0 if no edge exists.")
                << "<br />"
                << "</p>";
        writeMatrixHTMLTable(outText, AM, true, false, false);
        break;
    case MATRIX_LAPLACIAN:
        outText << "<p class=\"description\">"
                << tr("The laplacian matrix L of a social network is a NxN matrix ")
                << tr("with L = D - A, where D the degree matrix and A the "
                      "adjacency matrix. ")
                << "<br />"
                << tr("The elements of L are: "
                      "<br />"
                      "- L<sub>i,j</sub> = d<sub>i</sub>, if i = j, <br />"
                      "- L<sub>i,j</sub> = -1,  if i &ne; j and there is an edge (i,j)<br />"
                      "- and all other elements zero.<br />")
                << "<br />"
                << "</p>";
        writeMatrixHTMLTable(outText, AM.laplacianMatrix(), true, false, false);
        break;
    case MATRIX_DEGREE:
        outText << "<p class=\"description\">"
                << tr("The degree matrix D of a social network is a NxN matrix ")
                << tr("where each element (i,i) is the degree of actor i "
                      "and all other elements are zero.")
                << "<br />"
                << "</p>";
        writeMatrixHTMLTable(outText, AM.degreeMatrix(), true, false, false);
        break;
    case MATRIX_DISTANCES:
        outText << "<p class=\"description\">"
                << tr("The distance matrix of a social network is a NxN matrix "
                      "where each element (i,j) is the geodesic distance "
                      "(length of shortest path) from actor i to actor j, "
                      "or infinity if no shortest path exists.")
                << "<br />"
                << "</p>";
        writeMatrixHTMLTable(outText, DM, true);
        break;
    case MATRIX_GEODESICS:
        outText << "<p class=\"description\">"
                << tr("The geodesics matrix of a social network is a NxN matrix ")
                << tr("where each element (i,j) is the number of shortest paths"
                      "(geodesics) from actor i to actor j, "
                      "or infinity if no shortest path exists.")
                << "<br />"
                << "</p>";
        writeMatrixHTMLTable(outText, SIGMA, true);
        break;

    case MATRIX_ADJACENCY_INVERSE:
        if (!inverseResult)
        {
            outText << "<p class=\"description\">"
                    << tr("The adjacency matrix is singular.")
                    << "<br />"
                    << "</p>";
        }
        else
        {
            writeMatrixHTMLTable(outText, invAM, true);
        }
        break;
    case MATRIX_REACHABILITY:
        outText << "<p class=\"description\">"
                << tr("The reachability matrix R of a social network is a NxN matrix "
                      "where each element R(i,j) is 1 if actors j is reachable from i "
                      "otherwise 0. <br />"
                      "Two nodes are reachable if there is a walk between them "
                      "(their geodesic distance is non-zero). <br />"
                      "Essentially the reachability matrix is a dichotomized "
                      "geodesics matrix.")
                << "<br />"
                << "</p>";
        writeMatrixHTMLTable(outText, XRM, true);
        break;

    case MATRIX_ADJACENCY_TRANSPOSE:
        outText << "<p class=\"description\">"
                << tr("The adjacency matrix AM of a social network is a NxN matrix "
                      "where each element (i,j) is the value of the edge from "
                      "actor i to actor j, or 0 if no edge exists. ")
                << "<br />"
                << tr("This is the transpose of the adjacency matrix, AM<sup>T</sup>, "
                      "a matrix whose (i,j) element is the (j,i) element of AM.")
                << "</p>";

        writeMatrixHTMLTable(outText, AM.transpose(), true);
        break;

    case MATRIX_COCITATION:
        outText << "<p class=\"description\">"
                << tr("The Cocitation matrix, C = A<sup>T</sup> * A, is a "
                      "NxN matrix where each element (i,j) is the number of "
                      "actors that have outbound ties/links to both actors i and j.")
                << "<br />"
                << tr("The diagonal elements, C<sub>ii</sub>, of the Cocitation "
                      "matrix are equal to the number of inbound edges of i (inDegree).")
                << "<br />"
                << tr("C is a symmetric matrix.")
                << "</p>";
        writeMatrixHTMLTable(outText, AM.cocitationMatrix(), true);
        break;

    case MATRIX_DISTANCES_EUCLIDEAN:
        outText << "<p class=\"description\">"
                << tr("The Euclidean distances matrix is a "
                      "NxN matrix where each element (i,j) is the Euclidean distance"
                      "of the tie profiles between actors i and j, namely the "
                      "square root of the sum of their squared differences.")
                << "<br />"
                << "</p>";
        writeMatrixHTMLTable(outText,
                             AM.distancesMatrix(METRIC_EUCLIDEAN_DISTANCE, varLocation, false, true),
                             true, false, false);
        break;
    case MATRIX_DISTANCES_HAMMING:
        outText << "<p class=\"description\">"
                << tr("The Hamming distances matrix is a "
                      "NxN matrix where each element (i,j) is the Hamming distance"
                      "of the tie profiles between actors i and j, namely the "
                      "number of different ties to other actors.")
                << "<br />"
                << "</p>";
        writeMatrixHTMLTable(outText,
                             AM.distancesMatrix(METRIC_HAMMING_DISTANCE, varLocation, false, true),
                             true, false, false);
        break;
    case MATRIX_DISTANCES_JACCARD:
        outText << "<p class=\"description\">"
                << tr("The Jaccard distances matrix is a "
                      "NxN matrix where each element (i,j) is the Jaccard distance"
                      "of the tie profiles between actors i and j.")
                << "<br />"
                << "</p>";
        writeMatrixHTMLTable(outText,
                             AM.distancesMatrix(METRIC_JACCARD_INDEX, "Rows", false, true),
                             true, false, false);

        break;
    case MATRIX_DISTANCES_MANHATTAN:
        outText << "<p class=\"description\">"
                << tr("The Manhattan distances matrix is a "
                      "NxN matrix where each element (i,j) is the Manhattan distance"
                      "of the tie profiles between actors i and j, namely  the "
                      "sum of their absolute differences.")
                << "<br />"
                << "</p>";
        writeMatrixHTMLTable(outText,
                             AM.distancesMatrix(METRIC_MANHATTAN_DISTANCE, varLocation, false, true),
                             true, false, false);
        break;
    case MATRIX_DISTANCES_CHEBYSHEV:
        outText << "<p class=\"description\">"
                << tr("The Chebyshev distances matrix is a "
                      "NxN matrix where each element (i,j) is the Chebyshev distance"
                      "of the tie profiles between actors i and j, namely the greatest of their differences.")
                << "<br />"
                << "</p>";
        writeMatrixHTMLTable(outText,
                             AM.distancesMatrix(METRIC_CHEBYSHEV_MAXIMUM, varLocation, false, true),
                             true, false, false);
        break;

    default:
        break;
    }

    outText << "<p>&nbsp;</p>";
    outText << "<p class=\"small\">";
    outText << tr("Matrix report, <br />");
    outText << tr("Created by <a href=\"https://socnetv.org\" target=\"_blank\">Social Network Visualizer</a> v%1: %2")
                   .arg(VERSION)
                   .arg(actualDateTime.currentDateTime().toString(QString("ddd, dd.MMM.yyyy hh:mm:ss")));
    outText << "<br />";
    outText << tr("Computation time: %1 msecs").arg(computationTimer.elapsed());
    outText << "</p>";

    outText << htmlEnd;

    file.close();
    return true;
}

/**
 * @brief Writes the matrix M as HTML <table> to specified text stream outText
 * It is the same as Matrix::printHTMLTable except that
 * this method omits disabled vertices, thus the table header is correct
 * @param outText
 * @param M
 * @param markDiag
 * @param plain
 * @param printInfinity
 */
void Graph::writeMatrixHTMLTable(QTextStream &outText,
                                 Matrix &M,
                                 const bool &markDiag,
                                 const bool &plain,
                                 const bool &printInfinity,
                                 const bool &dropIsolates)
{

    Q_UNUSED(plain);

    qCDebug(lcReporting) << "Graph::writeMatrixHTMLTable() -"
             << "markDiag" << markDiag
             << "plain" << plain
             << " dropIsolates " << dropIsolates;

    int rowCount = 0, i = 0, j = 0;
    qreal maxVal, minVal, element;
    bool hasRealNumbers = false;

    VList::const_iterator it, jt;

    QString pMsg = tr("Writing matrix to file. \nPlease wait...");
    progressStatus(pMsg);

    M.findMinMaxValues(minVal, maxVal, hasRealNumbers);

    outText << ((hasRealNumbers) ? qSetRealNumberPrecision(3) : qSetRealNumberPrecision(0));

    qCDebug(lcReporting) << "Graph::writeMatrixHTMLTable() - minVal" << minVal
             << "maxVal" << maxVal << "hasRealNumbers" << hasRealNumbers;

    outText << "<table  border=\"1\" cellspacing=\"0\" cellpadding=\"0\" class=\"stripes\">"
            << "<thead>"
            << "<tr>"
            << "<th>"
            << tr("<sub>Actor</sup>/<sup>Actor</sup>")
            << "</th>";

    for (it = m_graph.cbegin(); it != m_graph.cend(); ++it)
    {

        if (!(*it)->isEnabled() || (dropIsolates && (*it)->isIsolated()))
        {
            continue;
        }
        outText << "<th>"
                << (*it)->number()
                << "</th>";
    }
    outText << "</tr>"
            << "</thead>"
            << "<tbody>";

    for (it = m_graph.cbegin(); it != m_graph.cend(); ++it)
    {

        if (!(*it)->isEnabled() || (dropIsolates && (*it)->isIsolated()))
        {
            continue;
        }

        rowCount++;

        if (progressCanceled())
        {
            return;
        }

        outText << "<tr class=" << ((rowCount % 2 == 0) ? "even" : "odd") << ">";

        outText << "<td class=\"header\">"
                << (*it)->number()
                << "</td>";

        for (jt = m_graph.cbegin(); jt != m_graph.cend(); ++jt)
        {

            if (!(*jt)->isEnabled() || (dropIsolates && (*jt)->isIsolated()))
            {
                continue;
            }
            outText << "<td" << ((markDiag && (*it)->number() == (*jt)->number()) ? " class=\"diag\">" : ">");

            element = M.item(i, j);

            qCDebug(lcReporting) << "Graph::writeMatrixHTMLTable() - M(" << i << "," << j << ") =" << M.item(i, j);

            if ((element == RAND_MAX) && printInfinity)
            {
                // print inf symbol instead of RAND_MAX (distances matrix).
                outText << infinity;
            }
            else if (qAbs(element) > 1000.0)
            {
                // Beyond this magnitude, fixed notation prints a wall of digits with no real
                // meaning past qreal's ~15-17 significant digits of actual precision (e.g. the
                // Walks Total matrix, which sums the adjacency matrix's powers up to N-1 and
                // grows combinatorially). Scientific notation is honest about the precision
                // that's actually there instead of implying false exactness. See #266.
                outText << Qt::scientific << qSetRealNumberPrecision(3) << Qt::right << element;
            }
            else
            {
                outText << Qt::fixed << qSetRealNumberPrecision(hasRealNumbers ? 3 : 0) << Qt::right << element;
            }

            outText << "</td>";
            j++;
        }
        outText << "</tr>";
        i++;
        j = 0;
    }
    outText << "</tbody></table>";

    outText << qSetFieldWidth(0) << "\n";

    outText << "<p>"
            << "<span class=\"info\">"
            << ("Values: ")
            << "</span>"
            << ((hasRealNumbers) ? ("real numbers (printed decimals 3)") : ("integers only"))
            << "<br />"
            << "<span class=\"info\">"
            << ("- Max value: ")
            << "</span>"
            << ((maxVal == RAND_MAX) ? ((printInfinity) ? infinity : QString::number(maxVal)) +
                                           " (=not connected nodes, in distance matrix)"
                                     : QString::number(maxVal))
            << "<br />"
            << "<span class=\"info\">"
            << ("- Min value: ")
            << "</span>"
            << ((minVal == RAND_MAX) ? ((printInfinity) ? infinity : QString::number(minVal)) +
                                           +" (usually denotes unconnected nodes, in distance matrix)"
                                     : QString::number(minVal))
            << "</p>";
}

/**
 * @brief Writes the matrix M as a comma-separated table to the specified text stream outText.
 *
 * CSV sibling of writeMatrixHTMLTable() (same vertex filtering, same RAND_MAX/large-magnitude/
 * precision value-formatting rules), but lean: header row of vertex numbers, one data row per
 * vertex, no markup, no min/max summary paragraph - a CSV consumer (spreadsheet app) has no use
 * for prose. Row/column headers are always plain vertex numbers, never labels, so no CSV
 * quoting/escaping is needed here (unlike the per-node score tables planned for centrality/
 * prestige reports, where free-text labels will need it).
 *
 * @param outText
 * @param M
 * @param printInfinity
 * @param dropIsolates
 */
void Graph::writeMatrixCSVTable(QTextStream &outText,
                                Matrix &M,
                                const bool &printInfinity,
                                const bool &dropIsolates)
{
    qCDebug(lcReporting) << "Graph::writeMatrixCSVTable() -"
             << " dropIsolates " << dropIsolates;

    int i = 0, j = 0;
    qreal maxVal, minVal, element;
    bool hasRealNumbers = false;

    VList::const_iterator it, jt;

    QString pMsg = tr("Writing matrix to file. \nPlease wait...");
    progressStatus(pMsg);

    M.findMinMaxValues(minVal, maxVal, hasRealNumbers);
    Q_UNUSED(maxVal);
    Q_UNUSED(minVal);

    // Header row: blank corner cell, then one column per enabled (non-isolate, if dropIsolates)
    // vertex number.
    QStringList headerRow;
    headerRow << "";
    for (it = m_graph.cbegin(); it != m_graph.cend(); ++it)
    {
        if (!(*it)->isEnabled() || (dropIsolates && (*it)->isIsolated()))
        {
            continue;
        }
        headerRow << QString::number((*it)->number());
    }
    outText << headerRow.join(",") << "\n";

    for (it = m_graph.cbegin(); it != m_graph.cend(); ++it)
    {
        if (!(*it)->isEnabled() || (dropIsolates && (*it)->isIsolated()))
        {
            continue;
        }

        if (progressCanceled())
        {
            return;
        }

        QStringList row;
        row << QString::number((*it)->number());

        for (jt = m_graph.cbegin(); jt != m_graph.cend(); ++jt)
        {
            if (!(*jt)->isEnabled() || (dropIsolates && (*jt)->isIsolated()))
            {
                continue;
            }

            element = M.item(i, j);

            if ((element == RAND_MAX) && printInfinity)
            {
                row << infinity;
            }
            else if (qAbs(element) > 1000.0)
            {
                // Same #266 rationale as writeMatrixHTMLTable(): past qreal's ~15-17 significant
                // digits of real precision, scientific notation is honest, fixed notation isn't.
                row << QString::number(element, 'e', 3);
            }
            else
            {
                row << QString::number(element, 'f', hasRealNumbers ? 3 : 0);
            }
            j++;
        }
        outText << row.join(",") << "\n";
        i++;
        j = 0;
    }
}

/**
    Exports the adjacency matrix to a given textstream
*/
void Graph::writeMatrixAdjacencyTo(QTextStream &os,
                                   const bool &saveEdgeWeights)
{
    qCDebug(lcReporting, "Graph: adjacencyMatrix(), writing matrix with %i vertices", vertices());
    VList::const_iterator it, it1;
    qreal weight = RAND_MAX;
    for (it = m_graph.cbegin(); it != m_graph.cend(); ++it)
    {
        if (!(*it)->isEnabled())
            continue;
        for (it1 = m_graph.cbegin(); it1 != m_graph.cend(); ++it1)
        {
            if (!(*it1)->isEnabled())
                continue;
            if ((weight = edgeExists((*it)->number(), (*it1)->number())) != 0)
            {
                // os << static_cast<int> (weight) << " ";
                os << ((saveEdgeWeights) ? weight : 1) << " ";
            }
            else
                os << "0 ";
        }
        os << "\n";
    }
}

/**
    Writes the adjacency matrix of G to a specified file fn
*/
bool Graph::writeMatrixAdjacency(const QString fn,
                                 const bool &markDiag,
                                 const int &format)
{

    qCDebug(lcReporting) << "Writing adjacency matrix to file:" << fn;

    QElapsedTimer computationTimer;
    computationTimer.start();

    QFile file(fn);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        qCDebug(lcReporting) << "Could not open (for writing) file:" << fn;
        progressStatus(tr("Error. Could not write to ") + fn);
        return false;
    }

    QTextStream outText(&file);

    int sum = 0;
    qreal weight = 0;
    int rowCount = 0;
    int N = vertices();

    VList::const_iterator it, it1;

    QString pMsg = tr("Writing Adjacency Matrix to file. \nPlease wait...");
    progressStatus(pMsg);

    if (format == ReportFormat::Csv)
    {
        // Doesn't reuse writeMatrixCSVTable() - this function (unlike writeMatrix(fn,
        // MATRIX_ADJACENCY)) deliberately computes each cell live via edgeExists() rather than
        // from a pre-built Matrix, to preserve real node numbers after deletions (see this
        // function's own doc comment). Same double-loop shape as the HTML branch below, just
        // comma-delimited.
        QStringList headerRow;
        headerRow << "";
        for (it = m_graph.cbegin(); it != m_graph.cend(); ++it)
        {
            if (!(*it)->isEnabled())
                continue;
            headerRow << QString::number((*it)->number());
        }
        outText << headerRow.join(",") << "\n";

        for (it = m_graph.cbegin(); it != m_graph.cend(); ++it)
        {
            if (!(*it)->isEnabled())
                continue;

            QStringList row;
            row << QString::number((*it)->number());
            for (it1 = m_graph.cbegin(); it1 != m_graph.cend(); ++it1)
            {
                if (!(*it1)->isEnabled())
                    continue;
                weight = edgeExists((*it)->number(), (*it1)->number());
                row << QString::number(weight != 0 ? weight : 0);
            }
            outText << row.join(",") << "\n";
        }

        file.close();
        return true;
    }

    outText << htmlHead;

    outText << "<h1>";
    outText << tr("ADJACENCY MATRIX");
    outText << "</h1>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Network name: ")
            << "</span>"
            << getName()
            << "<br />"
            << "<span class=\"info\">"
            << tr("Actors: ")
            << "</span>"
            << N
            << "</p>";

    outText << "<p class=\"description\">"
            << tr("The adjacency matrix of a social network is a NxN matrix ")
            << tr("where each element (i,j) is the value of the edge from "
                  "actor i to actor j, or 0 if no edge exists.")
            << "<br />"
            << "</p>";

    outText << "<table  border=\"1\" cellspacing=\"0\" cellpadding=\"0\" class=\"stripes\">"
            << "<thead>"
            << "<tr>"
            << "<th>"
            << tr("<sub>Actor</sup>/<sup>Actor</sup>")
            << "</th>";

    for (it = m_graph.cbegin(); it != m_graph.cend(); ++it)
    {
        if (!(*it)->isEnabled())
            continue;
        outText << "<th>"
                << (*it)->number()
                << "</th>";
    }
    outText << "</tr>"
            << "</thead>"
            << "<tbody>";

    for (it = m_graph.cbegin(); it != m_graph.cend(); ++it)
    {

        rowCount++;

        if (!(*it)->isEnabled())
            continue;

        outText << "<tr class=" << ((rowCount % 2 == 0) ? "even" : "odd") << ">";

        outText << "<td class=\"header\">"
                << (*it)->number()
                << "</td>";

        for (it1 = m_graph.cbegin(); it1 != m_graph.cend(); ++it1)
        {

            if (!(*it1)->isEnabled())
                continue;

            outText << "<td" << ((markDiag && (*it)->number() == (*it1)->number()) ? " class=\"diag\">" : ">");
            if ((weight = edgeExists((*it)->number(), (*it1)->number())) != 0)
            {
                sum++;
                outText << (weight);
            }
            else
            {
                outText << 0;
            }
            outText << "</td>";
        }
        outText << "</tr>";
    }
    outText << "</tbody></table>";

    qCDebug(lcReporting, "Graph: Found a total of %i edge", sum);
    if (sum != edgesEnabled())
        qCDebug(lcReporting, "Error in edge count found!!!");
    else
        qCDebug(lcReporting, "Edge count OK!");

    outText << "<p>&nbsp;</p>";
    outText << "<p class=\"small\">";
    outText << tr("Adjacency matrix report, <br />");
    outText << tr("Created by <a href=\"https://socnetv.org\" target=\"_blank\">Social Network Visualizer</a> v%1: %2")
                   .arg(VERSION)
                   .arg(actualDateTime.currentDateTime().toString(QString("ddd, dd.MMM.yyyy hh:mm:ss")));
    outText << "<br />";
    outText << tr("Computation time: %1 msecs").arg(computationTimer.elapsed());
    outText << "</p>";

    outText << htmlEnd;

    file.close();
    return true;
}

/**
 * @brief Writes a visual representation of the adjacency matrix of the graph to the specified file
 *
 * The resulting matrix HAS NO spaces between elements.
 *
 * @param fn
 * @param simpler
 */
void Graph::writeMatrixAdjacencyPlot(const QString fn,
                                     const bool &simpler)
{

    qCDebug(lcReporting) << "Writing adjacency matrix plot to file:" << fn;

    QElapsedTimer computationTimer;
    computationTimer.start();

    QFile file(fn);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        qCDebug(lcReporting) << "Could not open (for writing) file:" << fn;
        progressStatus(tr("Error. Could not write to ") + fn);
        return;
    }
    QTextStream outText(&file);

    VList::const_iterator it, it1;
    int sum = 0;
    int rowCount = 0;
    int N = vertices();
    qreal weight = 0;
    QString pMsg = tr("Plotting Adjacency Matrix. \nPlease wait...");
    progressStatus(pMsg);

    if (!simpler)
    {
        outText << htmlHead;
    }
    else
        outText << htmlHeadLight;

    outText << "<h1>";
    outText << tr("ADJACENCY MATRIX PLOT");
    outText << "</h1>";

    outText << "<p>"
            << "<span class=\"info\">"
            << tr("Network name: ")
            << "</span>"
            << getName()
            << "<br />"
            << "<span class=\"info\">"
            << tr("Actors: ")
            << "</span>"
            << N
            << "</p>";

    outText << "<p class=\"description\">"
            << tr("This a plot of the network's adjacency matrix, a NxN matrix ")
            << tr("where each element (i,j) is filled if there is an edge from "
                  "actor i to actor j, or not filled if no edge exists.")
            << "<br />"
            << "</p>";

    if (!simpler)
    {

        outText << "<table class=\"plot\" border=\"0\" cellspacing=\"0\" cellpadding=\"0\">";

        outText << "<tbody>";

        for (it = m_graph.cbegin(); it != m_graph.cend(); ++it)
        {

            if (!(*it)->isEnabled())
            {
                continue;
            }

            rowCount++;

            outText << "<tr class=" << ((rowCount % 2 == 0) ? "even" : "odd") << ">";

            for (it1 = m_graph.cbegin(); it1 != m_graph.cend(); ++it1)
            {

                if (!(*it1)->isEnabled())
                    continue;

                if ((weight = edgeExists((*it)->number(), (*it1)->number())) != 0)
                {
                    sum++;
                    outText << "<td class=\"filled\">"
                            << QString("\xe2\x96\xa0")
                            << "</td>";
                }
                else
                {
                    outText << "<td>"
                            //   << "&nbsp;&nbsp;"
                            << QString("\xe2\x96\xa1")
                            << "</td>";
                }
            }
            outText << "</tr>";
        }
        outText << "</tbody></table>";
    }
    else
    {
        outText << "<p class=\"pre\">";
        for (it = m_graph.cbegin(); it != m_graph.cend(); ++it)
        {

            if (!(*it)->isEnabled())
            {
                continue;
            }

            rowCount++;

            for (it1 = m_graph.cbegin(); it1 != m_graph.cend(); ++it1)
            {

                if (!(*it1)->isEnabled())
                    continue;

                if ((weight = edgeExists((*it)->number(), (*it1)->number())) != 0)
                {
                    sum++;
                    outText << QString("\xe2\x96\xa0") << " ";
                }
                else
                {
                    outText << QString("\xe2\x96\xa1") << " ";
                }
            }
            outText << "<br>" << "\n";
        }
        outText << "</p>";
    }
    qCDebug(lcReporting, "Graph: Found a total of %i edge", sum);
    if (sum != edgesEnabled())
        qCDebug(lcReporting, "Error in edge count found!!!");
    else
        qCDebug(lcReporting, "Edge count OK!");

    outText << "<p>&nbsp;</p>";
    outText << "<p class=\"small\">";
    outText << tr("Adjacency matrix plot, <br />");
    outText << tr("Created by <a href=\"https://socnetv.org\" target=\"_blank\">Social Network Visualizer</a> v%1: %2")
                   .arg(VERSION)
                   .arg(actualDateTime.currentDateTime().toString(QString("ddd, dd.MMM.yyyy hh:mm:ss")));
    outText << "<br />";
    outText << tr("Computation time: %1 msecs").arg(computationTimer.elapsed());
    outText << "</p>";

    outText << htmlEnd;

    file.close();
}

