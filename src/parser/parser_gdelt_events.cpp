/**
 * @file parser_gdelt_events.cpp
 * @brief Parser::parseAsGdeltEvents — GDELT 2.0 Event files as an actor-to-actor network (WS20 P3).
 * @author Dimitris B. Kalamaras
 * @copyright
 *   Copyright (C) 2005-2026 by Dimitris B. Kalamaras.
 *   This file is part of SocNetV (Social Network Visualizer).
 * @license
 *   GNU GPL v3 or later. See <http://www.gnu.org/licenses/>.
 * @see https://socnetv.org
 */

#include "parser.h"
#include "global.h"
#include "graph/io/gdelt/gdelt_feed.h"
#include "graph/io/gdelt/gdelt_events.h"
#include "graph/io/gdelt/gdelt_gkg.h"

#include <QFileInfo>

SOCNETV_USE_NAMESPACE

/**
 * @brief Parses GDELT 2.0 Event files as an actor-to-actor network.
 *
 * Accepts the unzipped tab-separated text, or the .zip the GDELT servers publish (detected by
 * its signature). Nodes are the actors (CAMEO codes, or countries) of Parser's
 * GdeltEvents::Options; an arc runs from Actor1 (who acts) to Actor2 (who is acted on), or an
 * undirected tie joins them if the options say so. See GdeltEvents::NetworkBuilder for the rules.
 *
 * Options::additionalFiles are read after the main file into the same network. With more than
 * one file, a file that cannot be read is skipped and counted in the network name; the load
 * fails only if no file could be read. A single file that cannot be read is an error.
 *
 * @param rawData contents of the main file
 * @param cfg Parse configuration; not used by this format.
 * @return false, with errorMessage set, if the data is not an Event file or has no ties
 */
bool Parser::parseAsGdeltEvents(const QByteArray &rawData, const ParseConfig &cfg)
{
    Q_UNUSED(cfg);
    qCDebug(lcParser) << "Parsing data as GDELT events...";

    const GdeltEvents::Options &opt = m_gdeltEventOptions;
    const QStringList &extraFiles = opt.additionalFiles;
    const int totalFiles = 1 + extraFiles.size();
    const QString mainFileName = networkName; // set from the file name before parsing

    GdeltEvents::NetworkBuilder builder(opt);
    int unreadable = 0;
    QString firstError;

    auto noteFailure = [&](const QString &error) {
        ++unreadable;
        if (firstError.isEmpty())
            firstError = error;
    };

    {
        QByteArray text;
        QString error;
        if (!GdeltGkg::textFromFileBytes(rawData, &text, &error) || !builder.addData(text, &error))
            noteFailure(error);
    }
    for (const QString &path : extraFiles)
    {
        if (m_cancelFlag && m_cancelFlag->load())
        {
            errorMessage = tr("Import cancelled.");
            return false;
        }
        QByteArray text;
        QString error;
        if (!GdeltGkg::readFile(path, &text, &error) || !builder.addData(text, &error))
            noteFailure(error);
    }

    if (unreadable == totalFiles)
    {
        errorMessage = firstError;
        return false;
    }
    const GdeltEvents::Network net = builder.build();

    if (net.actors.isEmpty())
    {
        errorMessage = tr("No actor ties found: %1 events read, %2 with two different actors "
                          "(minimum tie weight %3).")
                           .arg(net.stats.rows)
                           .arg(net.stats.eventsUsed)
                           .arg(qMax(1, opt.minEdgeWeight));
        return false;
    }

    // The window of slots, when every file is named like a GDELT event slot file.
    QVector<qint64> slotList;
    bool allSlots = totalFiles > 1;
    QStringList names;
    names << mainFileName;
    for (const QString &path : extraFiles)
        names << QFileInfo(path).fileName();
    for (const QString &name : names)
    {
        qint64 slot = 0;
        if (GdeltFeed::slotFromFileName(name, &slot, nullptr, GdeltFeed::Table::Events))
            slotList.append(slot);
        else
            allSlots = false;
    }

    networkName = opt.actors == GdeltEvents::ActorLevel::Country
                      ? tr("GDELT event network of countries")
                      : tr("GDELT event network of actors");
    if (opt.eventClass == GdeltEvents::EventClass::Cooperation)
        networkName += tr(", cooperation events");
    else if (opt.eventClass == GdeltEvents::EventClass::Conflict)
        networkName += tr(", conflict events");
    if (opt.rootOnly)
        networkName += tr(", root events only");
    if (allSlots)
        networkName += QStringLiteral(", ") + GdeltFeed::describeWindow(slotList);
    if (unreadable > 0)
        networkName += tr(", %1 of %2 files unreadable").arg(unreadable).arg(totalFiles);
    networkName += tr(" (source: The GDELT Project, https://www.gdeltproject.org/)");

    edgeDirType = opt.directed ? EdgeType::Directed : EdgeType::Undirected;
    arrows = opt.directed;
    bezier = false;
    totalNodes = net.actors.size();
    totalLinks = net.edges.size();

    for (int i = 0; i < net.actors.size(); ++i)
    {
        randX = rand() % gwWidth;
        randY = rand() % gwHeight;
        if (m_parseSink)
        {
            const GdeltEvents::Actor &actor = net.actors.at(i);
            QHash<QString, QString> attributes;
            attributes.insert(QStringLiteral("events"), QString::number(actor.events));
            if (!actor.name.isEmpty())
                attributes.insert(QStringLiteral("name"), actor.name);
            if (!actor.country.isEmpty())
                attributes.insert(QStringLiteral("country"), actor.country);
            if (!actor.type.isEmpty())
                attributes.insert(QStringLiteral("type"), actor.type);
            m_parseSink->createNode(i + 1,
                                    initNodeSize,
                                    initNodeColor,
                                    initNodeNumberColor,
                                    initNodeNumberSize,
                                    actor.code,
                                    initNodeLabelColor, initNodeLabelSize,
                                    QPointF(randX, randY),
                                    initNodeShape, QString(),
                                    false,
                                    attributes);
        }
    }

    for (const GdeltEvents::Edge &edge : net.edges)
    {
        if (m_parseSink)
        {
            QHash<QString, QString> attributes;
            attributes.insert(QStringLiteral("events"), QString::number(edge.events));
            attributes.insert(QStringLiteral("mentions"), QString::number(edge.mentions));
            QString color = initEdgeColor;
            if (edge.hasGoldstein)
            {
                attributes.insert(QStringLiteral("avg_goldstein"),
                                  QString::number(edge.meanGoldstein, 'f', 3));
                if (opt.colorByGoldstein)
                    color = GdeltEvents::goldsteinColor(edge.meanGoldstein);
            }
            if (edge.hasTone)
                attributes.insert(QStringLiteral("avg_tone"), QString::number(edge.meanTone, 'f', 3));
            m_parseSink->createEdge(edge.source,
                                    edge.target,
                                    GdeltEvents::round3(edge.weight),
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
            m_parseSink->addNewRelation(QStringLiteral("events"));
        }
    }

    qCDebug(lcParser) << "GDELT events: nodes" << totalNodes << "edges" << totalLinks
                      << "events used" << net.stats.eventsUsed << "of" << net.stats.rows;
    return true;
}
