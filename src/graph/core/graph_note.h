/**
 * @file graph_note.h
 * @brief Declares GraphNote, a free-floating text note of a network (#22).
 * @author Dimitris B. Kalamaras
 * @copyright
 *   Copyright (C) 2005-2026 by Dimitris B. Kalamaras.
 *   This file is part of SocNetV (Social Network Visualizer).
 * @license
 *   GNU GPL v3 or later. See <http://www.gnu.org/licenses/>.
 * @see https://socnetv.org
 */

#pragma once

#include <QPointF>
#include <QString>

/**
 * @brief A piece of text placed anywhere on the canvas: a title, a remark about a region of the network.
 *
 * A note is not a node and not an edge. It is kept in Graph::m_notes, apart from the vertices, so no
 * measure, count or layout ever sees it. Its position is in canvas coordinates, as a vertex position is.
 */
struct GraphNote
{
    int id = 0;                          ///< unique within the network; never reused until the network is cleared
    QString text;                        ///< one or more lines
    QPointF pos;                         ///< top-left corner of the text, in canvas coordinates
    int fontSize = 14;                   ///< in points
    QString color = QStringLiteral("#000000"); ///< text color, "#rrggbb"
};
