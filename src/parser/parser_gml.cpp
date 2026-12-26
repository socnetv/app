/**
 * @file parser_gml.cpp
 * @brief GML parsers for SocNetV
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
#include "graph/io/gml_tree.h"

SOCNETV_USE_NAMESPACE

#include <QColor>
#include <QIODevice>
#include <QTextStream>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>

namespace
{

// The node shapes of the canvas that a GML `type` names. An unknown type keeps the default shape.
QString gmlShape(const QString &type, const QString &fallback)
{
    const QString t = type.toLower();
    if (t == QLatin1String("rectangle") || t == QLatin1String("roundrectangle") || t == QLatin1String("box") ||
        t == QLatin1String("square"))
        return QStringLiteral("box");
    if (t == QLatin1String("ellipse") || t == QLatin1String("oval"))
        return QStringLiteral("ellipse");
    if (t == QLatin1String("circle") || t == QLatin1String("diamond") || t == QLatin1String("triangle") ||
        t == QLatin1String("star"))
        return t;
    return fallback;
}

// A key that is not read as an attribute of a node or edge: it is structure, or has its own field.
bool isNodeStructureKey(const QString &key)
{
    static const QSet<QString> keys = {QStringLiteral("id"), QStringLiteral("label"), QStringLiteral("graphics"),
                                       QStringLiteral("labelgraphics")};
    return keys.contains(key.toLower());
}

bool isEdgeStructureKey(const QString &key)
{
    static const QSet<QString> keys = {QStringLiteral("source"), QStringLiteral("target"), QStringLiteral("weight"),
                                       QStringLiteral("value"), QStringLiteral("label"), QStringLiteral("graphics"),
                                       QStringLiteral("labelgraphics"), QStringLiteral("directed"), QStringLiteral("id")};
    return keys.contains(key.toLower());
}

// The coordinates of a node: `graphics [ x .. y .. ]` or `graphics [ center [ x .. y .. ] ]`.
bool gmlNodePosition(const SocNetV::IO::GmlItem &graphics, double *x, double *y)
{
    const SocNetV::IO::GmlItem *gx = graphics.find(QStringLiteral("x"));
    const SocNetV::IO::GmlItem *gy = graphics.find(QStringLiteral("y"));
    if (!gx || !gy)
    {
        const SocNetV::IO::GmlItem *center = graphics.find(QStringLiteral("center"));
        if (!center || !center->isList)
            return false;
        gx = center->find(QStringLiteral("x"));
        gy = center->find(QStringLiteral("y"));
    }
    if (!gx || !gy || gx->isList || gy->isList)
        return false;
    bool okX = false, okY = false;
    *x = gx->text.toDouble(&okX);
    *y = gy->text.toDouble(&okY);
    return okX && okY;
}

} // namespace

/**
 * @brief Parses the data as a GML formatted network.
 *
 * The text is read into a tree of `key value` pairs by SocNetV::IO::readGmlTree(), which accepts the
 * compact form (`node [ id 1 label "1" ]`) and the expanded one alike and reads lists it does not know
 * like any other, so a nested block can no longer end a node or an edge early. Then the first `graph`
 * list is read:
 *
 * - `directed 1` makes the network directed (otherwise undirected). Other keys of the graph (`comment`,
 *   `creator`, `isPlanar`, ...) are ignored.
 * - `node [ ... ]`: `id` (a non-negative integer, required), `label` (default: the id), and
 *   `graphics [ x y type fill ]` (or `graphics [ center [ x y ] ]`): the position, the shape (rectangle,
 *   roundrectangle, ellipse, circle, diamond, triangle, star) and the fill colour. The width, height and
 *   outline are not read. Every other key with a plain value (`value`, `gender`, `group`, ...) becomes a
 *   custom attribute of the node; lists such as `LabelGraphics` are skipped.
 * - `edge [ ... ]`: `source` and `target` (non-negative integers, required), `weight` or `value`
 *   (default 1), `label` (default "source->target"), `graphics [ fill ]` for the colour, and the
 *   other plain keys as custom attributes of the edge.
 *
 * Positions are scaled to fit the canvas, keeping the aspect ratio, since GML files use any units. If
 * only some nodes have a position, the others are placed at random. A label is a GML string: the whole
 * text between the quotes, spaces included, with the entities &quot; &amp; &lt; &gt; and &#N; decoded.
 *
 * The first non-comment line must not hold, outside quoted text, a word reserved by another format
 * (vertices, network, digraph, DL, list, graphml, xml), and there must be a `graph` list; otherwise the
 * file is refused.
 *
 * @param rawData Raw file bytes.
 * @param cfg Parse configuration; not used by this format.
 * @return bool True on success, false on parse error.
 */
bool Parser::parseAsGML(const QByteArray &rawData, const ParseConfig &cfg)
{
    Q_UNUSED(cfg);
    qCDebug(lcParser) << "Parsing data as GML formatted...";

    const QString decodedData = SocNetV::IO::decodeText(rawData, m_textCodecName);

    // The first line of content must not belong to another format.
    {
        QString firstLines = decodedData; // shares the text; the stream only reads
        QTextStream ts(&firstLines, QIODevice::ReadOnly);
        int fileLine = 0;
        while (!ts.atEnd())
        {
            ++fileLine;
            QString str = ts.readLine().simplified();
            if (isComment(str))
                continue;
            // Words inside a quoted string (a creator, a title) belong to the text, not to another format.
            str.remove(QRegularExpression(QStringLiteral("\"[^\"]*\"")));
            if (str.contains("vertices", Qt::CaseInsensitive) ||
                str.contains("network", Qt::CaseInsensitive) ||
                str.contains("digraph", Qt::CaseInsensitive) ||
                str.contains("DL n", Qt::CaseInsensitive) ||
                str == "DL" || str == "dl" ||
                str.contains("list", Qt::CaseInsensitive) ||
                str.contains("graphml", Qt::CaseInsensitive) ||
                str.contains("xml", Qt::CaseInsensitive))
            {
                qCDebug(lcParser) << "*** Not a GML-formatted file. Aborting!!";
                errorMessage = tr("Not an GML-formatted file. "
                                  "Non-comment line %1 includes keywords reserved by other file formats  "
                                  "(i.e vertices, graphml, network, digraph, DL, xml)")
                                   .arg(fileLine);
                return false;
            }
            break;
        }
    }

    SocNetV::IO::GmlItem root;
    QString readError;
    if (!SocNetV::IO::readGmlTree(decodedData, &root, &readError))
    {
        errorMessage = tr("Not a proper GML-formatted file. %1.").arg(readError);
        return false;
    }

    const SocNetV::IO::GmlItem *graph = nullptr;
    for (const SocNetV::IO::GmlItem &i : root.items)
        if (i.isList && i.isKey(QStringLiteral("graph")))
        {
            graph = &i;
            break;
        }
    if (!graph)
    {
        errorMessage = tr("Not a proper GML-formatted file. There is no graph [ ... ] list.");
        return false;
    }

    relationsList.clear();
    arrows = true;
    bezier = false;
    totalNodes = 0;
    totalLinks = 0;

    const SocNetV::IO::GmlItem *directed = graph->find(QStringLiteral("directed"));
    edgeDirType = (directed && !directed->isList && directed->text.trimmed() == QLatin1String("1")) ? EdgeType::Directed
                                                                                                    : EdgeType::Undirected;

    const QRegularExpression onlyDigits(QStringLiteral("^\\d+$"));

    // The positions, to fit them to the canvas: the bounding box of the nodes that have one.
    double minX = 0, maxX = 0, minY = 0, maxY = 0;
    int positioned = 0, nodeCount = 0;
    for (const SocNetV::IO::GmlItem &i : graph->items)
    {
        if (!i.isList || !i.isKey(QStringLiteral("node")))
            continue;
        ++nodeCount;
        const SocNetV::IO::GmlItem *g = i.find(QStringLiteral("graphics"));
        double x = 0, y = 0;
        if (g && g->isList && gmlNodePosition(*g, &x, &y))
        {
            if (positioned == 0)
            {
                minX = maxX = x;
                minY = maxY = y;
            }
            minX = std::min(minX, x);
            maxX = std::max(maxX, x);
            minY = std::min(minY, y);
            maxY = std::max(maxY, y);
            ++positioned;
        }
    }
    // Scale and offset that map the boxes onto 90% of the canvas, centred, with one scale for both axes.
    double scale = 1.0, offsetX = 0, offsetY = 0;
    if (positioned > 0)
    {
        const double spanX = maxX - minX, spanY = maxY - minY;
        const double w = gwWidth * 0.9, h = gwHeight * 0.9;
        if (spanX > 0 && spanY > 0)
            scale = std::min(w / spanX, h / spanY);
        else if (spanX > 0)
            scale = w / spanX;
        else if (spanY > 0)
            scale = h / spanY;
        offsetX = (gwWidth - spanX * scale) / 2.0;
        offsetY = (gwHeight - spanY * scale) / 2.0;
    }

    for (const SocNetV::IO::GmlItem &item : graph->items)
    {
        if (!item.isList)
            continue;

        if (item.isKey(QStringLiteral("node")))
        {
            const SocNetV::IO::GmlItem *id = item.find(QStringLiteral("id"));
            if (!id || id->isList || !id->text.contains(onlyDigits))
            {
                errorMessage = tr("Not a proper GML-formatted file. "
                                  "Node id tag at line %1 has non-arithmetic value.")
                                   .arg(id ? id->line : item.line);
                return false;
            }
            ++totalNodes;
            const int number = id->text.toInt(nullptr, 10);

            const SocNetV::IO::GmlItem *labelItem = item.find(QStringLiteral("label"));
            const QString label = (labelItem && !labelItem->isList) ? SocNetV::IO::gmlDecodeString(labelItem->text)
                                                                    : QString::number(number);

            QString shape = initNodeShape;
            QString color = initNodeColor;
            double x = 0, y = 0;
            bool hasPosition = false;
            if (const SocNetV::IO::GmlItem *g = item.find(QStringLiteral("graphics")); g && g->isList)
            {
                hasPosition = gmlNodePosition(*g, &x, &y);
                if (const SocNetV::IO::GmlItem *t = g->find(QStringLiteral("type")); t && !t->isList)
                    shape = gmlShape(t->text, initNodeShape);
                if (const SocNetV::IO::GmlItem *f = g->find(QStringLiteral("fill")); f && !f->isList && QColor(f->text).isValid())
                    color = f->text;
            }

            QPointF position;
            if (hasPosition)
                position = QPointF(offsetX + (x - minX) * scale, offsetY + (y - minY) * scale);
            else
                position = QPointF(rand() % gwWidth, rand() % gwHeight);

            QHash<QString, QString> attributes;
            for (const SocNetV::IO::GmlItem &a : item.items)
                if (!a.isList && !isNodeStructureKey(a.key))
                    attributes.insert(a.key, SocNetV::IO::gmlDecodeString(a.text));

            if (m_parseSink)
            {
                m_parseSink->createNode(number, initNodeSize, color, initNodeNumberColor, initNodeNumberSize, label,
                                        initNodeLabelColor, initNodeLabelSize, position, shape, QString(), false,
                                        attributes);
            }
        }
        else if (item.isKey(QStringLiteral("edge")))
        {
            const SocNetV::IO::GmlItem *src = item.find(QStringLiteral("source"));
            if (!src || src->isList || !src->text.contains(onlyDigits))
            {
                errorMessage = tr("Not a proper GML-formatted file. "
                                  "Edge source tag at line %1 has non-arithmetic value.")
                                   .arg(src ? src->line : item.line);
                return false;
            }
            const SocNetV::IO::GmlItem *tgt = item.find(QStringLiteral("target"));
            if (!tgt || tgt->isList || !tgt->text.contains(onlyDigits))
            {
                errorMessage = tr("Not a proper GML-formatted file. "
                                  "Edge target tag at line %1 has non-arithmetic value.")
                                   .arg(tgt ? tgt->line : item.line);
                return false;
            }
            ++totalLinks;
            const int from = src->text.toInt(nullptr, 10);
            const int to = tgt->text.toInt(nullptr, 10);

            qreal weight = 1.0;
            const SocNetV::IO::GmlItem *w = item.find(QStringLiteral("weight"));
            if (!w)
                w = item.find(QStringLiteral("value"));
            if (w)
            {
                bool ok = false;
                weight = w->isList ? 0.0 : w->text.toDouble(&ok);
                if (!ok)
                {
                    errorMessage = tr("Not a proper GML-formatted file. "
                                      "Edge weight tag at line %1 has an invalid value.")
                                       .arg(w->line);
                    return false;
                }
            }

            const SocNetV::IO::GmlItem *labelItem = item.find(QStringLiteral("label"));
            QString label = (labelItem && !labelItem->isList) ? SocNetV::IO::gmlDecodeString(labelItem->text) : QString();
            if (label.isEmpty())
                label = src->text + "->" + tgt->text;

            QString color = QStringLiteral("black");
            if (const SocNetV::IO::GmlItem *g = item.find(QStringLiteral("graphics")); g && g->isList)
                if (const SocNetV::IO::GmlItem *f = g->find(QStringLiteral("fill")); f && !f->isList && QColor(f->text).isValid())
                    color = f->text;

            QHash<QString, QString> attributes;
            for (const SocNetV::IO::GmlItem &a : item.items)
                if (!a.isList && !isEdgeStructureKey(a.key))
                    attributes.insert(a.key, SocNetV::IO::gmlDecodeString(a.text));

            if (m_parseSink)
            {
                m_parseSink->createEdge(from, to, weight, color, edgeDirType, arrows, bezier, label, false, attributes);
            }
        }
    }

    if (relationsList.size() == 0)
    {
        if (m_parseSink)
        {
            m_parseSink->addNewRelation("unnamed");
        }
    }

    qCDebug(lcParser) << "Finished OK. Returning. Nodes:" << totalNodes << "edges:" << totalLinks << "positioned:" << positioned
                      << "of" << nodeCount;
    return true;
}
