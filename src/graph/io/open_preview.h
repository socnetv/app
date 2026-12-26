/**
 * @file open_preview.h
 * @brief What the Open network dialog shows of a file before it is loaded: the rows as the parser will
 *        split them, and the warnings (WS8). Constraint: QtCore only, no widgets.
 * @author Dimitris B. Kalamaras
 * @copyright
 *   Copyright (C) 2005-2026 by Dimitris B. Kalamaras.
 *   This file is part of SocNetV (Social Network Visualizer).
 * @license
 *   GNU GPL v3 or later. See <http://www.gnu.org/licenses/>.
 * @see https://socnetv.org
 */

#pragma once

#include <QList>
#include <QString>
#include <QStringList>

namespace SocNetV::IO
{

/// Limits of the preview (G5): the table shows at most this many rows and columns, the text this many
/// lines, each cut at this many characters.
constexpr int PreviewMaxRows = 50;
constexpr int PreviewMaxColumns = 30;
constexpr int PreviewMaxTextLines = 200;
constexpr int PreviewMaxLineChars = 300;

/**
 * @brief The preview of a decoded file sample.
 */
struct OpenPreview
{
    bool tabular = false;            ///< adjacency, edge lists and two-mode: `rows` is filled
    QList<QStringList> rows;         ///< data rows as the parser splits them, comments skipped; at most PreviewMaxRows, each at most PreviewMaxColumns
    QList<int> rowLines;             ///< the 1-based file line of each row in `rows`
    QStringList labels;              ///< node labels of an adjacency matrix, from the first line, if requested and present
    int dataRows = 0;                ///< data rows in the sample (not capped)
    int columns = 0;                 ///< columns of the first data row
    bool rowsCut = false;            ///< more data rows than are in `rows`
    bool columnsCut = false;         ///< a row has more columns than are in `rows`
    bool sampleCut = false;          ///< the file is longer than the sample: counts may grow
    QStringList warnings;            ///< one line each, for the warning area
    bool certainFailure = false;     ///< a warning is not a guess: the parser refuses this content as the chosen format
    QString text;                    ///< the sample as text: at most PreviewMaxTextLines lines, each cut, ending in "..." if more
};

/**
 * @brief Builds the preview of a decoded sample.
 *
 * Rows are split as the parser splits them: each line is simplified (a tab is a space, runs of white
 * space collapse; issue #315) and split on the delimiter. A two-mode sociomatrix is split on a comma if
 * the row has one, else on a space; its delimiter is ignored. Lines starting with #, %, // or a block
 * comment opener are comments.
 *
 * Warnings: rows with another number of columns than the first, a matrix that is not square, a labels
 * line that is missing or has the wrong number of names, rows of a weighted list that do not have 3
 * columns, rows of a simple list with fewer than 2, empty fields, and lines that hold a word reserved by
 * another format. Checks that need the whole file are skipped while `sampleCut` is true. A valid file
 * gives no warning.
 *
 * `certainFailure` is set for the warnings that the parser enforces as refusals: a reserved word, rows of
 * another length in a matrix or a weighted list, an empty field in a matrix or an edge list, and a matrix
 * that is not square (when the whole file is in the sample). The Open dialog disables Open on it.
 *
 * Rows are split with splitRow(), as the parsers do, so a tab delimiter shows empty cells as columns.
 * A column-count warning on a row that starts or ends with the delimiter adds a hint that the delimiter
 * adds an empty field (#302).
 *
 * @param decoded   the text of the file, or of its first bytes
 * @param fileType  a FileType; only adjacency, both edge lists and two-mode are tabular
 * @param delimiter the delimiter string the parser takes; empty means a space
 * @param hasLabels adjacency: the first line holds the node labels
 * @param sampleCut the text is a prefix of a longer file
 */
OpenPreview buildOpenPreview(const QString &decoded, int fileType, const QString &delimiter, bool hasLabels, bool sampleCut);

/// The text of a sample for the text view: at most PreviewMaxTextLines lines, each cut at
/// PreviewMaxLineChars characters, ending in a line "..." if lines were left out.
QString previewText(const QString &decoded);

} // namespace SocNetV::IO
