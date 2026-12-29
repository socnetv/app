// SPDX-License-Identifier: GPL-3.0-or-later
// SocNetV - Social Network Visualizer
//
// Community detection kernel (schema v13) for socnetv-cli.
// Dumps and compares the result of Graph::graphCommunitiesLouvain(): the communities, as the
// sorted vertex numbers of each, and the modularity of the partition. The method visits the
// actors in vertex order and breaks ties by the lowest community number, so the partition is the
// same on every run and can be compared exactly.

#include "kernel_community_v13.h"

#include "graph.h"
#include "tools/cli/cli_common.h"
#include "tools/headless_graph_loader.h"

#include <QFileInfo>
#include <QJsonArray>
#include <QMap>
#include <QTextStream>

#include <algorithm>

namespace cli
{

    // The communities block. computed is false, with a reason, when the network is refused: the
    // block keeps the same shape, so that a comparison needs no separate existence check.
    static QJsonObject buildCommunityBlockV13(Graph &g, const CliConfig &cfg)
    {
        QJsonObject block;
        QString refused;
        bool computed = false;

        if (g.hasNegativeWeight())
            refused = "negative weights";
        else if (!g.graphCommunitiesLouvain(cfg.considerWeights, cfg.communityResolution))
            refused = "not computed";
        else
            computed = true;

        block["computed"] = computed;
        block["refused_reason"] = refused;

        QMap<int, QList<int>> byCommunity;
        if (computed)
        {
            const QHash<int, int> &membership = g.vertexCommunity();
            for (auto it = membership.constBegin(); it != membership.constEnd(); ++it)
                byCommunity[it.value()].append(it.key());
        }

        QJsonArray communities;
        for (auto it = byCommunity.begin(); it != byCommunity.end(); ++it)
        {
            QList<int> members = it.value();
            std::sort(members.begin(), members.end());
            QJsonArray arr;
            for (int v : members)
                arr.append(v);
            communities.append(arr);
        }

        block["count"] = computed ? g.graphCommunityCount() : 0;
        block["modularity"] = d2s(computed ? g.graphCommunitiesModularity() : 0);
        block["communities"] = communities;
        return block;
    }

    static QJsonObject buildGoldenJsonV13(const QString &inputPath,
                                          int fileFormat,
                                          const HeadlessLoadResult &load,
                                          Graph &g,
                                          const CliConfig &cfg)
    {
        QJsonObject root;
        root["schema_version"] = 13;
        root["kernel"] = "community";

        QJsonObject dataset;
        dataset["path"] = inputPath;
        dataset["name"] = QFileInfo(inputPath).fileName();
        dataset["filetype"] = fileFormat;
        root["dataset"] = dataset;

        QJsonObject run;
        run["considerWeights"] = cfg.considerWeights;
        run["resolution"] = d2s(cfg.communityResolution);
        root["run"] = run;

        const int ties_graph = load.tiesGraph;
        QJsonObject counts;
        counts["nodes"] = load.totalNodes;
        counts["links_sna"] = g.isDirected() ? ties_graph : (2 * ties_graph);
        counts["ties_graph"] = ties_graph;
        root["counts"] = counts;

        QJsonObject graph;
        graph["directed"] = g.isDirected();
        graph["weighted"] = g.isWeighted();
        graph["symmetric"] = g.isSymmetric();
        root["graph"] = graph;

        root["community"] = buildCommunityBlockV13(g, cfg);

        QJsonObject loadReport;
        loadReport["ok"] = load.ok;
        loadReport["fileType_signal"] = load.fileType;
        loadReport["load_ms"] = static_cast<qint64>(load.elapsedTime);
        loadReport["load_msg"] = load.message;
        loadReport["net_name"] = load.netName;
        root["load_report"] = loadReport;

        return root;
    }

    static int compareGoldenV13(const QJsonObject &expected, const QJsonObject &actual)
    {
        QTextStream err(stderr);

        if (expected.value("schema_version").toInt() != 13 ||
            actual.value("schema_version").toInt() != 13)
        {
            err << "ERROR: schema_version mismatch or unsupported\n";
            return 2;
        }

        bool ok = true;
        ok &= cmpStr(expected, actual, "kernel", err);

        const QJsonObject eDataset = expected.value("dataset").toObject();
        const QJsonObject aDataset = actual.value("dataset").toObject();
        ok &= cmpInt(eDataset, aDataset, "filetype", err);
        ok &= cmpStr(eDataset, aDataset, "name", err);

        const QJsonObject eRun = expected.value("run").toObject();
        const QJsonObject aRun = actual.value("run").toObject();
        ok &= cmpBool(eRun, aRun, "considerWeights", err);
        ok &= cmpNumStrTol(eRun, aRun, "resolution", err);

        const QJsonObject eCounts = expected.value("counts").toObject();
        const QJsonObject aCounts = actual.value("counts").toObject();
        for (const QString &k : {"nodes", "links_sna", "ties_graph"})
            ok &= cmpInt(eCounts, aCounts, k, err);

        const QJsonObject eGraph = expected.value("graph").toObject();
        const QJsonObject aGraph = actual.value("graph").toObject();
        for (const QString &k : {"directed", "weighted", "symmetric"})
            ok &= cmpBool(eGraph, aGraph, k, err);

        const QJsonObject eCom = expected.value("community").toObject();
        const QJsonObject aCom = actual.value("community").toObject();
        ok &= cmpBool(eCom, aCom, "computed", err);
        ok &= cmpStr(eCom, aCom, "refused_reason", err);
        ok &= cmpInt(eCom, aCom, "count", err);
        ok &= cmpNumStrTol(eCom, aCom, "modularity", err);

        const QJsonArray eList = eCom.value("communities").toArray();
        const QJsonArray aList = aCom.value("communities").toArray();
        if (eList.size() != aList.size())
        {
            err << "MISMATCH community.communities.size expected=" << eList.size()
                << " got=" << aList.size() << "\n";
            ok = false;
        }
        else
        {
            for (int i = 0; i < eList.size(); ++i)
                ok &= cmpIntArray(eList.at(i).toArray(), aList.at(i).toArray(), err,
                                  QString("community.communities[%1]").arg(i));
        }

        if (!ok)
            return 1;

        err << "OK: baseline match\n";
        return 0;
    }

    int runKernelCommunityV13(const CliConfig &cfg,
                              const HeadlessLoadResult &load,
                              Graph &g)
    {
        const QJsonObject actual = buildGoldenJsonV13(cfg.inputPath, cfg.fileFormat, load, g, cfg);

        const QJsonObject block = actual.value("community").toObject();
        printKV("COMMUNITY_COMPUTED", block.value("computed").toBool() ? 1 : 0);
        printKV("COMMUNITY_COUNT", block.value("count").toInt());
        printKV("COMMUNITY_MODULARITY", block.value("modularity").toString());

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
            return compareGoldenV13(expected, actual);
        }

        return 0;
    }

} // namespace cli
