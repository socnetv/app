/**
 * @file format_registry.cpp
 * @brief Implements the registry of network file formats (WS8).
 * @author Dimitris B. Kalamaras
 * @copyright
 *   Copyright (C) 2005-2026 by Dimitris B. Kalamaras.
 *   This file is part of SocNetV (Social Network Visualizer).
 * @license
 *   GNU GPL v3 or later. See <http://www.gnu.org/licenses/>.
 * @see https://socnetv.org
 */

#include "format_registry.h"

#include <algorithm>

#include "global.h"

namespace SocNetV::IO
{

namespace
{

QList<FormatInfo> buildRegistry()
{
    QList<FormatInfo> list;

    // Import and export lists below are copied from the file dialogs: Import menu entries
    // (the former slotNetworkFileChoose), Export and Save entries (mainwindow_network_import_export.cpp,
    // mainwindow_network_file.cpp), and the status names (slotNetworkFileLoaded).

    FormatInfo graphml;
    graphml.fileType = FileType::GRAPHML;
    graphml.id = QStringLiteral("graphml");
    graphml.filterName = graphml.exportFilterName = graphml.statusName = QStringLiteral("GraphML");
    graphml.importExtensions = {QStringLiteral("graphml"), QStringLiteral("xml")};
    graphml.exportExtensions = graphml.importExtensions;
    graphml.defaultForExtensions = graphml.importExtensions;
    graphml.defaultExportExtension = QStringLiteral("graphml");
    graphml.canImport = graphml.canExport = true;
    graphml.preservesCustomAttributes = true;
    list << graphml;

    FormatInfo pajek;
    pajek.fileType = FileType::PAJEK;
    pajek.id = QStringLiteral("pajek");
    pajek.filterName = pajek.exportFilterName = pajek.statusName = QStringLiteral("Pajek");
    pajek.importExtensions = {QStringLiteral("net"), QStringLiteral("paj"), QStringLiteral("pajek")};
    pajek.exportExtensions = {QStringLiteral("paj"), QStringLiteral("net"), QStringLiteral("pajek")};
    pajek.defaultForExtensions = pajek.importExtensions;
    pajek.defaultExportExtension = QStringLiteral("paj");
    pajek.canImport = pajek.canExport = true;
    list << pajek;

    FormatInfo adjacency;
    adjacency.fileType = FileType::ADJACENCY;
    adjacency.id = QStringLiteral("adjacency");
    adjacency.filterName = adjacency.exportFilterName = adjacency.statusName = QStringLiteral("Adjacency");
    adjacency.importExtensions = {QStringLiteral("csv"), QStringLiteral("sm"), QStringLiteral("adj"),
                                  QStringLiteral("txt")};
    // ".net" is not offered: it is Pajek's extension and a file saved under it would reopen as Pajek.
    adjacency.exportExtensions = {QStringLiteral("csv"), QStringLiteral("txt"), QStringLiteral("adj"),
                                  QStringLiteral("sm")};
    adjacency.defaultExportExtension = QStringLiteral("csv");
    adjacency.defaultForExtensions = adjacency.importExtensions;
    adjacency.canImport = adjacency.canExport = true;
    adjacency.singleRelationOnly = true;
    list << adjacency;

    FormatInfo graphviz;
    graphviz.fileType = FileType::GRAPHVIZ;
    graphviz.id = QStringLiteral("graphviz");
    graphviz.filterName = graphviz.statusName = QStringLiteral("GraphViz");
    graphviz.exportFilterName = QStringLiteral("GraphViz DOT");
    graphviz.importExtensions = {QStringLiteral("dot")};
    graphviz.exportExtensions = graphviz.importExtensions;
    graphviz.defaultForExtensions = graphviz.importExtensions;
    graphviz.defaultExportExtension = QStringLiteral("dot");
    graphviz.canImport = graphviz.canExport = true;
    graphviz.singleRelationOnly = true;
    graphviz.preservesCustomAttributes = true;
    list << graphviz;

    FormatInfo ucinet;
    ucinet.fileType = FileType::UCINET;
    ucinet.id = QStringLiteral("ucinet");
    ucinet.filterName = ucinet.statusName = QStringLiteral("UCINET");
    ucinet.exportFilterName = QStringLiteral("UCINET DL");
    ucinet.importExtensions = {QStringLiteral("dl"), QStringLiteral("dat")};
    ucinet.exportExtensions = ucinet.importExtensions;
    ucinet.defaultForExtensions = ucinet.importExtensions;
    ucinet.defaultExportExtension = QStringLiteral("dl");
    ucinet.canImport = ucinet.canExport = true;
    list << ucinet;

    // The per-format Import dialog lists only "gml"; the all-formats dialog also lists "xml".
    FormatInfo gml;
    gml.fileType = FileType::GML;
    gml.id = QStringLiteral("gml");
    gml.filterName = gml.exportFilterName = gml.statusName = QStringLiteral("GML");
    gml.importExtensions = {QStringLiteral("gml")};
    gml.defaultForExtensions = gml.importExtensions;
    gml.exportExtensions = {QStringLiteral("gml")};
    gml.defaultExportExtension = QStringLiteral("gml");
    gml.canImport = gml.canExport = true;
    gml.singleRelationOnly = true;
    gml.preservesCustomAttributes = true; // as plain `name "value"` pairs, since #8
    list << gml;

    FormatInfo weighted;
    weighted.fileType = FileType::EDGELIST_WEIGHTED;
    weighted.id = QStringLiteral("edgelist_weighted");
    weighted.filterName = weighted.exportFilterName = QStringLiteral("Weighted Edge List");
    weighted.statusName = QStringLiteral("Weighted list");
    weighted.importExtensions = {QStringLiteral("txt"), QStringLiteral("list"), QStringLiteral("edgelist"),
                                 QStringLiteral("lst"), QStringLiteral("wlst")};
    weighted.otherExtensions = {QStringLiteral("wlist")};
    weighted.defaultForExtensions = {QStringLiteral("wlst"), QStringLiteral("wlist")};
    weighted.exportExtensions = {QStringLiteral("wlst"), QStringLiteral("csv"), QStringLiteral("txt")};
    weighted.defaultExportExtension = QStringLiteral("wlst");
    weighted.canImport = weighted.canExport = true;
    weighted.singleRelationOnly = true;
    list << weighted;

    FormatInfo simple;
    simple.fileType = FileType::EDGELIST_SIMPLE;
    simple.id = QStringLiteral("edgelist_simple");
    simple.filterName = simple.exportFilterName = QStringLiteral("Simple Edge List");
    simple.statusName = QStringLiteral("Simple list");
    simple.importExtensions = {QStringLiteral("txt"), QStringLiteral("list"), QStringLiteral("edgelist"),
                               QStringLiteral("lst")};
    simple.exportExtensions = {QStringLiteral("lst"), QStringLiteral("csv"), QStringLiteral("txt")};
    simple.defaultForExtensions = {QStringLiteral("lst"), QStringLiteral("list")};
    simple.defaultExportExtension = QStringLiteral("lst");
    simple.canImport = simple.canExport = true;
    simple.singleRelationOnly = true;
    list << simple;

    // Import-only on purpose. A two-mode sociomatrix is a rectangular persons x events matrix, and the
    // import builds a bipartite network, a person network or an event network from it; the last two
    // are projections that cannot be turned back. The graph has no bipartite model yet (#282), so no
    // network can be written as the matrix without guessing which nodes are the rows.
    FormatInfo twomode;
    twomode.fileType = FileType::TWOMODE;
    twomode.id = QStringLiteral("twomode");
    twomode.filterName = twomode.exportFilterName = QStringLiteral("Two-Mode Sociomatrix");
    twomode.statusName = QStringLiteral("Two-mode affiliation");
    twomode.importExtensions = {QStringLiteral("2sm"), QStringLiteral("aff")};
    twomode.defaultForExtensions = twomode.importExtensions;
    twomode.canImport = true;
    list << twomode;

    FormatInfo gdeltGkg;
    gdeltGkg.fileType = FileType::GDELT_GKG;
    gdeltGkg.id = QStringLiteral("gdelt_gkg");
    gdeltGkg.filterName = gdeltGkg.exportFilterName = gdeltGkg.statusName = QStringLiteral("GDELT GKG");
    gdeltGkg.importExtensions = {QStringLiteral("gkg.csv"), QStringLiteral("gkg.csv.zip")};
    gdeltGkg.canImport = true;
    gdeltGkg.viaFileDialog = false;
    list << gdeltGkg;

    FormatInfo gdeltEvents;
    gdeltEvents.fileType = FileType::GDELT_EVENTS;
    gdeltEvents.id = QStringLiteral("gdelt_events");
    gdeltEvents.filterName = gdeltEvents.exportFilterName = QStringLiteral("GDELT events");
    gdeltEvents.statusName = QStringLiteral("GDELT events");
    gdeltEvents.importExtensions = {QStringLiteral("export.csv"), QStringLiteral("export.csv.zip")};
    gdeltEvents.canImport = true;
    gdeltEvents.viaFileDialog = false;
    list << gdeltEvents;

    return list;
}

} // namespace

const QList<FormatInfo> &fileFormats()
{
    static const QList<FormatInfo> registry = buildRegistry();
    return registry;
}

const FormatInfo *fileFormatInfo(int fileType)
{
    for (const FormatInfo &info : fileFormats())
    {
        if (info.fileType == fileType)
            return &info;
    }
    return nullptr;
}

QList<int> fileFormatsForFileName(const QString &fileName)
{
    const QString name = fileName.toLower();

    // The longest matching extension wins, so "x.gkg.csv" is a GKG file, not an Adjacency ".csv".
    int bestLength = 0;
    QList<int> best;
    for (const FormatInfo &info : fileFormats())
    {
        int longest = 0;
        for (const QStringList *group : {&info.importExtensions, &info.otherExtensions})
        {
            for (const QString &ext : *group)
            {
                const int length = ext.size();
                // The extension must follow a dot and a non-empty base name.
                if (length > longest && name.size() > length + 1 &&
                    name.endsWith(ext) && name.at(name.size() - length - 1) == QLatin1Char('.'))
                {
                    longest = length;
                }
            }
        }
        if (longest == 0)
            continue;
        if (longest > bestLength)
        {
            bestLength = longest;
            best.clear();
        }
        if (longest == bestLength)
            best << info.fileType;
    }
    return best;
}

int defaultFormatForFileName(const QString &fileName)
{
    const QString name = fileName.toLower();
    int bestLength = 0;
    int best = FileType::UNRECOGNIZED;
    for (const FormatInfo &info : fileFormats())
    {
        for (const QString &ext : info.defaultForExtensions)
        {
            const int length = ext.size();
            if (length > bestLength && name.size() > length + 1 && name.endsWith(ext) &&
                name.at(name.size() - length - 1) == QLatin1Char('.'))
            {
                bestLength = length;
                best = info.fileType;
            }
        }
    }
    return best;
}

namespace
{

QString filterEntry(const QString &label, const QStringList &extensions)
{
    QStringList patterns;
    for (const QString &ext : extensions)
        patterns << QStringLiteral("*.") + ext;
    return label + QStringLiteral(" (") + patterns.join(QLatin1Char(' ')) + QLatin1Char(')');
}

} // namespace

QString importFilter(int fileType)
{
    const FormatInfo *info = fileFormatInfo(fileType);
    return info ? filterEntry(info->filterName, info->importExtensions) : QString();
}

int unambiguousFormatForFileName(const QString &fileName)
{
    QList<int> candidates = fileFormatsForFileName(fileName);
    for (int i = candidates.size() - 1; i >= 0; --i)
    {
        const FormatInfo *info = fileFormatInfo(candidates.at(i));
        if (!info || !info->viaFileDialog)
            candidates.removeAt(i);
    }
    return candidates.size() == 1 ? candidates.first() : FileType::UNRECOGNIZED;
}

QList<int> importDialogFormats()
{
    return {FileType::GRAPHML,           FileType::GML,
            FileType::PAJEK,             FileType::UCINET,
            FileType::ADJACENCY,         FileType::GRAPHVIZ,
            FileType::EDGELIST_WEIGHTED, FileType::EDGELIST_SIMPLE,
            FileType::TWOMODE};
}

QString allImportFilters()
{
    QStringList entries;
    for (int type : importDialogFormats())
        entries << importFilter(type);
    return entries.join(QStringLiteral(";;"));
}

QList<int> exportDialogFormats()
{
    return {FileType::GRAPHML,           FileType::PAJEK,
            FileType::ADJACENCY,         FileType::GRAPHVIZ,
            FileType::UCINET,            FileType::EDGELIST_WEIGHTED,
            FileType::EDGELIST_SIMPLE};
}

QString allExportFilters()
{
    QStringList entries;
    for (int type : exportDialogFormats())
        entries << exportFilter(type);
    return entries.join(QStringLiteral(";;"));
}

QString exportFilter(int fileType)
{
    const FormatInfo *info = fileFormatInfo(fileType);
    return (info && info->canExport) ? filterEntry(info->exportFilterName, info->exportExtensions) : QString();
}

QString defaultExportSuffix(int fileType)
{
    const FormatInfo *info = fileFormatInfo(fileType);
    return (info && info->canExport) ? QLatin1Char('.') + info->defaultExportExtension : QString();
}

QString fileTypeNumbersHelp()
{
    QList<const FormatInfo *> sorted;
    for (const FormatInfo &info : fileFormats())
        sorted << &info;
    std::sort(sorted.begin(), sorted.end(),
              [](const FormatInfo *a, const FormatInfo *b) { return a->fileType < b->fileType; });
    QStringList parts;
    for (const FormatInfo *info : sorted)
        parts << QStringLiteral("%1 %2").arg(info->fileType).arg(info->filterName);
    return parts.join(QStringLiteral(", "));
}

int fileFormatForFilter(const QString &filter, bool forExport)
{
    for (const FormatInfo &info : fileFormats())
    {
        if (forExport && !info.canExport)
            continue;
        const QString label = (forExport ? info.exportFilterName : info.filterName) + QStringLiteral(" (");
        if (filter.startsWith(label))
            return info.fileType;
    }
    return FileType::UNRECOGNIZED;
}

} // namespace SocNetV::IO
