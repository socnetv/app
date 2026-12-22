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
#include "graph/io/gdelt/gdelt_feed.h"
#include "graph/io/gdelt/gdelt_gkg.h"

#include <QFileInfo>

SOCNETV_USE_NAMESPACE

/**
 * @brief Parses a GDELT GKG 2.1 file as an undirected co-mention network.
 *
 * Accepts the unzipped tab-separated text, or the .zip the GDELT servers publish (detected by
 * its signature). Nodes are the entities of Parser's GdeltGkg::Options (persons by default),
 * edges are weighted by the number of articles mentioning both. See GdeltGkg::CoMentionBuilder
 * for the rules.
 *
 * Options::additionalFiles are read after the main file into the same network. With more than
 * one file, a file that cannot be read is skipped and counted in the network name; the load
 * fails only if no file could be read. A single file that cannot be read is an error.
 *
 * @param rawData contents of the main file
 * @param cfg Parse configuration; not used by this format.
 * @return false, with errorMessage set, if the data is not a GKG file or has no co-mentions
 */
bool Parser::parseAsGdeltGkg(const QByteArray &rawData, const ParseConfig &cfg)
{
    Q_UNUSED(cfg);
    qCDebug(lcParser) << "Parsing data as GDELT GKG...";

    const QStringList &extraFiles = m_gdeltOptions.additionalFiles;
    const int totalFiles = 1 + extraFiles.size();
    const QString mainFileName = networkName; // set from the file name before parsing

    GdeltGkg::CoMentionBuilder builder(m_gdeltOptions);
    int unreadable = 0;
    QString firstError;

    auto addFile = [&](const QByteArray &fileBytes) {
        QByteArray text;
        QString error;
        if (!GdeltGkg::textFromFileBytes(fileBytes, &text, &error) || !builder.addData(text, &error))
        {
            ++unreadable;
            if (firstError.isEmpty())
                firstError = error;
        }
    };

    addFile(rawData);
    for (const QString &path : extraFiles)
    {
        if (m_cancelFlag && m_cancelFlag->load())
        {
            errorMessage = tr("Import cancelled.");
            return false;
        }
        QByteArray text;
        QString error;
        // readFile() unzips; addData() then reads the text. A bad file is skipped, not fatal.
        if (!GdeltGkg::readFile(path, &text, &error) || !builder.addData(text, &error))
        {
            ++unreadable;
            if (firstError.isEmpty())
                firstError = error;
        }
    }

    if (unreadable == totalFiles)
    {
        errorMessage = firstError;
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

    // The window of slots, when every file is named like a GDELT slot file.
    QVector<qint64> slotList;
    bool allSlots = totalFiles > 1;
    QStringList names;
    names << mainFileName;
    for (const QString &path : extraFiles)
        names << QFileInfo(path).fileName();
    for (const QString &name : names)
    {
        qint64 slot = 0;
        if (GdeltFeed::slotFromFileName(name, &slot, nullptr))
            slotList.append(slot);
        else
            allSlots = false;
    }

    networkName = tr("GDELT co-mention network of %1")
                      .arg(GdeltGkg::entityTypeToString(m_gdeltOptions.entity));
    if (allSlots)
        networkName += QStringLiteral(", ") + GdeltFeed::describeWindow(slotList);
    if (unreadable > 0)
        networkName += tr(", %1 of %2 files unreadable").arg(unreadable).arg(totalFiles);
    networkName += tr(" (source: The GDELT Project, https://www.gdeltproject.org/)");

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
            QString color = initEdgeColor;
            if (edge.hasTone)
            {
                attributes.insert(QStringLiteral("avg_tone"),
                                  QString::number(edge.meanTone, 'f', 3));
                if (m_gdeltOptions.colorByTone)
                    color = GdeltGkg::toneColor(edge.meanTone);
            }
            m_parseSink->createEdge(edge.source,
                                    edge.target,
                                    edge.weight,
                                    color,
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
