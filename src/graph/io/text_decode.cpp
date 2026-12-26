/**
 * @file text_decode.cpp
 * @brief Implements decodeText(), availableTextEncodings() and the row splitting of the table parsers. Constraint: no widgets.
 * @copyright
 *   Copyright (C) 2005-2026 by Dimitris B. Kalamaras.
 *   This file is part of SocNetV (Social Network Visualizer).
 * @license
 *   GNU GPL v3 or later. See <http://www.gnu.org/licenses/>.
 */

#include "text_decode.h"

#include <QCoreApplication>
#include <QMap>
#include <QRegularExpression>
#include <QTextCodec>

namespace SocNetV::IO
{

QString decodeText(const QByteArray &rawData, const QString &codecName, bool *known)
{
    QTextCodec *codec = codecName.isEmpty() ? nullptr : QTextCodec::codecForName(codecName.toLatin1());
    if (known)
        *known = codec != nullptr;
    if (!codec)
        codec = QTextCodec::codecForName("UTF-8");
    return codec->toUnicode(rawData);
}

bool isKnownTextEncoding(const QString &codecName)
{
    return !codecName.isEmpty() && QTextCodec::codecForName(codecName.toLatin1()) != nullptr;
}

QStringList availableTextEncodings()
{
    static const QRegularExpression iso8859(QStringLiteral("ISO[- ]8859-([0-9]+).*"));
    QMap<QString, QString> sorted;
    const QList<int> mibs = QTextCodec::availableMibs();
    for (int mib : mibs)
    {
        const QTextCodec *codec = QTextCodec::codecForMib(mib);
        if (!codec)
            continue;
        const QString name = QString::fromLatin1(codec->name());
        QString key = name.toUpper();
        const QRegularExpressionMatch match = iso8859.match(key);
        int rank = 5;
        if (key.startsWith(QLatin1String("UTF-8")))
            rank = 1;
        else if (key.startsWith(QLatin1String("UTF-16")))
            rank = 2;
        else if (match.hasMatch())
            rank = match.captured(1).size() == 1 ? 3 : 4;
        sorted.insert(QString(QChar(u'0' + rank)) + key, name);
    }
    return sorted.values();
}

/**
 * Splits one row of an adjacency matrix or edge list into its fields.
 *
 * The delimiter " " (or an empty one) means "space or tab": runs of whitespace separate fields, so the
 * row never has an empty field. A tab, or any delimiter that contains one, splits the row as it is and
 * keeps empty fields ("a<TAB><TAB>b" has three fields; #315). Any other delimiter splits the row after
 * its whitespace is simplified, so comma, semicolon and pipe files read as they always did.
 *
 * @param rawLine   the row, without its line ending
 * @param delimiter the column delimiter
 * @return the fields of the row
 */
QStringList splitRow(const QString &rawLine, const QString &delimiter)
{
    if (delimiter.isEmpty() || delimiter == QLatin1String(" "))
        return rawLine.simplified().split(QLatin1Char(' '));
    if (delimiterKeepsEmptyFields(delimiter))
        return rawLine.split(delimiter);
    return rawLine.simplified().split(delimiter);
}

/**
 * Tells whether the delimiter keeps empty fields apart, that is whether it contains a tab. Rows split
 * on such a delimiter are not simplified, since that would turn the tabs into spaces.
 *
 * @param delimiter the column delimiter
 * @return true if the delimiter contains a tab
 */
bool delimiterKeepsEmptyFields(const QString &delimiter)
{
    return delimiter.contains(QLatin1Char('\t'));
}

/**
 * Finds the first empty field of a row.
 *
 * @param fields the fields splitRow() returned
 * @return the position of the first empty field, counted from 1, or 0 if no field is empty
 */
int firstEmptyField(const QStringList &fields)
{
    for (int i = 0; i < fields.size(); ++i)
        if (fields.at(i).isEmpty())
            return i + 1;
    return 0;
}

/**
 * Builds the hint that a wrong-field-count error appends when the row starts or ends with the
 * delimiter, which adds an empty field (#302). Runs of spaces or tabs are simplified away, so the
 * hint is never given for the "space or tab" delimiter.
 *
 * @param rawLine   the row, without its line ending
 * @param delimiter the column delimiter
 * @return the hint, with a leading space, or an empty string if the row neither starts nor ends with the delimiter
 */
QString delimiterEdgeHint(const QString &rawLine, const QString &delimiter)
{
    if (delimiter.isEmpty() || delimiter == QLatin1String(" "))
        return QString();
    const QString row = delimiterKeepsEmptyFields(delimiter) ? rawLine : rawLine.simplified();
    if (!row.startsWith(delimiter) && !row.endsWith(delimiter))
        return QString();
    return QCoreApplication::translate("SocNetV::IO", " A delimiter at the start or the end of a row adds an empty field. "
                                                      "Check that every row has one, or none.");
}

} // namespace SocNetV::IO
