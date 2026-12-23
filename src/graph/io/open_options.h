/**
 * @file open_options.h
 * @brief The choices that turn a file path into a loaded network (WS8): format, encoding and the
 *        per-format options. Constraint: QtCore only, no widgets.
 * @author Dimitris B. Kalamaras
 * @copyright
 *   Copyright (C) 2005-2026 by Dimitris B. Kalamaras.
 *   This file is part of SocNetV (Social Network Visualizer).
 * @license
 *   GNU GPL v3 or later. See <http://www.gnu.org/licenses/>.
 * @see https://socnetv.org
 */

#pragma once

#include <QString>

namespace SocNetV::IO
{

/**
 * @brief Everything Graph::loadFile() needs besides the file name.
 *
 * Filled by the Open network dialog, by the command-line options, or by a caller that wants the
 * defaults (Recreate data set).
 */
struct OpenChoices
{
    QString codecName = QStringLiteral("UTF-8"); ///< Text encoding, a name from availableTextEncodings().
    int fileFormat = -1;                         ///< A FileType number; -1 is not yet known.
    QString delimiter;                           ///< Column delimiter, for adjacency and edge lists; empty means space or tab.
    int twoMode = 0;                             ///< Two-mode import: 1 bipartite, 2 person network, 3 event network; 0 for other formats.
    bool hasLabels = false;                      ///< Adjacency: node labels on the first (comment) line.
};

} // namespace SocNetV::IO
