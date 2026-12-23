/**
 * @file open_options.cpp
 * @brief Implements the command-line vocabulary for opening a network (WS8). Constraint: QtCore only.
 * @copyright
 *   Copyright (C) 2005-2026 by Dimitris B. Kalamaras.
 *   This file is part of SocNetV (Social Network Visualizer).
 * @license
 *   GNU GPL v3 or later. See <http://www.gnu.org/licenses/>.
 */

#include "open_options.h"

#include "format_registry.h"

namespace SocNetV::IO
{

bool formatFromArgument(const QString &text, FormatArgument *out)
{
    const QString t = text.trimmed().toLower();
    if (t.isEmpty())
        return false;
    if (t == QLatin1String("auto"))
    {
        out->autoDetect = true;
        out->fileType = -1;
        return true;
    }
    for (const FormatInfo &info : fileFormats())
    {
        if (!info.canImport)
            continue;
        if (t == info.id || t == QString::number(info.fileType))
        {
            out->autoDetect = false;
            out->fileType = info.fileType;
            return true;
        }
    }
    return false;
}

QString validFormatArguments()
{
    QStringList ids;
    QStringList numbers;
    for (const FormatInfo &info : fileFormats())
    {
        if (!info.canImport)
            continue;
        ids << info.id;
        numbers << QString::number(info.fileType);
    }
    return QStringLiteral("auto, %1 (or the number %2)").arg(ids.join(QStringLiteral(", ")), numbers.join(QStringLiteral(", ")));
}

bool delimiterFromName(const QString &text, QString *delimiter)
{
    if (text.isEmpty())
        return false;
    const QString t = text.toLower();
    if (t == QLatin1String("space"))
        *delimiter = QStringLiteral(" ");
    else if (t == QLatin1String("comma"))
        *delimiter = QStringLiteral(",");
    else if (t == QLatin1String("semicolon"))
        *delimiter = QStringLiteral(";");
    else if (t == QLatin1String("pipe"))
        *delimiter = QStringLiteral("|");
    else
        *delimiter = text;
    return true;
}

QString validDelimiterNames()
{
    return QStringLiteral("space (space or tab), comma, semicolon, pipe, or the delimiter text itself");
}

bool twoModeFromName(const QString &text, int *mode)
{
    const QString t = text.trimmed().toLower();
    if (t == QLatin1String("bipartite") || t == QLatin1String("1"))
        *mode = 1;
    else if (t == QLatin1String("person") || t == QLatin1String("2"))
        *mode = 2;
    else if (t == QLatin1String("event") || t == QLatin1String("3"))
        *mode = 3;
    else
        return false;
    return true;
}

QString validTwoModeNames()
{
    return QStringLiteral("bipartite (1), person (2), event (3)");
}

} // namespace SocNetV::IO
