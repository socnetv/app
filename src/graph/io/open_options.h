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
#include <QStringList>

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

/**
 * @brief What a --format argument asked for: a detection, or a registry format.
 */
struct FormatArgument
{
    bool autoDetect = false; ///< "auto": detect the format from the content
    int fileType = -1;       ///< the FileType, when not autoDetect
};

/**
 * @brief Reads a --format argument: "auto", a registry id ("edgelist_weighted") or the FileType number
 *        `socnetv-cli -f` takes ("7"), case-insensitive. Only formats a parser exists for are valid.
 * @return false if the text names none of them; then @p out is unchanged.
 */
bool formatFromArgument(const QString &text, FormatArgument *out);

/// The values formatFromArgument() accepts, for the error text: "auto, graphml, pajek, ... (or 1 to 11)".
QString validFormatArguments();

/**
 * @brief Reads a --delimiter argument into the delimiter string the parsers take: "space" (space or
 *        tab; the parsers read it as a space), "comma", "semicolon", "pipe", case-insensitive; any other
 *        non-empty text is the delimiter itself.
 * @return false only for an empty argument.
 */
bool delimiterFromName(const QString &text, QString *delimiter);

/// The named delimiters, for the error text: "space, comma, semicolon, pipe, or the delimiter itself".
QString validDelimiterNames();

/**
 * @brief Reads a --two-mode argument: "bipartite" or 1, "person" or 2, "event" or 3, case-insensitive.
 * @return false if the text is none of them; then @p mode is unchanged.
 */
bool twoModeFromName(const QString &text, int *mode);

/// The values twoModeFromName() accepts, for the error text.
QString validTwoModeNames();

} // namespace SocNetV::IO
