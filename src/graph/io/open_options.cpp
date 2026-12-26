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
#include "text_decode.h"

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
    else if (t == QLatin1String("tab"))
        *delimiter = QStringLiteral("\t");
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
    return QStringLiteral("space (space or tab), tab, comma, semicolon, pipe, or the delimiter text itself");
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

bool openRequestFromArguments(const QStringList &files, const OpenArguments &a, OpenRequest *request, QString *error)
{
    OpenRequest r;
    r.files = files;
    const auto fail = [error](const QString &text)
    {
        *error = text;
        return false;
    };

    if (!a.encoding.isNull() && !isKnownTextEncoding(a.encoding))
        return fail(QStringLiteral("--encoding: unknown encoding '%1'").arg(a.encoding));
    r.encoding = a.encoding;

    const bool gdeltGiven = !a.gdeltEntity.isNull() || !a.gdeltMinWeight.isNull() || !a.gdeltMaxEntities.isNull() ||
                            !a.gdeltActors.isNull() || !a.gdeltWeight.isNull() || !a.gdeltEventClass.isNull() ||
                            a.gdeltColorByTone || a.gdeltRootOnly || a.gdeltUndirected || a.gdeltColorByGoldstein;
    const bool optionsGiven = !a.delimiter.isNull() || !a.labels.isNull() || !a.twoMode.isNull() || gdeltGiven;

    if (a.format.isNull())
    {
        if (optionsGiven)
            return fail(QStringLiteral("--delimiter, --labels, --two-mode and the --gdelt-* options need --format (one of: %1)")
                            .arg(validFormatArguments()));
        *request = r;
        return true;
    }

    FormatArgument format;
    if (!formatFromArgument(a.format, &format))
        return fail(QStringLiteral("--format: '%1' is not valid; use one of: %2").arg(a.format, validFormatArguments()));
    if (files.isEmpty())
        return fail(QStringLiteral("--format needs a network file to open"));
    r.direct = true;
    r.autoDetect = format.autoDetect;
    r.fileType = format.fileType;

    if (!a.delimiter.isNull() && !delimiterFromName(a.delimiter, &r.delimiter))
        return fail(QStringLiteral("--delimiter: empty; use one of: %1").arg(validDelimiterNames()));
    if (!a.labels.isNull())
    {
        const QString t = a.labels.trimmed().toLower();
        if (t == QLatin1String("1") || t == QLatin1String("yes") || t == QLatin1String("true"))
            r.labels = 1;
        else if (t == QLatin1String("0") || t == QLatin1String("no") || t == QLatin1String("false"))
            r.labels = 0;
        else
            return fail(QStringLiteral("--labels: '%1' is not valid; use 0 or 1").arg(a.labels));
    }
    if (!a.twoMode.isNull() && !twoModeFromName(a.twoMode, &r.twoMode))
        return fail(QStringLiteral("--two-mode: '%1' is not valid; use one of: %2").arg(a.twoMode, validTwoModeNames()));

    bool ok = true;
    if (!a.gdeltEntity.isNull() && !GdeltGkg::entityTypeFromString(a.gdeltEntity, &r.gdelt.entity))
        return fail(QStringLiteral("--gdelt-entity: '%1' is not valid; use persons, organizations, themes or locations").arg(a.gdeltEntity));
    if (!a.gdeltMinWeight.isNull())
    {
        const int minWeight = a.gdeltMinWeight.toInt(&ok);
        if (!ok || minWeight < 1)
            return fail(QStringLiteral("--gdelt-min-weight: '%1' is not valid; use a whole number of 1 or more").arg(a.gdeltMinWeight));
        r.gdelt.minEdgeWeight = minWeight;
        r.gdeltEvents.minEdgeWeight = minWeight;
    }
    if (!a.gdeltMaxEntities.isNull())
    {
        const int maxEntities = a.gdeltMaxEntities.toInt(&ok);
        if (!ok || maxEntities < 0)
            return fail(QStringLiteral("--gdelt-max-entities: '%1' is not valid; use a whole number of 0 or more").arg(a.gdeltMaxEntities));
        r.gdelt.maxEntitiesPerArticle = maxEntities;
    }
    if (!a.gdeltActors.isNull() && !GdeltEvents::actorLevelFromString(a.gdeltActors, &r.gdeltEvents.actors))
        return fail(QStringLiteral("--gdelt-actors: '%1' is not valid; use full or country").arg(a.gdeltActors));
    if (!a.gdeltWeight.isNull() && !GdeltEvents::weightModeFromString(a.gdeltWeight, &r.gdeltEvents.weight))
        return fail(QStringLiteral("--gdelt-weight: '%1' is not valid; use events or goldstein").arg(a.gdeltWeight));
    if (!a.gdeltEventClass.isNull() && !GdeltEvents::eventClassFromString(a.gdeltEventClass, &r.gdeltEvents.eventClass))
        return fail(QStringLiteral("--gdelt-event-class: '%1' is not valid; use all, cooperation or conflict").arg(a.gdeltEventClass));
    r.gdelt.colorByTone = a.gdeltColorByTone;
    r.gdeltEvents.rootOnly = a.gdeltRootOnly;
    r.gdeltEvents.directed = !a.gdeltUndirected;
    r.gdeltEvents.colorByGoldstein = a.gdeltColorByGoldstein;
    r.gdeltOptionsGiven = gdeltGiven;

    *request = r;
    return true;
}

} // namespace SocNetV::IO
