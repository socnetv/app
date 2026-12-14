// SPDX-License-Identifier: GPL-3.0-or-later
// SocNetV - Social Network Visualizer
//
// Prominence kernel (schema v4) for socnetv-cli.
// Covers ALL centrality + prestige indices stored on GraphVertex.

#include "kernel_prominence_v4.h"

#include "graph.h"
#include "graphvertex.h"
#include "tools/cli/cli_common.h"
#include "tools/headless_graph_loader.h"

#include <QElapsedTimer>
#include <QFileInfo>
#include <QJsonArray>
#include <QTextStream>

#include <algorithm>
#include <numeric>
#include <vector>

namespace cli
{

    // ------------------------------
    // Per-node builder
    // ------------------------------

    static QJsonArray buildPerNodeArrayV4(Graph &g, bool katzEnabled, bool bonacichEnabled, bool pnEnabled)
    {
        QJsonArray arr;

        const QList<int> verts = g.verticesList(); // deterministic order
        for (int v : verts)
        {
            GraphVertex *gv = g.vertexPtr(v);
            if (!gv)
                continue;

            QJsonObject o;
            o["id"] = v;
            o["label"] = gv->label();

            // ---- Katz (optional - only computed/valid when katzEnabled) ----
            if (katzEnabled)
            {
                o["KC"] = d2s(gv->KC());
                o["SKC"] = d2s(gv->SKC());
            }

            // ---- Bonacich (optional - only computed/valid when bonacichEnabled) ----
            if (bonacichEnabled)
            {
                o["BPC"] = d2s(gv->BPC());
                o["SBPC"] = d2s(gv->SBPC());
            }

            // ---- PN Centrality (WS18 P3, optional - only computed/valid when pnEnabled) ----
            if (pnEnabled)
            {
                o["PN"] = d2s(gv->PN());
            }

            // ---- Centrality ----
            o["DC"] = d2s(gv->DC());
            o["SDC"] = d2s(gv->SDC());

            // ---- Signed degree (WS18 P3) - always computed, no gating flag needed: unlike
            // Katz/Bonacich there's no user-supplied parameter with no meaningful default, same
            // cost/parameter profile as DC above. ----
            o["signedDegreePos"] = d2s(gv->signedDegreePos());
            o["signedDegreeNeg"] = d2s(gv->signedDegreeNeg());
            o["signedDegreeRatio"] = d2s(gv->signedDegreeRatio());
            o["signedDegreeNet"] = d2s(gv->signedDegreeNet());

            o["CC"] = d2s(gv->CC());
            o["SCC"] = d2s(gv->SCC());

            o["BC"] = d2s(gv->BC());
            o["SBC"] = d2s(gv->SBC());

            o["SC"] = d2s(gv->SC());
            o["SSC"] = d2s(gv->SSC());

            o["PC"] = d2s(gv->PC());
            o["SPC"] = d2s(gv->SPC());

            o["IC"] = d2s(gv->IC());
            o["SIC"] = d2s(gv->SIC());

            o["EVC"] = d2s(gv->EVC());
            o["SEVC"] = d2s(gv->SEVC());

            o["IRCC"] = d2s(gv->IRCC());
            o["SIRCC"] = d2s(gv->SIRCC());

            const qreal ecc = gv->eccentricity();
            o["eccentricity"] = d2s(ecc);
            o["eccentricity_inf"] = (ecc >= 2147483647.0);

            // ---- Prestige ----
            o["DP"] = d2s(gv->DP());
            o["SDP"] = d2s(gv->SDP());

            o["PP"] = d2s(gv->PP());
            o["SPP"] = d2s(gv->SPP());

            o["PRP"] = d2s(gv->PRP());
            o["SPRP"] = d2s(gv->SPRP());

            arr.append(o);
        }

        return arr;
    }

    // ------------------------------
    // JSON builder
    // ------------------------------

    static QJsonObject buildGoldenJsonV4(
        const QString &inputPath,
        int fileFormat,
        const HeadlessLoadResult &load,
        Graph &g,
        const CliConfig &cfg)
    {
        QJsonObject root;
        root["schema_version"] = 4;
        root["kernel"] = "prominence";

        QJsonObject dataset;
        dataset["path"] = inputPath;
        dataset["name"] = QFileInfo(inputPath).fileName();
        dataset["filetype"] = fileFormat;
        root["dataset"] = dataset;

        const bool katzEnabled = (cfg.katzAlpha >= 0);
        const bool bonacichEnabled = (cfg.bonacichAlpha >= 0);
        const bool pnEnabled = (cfg.pnMode != "off");

        QJsonObject run;
        run["considerWeights"] = cfg.considerWeights;
        run["inverseWeights"] = cfg.inverseWeights;
        run["dropIsolates"] = cfg.dropIsolates;
        run["katzEnabled"] = katzEnabled;
        if (katzEnabled)
            run["katzAlpha"] = d2s(cfg.katzAlpha);
        run["bonacichEnabled"] = bonacichEnabled;
        if (bonacichEnabled)
        {
            run["bonacichAlpha"] = d2s(cfg.bonacichAlpha);
            run["bonacichBeta"] = d2s(cfg.bonacichBeta);
        }
        run["pnEnabled"] = pnEnabled;
        if (pnEnabled)
            run["pnMode"] = cfg.pnMode;
        root["run"] = run;

        const int ties_graph = load.tiesGraph; // canonical, already correct
        // links_sna is the SNA convention: undirected ties are counted as 2 arcs.
        const int links_sna = g.isDirected() ? ties_graph : (2 * ties_graph);

        QJsonObject counts;
        counts["nodes"] = load.totalNodes;
        counts["links_sna"] = links_sna;
        counts["ties_graph"] = ties_graph;
        root["counts"] = counts;

        QJsonObject graph;
        graph["directed"] = g.isDirected();
        graph["weighted"] = g.isWeighted();
        graph["symmetric"] = g.isSymmetric();
        root["graph"] = graph;

        // Metrics (add density so golden JSONs carry it)
        QJsonObject metrics;
        metrics["density"] = d2s(g.graphDensity());
        metrics["spectralRadius"] = d2s(g.estimateSpectralRadius(cfg.considerWeights,
                                                                  cfg.inverseWeights,
                                                                  cfg.dropIsolates));
        root["metrics"] = metrics;

        root["per_node"] = buildPerNodeArrayV4(g, katzEnabled, bonacichEnabled, pnEnabled);

        QJsonObject loadReport;
        loadReport["ok"] = load.ok;
        loadReport["fileType_signal"] = load.fileType;
        loadReport["load_ms"] = static_cast<qint64>(load.elapsedTime);
        loadReport["load_msg"] = load.message;
        loadReport["net_name"] = load.netName;
        root["load_report"] = loadReport;

        return root;
    }

    // ------------------------------
    // Per-node comparator
    // ------------------------------

    // ---- schema v4 compare ----

    static bool cmpPerNodeArrayV4(const QJsonArray &eArr, const QJsonArray &aArr, bool katzEnabled, bool bonacichEnabled, bool pnEnabled, QTextStream &err)
    {
        if (eArr.size() != aArr.size())
        {
            err << "MISMATCH per_node.size expected=" << eArr.size() << " got=" << aArr.size() << "\n";
            return false;
        }

        bool ok = true;

        auto cmpNodeFieldStrictStr = [&](const QJsonObject &e, const QJsonObject &a, const QString &k, int id)
        {
            const QString ev = e.value(k).toString();
            const QString av = a.value(k).toString();
            if (ev != av)
            {
                err << "MISMATCH per_node id=" << id << " field=" << k
                    << " expected=" << ev << " got=" << av << "\n";
                ok = false;
            }
        };

        auto cmpNodeFieldNumStrTol = [&](const QJsonObject &e, const QJsonObject &a, const QString &k, int id, double tol)
        {
            const QString es = e.value(k).toString();
            const QString as = a.value(k).toString();

            // Both sides legitimately "nan" (a 0/0 ratio) is a match, not a mismatch - see
            // cli_common.cpp's cmpNumStrTol.
            if (es.compare("nan", Qt::CaseInsensitive) == 0 && as.compare("nan", Qt::CaseInsensitive) == 0)
                return;

            bool ok1 = false, ok2 = false;
            const double ev = es.toDouble(&ok1);
            const double av = as.toDouble(&ok2);

            if (!ok1 || !ok2)
            {
                err << "MISMATCH per_node id=" << id << " field=" << k
                    << " non-numeric expected=" << es << " got=" << as << "\n";
                ok = false;
                return;
            }

            if (!almostEqual(ev, av, tol))
            {
                err << "MISMATCH per_node id=" << id << " field=" << k
                    << " expected=" << es << " got=" << as
                    << " (diff=" << d2s(std::abs(ev - av)) << ")\n";
                ok = false;
            }
        };

        auto cmpNodeFieldInt = [&](const QJsonObject &e, const QJsonObject &a, const QString &k, int id)
        {
            const int ev = e.value(k).toInt();
            const int av = a.value(k).toInt();
            if (ev != av)
            {
                err << "MISMATCH per_node id=" << id << " field=" << k
                    << " expected=" << ev << " got=" << av << "\n";
                ok = false;
            }
        };

        auto cmpNodeFieldBool = [&](const QJsonObject &e, const QJsonObject &a, const QString &k, int id)
        {
            const bool ev = e.value(k).toBool();
            const bool av = a.value(k).toBool();
            if (ev != av)
            {
                err << "MISMATCH per_node id=" << id << " field=" << k
                    << " expected=" << (ev ? 1 : 0) << " got=" << (av ? 1 : 0) << "\n";
                ok = false;
            }
        };

        // Same tolerance policy as v1 unless you want tighter/looser:
        constexpr double TOL = kGoldenRelTol;

        for (int i = 0; i < eArr.size(); ++i)
        {
            const QJsonObject e = eArr.at(i).toObject();
            const QJsonObject a = aArr.at(i).toObject();

            const int eid = e.value("id").toInt();
            const int aid = a.value("id").toInt();
            if (eid != aid)
            {
                err << "MISMATCH per_node ordering at index=" << i
                    << " expected_id=" << eid << " got_id=" << aid << "\n";
                ok = false;
                continue;
            }

            cmpNodeFieldInt(e, a, "id", eid);
            cmpNodeFieldStrictStr(e, a, "label", eid);

            // Prominence v4 fields (centralities + prestige + eigenvector + pagerank + IRCC)
            const QStringList numFields = {
                "DC", "SDC",
                "signedDegreePos", "signedDegreeNeg", "signedDegreeRatio", "signedDegreeNet",
                "CC", "SCC",
                "IRCC", "SIRCC",
                "BC", "SBC",
                "SC", "SSC",
                "PC", "SPC",
                "IC", "SIC",
                "EVC", "SEVC",
                "DP", "SDP",
                "PP", "SPP",
                "PRP", "SPRP",
                "eccentricity"};

            // KC/SKC and BPC/SBPC are only populated (on both sides) when this run enabled the
            // corresponding measure - see the "katzEnabled"/"bonacichEnabled" run-config checks
            // in compareGoldenV4() below, which catch an enabled/disabled mismatch between
            // baseline and current run before we get here.
            QStringList allFields = numFields;
            if (katzEnabled)
                allFields << "KC" << "SKC";
            if (bonacichEnabled)
                allFields << "BPC" << "SBPC";
            if (pnEnabled)
                allFields << "PN";

            for (const QString &f : allFields)
                cmpNodeFieldNumStrTol(e, a, f, eid, TOL);

            // Sentinel flag must be exact
            cmpNodeFieldBool(e, a, "eccentricity_inf", eid);
        }

        return ok;
    }

    static int compareGoldenV4(const QJsonObject &expected, const QJsonObject &actual)
    {
        QTextStream err(stderr);

        if (expected.value("schema_version").toInt() != 4 || actual.value("schema_version").toInt() != 4)
        {
            err << "ERROR: schema_version mismatch or unsupported\n";
            return 2;
        }

        bool ok = true;

        ok &= cmpStr(expected, actual, "kernel", err); // should be "prominence"

        const QJsonObject eDataset = expected.value("dataset").toObject();
        const QJsonObject aDataset = actual.value("dataset").toObject();
        ok &= cmpInt(eDataset, aDataset, "filetype", err);
        ok &= cmpStr(eDataset, aDataset, "name", err);

        const QJsonObject eRun = expected.value("run").toObject();
        const QJsonObject aRun = actual.value("run").toObject();
        ok &= cmpBool(eRun, aRun, "considerWeights", err);
        ok &= cmpBool(eRun, aRun, "inverseWeights", err);
        ok &= cmpBool(eRun, aRun, "dropIsolates", err);
        ok &= cmpBool(eRun, aRun, "katzEnabled", err);
        const bool katzEnabled = aRun.value("katzEnabled").toBool();
        ok &= cmpBool(eRun, aRun, "bonacichEnabled", err);
        const bool bonacichEnabled = aRun.value("bonacichEnabled").toBool();
        ok &= cmpBool(eRun, aRun, "pnEnabled", err);
        const bool pnEnabled = aRun.value("pnEnabled").toBool();

        const QJsonObject eCounts = expected.value("counts").toObject();
        const QJsonObject aCounts = actual.value("counts").toObject();
        ok &= cmpInt(eCounts, aCounts, "nodes", err);
        ok &= cmpInt(eCounts, aCounts, "links_sna", err);
        ok &= cmpInt(eCounts, aCounts, "ties_graph", err);

        const QJsonObject eGraph = expected.value("graph").toObject();
        const QJsonObject aGraph = actual.value("graph").toObject();
        ok &= cmpBool(eGraph, aGraph, "directed", err);
        ok &= cmpBool(eGraph, aGraph, "weighted", err);
        ok &= cmpBool(eGraph, aGraph, "symmetric", err);

        const QJsonObject eMetrics = expected.value("metrics").toObject();
        const QJsonObject aMetrics = actual.value("metrics").toObject();
        ok &= cmpNumStrTol(eMetrics, aMetrics, "density", err);
        ok &= cmpNumStrTol(eMetrics, aMetrics, "spectralRadius", err);

        // Per-node (always present in v4)
        const QJsonArray ePN = expected.value("per_node").toArray();
        const QJsonArray aPN = actual.value("per_node").toArray();
        ok &= cmpPerNodeArrayV4(ePN, aPN, katzEnabled, bonacichEnabled, pnEnabled, err);

        if (!ok)
            return 1;

        err << "OK: baseline match\n";
        return 0;
    }

    // ------------------------------
    // Runner
    // ------------------------------

    int runKernelProminenceV4(const CliConfig &cfg,
                              const HeadlessLoadResult &load,
                              Graph &g)
    {
        auto run_compute_once_ms = [&]() -> qint64
        {
            // Force recomputation
            g.resetDistanceCentralityCacheFlags();

            QElapsedTimer t;
            t.start();

            // 1. Geodesic-based centralities
            g.graphDistancesGeodesic(true,
                                     cfg.considerWeights,
                                     cfg.inverseWeights,
                                     cfg.dropIsolates);

            // 2. Standalone centralities
            g.centralityDegree(cfg.considerWeights, cfg.dropIsolates);
            g.centralitySignedDegree(cfg.considerWeights, cfg.dropIsolates);
            g.centralityInformation(cfg.considerWeights, cfg.inverseWeights);
            g.centralityEigenvector(cfg.considerWeights, cfg.inverseWeights, cfg.dropIsolates);
            g.centralityClosenessIR(cfg.considerWeights,
                                    cfg.inverseWeights,
                                    cfg.dropIsolates);

            if (cfg.katzAlpha >= 0)
                g.centralityKatz(cfg.katzAlpha, cfg.considerWeights,
                                 cfg.inverseWeights, cfg.dropIsolates);

            if (cfg.bonacichAlpha >= 0)
                g.centralityBonacich(cfg.bonacichAlpha, cfg.bonacichBeta, cfg.considerWeights,
                                     cfg.inverseWeights, cfg.dropIsolates);

            if (cfg.pnMode != "off")
            {
                const PNMode mode = (cfg.pnMode == "out") ? PNMode::Out
                                   : (cfg.pnMode == "in") ? PNMode::In
                                                           : PNMode::All;
                g.centralityPN(mode, cfg.dropIsolates);
            }

            // 3. Prestige
            g.prestigeDegree(cfg.considerWeights, cfg.dropIsolates);
            g.prestigeProximity(cfg.considerWeights,
                                cfg.inverseWeights,
                                cfg.dropIsolates);
            g.prestigePageRank(cfg.dropIsolates);

            return t.elapsed();
        };

        if (cfg.benchRuns > 0)
        {
            // warmup (not measured)
            (void)run_compute_once_ms();

            std::vector<qint64> ms;
            ms.reserve(static_cast<size_t>(cfg.benchRuns));

            for (int r = 0; r < cfg.benchRuns; ++r)
                ms.push_back(run_compute_once_ms());

            std::sort(ms.begin(), ms.end());

            const qint64 minMs = ms.front();
            const qint64 maxMs = ms.back();

            const double meanMs =
                std::accumulate(ms.begin(), ms.end(), 0.0) / static_cast<double>(ms.size());

            const qint64 medianMs =
                (ms.size() % 2 == 1)
                    ? ms[ms.size() / 2]
                    : (ms[ms.size() / 2 - 1] + ms[ms.size() / 2]) / 2;

            printKV("COMPUTE_RUNS", cfg.benchRuns);
            printKV("COMPUTE_MS_MIN", minMs);
            printKV("COMPUTE_MS_MEDIAN", medianMs);
            printKV("COMPUTE_MS_MEAN", meanMs);
            printKV("COMPUTE_MS_MAX", maxMs);

            return 0;
        }

        const qint64 computeMs = run_compute_once_ms();
        printKV("COMPUTE_MS", computeMs);

        const QJsonObject actual =
            buildGoldenJsonV4(cfg.inputPath,
                              cfg.fileFormat,
                              load,
                              g,
                              cfg);

        if (!cfg.dumpJsonPath.isEmpty())
        {
            QString err;
            if (!writeJsonFile(cfg.dumpJsonPath, actual, &err))
            {
                QTextStream(stderr) << "ERROR: " << err << "\n";
                return 2;
            }
            QTextStream(stderr) << "WROTE_JSON=" << cfg.dumpJsonPath << "\n";
        }

        if (!cfg.compareJsonPath.isEmpty())
        {
            QJsonObject expected;
            QString err;
            if (!readJsonFile(cfg.compareJsonPath, &expected, &err))
            {
                QTextStream(stderr) << "ERROR: " << err << "\n";
                return 2;
            }
            return compareGoldenV4(expected, actual);
        }

        return 0;
    }

} // namespace cli