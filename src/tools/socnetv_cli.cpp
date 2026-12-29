// SPDX-License-Identifier: GPL-3.0-or-later
// SocNetV - Social Network Visualizer
//
// socnetv-cli façade: argument parsing + dispatch only.
// All kernel logic lives in src/tools/cli/kernels/.

#include <QCoreApplication>
#include <QCommandLineParser>
#include <QFileInfo>
#include <QTextStream>
#include <QMessageLogContext>
#include <QLoggingCategory>

#include "graph.h"
#include "graph/io/format_registry.h"
#include "graph/io/format_detect.h"
#include "graph/io/open_options.h"
#include "tools/headless_graph_loader.h"

#include "tools/cli/cli_common.h"
#include "tools/cli/check_formats.h"
#include "tools/cli/kernels/kernel_distance_v1.h"
#include "tools/cli/kernels/kernel_reachability_v2.h"
#include "tools/cli/kernels/kernel_walks_v3.h"
#include "tools/cli/kernels/kernel_prominence_v4.h"
#include "tools/cli/kernels/kernel_io_roundtrip_v5.h"
#include "tools/cli/kernels/kernel_clustering_v6.h"
#include "tools/cli/kernels/kernel_connectivity_v7.h"
#include "tools/cli/kernels/kernel_vertex_connectivity_v9.h"
#include "tools/cli/kernels/kernel_matrix_v8.h"
#include "tools/cli/kernels/kernel_signed_v10.h"
#include "tools/cli/kernels/kernel_community_v13.h"
#include "tools/cli/kernels/kernel_gdelt_v11.h"
#include "tools/cli/kernels/kernel_format_detect_v12.h"

namespace
{
    // QString::toInt()/toDouble() silently return 0 on unparseable input (e.g. "-f graphml"
    // instead of "-f 1") instead of failing - the caller can't tell a genuine 0 from a typo,
    // and a value like "-f" happened to still "work" here since the loader falls back to
    // file-extension auto-detection, masking the mistake entirely. These wrappers use the
    // ok-flag overloads to reject bad input outright instead of silently defaulting to 0.
    bool parseIntArg(const QCommandLineParser &cli, const QCommandLineOption &opt, int &out)
    {
        bool ok = false;
        const QString raw = cli.value(opt);
        out = raw.toInt(&ok);
        if (!ok)
        {
            QTextStream(stderr) << "ERROR: --" << opt.names().last() << " expects an integer, got \""
                                 << raw << "\"\n";
        }
        return ok;
    }

    bool parseDoubleArg(const QCommandLineParser &cli, const QCommandLineOption &opt, qreal &out)
    {
        bool ok = false;
        const QString raw = cli.value(opt);
        out = raw.toDouble(&ok);
        if (!ok)
        {
            QTextStream(stderr) << "ERROR: --" << opt.names().last() << " expects a number, got \""
                                 << raw << "\"\n";
        }
        return ok;
    }
}

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    QCommandLineParser cli;
    cli.addHelpOption();
    cli.addVersionOption();

    QCommandLineOption verboseOpt(QStringList() << "b" << "verbose", "Verbose debug output.");
    QCommandLineOption strictOpt(QStringList() << "strict", "Fail on timing regressions (io_roundtrip kernel).");
    QCommandLineOption fileOpt(QStringList() << "i" << "input", "Input network file path.", "path");
    QCommandLineOption typeOpt(QStringList() << "f" << "format",
                               "File type, as a number: " + SocNetV::IO::fileTypeNumbersHelp() + ". Default 1 (GraphML).", "int", "1");
    QCommandLineOption delimOpt(QStringList() << "d" << "delim", "Delimiter of an adjacency matrix or edge list: space (space or tab), tab, comma, semicolon, pipe, or the text itself.", "str", " ");
    QCommandLineOption twoModeOpt(QStringList() << "m" << "two-mode", "Two-mode int.", "int", "0");
    QCommandLineOption labelsOpt(QStringList() << "l" << "labels", "Adjacency has labels (0/1).", "int", "0");

    QCommandLineOption centralitiesOpt(QStringList() << "c" << "centralities", "Compute centralities (0/1).", "int", "1");
    QCommandLineOption weightsOpt(QStringList() << "w" << "weights", "Consider weights (0/1).", "int", "0");
    QCommandLineOption invWeightsOpt(QStringList() << "x" << "inverse-weights", "Inverse weights (0/1).", "int", "1");
    QCommandLineOption dropIsoOpt(QStringList() << "k" << "drop-isolates", "Drop isolates (0/1).", "int", "0");

    QCommandLineOption dumpJsonOpt(QStringList() << "j" << "dump-json", "Write JSON.", "path");
    QCommandLineOption compareJsonOpt(QStringList() << "p" << "compare-json", "Compare JSON.", "path");

    QCommandLineOption checkFormatsOpt(QStringList() << "check-formats",
                                       "Self-check of the file format registry (needs no input file).");

    QCommandLineOption exportToOpt(QStringList() << "export-to",
                                   "Write the loaded network to this file and stop; no kernel runs. The format is "
                                   "--export-format, by default the one of -f. Prints EXPORT_OK=1 and exits 0 on success, "
                                   "1 if the load or the write fails, 2 for a format that cannot be exported.",
                                   "path");

    QCommandLineOption exportFormatOpt(QStringList() << "export-format",
                                       "File type of --export-to, as a number: " + SocNetV::IO::fileTypeNumbersHelp() +
                                           ". Only the formats the app can export are accepted. Default: the value of -f.",
                                       "int", "-1");

    QCommandLineOption detectFormatOpt(QStringList() << "detect-format",
                                       "Print what the format detection finds for the --input file (needs no -f).");

    QCommandLineOption detectDataDirOpt(QStringList() << "detect-data-dir",
                                        "For --kernel format_detect: folder the manifest's file names are relative to "
                                        "(default: src/data, found from the manifest's own folder).",
                                        "dir");

    QCommandLineOption benchOpt(QStringList() << "bench",
                                "Benchmark compute kernel (distance only).",
                                "N", "0");

    QCommandLineOption kernelOpt(QStringList() << "kernel",
                                 "Kernel: distance|reachability|walks_matrix|prominence|io_roundtrip|clustering|connectivity|matrix|vertex_connectivity|signed|community",
                                 "name", "distance");

    QCommandLineOption walksLenOpt(QStringList() << "walks-length",
                                   "Walks length K for walks_matrix (K>=1).",
                                   "K", "0");

    QCommandLineOption connTypeOpt(QStringList() << "connectivity-type",
                                   "Connectivity type for --kernel connectivity on directed graphs: weak|strong.",
                                   "type", "weak");

    QCommandLineOption connModeOpt(QStringList() << "conn-mode",
                                   "Mode for --kernel vertex_connectivity: local|global.",
                                   "mode", "global");
    QCommandLineOption connSourceOpt(QStringList() << "conn-source",
                                     "Source node number for --kernel vertex_connectivity --conn-mode local.",
                                     "int", "-1");
    QCommandLineOption connTargetOpt(QStringList() << "conn-target",
                                     "Target node number for --kernel vertex_connectivity --conn-mode local.",
                                     "int", "-1");

    QCommandLineOption gdeltEntityOpt(QStringList() << "gdelt-entity",
                                      "For -f 10 (GDELT GKG): entity type of the nodes: "
                                      "persons|organizations|themes|locations.",
                                      "type", "persons");
    QCommandLineOption gdeltMinWeightOpt(QStringList() << "gdelt-min-weight",
                                         "For -f 10 (GDELT GKG): keep only ties seen in at least "
                                         "this many articles.",
                                         "int", "1");
    QCommandLineOption gdeltMaxEntitiesOpt(QStringList() << "gdelt-max-entities",
                                           "For -f 10 (GDELT GKG): skip articles listing more distinct "
                                           "entities than this. 0 = no limit.",
                                           "int", "40");

    QCommandLineOption gdeltZipDirOpt(QStringList() << "gdelt-zip-dir",
                                      "For --kernel gdelt: directory of .zip files to run through the "
                                      "GDELT zip reader; each file's outcome is recorded.",
                                      "dir");

    QCommandLineOption gdeltAddFileOpt(QStringList() << "gdelt-add-file",
                                       "For -f 10 (GDELT GKG): another GKG file (unzipped or .zip) read into "
                                       "the same network. May be given several times.",
                                       "path");
    QCommandLineOption gdeltColorByToneOpt(QStringList() << "gdelt-color-by-tone",
                                           "For -f 10 (GDELT GKG): color each tie by its mean tone "
                                           "(red = negative, blue = positive).");
    QCommandLineOption gdeltActorsOpt(QStringList() << "gdelt-actors",
                                      "For -f 11 (GDELT events): what a node is: full (the whole CAMEO actor "
                                      "code) | country (the actor's country code only).",
                                      "level", "full");
    QCommandLineOption gdeltWeightOpt(QStringList() << "gdelt-weight",
                                      "For -f 11 (GDELT events): the tie weight: events (number of events) | "
                                      "goldstein (mean Goldstein scale, signed).",
                                      "mode", "events");
    QCommandLineOption gdeltEventClassOpt(QStringList() << "gdelt-event-class",
                                          "For -f 11 (GDELT events): use all events, only cooperation "
                                          "(quad class 1-2) or only conflict (3-4): all|cooperation|conflict.",
                                          "class", "all");
    QCommandLineOption gdeltRootOnlyOpt(QStringList() << "gdelt-root-only",
                                        "For -f 11 (GDELT events): use only root events.");
    QCommandLineOption gdeltUndirectedOpt(QStringList() << "gdelt-undirected",
                                          "For -f 11 (GDELT events): one undirected tie per pair of actors, "
                                          "merging both directions (default: directed, Actor1 -> Actor2).");
    QCommandLineOption gdeltColorByGoldsteinOpt(QStringList() << "gdelt-color-by-goldstein",
                                                "For -f 11 (GDELT events): color each tie by its mean Goldstein "
                                                "scale (red = conflict, blue = cooperation).");
    QCommandLineOption gdeltSlotsOpt(QStringList() << "gdelt-slots",
                                     "For --kernel gdelt: START,COUNT - lists the file names of COUNT "
                                     "consecutive 15-minute slots from START (YYYYMMDDHHMMSS, UTC).",
                                     "start,count");
    QCommandLineOption gdeltIndexDirOpt(QStringList() << "gdelt-index-dir",
                                        "For --kernel gdelt: directory of index files (*.txt, as served "
                                        "as lastupdate.txt); the newest slot of each feed is recorded.",
                                        "dir");

    QCommandLineOption verifyNaiveOpt(QStringList() << "verify-naive",
                                      "For --kernel vertex_connectivity --conn-mode global: also runs "
                                      "graphConnectivityNaive() (the full O(n^2) pairwise sweep) and "
                                      "reports a mismatch against graphConnectivity() (Esfahanian-Hakimi, "
                                      "#281) if the two disagree.");

    QCommandLineOption katzAlphaOpt(QStringList() << "katz-alpha",
                                    "Attenuation factor alpha for --kernel prominence's Katz Centrality "
                                    "(must satisfy |alpha| < 1/lambda_max or the report will be all-zero). "
                                    "Omit to skip Katz Centrality entirely.",
                                    "alpha", "-1");

    QCommandLineOption bonacichAlphaOpt(QStringList() << "bonacich-alpha",
                                        "Overall scale factor alpha for --kernel prominence's Bonacich "
                                        "Power Centrality. Requires --bonacich-beta too. Omit to skip "
                                        "Bonacich Power Centrality entirely.",
                                        "alpha", "-1");

    QCommandLineOption bonacichBetaOpt(QStringList() << "bonacich-beta",
                                       "Attenuation factor beta for --kernel prominence's Bonacich Power "
                                       "Centrality (must satisfy |beta| < 1/lambda_max or the report will "
                                       "be all-zero). May be negative.",
                                       "beta", "0");

    QCommandLineOption pnModeOpt(QStringList() << "pn-mode",
                                "Mode for --kernel prominence's PN Centrality (WS18 P3): "
                                "off|all|out|in. \"all\" is undirected-only, \"out\"/\"in\" are "
                                "directed-only. Omit (\"off\") to skip PN Centrality entirely.",
                                "mode", "off");

    QCommandLineOption similarityMeasureOpt(QStringList() << "similarity-measure",
                                            "Measure for --kernel matrix's similarity category: "
                                            "simple_matching|jaccard|pearson.",
                                            "measure", "simple_matching");

    QCommandLineOption similarityInputOpt(QStringList() << "similarity-input",
                                          "Input matrix for --kernel matrix's similarity category: "
                                          "adjacency|distances.",
                                          "input", "adjacency");

    QCommandLineOption dissimilarityMeasureOpt(QStringList() << "dissimilarity-measure",
                                               "Measure for --kernel matrix's dissimilarity category: "
                                               "euclidean|manhattan|jaccard|hamming|chebyshev.",
                                               "measure", "euclidean");

    QCommandLineOption clusteringMethodOpt(QStringList() << "clustering-method",
                                           "Linkage method for --kernel clustering's hierarchical "
                                           "clustering category: single|complete|average|upgma. "
                                           "'average' is WPGMA (unweighted mean of prior cluster "
                                           "distances); 'upgma' weights by each old cluster's size.",
                                           "method", "average");

    QCommandLineOption communityResolutionOpt(QStringList() << "resolution",
                                              "Resolution of --kernel community (Louvain): above 0, default 1. "
                                              "Above 1 gives more, smaller communities; below 1 fewer, larger ones.",
                                              "gamma", "1");

    QCommandLineOption clusteringInputOpt(QStringList() << "clustering-input",
                                          "Input matrix for --kernel clustering's hierarchical "
                                          "clustering category: adjacency|distances.",
                                          "input", "adjacency");

    cli.addOption(verboseOpt);
    cli.addOption(strictOpt);
    cli.addOption(fileOpt);
    cli.addOption(typeOpt);
    cli.addOption(delimOpt);
    cli.addOption(twoModeOpt);
    cli.addOption(labelsOpt);
    cli.addOption(centralitiesOpt);
    cli.addOption(weightsOpt);
    cli.addOption(invWeightsOpt);
    cli.addOption(dropIsoOpt);
    cli.addOption(dumpJsonOpt);
    cli.addOption(compareJsonOpt);
    cli.addOption(benchOpt);
    cli.addOption(kernelOpt);
    cli.addOption(checkFormatsOpt);
    cli.addOption(detectFormatOpt);
    cli.addOption(exportToOpt);
    cli.addOption(exportFormatOpt);
    cli.addOption(detectDataDirOpt);
    cli.addOption(walksLenOpt);
    cli.addOption(connTypeOpt);
    cli.addOption(connModeOpt);
    cli.addOption(connSourceOpt);
    cli.addOption(connTargetOpt);
    cli.addOption(gdeltEntityOpt);
    cli.addOption(gdeltMinWeightOpt);
    cli.addOption(gdeltMaxEntitiesOpt);
    cli.addOption(gdeltZipDirOpt);
    cli.addOption(gdeltAddFileOpt);
    cli.addOption(gdeltColorByToneOpt);
    cli.addOption(gdeltActorsOpt);
    cli.addOption(gdeltWeightOpt);
    cli.addOption(gdeltEventClassOpt);
    cli.addOption(gdeltRootOnlyOpt);
    cli.addOption(gdeltUndirectedOpt);
    cli.addOption(gdeltColorByGoldsteinOpt);
    cli.addOption(gdeltSlotsOpt);
    cli.addOption(gdeltIndexDirOpt);
    cli.addOption(verifyNaiveOpt);
    cli.addOption(katzAlphaOpt);
    cli.addOption(bonacichAlphaOpt);
    cli.addOption(bonacichBetaOpt);
    cli.addOption(pnModeOpt);
    cli.addOption(similarityMeasureOpt);
    cli.addOption(similarityInputOpt);
    cli.addOption(dissimilarityMeasureOpt);
    cli.addOption(communityResolutionOpt);
    cli.addOption(clusteringMethodOpt);
    cli.addOption(clusteringInputOpt);

    cli.process(app);

    cli::CliConfig cfg;

    cfg.verbose = cli.isSet(verboseOpt);
    cfg.strict = cli.isSet(strictOpt);

    if (!cfg.verbose)
    {
        // Kill qDebug/qInfo output from Qt + your code (keeps warnings/criticals)
        qInstallMessageHandler([](QtMsgType type, const QMessageLogContext &, const QString &msg)
                               {
        if (type == QtWarningMsg || type == QtCriticalMsg || type == QtFatalMsg)
        {
            QTextStream(stderr) << msg << "\n";
        } });
        // WS14: the message handler above only discards output AFTER a message has already
        // been formatted -- it does nothing for qCDebug(category)'s actual cost-saving
        // mechanism, which is skipping argument evaluation BEFORE formatting, gated by the
        // category's own enabled/disabled state. Without this, a converted category (e.g.
        // socnetv.engine) defaults to enabled here and every qCDebug() call still pays full
        // formatting cost, just to have the result thrown away by the handler above -- the
        // exact "format-then-discard" tax WS14 exists to eliminate. Explicitly disabling the
        // categories is what actually lets the category-gate short-circuit take effect.
        QLoggingCategory::setFilterRules("default.debug=false\n"
                                         "socnetv.*.debug=false");
    }
    cfg.inputPath = cli.value(fileOpt);
    cfg.delimiter = cli.value(delimOpt);
    {
        QString named;
        if (SocNetV::IO::delimiterFromName(cfg.delimiter, &named))
            cfg.delimiter = named; // "tab", "comma", ...: the same names as --delimiter of the app
    }

    int hasLabelsRaw = 0, computeCentralitiesRaw = 0, considerWeightsRaw = 0,
        inverseWeightsRaw = 0, dropIsolatesRaw = 0, benchRunsRaw = 0, walksLength = 0;

    bool argsOk = true;
    argsOk &= parseIntArg(cli, typeOpt, cfg.fileFormat);
    argsOk &= parseIntArg(cli, twoModeOpt, cfg.twoMode);
    argsOk &= parseIntArg(cli, labelsOpt, hasLabelsRaw);
    argsOk &= parseIntArg(cli, centralitiesOpt, computeCentralitiesRaw);
    argsOk &= parseIntArg(cli, weightsOpt, considerWeightsRaw);
    argsOk &= parseIntArg(cli, invWeightsOpt, inverseWeightsRaw);
    argsOk &= parseIntArg(cli, dropIsoOpt, dropIsolatesRaw);
    argsOk &= parseIntArg(cli, benchOpt, benchRunsRaw);
    argsOk &= parseIntArg(cli, walksLenOpt, walksLength);
    argsOk &= parseIntArg(cli, connSourceOpt, cfg.connSource);
    argsOk &= parseIntArg(cli, connTargetOpt, cfg.connTarget);
    argsOk &= parseIntArg(cli, gdeltMinWeightOpt, cfg.gdeltMinWeight);
    argsOk &= parseIntArg(cli, gdeltMaxEntitiesOpt, cfg.gdeltMaxEntities);
    cfg.gdeltEntity = cli.value(gdeltEntityOpt);
    cfg.gdeltZipDir = cli.value(gdeltZipDirOpt);
    cfg.detectDataDir = cli.value(detectDataDirOpt);
    cfg.gdeltAddFiles = cli.values(gdeltAddFileOpt);
    cfg.gdeltColorByTone = cli.isSet(gdeltColorByToneOpt);
    cfg.gdeltActors = cli.value(gdeltActorsOpt);
    cfg.gdeltWeight = cli.value(gdeltWeightOpt);
    cfg.gdeltEventClass = cli.value(gdeltEventClassOpt);
    cfg.gdeltRootOnly = cli.isSet(gdeltRootOnlyOpt);
    cfg.gdeltUndirected = cli.isSet(gdeltUndirectedOpt);
    cfg.gdeltColorByGoldstein = cli.isSet(gdeltColorByGoldsteinOpt);
    cfg.gdeltSlots = cli.value(gdeltSlotsOpt);
    cfg.gdeltIndexDir = cli.value(gdeltIndexDirOpt);
    cfg.verifyNaive = cli.isSet(verifyNaiveOpt);
    argsOk &= parseDoubleArg(cli, katzAlphaOpt, cfg.katzAlpha);
    argsOk &= parseDoubleArg(cli, bonacichAlphaOpt, cfg.bonacichAlpha);
    argsOk &= parseDoubleArg(cli, bonacichBetaOpt, cfg.bonacichBeta);
    if (!argsOk)
    {
        return 2;
    }

    cfg.hasLabels = (hasLabelsRaw != 0);
    cfg.computeCentralities = (computeCentralitiesRaw != 0);
    cfg.considerWeights = (considerWeightsRaw != 0);
    cfg.inverseWeights = (inverseWeightsRaw != 0);
    cfg.dropIsolates = (dropIsolatesRaw != 0);

    cfg.dumpJsonPath = cli.value(dumpJsonOpt);
    cfg.compareJsonPath = cli.value(compareJsonOpt);

    cfg.benchRuns = (benchRunsRaw > 0) ? benchRunsRaw : 0;

    cfg.kernel = cli.value(kernelOpt).trimmed().toLower();
    cfg.connectivityType = cli.value(connTypeOpt).trimmed().toLower();
    cfg.connMode = cli.value(connModeOpt).trimmed().toLower();
    cfg.similarityMeasure = cli.value(similarityMeasureOpt).trimmed().toLower();
    cfg.similarityInput = cli.value(similarityInputOpt).trimmed().toLower();
    cfg.dissimilarityMeasure = cli.value(dissimilarityMeasureOpt).trimmed().toLower();
    cfg.clusteringMethod = cli.value(clusteringMethodOpt).trimmed().toLower();
    cfg.clusteringInput = cli.value(clusteringInputOpt).trimmed().toLower();
    cfg.pnMode = cli.value(pnModeOpt).trimmed().toLower();
    {
        bool resolutionOk = false;
        cfg.communityResolution = cli.value(communityResolutionOpt).toDouble(&resolutionOk);
        if (!resolutionOk || !(cfg.communityResolution > 0))
        {
            QTextStream(stderr) << "ERROR: --resolution must be a number above 0\n";
            return 2;
        }
    }

    if (cli.isSet(checkFormatsOpt))
        return cli::runCheckFormats(cfg.inputPath, cfg.fileFormat, cfg.detectDataDir);

    if (cfg.inputPath.isEmpty())
    {
        QTextStream(stderr) << "ERROR: --input is required\n";
        return 2;
    }

    if (cli.isSet(detectFormatOpt))
    {
        const SocNetV::IO::DetectionResult d = SocNetV::IO::detectFormatFile(cfg.inputPath);
        cli::printKV("FILE", QFileInfo(cfg.inputPath).fileName());
        cli::printKV("DETECT_KIND", SocNetV::IO::detectionKindName(d.kind));
        QStringList candidates;
        for (const SocNetV::IO::FormatCandidate &c : d.candidates)
        {
            const SocNetV::IO::FormatInfo *info = SocNetV::IO::fileFormatInfo(c.fileType);
            candidates << QStringLiteral("%1:%2").arg(info ? info->id : QString::number(c.fileType)).arg(c.score);
        }
        cli::printKV("DETECT_CANDIDATES", candidates.join(QLatin1Char(',')));
        cli::printKV("DETECT_NAME", d.unsupportedName);
        cli::printKV("DETECT_CONTAINER", d.container);
        cli::printKV("DETECT_ENCODING", d.encoding);
        cli::printKV("DETECT_BOM", d.hasBom ? 1 : 0);
        cli::printKV("DETECT_LINE_ENDING", d.lineEnding);
        cli::printKV("DETECT_SAMPLE_CUT", d.sampleCut ? 1 : 0);
        cli::printKV("DETECT_WEAK", d.weak ? 1 : 0);
        cli::printKV("DETECT_DELIMITER", d.delimiter == QLatin1Char('\t') ? QStringLiteral("tab") : QString(d.delimiter));
        cli::printKV("DETECT_DELIMITER_CERTAIN", d.delimiterCertain ? 1 : 0);
        cli::printKV("DETECT_COLUMNS", d.columns);
        cli::printKV("DETECT_ROWS", d.rows);
        cli::printKV("DETECT_LABELS", d.firstLineIsLabels ? 1 : 0);
        cli::printKV("DETECT_NOTES", d.notes.join(QStringLiteral("; ")));
        return 0;
    }

    // The format detection kernel reads a manifest, not a network: it runs before any load.
    if (cfg.kernel == "format_detect")
        return cli::runKernelFormatDetectV12(cfg);

    if (cfg.benchRuns > 0 && cfg.kernel != "distance" && cfg.kernel != "prominence")
    {
        QTextStream(stderr) << "ERROR: --bench is only supported with --kernel distance or prominence\n";
        return 2;
    }

    if (cfg.similarityMeasure != "simple_matching" && cfg.similarityMeasure != "jaccard"
        && cfg.similarityMeasure != "pearson")
    {
        QTextStream(stderr) << "ERROR: --similarity-measure must be one of "
                                "simple_matching|jaccard|pearson\n";
        return 2;
    }

    if (cfg.similarityInput != "adjacency" && cfg.similarityInput != "distances")
    {
        QTextStream(stderr) << "ERROR: --similarity-input must be one of adjacency|distances\n";
        return 2;
    }

    if (cfg.pnMode != "off" && cfg.pnMode != "all" && cfg.pnMode != "out" && cfg.pnMode != "in")
    {
        QTextStream(stderr) << "ERROR: --pn-mode must be one of off|all|out|in\n";
        return 2;
    }

    if (cfg.dissimilarityMeasure != "euclidean" && cfg.dissimilarityMeasure != "manhattan"
        && cfg.dissimilarityMeasure != "jaccard" && cfg.dissimilarityMeasure != "hamming"
        && cfg.dissimilarityMeasure != "chebyshev")
    {
        QTextStream(stderr) << "ERROR: --dissimilarity-measure must be one of "
                                "euclidean|manhattan|jaccard|hamming|chebyshev\n";
        return 2;
    }

    if (cfg.clusteringMethod != "single" && cfg.clusteringMethod != "complete"
        && cfg.clusteringMethod != "average" && cfg.clusteringMethod != "upgma")
    {
        QTextStream(stderr) << "ERROR: --clustering-method must be one of "
                                "single|complete|average|upgma\n";
        return 2;
    }

    if (cfg.clusteringInput != "adjacency" && cfg.clusteringInput != "distances")
    {
        QTextStream(stderr) << "ERROR: --clustering-input must be one of adjacency|distances\n";
        return 2;
    }

    // --export-to: the format must be one the app can write, checked before the file is loaded.
    const QString exportPath = cli.value(exportToOpt);
    int exportFormat = cfg.fileFormat;
    if (cli.isSet(exportToOpt))
    {
        if (cli.isSet(exportFormatOpt) && !parseIntArg(cli, exportFormatOpt, exportFormat))
            return 2;
        const SocNetV::IO::FormatInfo *exportInfo = SocNetV::IO::fileFormatInfo(exportFormat);
        if (exportPath.isEmpty() || !exportInfo || !exportInfo->canExport)
        {
            QTextStream(stderr) << "ERROR: --export-to needs a file name and an exportable --export-format "
                                   "(or -f), got format " << exportFormat << "\n";
            return 2;
        }
    }

    GdeltGkg::Options gdeltOptions;
    if (!GdeltGkg::entityTypeFromString(cfg.gdeltEntity, &gdeltOptions.entity))
    {
        QTextStream(stderr) << "ERROR: --gdelt-entity must be one of "
                               "persons|organizations|themes|locations\n";
        return 2;
    }
    if (cfg.gdeltMinWeight < 1 || cfg.gdeltMaxEntities < 0)
    {
        QTextStream(stderr) << "ERROR: --gdelt-min-weight must be >= 1 and "
                               "--gdelt-max-entities >= 0\n";
        return 2;
    }
    gdeltOptions.minEdgeWeight = cfg.gdeltMinWeight;
    gdeltOptions.maxEntitiesPerArticle = cfg.gdeltMaxEntities;
    gdeltOptions.additionalFiles = cfg.gdeltAddFiles;
    gdeltOptions.colorByTone = cfg.gdeltColorByTone;

    GdeltEvents::Options gdeltEventOptions;
    if (!GdeltEvents::actorLevelFromString(cfg.gdeltActors, &gdeltEventOptions.actors) ||
        !GdeltEvents::weightModeFromString(cfg.gdeltWeight, &gdeltEventOptions.weight) ||
        !GdeltEvents::eventClassFromString(cfg.gdeltEventClass, &gdeltEventOptions.eventClass))
    {
        QTextStream(stderr) << "ERROR: --gdelt-actors must be full|country, --gdelt-weight "
                               "events|goldstein, --gdelt-event-class all|cooperation|conflict\n";
        return 2;
    }
    gdeltEventOptions.rootOnly = cfg.gdeltRootOnly;
    gdeltEventOptions.minEdgeWeight = cfg.gdeltMinWeight;
    gdeltEventOptions.directed = !cfg.gdeltUndirected;
    gdeltEventOptions.additionalFiles = cfg.gdeltAddFiles;
    gdeltEventOptions.colorByGoldstein = cfg.gdeltColorByGoldstein;

    Graph g;
    // A GDELT event network with Goldstein weights can hold weight-0 ties; the GUI shows zero-weight
    // edges by default (Settings), so the headless run does too.
    if (cfg.fileFormat == FileType::GDELT_EVENTS)
        g.showZeroWeightEdgesSet(true);

    const auto load = loadGraphHeadless(
        g,
        cfg.inputPath,
        "UTF-8",
        cfg.fileFormat,
        cfg.delimiter,
        cfg.twoMode,
        cfg.hasLabels,
        gdeltOptions,
        gdeltEventOptions);

    cli::printKV("LOAD_OK", load.ok ? "1" : "0");
    cli::printKV("FILE", QFileInfo(cfg.inputPath).fileName());
    cli::printKV("FILETYPE", load.fileType);
    cli::printKV("N", load.totalNodes);
    cli::printKV("LOAD_MS", load.elapsedTime);
    cli::printKV("LOAD_MSG", load.message);

    if (!load.ok)
        return 1;

    // now safe to derive from graph state
    const int ties_graph = load.tiesGraph;
    const int links_sna = g.isDirected() ? ties_graph : (2 * ties_graph);

    cli::printKV("DIRECTED", g.isDirected() ? 1 : 0);
    cli::printKV("SYMMETRIC", g.isSymmetric() ? 1 : 0);
    cli::printKV("WEIGHTED", g.isWeighted() ? 1 : 0);
    cli::printKV("RELATIONS", g.relations());
    cli::printKV("TIES_GRAPH", ties_graph);
    cli::printKV("LINKS_SNA", links_sna);
    if (cli.isSet(exportToOpt))
    {
        bool saveFailed = false;
        QObject::connect(&g, &Graph::signalGraphSavedStatus, [&saveFailed](const int &status)
                         { saveFailed = saveFailed || status == FileType::UNRECOGNIZED; });
        g.saveToFile(exportPath, exportFormat, true /*saveEdgeWeights*/, false /*saveZeroWeightEdges*/);
        const bool exported = !saveFailed && QFileInfo::exists(exportPath);
        cli::printKV("EXPORT_OK", exported ? 1 : 0);
        cli::printKV("EXPORT_FORMAT", exportFormat);
        cli::printKV("EXPORT_FILE", exportPath);
        return exported ? 0 : 1;
    }
    if (cfg.kernel == "io_roundtrip")
    {
        cli::printKV("KERNEL_DESC",
                     "io_roundtrip: load -> save(same-format) -> reload; compares per-relation signatures from the reloaded file");
    }

    if (cfg.kernel == "distance")
        return cli::runKernelDistanceV1(cfg, load, g);

    if (cfg.kernel == "reachability")
        return cli::runKernelReachabilityV2(cfg, load, g);

    if (cfg.kernel == "walks_matrix")
        return cli::runKernelWalksV3(cfg, load, g, walksLength);

    if (cfg.kernel == "prominence")
        return cli::runKernelProminenceV4(cfg, load, g);

    if (cfg.kernel == "io_roundtrip")
        return cli::runKernelIoRoundtripV5(cfg, load, g);

    if (cfg.kernel == "clustering")
        return runKernelClusteringV6(cfg, load, g);

    if (cfg.kernel == "connectivity")
        return cli::runKernelConnectivityV7(cfg, load, g);

    if (cfg.kernel == "matrix")
        return cli::runKernelMatrixV8(cfg, load, g);

    if (cfg.kernel == "vertex_connectivity")
        return cli::runKernelVertexConnectivityV9(cfg, load, g);

    if (cfg.kernel == "signed")
        return cli::runKernelSignedV10(cfg, load, g);

    if (cfg.kernel == "gdelt")
        return cli::runKernelGdeltV11(cfg, load, g);

    if (cfg.kernel == "community")
        return cli::runKernelCommunityV13(cfg, load, g);

    QTextStream(stderr) << "ERROR: unsupported --kernel: " << cfg.kernel << "\n";
    return 2;
}
