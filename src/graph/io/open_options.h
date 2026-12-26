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

#include "gdelt/gdelt_events.h"
#include "gdelt/gdelt_gkg.h"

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
 *        tab; the parsers read it as a space), "tab" (one tab; empty fields are kept), "comma",
 *        "semicolon", "pipe", case-insensitive; any other non-empty text is the delimiter itself.
 * @return false only for an empty argument.
 */
bool delimiterFromName(const QString &text, QString *delimiter);

/// The named delimiters, for the error text: "space, tab, comma, semicolon, pipe, or the delimiter itself".
QString validDelimiterNames();

/**
 * @brief Reads a --two-mode argument: "bipartite" or 1, "person" or 2, "event" or 3, case-insensitive.
 * @return false if the text is none of them; then @p mode is unchanged.
 */
bool twoModeFromName(const QString &text, int *mode);

/// The values twoModeFromName() accepts, for the error text.
QString validTwoModeNames();

/**
 * @brief The raw text of the command-line options that open a network (`--format`, `--encoding`,
 *        `--delimiter`, `--labels`, `--two-mode`, `--gdelt-*`). A null QString means the option was not given.
 */
struct OpenArguments
{
    QString format;
    QString encoding;
    QString delimiter;
    QString labels;
    QString twoMode;
    QString gdeltEntity;
    QString gdeltMinWeight;
    QString gdeltMaxEntities;
    QString gdeltActors;
    QString gdeltWeight;
    QString gdeltEventClass;
    bool gdeltColorByTone = false;
    bool gdeltRootOnly = false;
    bool gdeltUndirected = false;
    bool gdeltColorByGoldstein = false;
};

/**
 * @brief A request to open one network, as made by the command line: the files and the choices that
 *        were given. Anything left empty (or -1) is filled from detection when the file is opened.
 */
struct OpenRequest
{
    QStringList files;         ///< the first is the main file; a GDELT format reads all of them into one network
    bool direct = false;       ///< --format was given: open without any dialog
    bool autoDetect = false;   ///< --format auto: take the format from detection
    int fileType = -1;         ///< the FileType, when direct and not autoDetect
    QString encoding;          ///< empty: detect
    QString delimiter;         ///< empty: detect (a certain delimiter), else space or tab
    int twoMode = 0;           ///< 0: bipartite
    int labels = -1;           ///< -1: detect; 0 or 1
    GdeltGkg::Options gdelt;             ///< GKG options, when given
    GdeltEvents::Options gdeltEvents;    ///< event options, when given
    bool gdeltOptionsGiven = false;      ///< any --gdelt-* option was given
};

/**
 * @brief Checks the command-line options that open a network and builds the request.
 *
 * Rules: `--format` needs a file; `--delimiter`, `--labels`, `--two-mode` and the `--gdelt-*` options
 * need `--format`; `--encoding` alone is valid (it only presets the encoding); every value must be valid.
 *
 * @param error on failure, one line with the offending option and its valid values
 * @return false if an option or value is invalid; then @p request is unchanged.
 */
bool openRequestFromArguments(const QStringList &files, const OpenArguments &arguments, OpenRequest *request, QString *error);

} // namespace SocNetV::IO
