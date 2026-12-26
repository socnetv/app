/**
 * @file open_preview.cpp
 * @brief Implements buildOpenPreview(). Constraint: QtCore only.
 * @copyright
 *   Copyright (C) 2005-2026 by Dimitris B. Kalamaras.
 *   This file is part of SocNetV (Social Network Visualizer).
 * @license
 *   GNU GPL v3 or later. See <http://www.gnu.org/licenses/>.
 */

#include "open_preview.h"

#include "global.h"
#include "text_decode.h"

#include <QRegularExpression>

namespace SocNetV::IO
{

namespace
{

// Mirrors Parser::isComment().
bool isCommentLine(const QString &s)
{
    return s.isEmpty() || s.startsWith(QLatin1Char('#')) || s.startsWith(QLatin1Char('%')) ||
           s.startsWith(QLatin1String("/*")) || s.startsWith(QLatin1String("//"));
}

// The words the parsers reject as belonging to another format.
bool hasReservedWord(const QString &s)
{
    static const QStringList words = {QStringLiteral("vertices"), QStringLiteral("network"), QStringLiteral("graph"),
                                      QStringLiteral("digraph"), QStringLiteral("dl n"), QStringLiteral("list"),
                                      QStringLiteral("graphml"), QStringLiteral("xml")};
    for (const QString &w : words)
        if (s.contains(w, Qt::CaseInsensitive))
            return true;
    return s.compare(QLatin1String("dl"), Qt::CaseInsensitive) == 0;
}

} // namespace

QString previewText(const QString &decoded)
{
    const QStringList lines = decoded.split(QLatin1Char('\n'));
    QStringList out;
    const int n = qMin(int(lines.size()), PreviewMaxTextLines);
    for (int i = 0; i < n; ++i)
    {
        QString line = lines.at(i);
        if (line.endsWith(QLatin1Char('\r')))
            line.chop(1);
        if (line.size() > PreviewMaxLineChars)
            line = line.left(PreviewMaxLineChars) + QStringLiteral("…");
        out << line;
    }
    if (lines.size() > PreviewMaxTextLines)
        out << QStringLiteral("...");
    return out.join(QLatin1Char('\n'));
}

OpenPreview buildOpenPreview(const QString &decoded, int fileType, const QString &delimiter, bool hasLabels, bool sampleCut)
{
    OpenPreview p;
    p.sampleCut = sampleCut;
    p.text = previewText(decoded);

    const bool adjacency = fileType == FileType::ADJACENCY;
    const bool weighted = fileType == FileType::EDGELIST_WEIGHTED;
    const bool simple = fileType == FileType::EDGELIST_SIMPLE;
    const bool twoMode = fileType == FileType::TWOMODE;
    p.tabular = adjacency || weighted || simple || twoMode;
    if (!p.tabular)
        return p;

    const QString delim = delimiter.isEmpty() ? QStringLiteral(" ") : delimiter;

    QStringList lines = decoded.split(QLatin1Char('\n'));
    // A prefix of a longer file ends in the middle of a line.
    if (sampleCut && !lines.isEmpty())
        lines.removeLast();

    int firstColumns = 0;
    int raggedRows = 0;
    int firstRagged = 0;
    int firstRaggedLine = 0;
    int firstRaggedColumns = 0;
    QString firstRaggedHint;
    QString firstRowLine;
    int emptyFieldRows = 0;
    int firstEmptyLine = 0;
    int reservedLine = 0;
    int dataRow = 0;
    int firstContentLine = 0;
    bool labelsLineSeen = false;

    for (int i = 0; i < lines.size(); ++i)
    {
        const int fileLine = i + 1;
        QString rawLine = lines.at(i);
        if (rawLine.endsWith(QLatin1Char('\r')))
            rawLine.chop(1);
        const QString s = rawLine.simplified();

        if (!firstContentLine && !s.isEmpty())
        {
            firstContentLine = fileLine;
            if (adjacency && hasLabels && s.startsWith(QLatin1Char('#')))
            {
                labelsLineSeen = true;
                QString names = rawLine;
                names.remove(QRegularExpression(QStringLiteral("^\\s*#[ ]*")));
                p.labels = splitRow(names, delim);
            }
        }

        if (isCommentLine(s))
            continue;

        if (hasReservedWord(s) && !reservedLine)
            reservedLine = fileLine;

        ++dataRow;
        const QStringList cells = twoMode ? (s.contains(QLatin1Char(',')) ? s.split(QLatin1Char(',')) : s.split(QLatin1Char(' ')))
                                          : splitRow(rawLine, delim);
        const int columns = int(cells.size());

        if (dataRow == 1)
        {
            firstColumns = columns;
            firstRowLine = rawLine;
        }
        else if (columns != firstColumns && (adjacency || twoMode))
        {
            ++raggedRows;
            if (!firstRagged)
            {
                firstRagged = dataRow;
                firstRaggedLine = fileLine;
                firstRaggedColumns = columns;
                firstRaggedHint = delimiterEdgeHint(rawLine, delim);
                if (firstRaggedHint.isEmpty())
                    firstRaggedHint = delimiterEdgeHint(firstRowLine, delim);
            }
        }

        if (weighted && columns != 3)
        {
            ++raggedRows;
            if (!firstRagged)
            {
                firstRagged = dataRow;
                firstRaggedLine = fileLine;
                firstRaggedColumns = columns;
                firstRaggedHint = delimiterEdgeHint(rawLine, delim);
                if (firstRaggedHint.isEmpty())
                    firstRaggedHint = delimiterEdgeHint(firstRowLine, delim);
            }
        }
        else if (simple && columns < 2)
        {
            ++raggedRows;
            if (!firstRagged)
            {
                firstRagged = dataRow;
                firstRaggedLine = fileLine;
                firstRaggedColumns = columns;
                firstRaggedHint = delimiterEdgeHint(rawLine, delim);
                if (firstRaggedHint.isEmpty())
                    firstRaggedHint = delimiterEdgeHint(firstRowLine, delim);
            }
        }

        bool empty = false;
        for (const QString &c : cells)
            if (c.isEmpty())
                empty = true;
        if (empty)
        {
            ++emptyFieldRows;
            if (!firstEmptyLine)
                firstEmptyLine = fileLine;
        }

        if (p.rows.size() < PreviewMaxRows)
        {
            QStringList shown = cells;
            if (shown.size() > PreviewMaxColumns)
            {
                shown = shown.mid(0, PreviewMaxColumns);
                p.columnsCut = true;
            }
            p.rows << shown;
            p.rowLines << fileLine;
        }
        else
            p.rowsCut = true;
    }

    p.dataRows = dataRow;
    p.columns = firstColumns;

    if (dataRow == 0)
    {
        p.warnings << QStringLiteral("No data rows found.");
        return p;
    }

    // What the parsers refuse (adjacency, weighted and simple lists): a reserved word, rows of another length
    // (matrix, weighted list), an empty field. A square matrix is checked below.
    if (reservedLine || (raggedRows && (adjacency || weighted)) || (emptyFieldRows && (adjacency || weighted || simple)))
        p.certainFailure = true;

    if (reservedLine)
        p.warnings << QStringLiteral("Line %1 holds a word reserved by another format (graph, list, vertices, network, DL, xml): "
                                     "the parser will refuse the file.")
                          .arg(reservedLine);

    if (raggedRows)
    {
        if (weighted)
            p.warnings << QStringLiteral("Row %1 (line %2) has %3 columns, not 3 (source, target, weight)%4.")
                              .arg(firstRagged).arg(firstRaggedLine).arg(firstRaggedColumns)
                              .arg(raggedRows > 1 ? QStringLiteral("; %1 rows in all").arg(raggedRows) : QString()) + firstRaggedHint;
        else if (simple)
            p.warnings << QStringLiteral("Row %1 (line %2) has %3 column, fewer than 2 (source, target)%4.")
                              .arg(firstRagged).arg(firstRaggedLine).arg(firstRaggedColumns)
                              .arg(raggedRows > 1 ? QStringLiteral("; %1 rows in all").arg(raggedRows) : QString()) + firstRaggedHint;
        else
            p.warnings << QStringLiteral("Row %1 (line %2) has %3 columns, row 1 has %4: not a rectangular table%5.")
                              .arg(firstRagged).arg(firstRaggedLine).arg(firstRaggedColumns).arg(firstColumns)
                              .arg(raggedRows > 1 ? QStringLiteral("; %1 rows in all").arg(raggedRows) : QString()) + firstRaggedHint;
    }

    if (emptyFieldRows)
        p.warnings << QStringLiteral("Line %1 has empty fields (two delimiters in a row, or one at an end)%2.")
                          .arg(firstEmptyLine)
                          .arg(emptyFieldRows > 1 ? QStringLiteral("; %1 rows in all").arg(emptyFieldRows) : QString());

    if (adjacency)
    {
        if (!raggedRows && !sampleCut && firstColumns != dataRow)
        {
            p.certainFailure = true;
            p.warnings << QStringLiteral("%1 rows but %2 columns: not a square matrix.").arg(dataRow).arg(firstColumns);
        }
        if (hasLabels && !labelsLineSeen)
            p.warnings << QStringLiteral("Labels were requested, but the first line is not a # comment holding them.");
        else if (hasLabels && p.labels.size() != firstColumns)
            p.warnings << QStringLiteral("The labels line has %1 names, the matrix has %2 columns.").arg(p.labels.size()).arg(firstColumns);
    }

    return p;
}

} // namespace SocNetV::IO
