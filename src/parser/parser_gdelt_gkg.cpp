/**
 * @file parser_gdelt_gkg.cpp
 * @brief GDELT GKG co-mention network parser for SocNetV (WS20)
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
#include "graph/io/gdelt/gdelt_gkg.h"
#include "graph/io/gdelt/gdelt_zip.h"

SOCNETV_USE_NAMESPACE

/**
 * @brief Parses a GDELT GKG 2.1 file as an undirected co-mention network.
 *
 * Accepts the unzipped tab-separated text, or the .zip the GDELT servers publish (detected by
 * its signature). Nodes are the entities of Parser's GdeltGkg::Options (persons by default),
 * edges are weighted by the number of articles mentioning both. See GdeltGkg::CoMentionBuilder
 * for the rules.
 *
 * @param rawData file contents
 * @return false, with errorMessage set, if the data is not a GKG file or has no co-mentions
 */
bool Parser::parseAsGdeltGkg(const QByteArray &rawData)
{
    qCDebug(lcParser) << "Parsing data as GDELT GKG...";

    QByteArray text = rawData;
    if (text.startsWith("PK\x03\x04"))
    {
        const GdeltZip::Result unzipped = GdeltZip::extractDataFile(rawData);
        if (!unzipped.ok())
        {
            errorMessage = tr("Cannot read the GDELT zip file: %1").arg(unzipped.errorString);
            return false;
        }
        text = unzipped.data;
    }

    GdeltGkg::CoMentionBuilder builder(m_gdeltOptions);
    QString error;
    if (!builder.addData(text, &error))
    {
        errorMessage = error;
        return false;
    }
    const GdeltGkg::Network net = builder.build();

    if (net.names.isEmpty())
    {
        errorMessage = tr("No co-mentions found: %1 articles read, %2 with at least two %3 "
                          "(minimum tie weight %4).")
                           .arg(net.stats.rows)
                           .arg(net.stats.articlesUsed)
                           .arg(GdeltGkg::entityTypeToString(m_gdeltOptions.entity))
                           .arg(qMax(1, m_gdeltOptions.minEdgeWeight));
        return false;
    }

    networkName = tr("GDELT co-mention network of %1 (source: The GDELT Project, "
                     "https://www.gdeltproject.org/)")
                      .arg(GdeltGkg::entityTypeToString(m_gdeltOptions.entity));

    edgeDirType = EdgeType::Undirected;
    arrows = false;
    bezier = false;
    totalNodes = net.names.size();
    totalLinks = net.edges.size();

    for (int i = 0; i < net.names.size(); ++i)
    {
        randX = rand() % gwWidth;
        randY = rand() % gwHeight;
        if (m_parseSink)
        {
            QHash<QString, QString> attributes;
            attributes.insert(QStringLiteral("articles"), QString::number(net.articles.at(i)));
            m_parseSink->createNode(i + 1,
                                    initNodeSize,
                                    initNodeColor,
                                    initNodeNumberColor,
                                    initNodeNumberSize,
                                    net.names.at(i),
                                    initNodeLabelColor, initNodeLabelSize,
                                    QPointF(randX, randY),
                                    initNodeShape, QString(),
                                    false,
                                    attributes);
        }
    }

    for (const GdeltGkg::Edge &edge : net.edges)
    {
        if (m_parseSink)
        {
            QHash<QString, QString> attributes;
            if (edge.hasTone)
                attributes.insert(QStringLiteral("avg_tone"),
                                  QString::number(edge.meanTone, 'f', 3));
            m_parseSink->createEdge(edge.source,
                                    edge.target,
                                    edge.weight,
                                    initEdgeColor,
                                    edgeDirType,
                                    arrows,
                                    bezier,
                                    QString(),
                                    false,
                                    attributes);
        }
    }

    if (relationsList.size() == 0)
    {
        if (m_parseSink)
        {
            m_parseSink->addNewRelation(QStringLiteral("co-mentions"));
        }
    }

    qCDebug(lcParser) << "GDELT GKG: nodes" << totalNodes << "edges" << totalLinks
                      << "articles used" << net.stats.articlesUsed << "of" << net.stats.rows;
    return true;
}
