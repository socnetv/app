// SPDX-License-Identifier: GPL-3.0-or-later
// SocNetV - Social Network Visualizer
//
// Self-check of the file format registry (WS8) for socnetv-cli: --check-formats.

#include "tools/cli/check_formats.h"

#include "global.h"
#include "parser.h"
#include "graph.h"
#include "graph/io/format_registry.h"
#include "graph/io/open_options.h"
#include "graph/io/open_preview.h"
#include "graph/io/format_detect.h"
#include "graph/io/text_decode.h"
#include "graph/io/gml_tree.h"
#include "tools/cli/cli_common.h"
#include "tools/headless_graph_loader.h"

#include <QColor>
#include <QRegularExpression>
#include <QFileInfo>
#include <QFile>
#include <algorithm>
#include <QDir>
#include <QSet>
#include <QTemporaryDir>

namespace cli
{

namespace
{

int g_failures = 0;

void check(bool ok, const QString &what)
{
    if (!ok)
    {
        ++g_failures;
        printKV("CHECK_FAILED", what);
    }
}

QString typesToString(const QList<int> &types)
{
    QStringList parts;
    for (int t : types)
        parts << QString::number(t);
    return parts.join(QLatin1Char(','));
}

} // namespace

int runCheckFormats(const QString &sampleNetwork, int sampleFormat, const QString &dataDir)
{
    using namespace SocNetV::IO;

    g_failures = 0;
    const QList<FormatInfo> &formats = fileFormats();

    // One entry per FileType value, 1..GDELT_EVENTS, in order. A new FileType must be added to the
    // registry, and to this range.
    const int lastType = FileType::GDELT_EVENTS;
    check(formats.size() == lastType,
          QStringLiteral("registry has %1 entries, expected %2").arg(formats.size()).arg(lastType));
    for (int i = 0; i < formats.size(); ++i)
        check(formats.at(i).fileType == i + 1,
              QStringLiteral("entry %1 has fileType %2").arg(i).arg(formats.at(i).fileType));

    check(fileFormatInfo(FileType::NOT_SAVED) == nullptr, QStringLiteral("NOT_SAVED has an entry"));
    check(fileFormatInfo(FileType::UNRECOGNIZED) == nullptr, QStringLiteral("UNRECOGNIZED has an entry"));
    check(fileFormatInfo(lastType + 1) == nullptr, QStringLiteral("a value past the last FileType has an entry"));

    Graph g;
    QSet<QString> ids;
    const QRegularExpression idPattern(QStringLiteral("^[a-z][a-z0-9_]*$"));
    const QRegularExpression extPattern(QStringLiteral("^[a-z0-9]+(\\.[a-z0-9]+)*$"));

    for (const FormatInfo &f : formats)
    {
        const QString who = QStringLiteral("%1 (type %2)").arg(f.id).arg(f.fileType);

        check(fileFormatInfo(f.fileType) == &f, who + QStringLiteral(": lookup by type"));
        check(idPattern.match(f.id).hasMatch(), who + QStringLiteral(": id is not lower_snake_case"));
        check(!ids.contains(f.id), who + QStringLiteral(": duplicate id"));
        ids.insert(f.id);
        check(!f.filterName.isEmpty() && !f.exportFilterName.isEmpty() && !f.statusName.isEmpty(),
              who + QStringLiteral(": empty name"));
        check(f.canImport, who + QStringLiteral(": not importable"));
        check(!f.importExtensions.isEmpty(), who + QStringLiteral(": no import extensions"));

        QSet<QString> seen;
        QStringList all = f.importExtensions + f.otherExtensions + f.exportExtensions;
        for (const QString &ext : all)
            check(extPattern.match(ext).hasMatch(), who + QStringLiteral(": bad extension '%1'").arg(ext));
        for (const QString &ext : f.importExtensions + f.otherExtensions)
        {
            check(!seen.contains(ext), who + QStringLiteral(": extension '%1' listed twice").arg(ext));
            seen.insert(ext);
        }

        // Graph's exporter table must agree with canExport; the saves below show that saveToFile()
        // really writes exactly these.
        check(f.canExport == g.isFileFormatExportSupported(f.fileType),
              who + QStringLiteral(": canExport differs from Graph::isFileFormatExportSupported()"));
        check(f.canExport == !f.exportExtensions.isEmpty(),
              who + QStringLiteral(": export extensions and canExport disagree"));
        check(f.canExport == !f.defaultExportExtension.isEmpty(),
              who + QStringLiteral(": default export extension and canExport disagree"));
        if (f.canExport)
            check(f.exportExtensions.contains(f.defaultExportExtension),
                  who + QStringLiteral(": default export extension not in the export list"));
        if (!f.canExport)
            check(!f.singleRelationOnly && !f.preservesCustomAttributes,
                  who + QStringLiteral(": export flags set on an import-only format"));

        printKV(QStringLiteral("FORMAT_%1").arg(f.id.toUpper()),
                QStringLiteral("type=%1 import=%2 export=%3 single_relation=%4 attrs=%5 dialog=%6 ext=%7 other=%8 export_ext=%9")
                    .arg(f.fileType)
                    .arg(f.canImport)
                    .arg(f.canExport)
                    .arg(f.singleRelationOnly)
                    .arg(f.preservesCustomAttributes)
                    .arg(f.viaFileDialog)
                    .arg(f.importExtensions.join(QLatin1Char(',')))
                    .arg(f.otherExtensions.join(QLatin1Char(',')))
                    .arg(f.exportExtensions.join(QLatin1Char(','))));
    }

    // The parser's dispatch table lists exactly the formats the registry says can be imported.
    {
        QList<int> registryImport;
        for (const FormatInfo &f : formats)
            if (f.canImport)
                registryImport << f.fileType;
        QList<int> parserTypes = Parser::supportedFileTypes();
        std::sort(registryImport.begin(), registryImport.end());
        std::sort(parserTypes.begin(), parserTypes.end());
        check(registryImport == parserTypes,
              QStringLiteral("parser dispatch table [%1] differs from the registry's importable formats [%2]")
                  .arg(typesToString(parserTypes), typesToString(registryImport)));
        printKV(QStringLiteral("PARSER_TYPES"), typesToString(parserTypes));

        // The same for the exporters: Graph's table lists exactly the registry's canExport formats.
        QList<int> registryExport;
        for (const FormatInfo &f : formats)
            if (f.canExport)
                registryExport << f.fileType;
        QList<int> exporterTypes = Graph::exportableFileTypes();
        std::sort(registryExport.begin(), registryExport.end());
        std::sort(exporterTypes.begin(), exporterTypes.end());
        check(registryExport == exporterTypes,
              QStringLiteral("exporter table [%1] differs from the registry's exportable formats [%2]")
                  .arg(typesToString(exporterTypes), typesToString(registryExport)));
        printKV(QStringLiteral("EXPORTER_TYPES"), typesToString(exporterTypes));
    }

    // Lookup by file name. Expected values come from the Import file dialog filters and from the
    // extension chain of the old file chooser, read by hand before it was removed.
    struct NameCase
    {
        const char *name;
        QList<int> expected;
    };
    const QList<NameCase> cases = {
        {"a.graphml", {FileType::GRAPHML}},
        {"a.XML", {FileType::GRAPHML}},
        {"a.paj", {FileType::PAJEK}},
        {"a.net", {FileType::PAJEK}},
        {"a.pajek", {FileType::PAJEK}},
        {"a.csv", {FileType::ADJACENCY}},
        {"a.adj", {FileType::ADJACENCY}},
        {"a.sm", {FileType::ADJACENCY}},
        {"a.txt", {FileType::ADJACENCY, FileType::EDGELIST_WEIGHTED, FileType::EDGELIST_SIMPLE}},
        {"a.dot", {FileType::GRAPHVIZ}},
        {"a.dl", {FileType::UCINET}},
        {"a.DAT", {FileType::UCINET}},
        {"a.gml", {FileType::GML}},
        {"a.lst", {FileType::EDGELIST_WEIGHTED, FileType::EDGELIST_SIMPLE}},
        {"a.list", {FileType::EDGELIST_WEIGHTED, FileType::EDGELIST_SIMPLE}},
        {"a.edgelist", {FileType::EDGELIST_WEIGHTED, FileType::EDGELIST_SIMPLE}},
        {"a.wlst", {FileType::EDGELIST_WEIGHTED}},
        {"a.wlist", {FileType::EDGELIST_WEIGHTED}},
        {"a.2sm", {FileType::TWOMODE}},
        {"a.aff", {FileType::TWOMODE}},
        {"a.gkg.csv", {FileType::GDELT_GKG}},
        {"a.gkg.csv.zip", {FileType::GDELT_GKG}},
        {"20261218144500.export.CSV", {FileType::GDELT_EVENTS}},
        {"20261218144500.export.CSV.zip", {FileType::GDELT_EVENTS}},
        {"/data/dir.csv/file.graphml", {FileType::GRAPHML}},
        {"a.zip", {}},
        {"a.png", {}},
        {"graphml", {}},
        {".csv", {}},
        {"a.", {}},
        {"", {}},
    };
    for (const NameCase &c : cases)
    {
        const QList<int> got = fileFormatsForFileName(QString::fromLatin1(c.name));
        check(got == c.expected,
              QStringLiteral("fileFormatsForFileName('%1') = [%2], expected [%3]")
                  .arg(QString::fromLatin1(c.name), typesToString(got), typesToString(c.expected)));
    }

    // Opening a file by name (startup, recent files, the "All" filter): the formats that open
    // without a question. Before the registry, a fixed list of extensions did; the list left out
    // .xml and .adj, which were asked about although the code beside it handled them.
    const int none = FileType::UNRECOGNIZED;
    struct OpenCase
    {
        const char *name;
        int expected;
    };
    const QList<OpenCase> openCases = {
        {"a.graphml", FileType::GRAPHML}, {"a.net", FileType::PAJEK}, {"a.paj", FileType::PAJEK},
        {"a.pajek", FileType::PAJEK}, {"a.dl", FileType::UCINET}, {"a.dat", FileType::UCINET},
        {"a.sm", FileType::ADJACENCY}, {"a.csv", FileType::ADJACENCY}, {"a.dot", FileType::GRAPHVIZ},
        {"a.gml", FileType::GML}, {"a.wlst", FileType::EDGELIST_WEIGHTED},
        {"a.wlist", FileType::EDGELIST_WEIGHTED}, {"a.2sm", FileType::TWOMODE},
        {"a.aff", FileType::TWOMODE}, {"A.GRAPHML", FileType::GRAPHML},
        // now opened without a question
        {"a.xml", FileType::GRAPHML}, {"a.adj", FileType::ADJACENCY},
        // still asked: shared or unknown extensions, and GDELT names
        {"a.txt", none}, {"a.lst", none}, {"a.list", none}, {"a.edgelist", none}, {"a.zip", none},
        {"a", none}, {"a.gkg.csv", none}, {"a.gkg.csv.zip", none}, {"a.export.CSV", none},
    };
    for (const OpenCase &c : openCases)
    {
        const int got = unambiguousFormatForFileName(QString::fromLatin1(c.name));
        check(got == c.expected,
              QStringLiteral("unambiguousFormatForFileName('%1') = %2, expected %3")
                  .arg(QString::fromLatin1(c.name))
                  .arg(got)
                  .arg(c.expected));
    }
    printKV("OPEN_CASES", openCases.size());

    // Save a small network in every format: a file must appear exactly for the exportable formats.
    int savesChecked = 0;
    if (!sampleNetwork.isEmpty())
    {
        // A format without a parser is not read as another one: the load fails.
        for (int unknown : {int(FileType::NOT_SAVED), int(FileType::UNRECOGNIZED), 99})
        {
            Graph none;
            const HeadlessLoadResult refused =
                loadGraphHeadless(none, sampleNetwork, "UTF-8", unknown, QString(), 0, false);
            check(!refused.ok, QStringLiteral("a load as format %1 succeeded; it has no parser").arg(unknown));
        }
        QTemporaryDir tmp;
        check(tmp.isValid(), QStringLiteral("could not create a temporary directory"));
        for (const FormatInfo &f : formats)
        {
            Graph sample;
            const HeadlessLoadResult loaded =
                loadGraphHeadless(sample, sampleNetwork, "UTF-8", sampleFormat, QString(), 0, false);
            check(loaded.ok, QStringLiteral("could not load %1 as type %2: %3")
                                 .arg(sampleNetwork)
                                 .arg(sampleFormat)
                                 .arg(loaded.message));
            if (!loaded.ok)
                break;

            const QString out = tmp.path() + QStringLiteral("/sample_%1.out").arg(f.id);
            sample.saveToFile(out, f.fileType, true, false);
            const QFileInfo info(out);
            const bool written = info.exists() && info.size() > 0;
            check(written == f.canExport,
                  QStringLiteral("%1 (type %2): saveToFile() %3, canExport is %4")
                      .arg(f.id)
                      .arg(f.fileType)
                      .arg(written ? QStringLiteral("wrote a file") : QStringLiteral("wrote no file"))
                      .arg(f.canExport));
            ++savesChecked;
        }
    }
    printKV("SAVES_CHECKED", savesChecked);

    // Default format for a file name: what the startup and recent-files chain decides today, and the
    // dataset names the Recreate menu uses. Unresolved names give UNRECOGNIZED.
    struct DefaultCase
    {
        const char *name;
        int expected;
    };
    const QList<DefaultCase> defaults = {
        {"a.graphml", FileType::GRAPHML}, {"a.xml", FileType::GRAPHML}, {"A.XML", FileType::GRAPHML},
        {"a.net", FileType::PAJEK}, {"a.paj", FileType::PAJEK}, {"a.pajek", FileType::PAJEK},
        {"A.PAJ", FileType::PAJEK},
        {"a.dl", FileType::UCINET}, {"a.dat", FileType::UCINET},
        {"a.sm", FileType::ADJACENCY}, {"a.csv", FileType::ADJACENCY}, {"a.adj", FileType::ADJACENCY},
        {"a.txt", FileType::ADJACENCY},
        {"a.dot", FileType::GRAPHVIZ}, {"a.gml", FileType::GML},
        {"a.list", FileType::EDGELIST_SIMPLE}, {"a.lst", FileType::EDGELIST_SIMPLE},
        {"a.wlist", FileType::EDGELIST_WEIGHTED}, {"a.wlst", FileType::EDGELIST_WEIGHTED},
        {"a.2sm", FileType::TWOMODE}, {"a.aff", FileType::TWOMODE},
        // the Recreate dataset menu
        {"Mexican_Power_Network_1940s.lst", FileType::EDGELIST_SIMPLE},
        {"Galaskiewicz_CEOs_and_clubs_affiliation_network_data.2sm", FileType::TWOMODE},
        {"Zachary_Karate_Club.dl", FileType::UCINET},
        {"Padgett_Florentine_Families.paj", FileType::PAJEK},
        {"Knoke_Bureaucracies_Network.pajek", FileType::PAJEK},
        // not resolved: no default for .edgelist; GDELT names go through the GDELT dialog and
        // resolve like any other .csv or .zip
        {"a.edgelist", none}, {"a.zip", none}, {"a.png", none}, {"graphml", none}, {".csv", none},
        {"a.", none}, {"", none},
        {"a.gkg.csv", FileType::ADJACENCY}, {"a.export.CSV", FileType::ADJACENCY},
    };
    for (const DefaultCase &c : defaults)
    {
        const int got = defaultFormatForFileName(QString::fromLatin1(c.name));
        check(got == c.expected,
              QStringLiteral("defaultFormatForFileName('%1') = %2, expected %3")
                  .arg(QString::fromLatin1(c.name))
                  .arg(got)
                  .arg(c.expected));
    }

    // Filter entries: the strings the Import and Export dialogs use today (without "All (*)"),
    // copied from the old file chooser and the export slots.
    struct FilterCase
    {
        int fileType;
        const char *importFilter;
        const char *exportFilter;
    };
    const QList<FilterCase> filters = {
        {FileType::GRAPHML, "GraphML (*.graphml *.xml)", "GraphML (*.graphml *.xml)"},
        {FileType::PAJEK, "Pajek (*.net *.paj *.pajek)", "Pajek (*.paj *.net *.pajek)"},
        {FileType::ADJACENCY, "Adjacency (*.csv *.sm *.adj *.txt)", "Adjacency (*.csv *.txt *.adj *.sm)"},
        {FileType::GRAPHVIZ, "GraphViz (*.dot)", "GraphViz DOT (*.dot)"},
        {FileType::UCINET, "UCINET (*.dl *.dat)", "UCINET DL (*.dl *.dat)"},
        {FileType::GML, "GML (*.gml)", "GML (*.gml)"},
        {FileType::EDGELIST_WEIGHTED, "Weighted Edge List (*.txt *.list *.edgelist *.lst *.wlst)",
         "Weighted Edge List (*.wlst *.csv *.txt)"},
        {FileType::EDGELIST_SIMPLE, "Simple Edge List (*.txt *.list *.edgelist *.lst)",
         "Simple Edge List (*.lst *.csv *.txt)"},
        {FileType::TWOMODE, "Two-Mode Sociomatrix (*.2sm *.aff)", ""},
    };
    for (const FilterCase &c : filters)
    {
        const QString imp = importFilter(c.fileType);
        const QString exp = exportFilter(c.fileType);
        check(imp == QString::fromLatin1(c.importFilter),
              QStringLiteral("importFilter(%1) = '%2', expected '%3'").arg(c.fileType).arg(imp, QString::fromLatin1(c.importFilter)));
        check(exp == QString::fromLatin1(c.exportFilter),
              QStringLiteral("exportFilter(%1) = '%2', expected '%3'").arg(c.fileType).arg(exp, QString::fromLatin1(c.exportFilter)));
        check(fileFormatForFilter(imp, false) == c.fileType,
              QStringLiteral("fileFormatForFilter('%1', import) did not return %2").arg(imp).arg(c.fileType));
        if (!exp.isEmpty())
            check(fileFormatForFilter(exp, true) == c.fileType,
                  QStringLiteral("fileFormatForFilter('%1', export) did not return %2").arg(exp).arg(c.fileType));
    }
    check(importFilter(FileType::UNRECOGNIZED).isEmpty() && exportFilter(FileType::NOT_SAVED).isEmpty(),
          QStringLiteral("filters for a type without an entry are not empty"));
    check(fileFormatForFilter(QStringLiteral("All (*)"), false) == FileType::UNRECOGNIZED &&
              fileFormatForFilter(QString(), true) == FileType::UNRECOGNIZED &&
              fileFormatForFilter(QStringLiteral("Two-Mode Sociomatrix (*.2sm *.aff)"), true) == FileType::UNRECOGNIZED,
          QStringLiteral("fileFormatForFilter() matched something it should not"));
    // "GraphViz" and "GraphViz DOT" differ only by the label; neither may match the other's entry.
    check(fileFormatForFilter(QStringLiteral("GraphViz DOT (*.dot)"), false) == FileType::UNRECOGNIZED,
          QStringLiteral("export label matched as an import label"));

    // Status-bar names: the strings the switch in slotNetworkFileLoaded() used before it read the
    // registry (taken from that code).
    struct StatusCase
    {
        int fileType;
        const char *name;
    };
    const QList<StatusCase> statusNames = {
        {FileType::GRAPHML, "GraphML"},
        {FileType::PAJEK, "Pajek"},
        {FileType::ADJACENCY, "Adjacency"},
        {FileType::GRAPHVIZ, "GraphViz"},
        {FileType::UCINET, "UCINET"},
        {FileType::GML, "GML"},
        {FileType::EDGELIST_WEIGHTED, "Weighted list"},
        {FileType::EDGELIST_SIMPLE, "Simple list"},
        {FileType::TWOMODE, "Two-mode affiliation"},
        {FileType::GDELT_GKG, "GDELT GKG"},
        {FileType::GDELT_EVENTS, "GDELT events"},
    };
    for (const StatusCase &c : statusNames)
    {
        const FormatInfo *info = fileFormatInfo(c.fileType);
        check(info && info->statusName == QString::fromLatin1(c.name),
              QStringLiteral("statusName of type %1 is '%2', expected '%3'")
                  .arg(c.fileType)
                  .arg(info ? info->statusName : QString(), QString::fromLatin1(c.name)));
    }
    printKV("STATUS_CASES", statusNames.size());

    // The all-formats Import dialog: the entries the dialog showed before it read the registry, in
    // order. The new list has the same entries and extensions; it differs by dropping "*.xml" from
    // GML (".xml" opens as GraphML) and by listing each entry's extensions in the registry's order.
    const QStringList oldAllFormats = {
        QStringLiteral("GraphML (*.graphml *.xml)"),
        QStringLiteral("GML (*.gml *.xml)"),
        QStringLiteral("Pajek (*.net *.pajek *.paj)"),
        QStringLiteral("UCINET (*.dl *.dat)"),
        QStringLiteral("Adjacency (*.csv *.adj *.sm *.txt)"),
        QStringLiteral("GraphViz (*.dot)"),
        QStringLiteral("Weighted Edge List (*.txt *.edgelist *.list *.lst *.wlst)"),
        QStringLiteral("Simple Edge List (*.txt *.edgelist *.list *.lst)"),
        QStringLiteral("Two-Mode Sociomatrix (*.2sm *.aff)"),
    };
    const QStringList newAllFormats = allImportFilters().split(QStringLiteral(";;"));
    check(newAllFormats.size() == oldAllFormats.size(),
          QStringLiteral("allImportFilters() has %1 entries, expected %2")
              .arg(newAllFormats.size())
              .arg(oldAllFormats.size()));
    auto labelOf = [](const QString &entry) { return entry.left(entry.indexOf(QStringLiteral(" ("))); };
    auto extensionsOf = [](const QString &entry) {
        QStringList list = entry.mid(entry.indexOf(QLatin1Char('(')) + 1).chopped(1).split(QLatin1Char(' '));
        list.sort();
        return list;
    };
    for (int i = 0; i < qMin(newAllFormats.size(), oldAllFormats.size()); ++i)
    {
        check(labelOf(newAllFormats.at(i)) == labelOf(oldAllFormats.at(i)),
              QStringLiteral("allImportFilters() entry %1 is '%2', expected '%3'")
                  .arg(i)
                  .arg(labelOf(newAllFormats.at(i)), labelOf(oldAllFormats.at(i))));
        QStringList expectedExt = extensionsOf(oldAllFormats.at(i));
        if (labelOf(oldAllFormats.at(i)) == QStringLiteral("GML"))
            expectedExt.removeAll(QStringLiteral("*.xml"));
        check(extensionsOf(newAllFormats.at(i)) == expectedExt,
              QStringLiteral("allImportFilters() entry '%1' has other extensions than before")
                  .arg(labelOf(oldAllFormats.at(i))));
    }
    check(allImportFilters().contains(QStringLiteral("gkg")) == false,
          QStringLiteral("allImportFilters() lists a GDELT format"));

    // Save Subgraph: the entries and the per-format facts its code tested before it read the
    // registry. The extension lists are now those of the Export menu (decision D2): Pajek lists
    // ".paj" first and defaults to it; Adjacency, UCINET and GraphML list the same extensions.
    struct SubgraphCase
    {
        int fileType;
        const char *label;
        bool keepsCustomAttributes;
        bool singleRelationOnly;
    };
    const QList<SubgraphCase> subgraphCases = {
        {FileType::GRAPHML, "GraphML", true, false},
        {FileType::PAJEK, "Pajek", false, false},
        {FileType::ADJACENCY, "Adjacency", false, true},
        {FileType::GRAPHVIZ, "GraphViz DOT", true, true},
        {FileType::UCINET, "UCINET DL", false, false},
        {FileType::EDGELIST_WEIGHTED, "Weighted Edge List", false, true},
        {FileType::EDGELIST_SIMPLE, "Simple Edge List", false, true},
    };
    const QList<int> exportTypes = exportDialogFormats();
    const QStringList exportEntries = allExportFilters().split(QStringLiteral(";;"));
    check(exportTypes.size() == subgraphCases.size() && exportEntries.size() == subgraphCases.size(),
          QStringLiteral("export dialog list has %1 formats and %2 entries, expected %3")
              .arg(exportTypes.size())
              .arg(exportEntries.size())
              .arg(subgraphCases.size()));
    for (int i = 0; i < qMin(subgraphCases.size(), qMin(exportTypes.size(), exportEntries.size())); ++i)
    {
        const SubgraphCase &c = subgraphCases.at(i);
        const FormatInfo *info = fileFormatInfo(c.fileType);
        const QString label = QString::fromLatin1(c.label);
        check(exportTypes.at(i) == c.fileType,
              QStringLiteral("export dialog entry %1 is type %2, expected %3")
                  .arg(i)
                  .arg(exportTypes.at(i))
                  .arg(c.fileType));
        check(exportEntries.at(i).startsWith(label + QStringLiteral(" (")),
              QStringLiteral("export entry %1 is '%2', expected label '%3'")
                  .arg(i)
                  .arg(exportEntries.at(i), label));
        check(fileFormatForFilter(exportEntries.at(i), true) == c.fileType,
              QStringLiteral("export entry '%1' does not map back to type %2")
                  .arg(exportEntries.at(i))
                  .arg(c.fileType));
        check(info && info->exportFilterName == label && info->preservesCustomAttributes == c.keepsCustomAttributes &&
                  info->singleRelationOnly == c.singleRelationOnly,
              QStringLiteral("type %1: export name, custom-attribute or single-relation flag differs from "
                             "what Save Subgraph tested before")
                  .arg(c.fileType));
    }
    check(fileFormatForFilter(QStringLiteral("All (*)"), true) == FileType::UNRECOGNIZED,
          QStringLiteral("'All (*)' maps to a format"));
    printKV("SUBGRAPH_CASES", subgraphCases.size());

    // The -f help: every format's number and name, in number order.
    {
        const QString help = fileTypeNumbersHelp();
        const QStringList items = help.split(QStringLiteral(", "));
        check(items.size() == formats.size(),
              QStringLiteral("fileTypeNumbersHelp() has %1 items, expected %2").arg(items.size()).arg(formats.size()));
        int previous = -1;
        for (const QString &item : items)
        {
            const int number = item.section(QLatin1Char(' '), 0, 0).toInt();
            const FormatInfo *info = fileFormatInfo(number);
            check(number > previous, QStringLiteral("fileTypeNumbersHelp() item '%1' is out of order").arg(item));
            check(info && item == QStringLiteral("%1 %2").arg(number).arg(info->filterName),
                  QStringLiteral("fileTypeNumbersHelp() item '%1' does not match the registry").arg(item));
            previous = number;
        }
        check(help.startsWith(QStringLiteral("1 GraphML, 2 Pajek")) &&
                  help.endsWith(QStringLiteral("10 GDELT GKG, 11 GDELT events")),
              QStringLiteral("fileTypeNumbersHelp() is '%1'").arg(help));
    }

    // The extension appended to an export file name without one: what the export slots appended
    // before they read the registry.
    struct SuffixCase
    {
        int fileType;
        const char *suffix;
    };
    const QList<SuffixCase> suffixes = {
        {FileType::GRAPHML, ".graphml"}, {FileType::PAJEK, ".paj"},
        {FileType::ADJACENCY, ".csv"},   {FileType::GRAPHVIZ, ".dot"},
        {FileType::UCINET, ".dl"},       {FileType::EDGELIST_WEIGHTED, ".wlst"},
        {FileType::EDGELIST_SIMPLE, ".lst"}, {FileType::GML, ".gml"},
        {FileType::TWOMODE, ""},         {FileType::GDELT_GKG, ""},
        {FileType::GDELT_EVENTS, ""},    {FileType::UNRECOGNIZED, ""},
    };
    for (const SuffixCase &c : suffixes)
        check(defaultExportSuffix(c.fileType) == QString::fromLatin1(c.suffix),
              QStringLiteral("defaultExportSuffix(%1) = '%2', expected '%3'")
                  .arg(c.fileType)
                  .arg(defaultExportSuffix(c.fileType), QString::fromLatin1(c.suffix)));
    printKV("SUFFIX_CASES", suffixes.size());

    // Text decoding: what decodeText() returns for known, unknown and empty encoding names, and the
    // list of encodings the open dialog offers.
    {
        struct DecodeCase
        {
            const char *name;
            QByteArray bytes;
            const char *encoding;
            QString expected;
            bool known;
        };
        const QString eAcute = QString(QChar(0x00e9));
        const QList<DecodeCase> decodeCases = {
            {"utf8", QByteArray("caf\xc3\xa9"), "UTF-8", QStringLiteral("caf") + eAcute, true},
            {"latin1", QByteArray("caf\xe9"), "ISO-8859-1", QStringLiteral("caf") + eAcute, true},
            {"utf8_read_as_latin1", QByteArray("caf\xc3\xa9"), "ISO-8859-1", QStringLiteral("caf") + QChar(0x00c3) + QChar(0x00a9), true},
            {"utf16le", QByteArray("c\0a\0f\0\xe9\0", 8), "UTF-16LE", QStringLiteral("caf") + eAcute, true},
            {"utf16be", QByteArray("\0c\0a\0f\0\xe9", 8), "UTF-16BE", QStringLiteral("caf") + eAcute, true},
            {"utf16_with_bom", QByteArray("\xff\xfe" "c\0a\0", 6), "UTF-16", QStringLiteral("ca"), true},
            {"unknown_name_is_utf8", QByteArray("caf\xc3\xa9"), "no-such-encoding", QStringLiteral("caf") + eAcute, false},
            {"empty_name_is_utf8", QByteArray("caf\xc3\xa9"), "", QStringLiteral("caf") + eAcute, false},
            {"invalid_utf8_gives_replacement", QByteArray("a\xffz"), "UTF-8", QStringLiteral("a") + QChar(0xfffd) + QStringLiteral("z"), true},
            {"empty_bytes", QByteArray(), "UTF-8", QString(), true},
        };
        for (const DecodeCase &c : decodeCases)
        {
            bool known = false;
            const QString text = decodeText(c.bytes, QString::fromLatin1(c.encoding), &known);
            check(text == c.expected && known == c.known,
                  QStringLiteral("decodeText case '%1': got '%2' (known %3), expected '%4' (known %5)")
                      .arg(QString::fromLatin1(c.name), text)
                      .arg(known)
                      .arg(c.expected)
                      .arg(c.known));
        }
        check(isKnownTextEncoding(QStringLiteral("UTF-8")) && isKnownTextEncoding(QStringLiteral("ISO-8859-1")) &&
                  !isKnownTextEncoding(QStringLiteral("no-such-encoding")) && !isKnownTextEncoding(QString()),
              QStringLiteral("isKnownTextEncoding() is wrong for UTF-8, ISO-8859-1, an unknown name or an empty name"));

        const QStringList encodings = availableTextEncodings();
        check(!encodings.isEmpty() && encodings.first() == QStringLiteral("UTF-8"),
              QStringLiteral("availableTextEncodings() does not start with UTF-8: '%1'").arg(encodings.value(0)));
        check(encodings.contains(QStringLiteral("ISO-8859-1")) && encodings.contains(QStringLiteral("UTF-16")),
              QStringLiteral("availableTextEncodings() lacks ISO-8859-1 or UTF-16"));
        check(QSet<QString>(encodings.cbegin(), encodings.cend()).size() == encodings.size(), QStringLiteral("availableTextEncodings() has duplicates"));
        int previousRank = 0;
        static const QRegularExpression iso(QStringLiteral("^ISO[- ]8859-([0-9]+)"));
        for (const QString &name : encodings)
        {
            check(isKnownTextEncoding(name), QStringLiteral("availableTextEncodings() lists '%1', which decodeText() does not know").arg(name));
            const QString up = name.toUpper();
            const QRegularExpressionMatch m = iso.match(up);
            const int rank = up.startsWith(QLatin1String("UTF-8"))    ? 1
                             : up.startsWith(QLatin1String("UTF-16")) ? 2
                             : m.hasMatch()                           ? (m.captured(1).size() == 1 ? 3 : 4)
                                                                      : 5;
            check(rank >= previousRank, QStringLiteral("availableTextEncodings() is out of order at '%1'").arg(name));
            previousRank = rank;
        }
        printKV("DECODE_CASES", decodeCases.size());
        printKV("ENCODINGS", encodings.size());
    }

    // Command-line vocabulary of the open options.
    {
        struct FormatArgCase { const char *text; bool ok; bool autoDetect; int fileType; };
        const QList<FormatArgCase> formatArgs = {
            {"auto", true, true, -1}, {"AUTO", true, true, -1}, {" auto ", true, true, -1},
            {"graphml", true, false, FileType::GRAPHML}, {"GraphML", true, false, FileType::GRAPHML},
            {"pajek", true, false, FileType::PAJEK}, {"adjacency", true, false, FileType::ADJACENCY},
            {"graphviz", true, false, FileType::GRAPHVIZ}, {"ucinet", true, false, FileType::UCINET},
            {"gml", true, false, FileType::GML}, {"edgelist_weighted", true, false, FileType::EDGELIST_WEIGHTED},
            {"edgelist_simple", true, false, FileType::EDGELIST_SIMPLE}, {"twomode", true, false, FileType::TWOMODE},
            {"gdelt_gkg", true, false, FileType::GDELT_GKG}, {"gdelt_events", true, false, FileType::GDELT_EVENTS},
            {"1", true, false, FileType::GRAPHML}, {"7", true, false, FileType::EDGELIST_WEIGHTED}, {"11", true, false, FileType::GDELT_EVENTS},
            {"", false, false, -1}, {"0", false, false, -1}, {"12", false, false, -1}, {"-1", false, false, -1},
            {"edgelist", false, false, -1}, {"xyz", false, false, -1}, {"1.0", false, false, -1},
        };
        for (const FormatArgCase &c : formatArgs)
        {
            FormatArgument arg;
            const bool ok = formatFromArgument(QString::fromLatin1(c.text), &arg);
            check(ok == c.ok && (!ok || (arg.autoDetect == c.autoDetect && arg.fileType == c.fileType)),
                  QStringLiteral("formatFromArgument('%1'): ok %2, auto %3, type %4").arg(QString::fromLatin1(c.text)).arg(ok).arg(arg.autoDetect).arg(arg.fileType));
        }
        // Every registry id and number must be accepted; the help text must name them all.
        const QString validFormats = validFormatArguments();
        for (const FormatInfo &info : fileFormats())
        {
            FormatArgument byId, byNumber;
            check(formatFromArgument(info.id, &byId) && byId.fileType == info.fileType &&
                      formatFromArgument(QString::number(info.fileType), &byNumber) && byNumber.fileType == info.fileType,
                  QStringLiteral("formatFromArgument does not take the id or number of '%1'").arg(info.id));
            check(validFormats.contains(info.id), QStringLiteral("validFormatArguments() lacks '%1'").arg(info.id));
        }

        struct DelimCase { const char *text; bool ok; const char *delimiter; };
        const QList<DelimCase> delimiters = {
            {"space", true, " "}, {"SPACE", true, " "}, {"comma", true, ","}, {"semicolon", true, ";"}, {"pipe", true, "|"},
            {",", true, ","}, {";", true, ";"}, {"|", true, "|"}, {"::", true, "::"}, {"tab", true, "\t"}, {"TAB", true, "\t"}, {"\t", true, "\t"}, {" ", true, " "},
            {"", false, ""},
        };
        for (const DelimCase &c : delimiters)
        {
            QString delimiter;
            const bool ok = delimiterFromName(QString::fromLatin1(c.text), &delimiter);
            check(ok == c.ok && (!ok || delimiter == QString::fromLatin1(c.delimiter)),
                  QStringLiteral("delimiterFromName('%1'): ok %2, got '%3'").arg(QString::fromLatin1(c.text)).arg(ok).arg(delimiter));
        }

        // splitRow(): "space or tab" merges whitespace, a tab keeps empty fields, other delimiters read as before (#315).
        {
            const auto fields = [](const QString &line, const QString &delimiter) { return splitRow(line, delimiter).join(QLatin1Char('|')); };
            check(fields(QStringLiteral("a  b\t\tc"), QStringLiteral(" ")) == QLatin1String("a|b|c"), QStringLiteral("splitRow: space or tab merges whitespace"));
            check(fields(QStringLiteral("a  b\t\tc"), QString()) == QLatin1String("a|b|c"), QStringLiteral("splitRow: an empty delimiter is space or tab"));
            check(fields(QStringLiteral("a\t\tb"), QStringLiteral("\t")) == QLatin1String("a||b"), QStringLiteral("splitRow: a tab keeps an empty field"));
            check(fields(QStringLiteral("a b\tc d"), QStringLiteral("\t")) == QLatin1String("a b|c d"), QStringLiteral("splitRow: a tab keeps the spaces inside a field"));
            check(fields(QStringLiteral("\ta\t"), QStringLiteral("\t")) == QLatin1String("|a|"), QStringLiteral("splitRow: a tab keeps the empty ends"));
            check(fields(QStringLiteral(" 1 , 0 ,,1 "), QStringLiteral(",")) == QLatin1String("1 | 0 ||1"), QStringLiteral("splitRow: a comma reads as before"));
            check(firstEmptyField(QStringList{QStringLiteral("a"), QString(), QString()}) == 2 && firstEmptyField(QStringList{QStringLiteral("a")}) == 0,
                  QStringLiteral("firstEmptyField()"));
            check(!delimiterEdgeHint(QStringLiteral("1,0,1,"), QStringLiteral(",")).isEmpty() && !delimiterEdgeHint(QStringLiteral(",1,0"), QStringLiteral(",")).isEmpty() &&
                      !delimiterEdgeHint(QStringLiteral("1\t0\t"), QStringLiteral("\t")).isEmpty() && delimiterEdgeHint(QStringLiteral("1,0,1"), QStringLiteral(",")).isEmpty() &&
                      delimiterEdgeHint(QStringLiteral("1 0 1 "), QStringLiteral(" ")).isEmpty(),
                  QStringLiteral("delimiterEdgeHint()"));
            // A tab-separated matrix with an empty cell: the preview counts the columns and flags the empty field.
            const OpenPreview tabs = buildOpenPreview(QStringLiteral("0\t1\t0\n1\t\t1\n0\t1\t0\n"), FileType::ADJACENCY, QStringLiteral("\t"), false, false);
            check(tabs.columns == 3 && tabs.warnings.size() == 1 && tabs.warnings.first().contains(QLatin1String("empty fields")),
                  QStringLiteral("preview: a tab keeps the empty cell: %1").arg(tabs.warnings.join(QStringLiteral(" | "))));
            // A trailing comma on one row only: the column count is off by one, and the warning says why.
            const OpenPreview trailing = buildOpenPreview(QStringLiteral("0,1,0\n1,0,1,\n0,1,0\n"), FileType::ADJACENCY, QStringLiteral(","), false, false);
            check(!trailing.warnings.isEmpty() && trailing.warnings.first().contains(QLatin1String("adds an empty field")),
                  QStringLiteral("preview: a trailing delimiter is named: %1").arg(trailing.warnings.join(QStringLiteral(" | "))));
            // The Open dialog disables Open when the parser is sure to refuse the content.
            check(tabs.certainFailure && trailing.certainFailure, QStringLiteral("preview: an empty cell and ragged rows are certain failures"));
            check(buildOpenPreview(QStringLiteral("0 1\n1 0\n0 1 0\n"), FileType::ADJACENCY, QString(), false, false).certainFailure &&
                      buildOpenPreview(QStringLiteral("0 1 0\n1 0 1\n"), FileType::ADJACENCY, QString(), false, false).certainFailure &&
                      !buildOpenPreview(QStringLiteral("0 1 0\n1 0 1\n"), FileType::ADJACENCY, QString(), false, true).certainFailure &&
                      buildOpenPreview(QStringLiteral("a b\nc d e\n"), FileType::EDGELIST_WEIGHTED, QString(), false, false).certainFailure &&
                      buildOpenPreview(QStringLiteral("graph a\nb c\n"), FileType::EDGELIST_SIMPLE, QString(), false, false).certainFailure,
                  QStringLiteral("preview: rows of another length, a matrix that is not square, a reserved word"));
            check(!buildOpenPreview(QStringLiteral("0 1 0\n1 0 1\n0 1 0\n"), FileType::ADJACENCY, QString(), false, false).certainFailure &&
                      !buildOpenPreview(QStringLiteral("1 2\n2 3\n"), FileType::EDGELIST_SIMPLE, QString(), false, false).certainFailure,
                  QStringLiteral("preview: a valid matrix and list are not certain failures"));
        }

        // GML: the tree reader, and what the parser keeps of graphics, nested lists and other attributes (#8).
        {
            GmlItem tree;
            QString err;
            check(readGmlTree(QStringLiteral("a 1 b \"x y\" c [ d 2 e [ f 3 ] ]\n# comment\ng 4"), &tree, &err) && tree.items.size() == 4 && tree.items.at(2).items.size() == 2,
                  QStringLiteral("readGmlTree: %1 items, %2").arg(tree.items.size()).arg(err));
            check(!readGmlTree(QStringLiteral("graph [ node [ id 1 ]"), &tree, &err), QStringLiteral("readGmlTree: an open list is refused"));
            check(!readGmlTree(QStringLiteral("graph [ ] ]"), &tree, &err), QStringLiteral("readGmlTree: a stray ] is refused"));
            check(!readGmlTree(QStringLiteral("graph [ id ]"), &tree, &err), QStringLiteral("readGmlTree: a key without a value is refused"));
            check(gmlDecodeString(QStringLiteral("a &amp;quot; &lt;b&gt; &#65;")) == QLatin1String("a &quot; <b> A"), QStringLiteral("gmlDecodeString"));

            QTemporaryDir gmlDir;
            check(gmlDir.isValid(), QStringLiteral("could not create a temporary directory for GML"));
            const auto writeGml = [&](const QString &name, const QByteArray &text) {
                const QString path = gmlDir.path() + QLatin1Char('/') + name;
                QFile f(path);
                if (f.open(QIODevice::WriteOnly))
                    f.write(text);
                return path;
            };
            const auto load = [&](Graph &g, const QString &path) { return loadGraphHeadless(g, path, "UTF-8", FileType::GML, QString(), 0, false); };

            // yEd style: graphics with x, y, type and fill, a LabelGraphics list, an attribute, nested lists in an edge.
            const QString yed = writeGml(QStringLiteral("yed.gml"),
                "graph [ directed 1\n"
                " node [ id 1 label \"A B\" graphics [ x 10.0 y 20.0 w 30.0 h 30.0 type \"rectangle\" fill \"#FFCC00\" ] LabelGraphics [ text \"A\" ] group \"g1\" ]\n"
                " node [ id 2 label \"B\" graphics [ x 110.0 y 20.0 type \"ellipse\" ] ]\n"
                " node [ id 3 label \"C\" graphics [ center [ x 60.0 y 120.0 ] ] ]\n"
                " edge [ source 1 target 2 info [ kind \"x\" ] value 3 graphics [ fill \"#00FF00\" ] kind \"strong\" ]\n"
                " edge [ source 2 target 3 ] ]\n");
            Graph g;
            const HeadlessLoadResult r = load(g, yed);
            check(r.ok && r.totalNodes == 3 && r.tiesGraph == 2, QStringLiteral("GML graphics: load %1 %2").arg(r.ok).arg(r.message));
            if (r.ok)
            {
                check(g.vertexLabel(1) == QLatin1String("A B"), QStringLiteral("GML graphics: label with a space"));
                check(g.vertexShape(1) == QLatin1String("box") && g.vertexShape(2) == QLatin1String("ellipse"), QStringLiteral("GML graphics: shapes, got '%1' '%2'").arg(g.vertexShape(1), g.vertexShape(2)));
                check(g.vertexColor(1) == QColor(QStringLiteral("#FFCC00")), QStringLiteral("GML graphics: fill"));
                const QPointF p1 = g.vertexPos(1), p2 = g.vertexPos(2), p3 = g.vertexPos(3);
                check(qFuzzyCompare(p1.y() + 1, p2.y() + 1) && p1.x() < p3.x() && p3.x() < p2.x() && p3.y() > p1.y(),
                      QStringLiteral("GML graphics: positions keep their order (%1,%2) (%3,%4) (%5,%6)").arg(p1.x()).arg(p1.y()).arg(p2.x()).arg(p2.y()).arg(p3.x()).arg(p3.y()));
                check(p1.x() > 0 && p1.y() > 0 && p2.x() < 10000 && p3.y() < 10000, QStringLiteral("GML graphics: positions are canvas coordinates, not the file's units"));
                check(g.vertexCustomAttributes(1).value(QStringLiteral("group")) == QLatin1String("g1") && g.vertexCustomAttributes(1).size() == 1,
                      QStringLiteral("GML graphics: a node attribute is kept, LabelGraphics is not"));
                check(qFuzzyCompare(g.edgeWeight(1, 2), 3.0), QStringLiteral("GML graphics: the weight after a nested list, got %1").arg(g.edgeWeight(1, 2)));
                check(g.edgeColor(1, 2) == QLatin1String("#00ff00") || g.edgeColor(1, 2).toLower() == QLatin1String("#00ff00"), QStringLiteral("GML graphics: edge fill, got %1").arg(g.edgeColor(1, 2)));
                check(g.edgeCustomAttributes(1, 2).value(QStringLiteral("kind")) == QLatin1String("strong"), QStringLiteral("GML graphics: an edge attribute is kept"));

                // Written and read again: shapes, colours, attributes, weights and the layout survive.
                const QString back = gmlDir.path() + QStringLiteral("/back.gml");
                g.saveToFile(back, FileType::GML, true, false);
                Graph g2;
                const HeadlessLoadResult r2 = load(g2, back);
                check(r2.ok && r2.totalNodes == 3 && r2.tiesGraph == 2, QStringLiteral("GML round trip: load %1").arg(r2.message));
                if (r2.ok)
                {
                    const QPointF q1 = g2.vertexPos(1), q2 = g2.vertexPos(2), q3 = g2.vertexPos(3);
                    check(g2.vertexShape(1) == QLatin1String("box") && g2.vertexColor(1) == QColor(QStringLiteral("#FFCC00")) &&
                              g2.vertexCustomAttributes(1).value(QStringLiteral("group")) == QLatin1String("g1") &&
                              qFuzzyCompare(g2.edgeWeight(1, 2), 3.0) && g2.edgeCustomAttributes(1, 2).value(QStringLiteral("kind")) == QLatin1String("strong"),
                          QStringLiteral("GML round trip: attributes"));
                    check(qAbs(q1.x() - p1.x()) < 1 && qAbs(q2.x() - p2.x()) < 1 && qAbs(q3.y() - p3.y()) < 1, QStringLiteral("GML round trip: positions"));
                }
            }

            // Newman style: no graphics; value and gender on the nodes, value on the edges.
            Graph n;
            const HeadlessLoadResult rn = load(n, writeGml(QStringLiteral("newman.gml"),
                "Creator \"x\"\ngraph\n[\n directed 0\n node\n [\n id 0\n label \"Alice\"\n value 1\n gender \"f\"\n ]\n"
                " node [ id 1 label \"Bob\" value 0 ]\n edge [ source 0 target 1 value 2.5 ]\n]\n"));
            check(rn.ok && rn.totalNodes == 2 && rn.tiesGraph == 1 && qFuzzyCompare(n.edgeWeight(0, 1), 2.5) &&
                      n.vertexCustomAttributes(0).value(QStringLiteral("value")) == QLatin1String("1") &&
                      n.vertexCustomAttributes(0).value(QStringLiteral("gender")) == QLatin1String("f"),
                  QStringLiteral("GML Newman style: %1").arg(rn.message));

            // Refusals.
            Graph bad;
            check(!load(bad, writeGml(QStringLiteral("noid.gml"), "graph [ node [ label \"a\" ] ]")).ok, QStringLiteral("GML: a node without an id is refused"));
            check(!load(bad, writeGml(QStringLiteral("nograph.gml"), "node [ id 1 ]")).ok, QStringLiteral("GML: a file without a graph list is refused"));
            check(!load(bad, writeGml(QStringLiteral("open.gml"), "graph [ node [ id 1 ]")).ok, QStringLiteral("GML: an open list is refused"));
        }

        // Removing a node in a multirelational network (#57): its ties go from every relation, none is left
        // pointing at it, and the network saves and loads again.
        if (!dataDir.isEmpty())
        {
            Graph g;
            const HeadlessLoadResult r = loadGraphHeadless(g, QDir(dataDir).filePath(QStringLiteral("TinyDir_N3_REL2.graphml")), "UTF-8", FileType::GRAPHML, QString(), 0, false);
            check(r.ok && g.relations() == 2 && g.vertices() == 3, QStringLiteral("remove node: fixture loads with 2 relations and 3 nodes"));
            if (r.ok)
            {
                // relation 1: 1->2, 2->3. relation 2: 1->2, 3->1. Node 2 is in all four ties but 3->1.
                g.vertexRemove(2);
                check(g.vertices() == 2 && g.vertexIndexByNumber(2) < 0, QStringLiteral("remove node: the node is gone"));
                bool dangling = false;
                for (int i = 0; i < g.vertices(); ++i)
                {
                    const GraphVertex *v = g.vertexAtIndex(i);
                    dangling = dangling || v->m_outEdges.contains(2) || v->m_inEdges.contains(2);
                }
                check(!dangling, QStringLiteral("remove node: no tie of any relation points at the removed node"));
                g.relationSet(0);
                const int ties1 = g.edgesEnabled();
                g.relationSet(1);
                const int ties2 = g.edgesEnabled();
                check(ties1 == 0 && ties2 == 1 && g.edgeExists(3, 1) != 0, QStringLiteral("remove node: ties left are %1 and %2 (expected 0 and 1)").arg(ties1).arg(ties2));

                QTemporaryDir removeDir;
                const QString path = removeDir.path() + QStringLiteral("/after.graphml");
                g.saveToFile(path, FileType::GRAPHML, true, false);
                Graph g2;
                const HeadlessLoadResult r2 = loadGraphHeadless(g2, path, "UTF-8", FileType::GRAPHML, QString(), 0, false);
                check(r2.ok && r2.totalNodes == 2 && g2.relations() == 2, QStringLiteral("remove node: the network saves and loads again: %1").arg(r2.message));
            }
        }

        // Text notes (#22): kept in the Graph apart from the nodes, saved in GraphML, and never counted as nodes or ties.
        {
            QTemporaryDir noteDir;
            check(noteDir.isValid(), QStringLiteral("could not create a temporary directory for notes"));
            Graph g;
            const QString basePath = noteDir.path() + QStringLiteral("/base.gml");
            {
                QFile f(basePath);
                if (f.open(QIODevice::WriteOnly))
                    f.write("graph [ node [ id 1 label \"A\" ] node [ id 2 label \"B\" ] node [ id 3 label \"C\" ] edge [ source 1 target 2 ] ]");
            }
            check(loadGraphHeadless(g, basePath, "UTF-8", FileType::GML, QString(), 0, false).ok, QStringLiteral("notes: base network loads"));
            const int nodesBefore = g.vertices();
            const int tiesBefore = g.edgesEnabled();
            const qreal densityBefore = g.graphDensity();

            const int id1 = g.noteAdd(QStringLiteral("Title\nsecond \"line\" & <b>"), QPointF(120, 40), 20, QStringLiteral("#ff0000"));
            const int id2 = g.noteAdd(QStringLiteral("Remark"), QPointF(250, 250));
            check(id1 > 0 && id2 > id1 && g.noteCount() == 2, QStringLiteral("notes: added"));
            check(g.vertices() == nodesBefore && g.edgesEnabled() == tiesBefore && qFuzzyCompare(g.graphDensity(), densityBefore),
                  QStringLiteral("notes: do not change the node count, the tie count or the density"));
            check(g.noteSetText(id2, QStringLiteral("Changed")) && g.noteSetPos(id2, QPointF(260, 240)) && g.noteSetStyle(id2, 3, QStringLiteral("#00ff00")),
                  QStringLiteral("notes: edit"));
            check(g.noteById(id2) && g.noteById(id2)->fontSize == 6, QStringLiteral("notes: font size is kept within 6..200"));
            check(!g.noteSetText(9999, QStringLiteral("x")) && !g.noteRemove(9999), QStringLiteral("notes: an unknown id is refused"));

            const QString path = noteDir.path() + QStringLiteral("/notes.graphml");
            g.saveToFile(path, FileType::GRAPHML, true, false);
            Graph g2;
            const HeadlessLoadResult r = loadGraphHeadless(g2, path, "UTF-8", FileType::GRAPHML, QString(), 0, false);
            check(r.ok && r.totalNodes == 3 && r.tiesGraph == 1, QStringLiteral("notes: GraphML loads with the same nodes and ties: %1").arg(r.message));
            check(g2.noteCount() == 2, QStringLiteral("notes: both come back, got %1").arg(g2.noteCount()));
            if (g2.noteCount() == 2)
            {
                const GraphNote *n1 = g2.noteById(g2.notes().at(0).id);
                const GraphNote *n2 = g2.noteById(g2.notes().at(1).id);
                check(n1->text == QStringLiteral("Title\nsecond \"line\" & <b>") && n1->fontSize == 20 && n1->color == QLatin1String("#ff0000"),
                      QStringLiteral("notes: text with a line break, quotes and markup, size and color survive"));
                check(qAbs(n1->pos.x() - 120) < 1 && qAbs(n1->pos.y() - 40) < 1 && qAbs(n2->pos.x() - 260) < 1 && qAbs(n2->pos.y() - 240) < 1,
                      QStringLiteral("notes: positions survive, got (%1,%2) (%3,%4)").arg(n1->pos.x()).arg(n1->pos.y()).arg(n2->pos.x()).arg(n2->pos.y()));
                check(g2.vertices() == nodesBefore && qFuzzyCompare(g2.graphDensity(), densityBefore), QStringLiteral("notes: density after loading"));
            }
            g2.clear();
            check(g2.noteCount() == 0, QStringLiteral("notes: clear() drops them"));
            check(g.noteRemove(id1) && g.noteCount() == 1, QStringLiteral("notes: remove"));
            g.notesClear();
            check(g.noteCount() == 0 && g.vertices() == nodesBefore, QStringLiteral("notes: notesClear leaves the nodes"));
        }

        struct ModeCase { const char *text; bool ok; int mode; };
        const QList<ModeCase> modes = {
            {"bipartite", true, 1}, {"1", true, 1}, {"person", true, 2}, {"2", true, 2}, {"event", true, 3}, {"3", true, 3},
            {"Event", true, 3}, {" person ", true, 2}, {"", false, 0}, {"0", false, 0}, {"4", false, 0}, {"both", false, 0},
        };
        for (const ModeCase &c : modes)
        {
            int mode = 0;
            const bool ok = twoModeFromName(QString::fromLatin1(c.text), &mode);
            check(ok == c.ok && mode == c.mode, QStringLiteral("twoModeFromName('%1'): ok %2, got %3").arg(QString::fromLatin1(c.text)).arg(ok).arg(mode));
        }
        // openRequestFromArguments(): the rules for combining the options.
        {
            const QStringList file{QStringLiteral("net.txt")};
            const auto build = [&](const QStringList &files, const OpenArguments &args, OpenRequest *r)
            {
                QString error;
                const bool ok = openRequestFromArguments(files, args, r, &error);
                check(ok == error.isEmpty(), QStringLiteral("openRequestFromArguments: ok %1 but error '%2'").arg(ok).arg(error));
                return ok;
            };
            OpenRequest r;
            OpenArguments none;
            check(build(file, none, &r) && !r.direct && r.encoding.isEmpty(), QStringLiteral("no options: not direct"));
            check(build(QStringList(), none, &r), QStringLiteral("no options and no file is valid"));
            OpenArguments enc;
            enc.encoding = QStringLiteral("ISO-8859-1");
            check(build(file, enc, &r) && !r.direct && r.encoding == QStringLiteral("ISO-8859-1"), QStringLiteral("--encoding alone presets the encoding"));
            enc.encoding = QStringLiteral("nope");
            check(!build(file, enc, &r), QStringLiteral("an unknown --encoding is an error"));
            OpenArguments fmt;
            fmt.format = QStringLiteral("adjacency");
            fmt.delimiter = QStringLiteral("comma");
            fmt.labels = QStringLiteral("1");
            check(build(file, fmt, &r) && r.direct && !r.autoDetect && r.fileType == FileType::ADJACENCY &&
                      r.delimiter == QStringLiteral(",") && r.labels == 1 && r.twoMode == 0,
                  QStringLiteral("--format adjacency --delimiter comma --labels 1"));
            fmt.format = QStringLiteral("auto");
            check(build(file, fmt, &r) && r.direct && r.autoDetect, QStringLiteral("--format auto"));
            check(!build(QStringList(), fmt, &r), QStringLiteral("--format without a file is an error"));
            OpenArguments noFormat;
            noFormat.delimiter = QStringLiteral("comma");
            check(!build(file, noFormat, &r), QStringLiteral("--delimiter without --format is an error"));
            noFormat = OpenArguments();
            noFormat.gdeltColorByTone = true;
            check(!build(file, noFormat, &r), QStringLiteral("--gdelt-color-by-tone without --format is an error"));
            OpenArguments bad;
            bad.format = QStringLiteral("csv");
            check(!build(file, bad, &r), QStringLiteral("an unknown --format is an error"));
            bad.format = QStringLiteral("adjacency");
            bad.labels = QStringLiteral("maybe");
            check(!build(file, bad, &r), QStringLiteral("--labels maybe is an error"));
            bad.labels = QString();
            bad.twoMode = QStringLiteral("both");
            check(!build(file, bad, &r), QStringLiteral("--two-mode both is an error"));
            bad.twoMode = QStringLiteral("event");
            bad.delimiter = QStringLiteral("");
            check(!build(file, bad, &r), QStringLiteral("an empty --delimiter is an error"));
            OpenArguments two;
            two.format = QStringLiteral("twomode");
            two.twoMode = QStringLiteral("person");
            check(build(file, two, &r) && r.fileType == FileType::TWOMODE && r.twoMode == 2, QStringLiteral("--two-mode person"));
            OpenArguments gk;
            gk.format = QStringLiteral("gdelt_gkg");
            gk.gdeltEntity = QStringLiteral("themes");
            gk.gdeltMinWeight = QStringLiteral("3");
            gk.gdeltMaxEntities = QStringLiteral("0");
            gk.gdeltColorByTone = true;
            check(build(QStringList{QStringLiteral("a.csv"), QStringLiteral("b.csv")}, gk, &r) && r.files.size() == 2 && r.gdeltOptionsGiven &&
                      r.gdelt.entity == GdeltGkg::EntityType::Themes && r.gdelt.minEdgeWeight == 3 && r.gdelt.maxEntitiesPerArticle == 0 && r.gdelt.colorByTone,
                  QStringLiteral("GDELT GKG options"));
            gk.gdeltEntity = QStringLiteral("cats");
            check(!build(file, gk, &r), QStringLiteral("--gdelt-entity cats is an error"));
            gk.gdeltEntity = QString();
            gk.gdeltMinWeight = QStringLiteral("0");
            check(!build(file, gk, &r), QStringLiteral("--gdelt-min-weight 0 is an error"));
            gk.gdeltMinWeight = QStringLiteral("x");
            check(!build(file, gk, &r), QStringLiteral("--gdelt-min-weight x is an error"));
            gk.gdeltMinWeight = QString();
            gk.gdeltMaxEntities = QStringLiteral("-1");
            check(!build(file, gk, &r), QStringLiteral("--gdelt-max-entities -1 is an error"));
            OpenArguments ev;
            ev.format = QStringLiteral("gdelt_events");
            ev.gdeltActors = QStringLiteral("country");
            ev.gdeltWeight = QStringLiteral("goldstein");
            ev.gdeltEventClass = QStringLiteral("conflict");
            ev.gdeltRootOnly = true;
            ev.gdeltUndirected = true;
            ev.gdeltMinWeight = QStringLiteral("2");
            check(build(file, ev, &r) && r.gdeltEvents.actors == GdeltEvents::ActorLevel::Country && r.gdeltEvents.weight == GdeltEvents::WeightMode::MeanGoldstein &&
                      r.gdeltEvents.eventClass == GdeltEvents::EventClass::Conflict && r.gdeltEvents.rootOnly && !r.gdeltEvents.directed && r.gdeltEvents.minEdgeWeight == 2,
                  QStringLiteral("GDELT event options"));
            ev.gdeltWeight = QStringLiteral("mean");
            check(!build(file, ev, &r), QStringLiteral("--gdelt-weight mean is an error"));
            OpenArguments defaults;
            defaults.format = QStringLiteral("gdelt_events");
            check(build(file, defaults, &r) && r.gdeltEvents.directed && !r.gdeltOptionsGiven, QStringLiteral("event options default to directed"));
        }
        check(!validDelimiterNames().isEmpty() && !validTwoModeNames().isEmpty(), QStringLiteral("a valid-values text is empty"));
        printKV("OPTION_CASES", formatArgs.size() + delimiters.size() + modes.size());
    }

    printKV("FILTER_CASES", filters.size());
    printKV("DEFAULT_CASES", defaults.size());
    printKV("FORMATS_COUNT", formats.size());
    printKV("NAME_CASES", cases.size());
    // Open preview: hand-made cases.
    {
        const auto preview = [](const QString &text, int type, const QString &delim = QString(), bool labels = false)
        {
            return buildOpenPreview(text, type, delim, labels, false);
        };
        const auto hasWarning = [](const OpenPreview &p, const QString &part)
        {
            for (const QString &w : p.warnings)
                if (w.contains(part))
                    return true;
            return false;
        };

        // A valid matrix has no warning; a tab is a space; comments and blank lines are skipped.
        OpenPreview p = preview(QStringLiteral("0 1 0\n1 0 1\n0 1 0\n"), FileType::ADJACENCY);
        check(p.tabular && p.warnings.isEmpty() && p.dataRows == 3 && p.columns == 3 && p.rows.size() == 3,
              QStringLiteral("preview: a 3x3 matrix gives rows 3, columns 3 and no warning (got %1 warnings)").arg(p.warnings.size()));
        p = preview(QStringLiteral("# a\n\n0\t1   0\n1 0\t1\n// c\n0 1 0\n"), FileType::ADJACENCY);
        check(p.warnings.isEmpty() && p.dataRows == 3 && p.rows.value(0) == QStringList({"0", "1", "0"}) && p.rowLines.value(0) == 3,
              QStringLiteral("preview: tabs and runs of spaces split as the parser does; comments and blank lines are skipped"));

        // The bug report: one row has 23 columns where row 1 has 24.
        QStringList big;
        for (int r = 0; r < 24; ++r)
        {
            QStringList cols;
            for (int c = 0; c < (r == 3 ? 23 : 24); ++c)
                cols << QStringLiteral("0");
            big << cols.join(QLatin1Char(' '));
        }
        p = preview(big.join(QLatin1Char('\n')), FileType::ADJACENCY);
        check(hasWarning(p, QStringLiteral("Row 4 (line 4) has 23 columns, row 1 has 24")), QStringLiteral("preview: a short row names row 4, 23 and 24"));
        check(!hasWarning(p, QStringLiteral("not a square")), QStringLiteral("preview: a ragged matrix does not also say 'not a square matrix'"));

        p = preview(QStringLiteral("0 1 0\n1 0 1\n"), FileType::ADJACENCY);
        check(hasWarning(p, QStringLiteral("2 rows but 3 columns: not a square")), QStringLiteral("preview: 2 rows of 3 columns is not square"));
        p = buildOpenPreview(QStringLiteral("0 1 0\n1 0 1\n"), FileType::ADJACENCY, QString(), false, true);
        check(!hasWarning(p, QStringLiteral("not a square")), QStringLiteral("preview: squareness is not judged on a cut sample"));

        // Labels.
        p = preview(QStringLiteral("# a b c\n0 1 0\n1 0 1\n0 1 0\n"), FileType::ADJACENCY, QString(), true);
        check(p.warnings.isEmpty() && p.labels == QStringList({"a", "b", "c"}), QStringLiteral("preview: labels line a b c is read"));
        p = preview(QStringLiteral("0 1 0\n1 0 1\n0 1 0\n"), FileType::ADJACENCY, QString(), true);
        check(hasWarning(p, QStringLiteral("first line is not a # comment")), QStringLiteral("preview: labels requested but no comment line"));
        p = preview(QStringLiteral("# a b\n0 1 0\n1 0 1\n0 1 0\n"), FileType::ADJACENCY, QString(), true);
        check(hasWarning(p, QStringLiteral("2 names, the matrix has 3 columns")), QStringLiteral("preview: 2 labels for 3 columns"));
        p = preview(QStringLiteral("# a b c\n0 1 0\n1 0 1\n0 1 0\n"), FileType::ADJACENCY, QString(), false);
        check(p.warnings.isEmpty() && p.labels.isEmpty(), QStringLiteral("preview: labels not requested are not read and not warned about"));

        // Delimiters.
        p = preview(QStringLiteral("0,1,0\n1,0,1\n0,1,0\n"), FileType::ADJACENCY, QStringLiteral(","));
        check(p.warnings.isEmpty() && p.columns == 3, QStringLiteral("preview: comma delimiter"));
        p = preview(QStringLiteral("0,1,0\n1,0,1\n0,1,0\n"), FileType::ADJACENCY);
        check(p.columns == 1 && hasWarning(p, QStringLiteral("1 rows")) == false && !p.warnings.isEmpty(),
              QStringLiteral("preview: a comma matrix read as space-delimited is one column and warns"));
        p = preview(QStringLiteral("0;1;;\n1;0;1;0\n"), FileType::ADJACENCY, QStringLiteral(";"));
        check(hasWarning(p, QStringLiteral("empty fields")), QStringLiteral("preview: empty fields are reported"));

        // Reserved words.
        p = preview(QStringLiteral("graph [\n0 1\n"), FileType::ADJACENCY);
        check(hasWarning(p, QStringLiteral("reserved by another format")), QStringLiteral("preview: a reserved word is reported"));

        // Edge lists.
        p = preview(QStringLiteral("1 2 3.5\n2 3 1\n"), FileType::EDGELIST_WEIGHTED);
        check(p.warnings.isEmpty() && p.columns == 3, QStringLiteral("preview: a weighted list of 3 columns is clean"));
        p = preview(QStringLiteral("1 2 3.5\n2 3 1 7\n3 1\n"), FileType::EDGELIST_WEIGHTED);
        check(hasWarning(p, QStringLiteral("Row 2 (line 2) has 4 columns, not 3")) && hasWarning(p, QStringLiteral("2 rows in all")),
              QStringLiteral("preview: weighted list rows with 4 and 2 columns"));
        p = preview(QStringLiteral("1 2\n2 3\n"), FileType::EDGELIST_SIMPLE);
        check(p.warnings.isEmpty(), QStringLiteral("preview: a simple list of 2 columns is clean"));
        p = preview(QStringLiteral("1 2\n3\n"), FileType::EDGELIST_SIMPLE);
        check(hasWarning(p, QStringLiteral("Row 2 (line 2) has 1 column")), QStringLiteral("preview: a simple list row with 1 column"));

        // Two-mode: comma if the row has one, else space; the delimiter argument is ignored.
        p = preview(QStringLiteral("1,0,1\n0,1,1\n"), FileType::TWOMODE, QStringLiteral(";"));
        check(p.warnings.isEmpty() && p.dataRows == 2 && p.columns == 3, QStringLiteral("preview: a 2x3 two-mode matrix with commas"));
        p = preview(QStringLiteral("1 0 1\n0 1\n"), FileType::TWOMODE);
        check(hasWarning(p, QStringLiteral("Row 2 (line 2) has 2 columns, row 1 has 3")), QStringLiteral("preview: a ragged two-mode matrix"));

        // Other formats: text only.
        p = preview(QStringLiteral("graph [\n]\n"), FileType::GML);
        check(!p.tabular && p.rows.isEmpty() && p.warnings.isEmpty() && !p.text.isEmpty(), QStringLiteral("preview: GML is text only"));
        p = preview(QString(), FileType::ADJACENCY);
        check(hasWarning(p, QStringLiteral("No data rows")), QStringLiteral("preview: an empty file has no data rows"));

        // Caps.
        QStringList wide;
        for (int r = 0; r < 60; ++r)
        {
            QStringList cols;
            for (int c = 0; c < 40; ++c)
                cols << QString::number(r == c ? 1 : 0);
            wide << cols.join(QLatin1Char(' '));
        }
        p = preview(wide.join(QLatin1Char('\n')), FileType::EDGELIST_SIMPLE);
        check(p.rows.size() == PreviewMaxRows && p.rowsCut && p.columnsCut && p.rows.first().size() == PreviewMaxColumns && p.dataRows == 60 && p.columns == 40,
              QStringLiteral("preview: 60 rows of 40 columns are capped at %1 x %2 and counted in full").arg(PreviewMaxRows).arg(PreviewMaxColumns));
        QStringList many;
        for (int i = 0; i < 300; ++i)
            many << QStringLiteral("line %1").arg(i);
        many << QString(400, QLatin1Char('x'));
        const QStringList shown = previewText(many.join(QLatin1Char('\n'))).split(QLatin1Char('\n'));
        check(shown.size() == PreviewMaxTextLines + 1 && shown.last() == QStringLiteral("..."), QStringLiteral("preview: text is cut at %1 lines with '...'").arg(PreviewMaxTextLines));
        QStringList longLine{QString(400, QLatin1Char('x'))};
        check(previewText(longLine.first()).size() == PreviewMaxLineChars + 1, QStringLiteral("preview: a long line is cut at %1 characters").arg(PreviewMaxLineChars));
        QString ragged = buildOpenPreview(QStringLiteral("0 1\n1 0\n0 1 0 1 0 1 0 1 0 1 0 1 0 1 0 1 0 1 0 1 0 1 0 1 0 1 0"), FileType::ADJACENCY, QString(), false, true).warnings.join(QLatin1Char(' '));
        check(!ragged.contains(QStringLiteral("Row 3")), QStringLiteral("preview: the last, cut line of a cut sample is dropped"));
        printKV("PREVIEW_CASES", 28);
    }

    // The GML data sets of the Famous data sets list: node and tie counts, equal to the number of distinct
    // source/target pairs counted in each file outside SocNetV (a repeated directed pair is one tie).
    if (!dataDir.isEmpty())
    {
        struct GmlSet { const char *file; int nodes; int ties; bool directed; };
        const QList<GmlSet> sets = {
            {"Knuth_Les_Miserables_Coappearances.gml", 77, 254, false},
            {"Lusseau_Dolphins_Doubtful_Sound.gml", 62, 159, false},
            {"Krebs_Political_Books_Copurchasing.gml", 105, 441, false},
            {"Girvan_Newman_American_College_Football.gml", 115, 613, false},
            {"Newman_Adjectives_Nouns_David_Copperfield.gml", 112, 425, false},
            {"Watts_Strogatz_CElegans_Neural_Network.gml", 297, 2345, true},
            {"Newman_Network_Scientists_Coauthorship.gml", 1589, 2742, false},
            {"Watts_Strogatz_Western_US_Power_Grid.gml", 4941, 6594, false},
        };
        for (const GmlSet &s : sets)
        {
            Graph g;
            const HeadlessLoadResult r = loadGraphHeadless(g, QDir(dataDir).filePath(QString::fromLatin1(s.file)), "UTF-8", FileType::GML, QString(), 0, false);
            check(r.ok && r.totalNodes == s.nodes && r.tiesGraph == s.ties && g.isDirected() == s.directed,
                  QStringLiteral("data set %1: %2 nodes, %3 ties, directed %4 (expected %5, %6, %7)")
                      .arg(QString::fromLatin1(s.file)).arg(r.totalNodes).arg(r.tiesGraph).arg(g.isDirected()).arg(s.nodes).arg(s.ties).arg(s.directed));
        }
        printKV("GML_DATA_SETS", int(sets.size()));
    }

    // Open preview: every tabular file of the data set gives a clean preview.
    if (!dataDir.isEmpty())
    {
        QFile manifest(QDir(dataDir).filePath(QStringLiteral("../tools/baselines/format_detect/manifest.tsv")));
        int files = 0;
        if (!manifest.open(QIODevice::ReadOnly | QIODevice::Text))
            check(false, QStringLiteral("preview: cannot read the manifest next to %1").arg(dataDir));
        else
        {
            while (!manifest.atEnd())
            {
                const QString line = QString::fromUtf8(manifest.readLine()).trimmed();
                if (line.isEmpty() || line.startsWith(QLatin1Char('#')))
                    continue;
                const QStringList parts = line.split(QLatin1Char('\t'));
                FormatArgument label;
                if (parts.size() < 2 || !formatFromArgument(parts.at(1), &label) || label.autoDetect)
                    continue;
                const int type = label.fileType;
                if (type != FileType::ADJACENCY && type != FileType::EDGELIST_WEIGHTED && type != FileType::EDGELIST_SIMPLE && type != FileType::TWOMODE)
                    continue;
                QFile data(QDir(dataDir).filePath(parts.at(0)));
                if (!data.open(QIODevice::ReadOnly))
                {
                    check(false, QStringLiteral("preview: cannot read %1").arg(parts.at(0)));
                    continue;
                }
                const QByteArray bytes = data.readAll();
                const QByteArray sample = bytes.left(DetectSampleBytes);
                const DetectionResult d = detectFormat(sample, parts.at(0), bytes.size() > sample.size());
                const QString decoded = decodeText(sample, isKnownTextEncoding(d.encoding) ? d.encoding : QStringLiteral("UTF-8"));
                const QString delim = (d.delimiterCertain && !d.delimiter.isNull() && (!d.delimiter.isSpace() || d.delimiter == QLatin1Char('\t'))) ? QString(d.delimiter) : QString();
                const OpenPreview preview = buildOpenPreview(decoded, type, delim, type == FileType::ADJACENCY && d.firstLineIsLabels, bytes.size() > sample.size());
                check(!preview.certainFailure, QStringLiteral("preview of %1 (%2): a file that loads is not a certain failure").arg(parts.at(0), parts.at(1)));
                check(preview.warnings.isEmpty() && preview.dataRows > 0,
                      QStringLiteral("preview of %1 (%2): %3 data rows, warnings: %4").arg(parts.at(0), parts.at(1)).arg(preview.dataRows).arg(preview.warnings.join(QStringLiteral(" | "))));
                ++files;
            }
        }
        check(files > 0, QStringLiteral("preview: no tabular file in the manifest"));
        printKV("PREVIEW_DATA_FILES", files);
    }

    printKV("FORMATS_FAILURES", g_failures);
    printKV("FORMATS_OK", g_failures == 0 ? 1 : 0);
    return g_failures == 0 ? 0 : 1;
}

} // namespace cli
