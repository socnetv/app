/**
 * @file parser_edgelist.cpp
 * @brief Edge-list parsers for SocNetV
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


#include "parser.h"
#include "global.h"
#include "graph/io/text_decode.h"

SOCNETV_USE_NAMESPACE

#include <QRegularExpression>

#include <queue>
#include <vector>

using namespace std;

/**
 * @brief Parses the data as weighted edgelist formatted network
 *
 *  This method can read and parse edgelist formated files
 * where edge source and target are either named with numbers or with labels
 * That is the following formats can be parsed:
 * # edgelist with node numbers
 * 1 2 1
 * 1 3 2
 * 1 6 2
 * 1 8 2
 * ...
 *
 * # edgelist with node labels
 * actor1 actor2 1
 * actor2 actor4 2
 * actor1 actor3 1
 * actorX actorY 3
 * name othername 1
 * othername somename 2
 * ...
 *
 * Rows are split with SocNetV::IO::splitRow(): a tab delimiter keeps empty fields, and a row with an empty
 * field, or without exactly 3 fields, is rejected, with a hint if the row starts or ends with the
 * delimiter (#302, #315).
 *
 * @param rawData
 * @param cfg Parse configuration; not used here. The column delimiter is the member `delimiter`,
 *            set from `cfg.delim`.
 * @return
 */
bool Parser::parseAsEdgeListWeighted(const QByteArray &rawData, const ParseConfig &cfg)
{
    Q_UNUSED(cfg);

    qCDebug(lcParser) << "Parsing data as weighted edgelist formatted..." << "column delimiter" << delimiter;

    QString decodedData = SocNetV::IO::decodeText(rawData, m_textCodecName);
    QTextStream ts(&decodedData);

    QMap<QString, int> nodeMap;
    // use a minimum priority queue to order Actors<QString key, int value> by their value
    // so that we can create the discovered nodes by either their increasing nodeNumber
    // (if nodesWithLabels == true) or by their actual number in the file (if nodesWithLabels == false).
    priority_queue<Actor, vector<Actor>, CompareActors> nodeQ;
    QHash<QString, qreal> edgeList;
    QString str, rawLine, edgeKey, edgeKeyDelimiter = "====>";
    QStringList lineElement, edgeElement;
    // one or more digits
    QRegularExpression onlyDigitsExp("^\\d+$");

    bool nodesWithLabels = false;
    bool conversionOK = false;
    int fileLine = 0, actualLineNumber = 0;
    totalNodes = 0;
    edgeWeight = 1.0;
    edgeDirType = EdgeType::Directed;
    arrows = true;
    bezier = false;

    relationsList.clear();

    qCDebug(lcParser) << "***  Initial file parsing "
                "to test integrity and edge naming scheme";
    while (!ts.atEnd())
    {

        fileLine++;

        rawLine = ts.readLine();
        str = rawLine.simplified().trimmed();

        qCDebug(lcParser) << " simplified str" << str;

        if (isComment(str))
            continue;

        actualLineNumber++;

        if (
            actualLineNumber == 1 &&

            (str.contains("vertices", Qt::CaseInsensitive) || str.contains("network", Qt::CaseInsensitive) || str.contains("graph", Qt::CaseInsensitive) || str.contains("digraph", Qt::CaseInsensitive) || str.contains("DL n", Qt::CaseInsensitive) // DL format
             || str == "DL" || str == "dl" || str.contains("list", Qt::CaseInsensitive) || str.contains("graphml", Qt::CaseInsensitive) || str.contains("xml", Qt::CaseInsensitive)))
        {
            qCDebug(lcParser) << "Not a Weighted list-formatted file. Aborting!!";

            errorMessage = tr("Not an EdgeList-formatted file. "
                              "A non-comment line includes keywords reserved by other file formats (i.e vertices, graphml, network, graph, digraph, DL, xml)");
            return false;
        }

        lineElement = SocNetV::IO::splitRow(rawLine, delimiter);

        if (lineElement.size() != 3)
        {
            qCDebug(lcParser) << "*** Not a Weighted list-formatted file. Aborting!!";

            errorMessage = tr("Not a properly EdgeList-formatted file. "
                              "Row %1 has not 3 elements as expected (i.e. source, target, weight)")
                               .arg(fileLine) +
                           SocNetV::IO::delimiterEdgeHint(rawLine, delimiter);
            return false;
        }

        if (const int emptyField = SocNetV::IO::firstEmptyField(lineElement))
        {
            errorMessage = tr("Not a properly EdgeList-formatted file. "
                              "Row %1 has an empty field (field %2).")
                               .arg(fileLine)
                               .arg(emptyField) +
                           SocNetV::IO::delimiterEdgeHint(rawLine, delimiter);
            return false;
        }

        edge_source = lineElement[0];
        edge_target = lineElement[1];
        edge_weight = lineElement[2];
        qCDebug(lcParser) << " Dissecting line - "
                    "source:"
                 << edge_source
                 << "target:"
                 << edge_target
                 << "weight:"
                 << edge_weight;

        if (!edge_source.contains(onlyDigitsExp))
        {
            qCDebug(lcParser) << " node named by non-digit only string. "
                        "nodesWithLabels = true";
            nodesWithLabels = true;
        }

        if (!edge_target.contains(onlyDigitsExp))
        {
            qCDebug(lcParser) << " node named by non-digit only string. "
                        "nodesWithLabels = true";
            nodesWithLabels = true;
        }
    }

    ts.seek(0);
    fileLine = 0;

    qCDebug(lcParser) << "***  Initial file parsing finished. "
                "This is really a weighted edge list. Proceed to main parsing";

    while (!ts.atEnd())
    {
        rawLine = ts.readLine();
        str = rawLine;

        qCDebug(lcParser) << " str" << str;

        str = str.simplified();
        qCDebug(lcParser) << " simplified str" << str;

        if (isComment(str))
            continue;

        lineElement = SocNetV::IO::splitRow(rawLine, delimiter);

        edge_source = lineElement[0];
        edge_target = lineElement[1];
        edge_weight = lineElement[2];
        qCDebug(lcParser) << " Dissecting line - "
                    "source:"
                 << edge_source
                 << "target:"
                 << edge_target
                 << "weight:"
                 << edge_weight;

        if (!nodeMap.contains(edge_source))
        {
            totalNodes++;
            Actor sourceActor;
            sourceActor.key = edge_source;
            if (nodesWithLabels)
            {
                sourceActor.value = totalNodes;
                // order by an increasing totalNodes index
                nodeQ.push(sourceActor);
                nodeMap.insert(edge_source, totalNodes);
            }
            else
            {
                sourceActor.value = edge_source.toInt();
                // order by the actual actor number in the file
                nodeQ.push(sourceActor);
                nodeMap.insert(edge_source, edge_source.toInt());
            }
            qCDebug(lcParser) << " source, new node named"
                     << edge_source
                     << "totalNodes" << totalNodes
                     << "nodeMap.count"
                     << nodeMap.size();
        }
        else
        {
            qCDebug(lcParser) << " source already found, continue";
        }
        if (!nodeMap.contains(edge_target))
        {
            totalNodes++;
            Actor targetActor;
            targetActor.key = edge_target;
            if (nodesWithLabels)
            {
                targetActor.value = totalNodes;
                // order by an increasing totalNodes index
                nodeQ.push(targetActor);
                nodeMap.insert(edge_target, totalNodes);
            }
            else
            {
                targetActor.value = edge_target.toInt();
                // order by the actual actor number in the file
                nodeQ.push(targetActor);
                nodeMap.insert(edge_target, edge_target.toInt());
            }
            qCDebug(lcParser) << " target, new node named"
                     << edge_target
                     << "totalNodes" << totalNodes
                     << "nodeMap.count"
                     << nodeMap.size();
        }
        else
        {
            qCDebug(lcParser) << " target already found, continue";
        }

        edgeWeight = edge_weight.toDouble(&conversionOK);
        if (conversionOK)
        {
            qCDebug(lcParser) << " read edge weight"
                     << edgeWeight;
        }
        else
        {
            edgeWeight = 1.0;
            qCDebug(lcParser) << " error reading edge weight."
                        "Using default edgeWeight"
                     << edgeWeight;
        }
        edgeKey = edge_source + edgeKeyDelimiter + edge_target;
        if (!edgeList.contains(edgeKey))
        {
            qCDebug(lcParser) << " inserting edgeKey"
                     << edgeKey
                     << "in edgeList with weight" << edgeWeight;
            edgeList.insert(edgeKey, edgeWeight);
            totalLinks++;
        }

    } // end ts.stream while here

    qCDebug(lcParser) << " finished reading file, "
                "start creating nodes and edges";

    // print_queue(nodeQ);

    // create nodes one by one
    while (!nodeQ.empty())
    {

        Actor node = nodeQ.top();
        nodeQ.pop();
        randX = rand() % gwWidth;
        randY = rand() % gwHeight;

        if (nodesWithLabels)
        {
            qCDebug(lcParser) << "signaling to create new node" << node.value
                     << "label" << node.key
                     << "at pos" << QPointF(randX, randY);
            if (m_parseSink)
            {
                m_parseSink->createNode(node.value,
                                        initNodeSize,
                                        initNodeColor,
                                        initNodeNumberColor,
                                        initNodeNumberSize,
                                        node.key,
                                        initNodeLabelColor, initNodeLabelSize,
                                        QPointF(randX, randY),
                                        initNodeShape, QString());
            }
        }
        else
        {

            qCDebug(lcParser) << "signaling to create new node" << node.key.toInt()
                     << "label" << node.key
                     << "at pos" << QPointF(randX, randY);
            if (m_parseSink)
            {
                m_parseSink->createNode(node.key.toInt(),
                                        initNodeSize,
                                        initNodeColor,
                                        initNodeNumberColor,
                                        initNodeNumberSize,
                                        node.key,
                                        initNodeLabelColor, initNodeLabelSize,
                                        QPointF(randX, randY),
                                        initNodeShape, QString());
            }
        }
    }

    // create edges one by one
    QHash<QString, qreal>::const_iterator edge = edgeList.constBegin();
    while (edge != edgeList.constEnd())
    {

        qCDebug(lcParser) << " creating edge named"
                 << edge.key() << " weight " << edge.value();

        edgeElement = edge.key().split(edgeKeyDelimiter);
        if (nodesWithLabels)
        {
            source = nodeMap.value(edgeElement[0]);
            target = nodeMap.value(edgeElement[1]);
        }
        else
        {
            source = edgeElement[0].toInt();
            target = edgeElement[1].toInt();
        }
        edgeWeight = edge.value();
        if (m_parseSink)
        {
            m_parseSink->createEdge(source,
                                    target,
                                    edgeWeight,
                                    initEdgeColor,
                                    edgeDirType,
                                    arrows,
                                    bezier);
        }

        ++edge;
    }

    if (relationsList.size() == 0)
    {
        if (m_parseSink)
        {
            m_parseSink->addNewRelation("unnamed");
        }
    }

    qCDebug(lcParser) << " END. Returning.";
    return true;
}

/**
 * @brief Parses the data as simple edgelist formatted
 *
 * Rows are split with SocNetV::IO::splitRow(): a tab delimiter keeps empty fields, and a row with an empty
 * field is rejected, with a hint if the row starts or ends with the delimiter (#302, #315).
 *
 * @param rawData
 * @param cfg Parse configuration; not used here. The column delimiter is the member `delimiter`,
 *            set from `cfg.delim`.
 * @return bool
 */
bool Parser::parseAsEdgeListSimple(const QByteArray &rawData, const ParseConfig &cfg)
{
    Q_UNUSED(cfg);

    qCDebug(lcParser) << "Parsing data as simple edgelist formatted..." << "column delimiter" << delimiter;

    QString decodedData = SocNetV::IO::decodeText(rawData, m_textCodecName);
    QTextStream ts(&decodedData);

    QString str, rawLine, edgeKey, edgeKeyDelimiter = "====>";
    QStringList lineElement, edgeElement;
    int columnCount = 0;
    int fileLine = 0, actualLineNumber = 0;
    bool nodesWithLabels = false;
    //@TODO Always use nodesWithLabels= true

    QMap<QString, int> nodeMap;
    // use a minimum priority queue to order Actors<QString key, int value> by their value
    // so that we can create the discovered nodes by either their increasing nodeNumber
    // (if nodesWithLabels == true) or by their actual number in the file (if nodesWithLabels == false).
    priority_queue<Actor, vector<Actor>, CompareActors> nodeQ;
    QHash<QString, qreal> edgeList;

    QRegularExpression onlyDigitsExp("^\\d+$");

    totalNodes = 0;
    initEdgeWeight = 1.0;

    edgeDirType = EdgeType::Directed;
    arrows = true;
    bezier = false;

    relationsList.clear();

    qCDebug(lcParser) << "***  Initial file parsing "
                "to test integrity and edge naming scheme";

    while (!ts.atEnd())
    {

        fileLine++;

        rawLine = ts.readLine();
        str = rawLine.simplified().trimmed();

        qCDebug(lcParser) << " line " << fileLine
                 << "\n"
                 << str;

        if (isComment(str))
        {
            continue;
        }

        actualLineNumber++;

        if (actualLineNumber == 1 &&
            (str.contains("vertices", Qt::CaseInsensitive) || str.contains("network", Qt::CaseInsensitive) || str.contains("graph", Qt::CaseInsensitive) || str.contains("digraph", Qt::CaseInsensitive) || str.contains("DL n", Qt::CaseInsensitive) || str == "DL" || str == "dl" || str.contains("list", Qt::CaseInsensitive) || str.contains("graphml", Qt::CaseInsensitive) || str.contains("xml", Qt::CaseInsensitive)))
        {
            qCDebug(lcParser) << "*** Not an EdgeList-formatted file. Aborting!!";
            errorMessage = tr("Not an EdgeList-formatted file. "
                              "Non-comment line %1 includes keywords reserved by other file formats (i.e vertices, graphml, network, graph, digraph, DL, xml)")
                               .arg(fileLine);

            return false;
        }

        lineElement = SocNetV::IO::splitRow(rawLine, delimiter);

        if (const int emptyField = SocNetV::IO::firstEmptyField(lineElement))
        {
            errorMessage = tr("Not a properly EdgeList-formatted file. "
                              "Row %1 has an empty field (field %2).")
                               .arg(fileLine)
                               .arg(emptyField) +
                           SocNetV::IO::delimiterEdgeHint(rawLine, delimiter);
            return false;
        }

        for (QStringList::Iterator it1 = lineElement.begin(); it1 != lineElement.end(); ++it1)
        {
            edge_source = (*it1);
            if (!edge_source.contains(onlyDigitsExp))
            {
                qCDebug(lcParser) << " node named by non-digit only string. "
                            "nodesWithLabels = true";
                nodesWithLabels = true;
            }
            if (edge_source == "0")
            {
                nodesWithLabels = true;
            }
        }
    }

    ts.seek(0);
    fileLine = 0;

    qCDebug(lcParser) << " Reset and read lines. nodesWithLabels"
             << nodesWithLabels;

    while (!ts.atEnd())
    {
        fileLine++;
        rawLine = ts.readLine();
        str = rawLine;

        str = str.simplified();

        qCDebug(lcParser) << " line" << fileLine
                 << "\n"
                 << str;

        if (isComment(str))
            continue;

        lineElement = SocNetV::IO::splitRow(rawLine, delimiter);

        columnCount = 0;
        for (QStringList::Iterator it1 = lineElement.begin(); it1 != lineElement.end(); ++it1)
        {
            columnCount++;
            if (columnCount == 1)
            { // source node
                edge_source = (*it1);
                qCDebug(lcParser) << " Dissecting line - "
                            "source node:"
                         << edge_source;

                if (!nodeMap.contains(edge_source))
                {

                    totalNodes++;
                    Actor sourceActor;
                    sourceActor.key = edge_source;
                    if (nodesWithLabels)
                    {
                        sourceActor.value = totalNodes;
                        // order by an increasing totalNodes index
                        nodeQ.push(sourceActor);
                        nodeMap.insert(edge_source, totalNodes);
                    }
                    else
                    {
                        sourceActor.value = edge_source.toInt();
                        // order by the actual actor number in the file
                        nodeQ.push(sourceActor);
                        nodeMap.insert(edge_source, edge_source.toInt());
                    }
                    qCDebug(lcParser) << " source, new node named"
                             << edge_source
                             << "totalNodes" << totalNodes
                             << "nodeMap.count"
                             << nodeMap.size();
                }
                else
                {
                    qCDebug(lcParser) << " source already found, continue";
                }
            }
            else
            { // target nodes
                edge_target = (*it1);
                qCDebug(lcParser) << " Dissecting line - "
                            "target node:"
                         << edge_target;

                if (!nodeMap.contains(edge_target))
                {

                    totalNodes++;
                    Actor targetActor;
                    targetActor.key = edge_target;
                    if (nodesWithLabels)
                    {
                        targetActor.value = totalNodes;
                        // order by an increasing totalNodes index
                        nodeQ.push(targetActor);
                        nodeMap.insert(edge_target, totalNodes);
                    }
                    else
                    {
                        targetActor.value = edge_target.toInt();
                        // order by the actual actor number in the file
                        nodeQ.push(targetActor);
                        nodeMap.insert(edge_target, edge_target.toInt());
                    }
                    qCDebug(lcParser) << " target, new node named"
                             << edge_target
                             << "totalNodes" << totalNodes
                             << "nodeMap.count"
                             << nodeMap.size();
                }
                else
                {
                    qCDebug(lcParser) << " target already found, continue";
                }
            }

            if (columnCount > 1)
            {
                edgeKey = edge_source + edgeKeyDelimiter + edge_target;
                if (!edgeList.contains(edgeKey))
                {
                    qCDebug(lcParser) << " inserting edgeKey"
                             << edgeKey
                             << "in edgeList with initial weight" << initEdgeWeight;
                    edgeList.insert(edgeKey, initEdgeWeight);
                    totalLinks++;
                }
                else
                { // if edge already discovered, then increase its weight by 1
                    edgeWeight = edgeList.value(edgeKey);
                    edgeWeight = edgeWeight + 1;
                    qCDebug(lcParser) << " edgeKey"
                             << edgeKey
                             << "found before, adding in edgeList with increased weight"
                             << edgeWeight;

                    edgeList.insert(edgeKey, edgeWeight);
                }
            }

        } // end for QStringList::Iterator

    } // end ts.stream while here

    // create nodes one by one
    while (!nodeQ.empty())
    {

        Actor node = nodeQ.top();
        nodeQ.pop();
        randX = rand() % gwWidth;
        randY = rand() % gwHeight;

        if (nodesWithLabels)
        {
            qCDebug(lcParser) << "signaling to create new node" << node.value
                     << "label" << node.key
                     << "at pos" << QPointF(randX, randY);
            if (m_parseSink)
            {
                m_parseSink->createNode(node.value,
                                        initNodeSize,
                                        initNodeColor,
                                        initNodeNumberColor,
                                        initNodeNumberSize,
                                        node.key,
                                        initNodeLabelColor, initNodeLabelSize,
                                        QPointF(randX, randY),
                                        initNodeShape, QString());
            }
        }
        else
        {

            qCDebug(lcParser) << "signaling to create new node"
                     << node.key.toInt()
                     << "label" << node.key
                     << "at pos" << QPointF(randX, randY);
            if (m_parseSink)
            {
                m_parseSink->createNode(node.key.toInt(),
                                        initNodeSize,
                                        initNodeColor,
                                        initNodeNumberColor,
                                        initNodeNumberSize,
                                        node.key,
                                        initNodeLabelColor, initNodeLabelSize,
                                        QPointF(randX, randY),
                                        initNodeShape, QString());
            }
        }
    }

    // create edges one by one
    QHash<QString, qreal>::const_iterator edge = edgeList.constBegin();
    while (edge != edgeList.constEnd())
    {

        qCDebug(lcParser) << " creating edge named"
                 << edge.key() << " weight " << edge.value();

        edgeElement = edge.key().split(edgeKeyDelimiter);
        if (nodesWithLabels)
        {
            source = nodeMap.value(edgeElement[0]);
            target = nodeMap.value(edgeElement[1]);
        }
        else
        {
            source = edgeElement[0].toInt();
            target = edgeElement[1].toInt();
        }
        edgeWeight = edge.value();
        if (m_parseSink)
        {
            m_parseSink->createEdge(source,
                                    target,
                                    edgeWeight,
                                    initEdgeColor,
                                    edgeDirType,
                                    arrows,
                                    bezier);
        }

        ++edge;
    }

    if (relationsList.size() == 0)
    {
        if (m_parseSink)
        {
            m_parseSink->addNewRelation("unnamed");
        }
    }

    qCDebug(lcParser) << " Finished OK. Returning.";
    return true;
}


/**
 * Debugging only - Used while parsing weighted edge lists
 */
template <typename T>
void print_queue(T &q)
{
    qCDebug(lcParser) << "print_queue() ";
    while (!q.empty())
    {
        qCDebug(lcParser) << q.top().key << " value: " << q.top().value << " ";
        q.pop();
    }
    qCDebug(lcParser) << "\n";
}
