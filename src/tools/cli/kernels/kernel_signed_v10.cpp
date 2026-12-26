// SPDX-License-Identifier: GPL-3.0-or-later
// SocNetV - Social Network Visualizer
//
// Signed-network analysis kernel (schema v10) for socnetv-cli.
// Computes Johnson's-algorithm potentials h(v) via Graph::graphBellmanFordPotentials() and reports
// negative-cycle detection, plus (WS18 P4) structural balance triad classification, so both can be
// covered by golden-baseline regression testing. Signed centrality (Signed Degree, PN) lives in
// the prominence kernel (kernel_prominence_v4.cpp) instead, alongside the other prominence
// measures, not here.

#include "kernel_signed_v10.h"

#include "graph.h"
#include "graphvertex.h"
#include "tools/headless_graph_loader.h"
#include "tools/cli/cli_common.h"

#include <QFileInfo>
#include <QJsonArray>
#include <QTextStream>

namespace cli {

static QJsonArray buildDistancesPerNodeArray(Graph &g, bool negativeCycleDetected)
{
    QJsonArray arr;
    const QList<int> verts = g.verticesList();
    for (int v : verts)
    {
        GraphVertex *gv = g.vertexPtr(v);
        if (!gv) continue;

        QJsonObject o;
        o["id"] = v;
        o["label"] = gv->label();
        // Not meaningful when negativeCycleDetected is true - same "shape stays uniform,
        // check the flag first" convention as the potentials section above.
        o["BC"] = negativeCycleDetected ? d2s(0) : d2s(gv->BC());
        o["CC"] = negativeCycleDetected ? d2s(0) : d2s(gv->CC());
        o["distance_sum"] = negativeCycleDetected ? d2s(0) : d2s(gv->distanceSum());
        const qreal ecc = negativeCycleDetected ? 0 : gv->eccentricity();
        o["eccentricity"] = d2s(ecc);
        arr.append(o);
    }
    return arr;
}

// WS18 P4: structural balance of a signed graph. Graph::graphStructuralBalance() refuses cleanly
// (returns false) when there is no negative tie - see its own doc comment. When refused, emits a
// uniform-shaped block with balance_computed=false and all counts 0, rather than omitting the
// "structural_balance" key, so callers don't need a separate existence check.
//
// #303: on a directed graph the balance is read on the semicycles, and the block gains three
// fields: balance_semantics ("semicycle"), undefined_triads (closed triads containing a pair with
// ties of opposite sign in the two directions) and conflicted_pairs (those pairs, as vertex ids).
// They are left out on an undirected graph, and when the run is refused, so those golden outputs
// are unchanged.
static QJsonObject buildStructuralBalanceObj(Graph &g)
{
    QJsonObject obj;
    const bool ok = g.graphStructuralBalance();
    obj["balance_computed"] = ok;

    const QList<int> &c = g.graphStructuralBalanceCounts();
    const int cPPP = ok && c.size() > 0 ? c[0] : 0;
    const int cPPM = ok && c.size() > 1 ? c[1] : 0;
    const int cPMM = ok && c.size() > 2 ? c[2] : 0;
    const int cMMM = ok && c.size() > 3 ? c[3] : 0;
    const int cOpen = ok && c.size() > 4 ? c[4] : 0;
    const int balanced = cPPP + cPMM;
    const int unbalanced = cPPM + cMMM;
    const int closed = balanced + unbalanced;

    QJsonObject classes;
    classes["+++"] = cPPP;
    classes["++-"] = cPPM;
    classes["+--"] = cPMM;
    classes["---"] = cMMM;
    obj["classes"] = classes;

    obj["open_triads"] = cOpen;
    obj["balanced_triads"] = balanced;
    obj["unbalanced_triads"] = unbalanced;
    obj["closed_triads"] = closed;
    obj["balance_ratio"] = d2s((closed > 0) ? (qreal(balanced) / qreal(closed)) : 0.0);

    if (ok && g.isDirected())
    {
        obj["balance_semantics"] = "semicycle";
        obj["undefined_triads"] = c.size() > 5 ? c[5] : 0;
        QJsonArray pairs;
        for (const QPair<int, int> &p : g.graphSignedConflictedPairs())
        {
            QJsonArray pair;
            pair.append(p.first);
            pair.append(p.second);
            pairs.append(pair);
        }
        obj["conflicted_pairs"] = pairs;
    }

    return obj;
}

// #304: clusterizability is a separate, whole-graph yes/no question from the per-triad balance
// ratio above - same signed guard (Graph::graphClusterizability() refuses cleanly
// the same way graphStructuralBalance() does), so this reuses the same "uniform shape, check
// the flag first" convention: refused_reason distinguishes "not applicable" from "computed and
// found not clusterizable" from "computed and clusterizable", factions is only populated in the
// last case.
static QJsonObject buildClusterizabilityObj(Graph &g)
{
    QJsonObject obj;

    QString refusedReason;
    if (!g.hasNegativeWeight())
        refusedReason = "unsigned";

    if (!refusedReason.isEmpty())
    {
        obj["refused_reason"] = refusedReason;
        obj["clusterizable"] = false;
        obj["factions"] = QJsonArray();
        return obj;
    }

    const bool clusterizable = g.graphClusterizability();
    obj["refused_reason"] = QJsonValue();
    obj["clusterizable"] = clusterizable;

    QJsonArray factions;
    if (clusterizable)
    {
        const QList<int> verts = g.verticesList();
        for (int v : verts)
        {
            GraphVertex *gv = g.vertexPtr(v);
            if (!gv) continue;
            QJsonObject o;
            o["id"] = v;
            o["faction"] = gv->faction();
            factions.append(o);
        }
    }
    obj["factions"] = factions;

    // #303: what stands in the way on a directed graph; left out when undirected (see above).
    if (g.isDirected())
    {
        obj["conflicted_pairs"] = g.graphSignedConflictedPairs().size();
        obj["negative_loops"] = g.graphSignedNegativeLoops();
    }

    return obj;
}

// WS18: frustration index - how far a signed network is from balance. Same uniform-shape
// convention as above: computed=false and refused_reason="unsigned" when Graph::graphFrustration()
// refuses, so callers check one flag. `exact` is false when a component was too big for the exact
// search and the numbers are upper bounds. `split` is the best two-faction split, 0 or 1 per actor.
static QJsonObject buildFrustrationObj(Graph &g)
{
    QJsonObject obj;
    const bool ok = g.graphFrustration();
    obj["computed"] = ok;
    obj["refused_reason"] = ok ? QJsonValue() : QJsonValue("unsigned");
    const FrustrationResult &r = g.graphFrustrationResult();
    obj["exact"] = r.exact;
    obj["frustration_index"] = r.frustratedTies;
    obj["signed_ties"] = r.signedPairs;
    obj["degree_of_balance"] = d2s(r.degreeOfBalance());
    obj["frustration_weighted"] = d2s(r.frustratedWeight);
    obj["total_weight"] = d2s(r.totalWeight);
    obj["degree_of_balance_weighted"] = d2s(r.degreeOfBalanceWeighted());
    obj["conflicted_pairs"] = r.conflictedPairs;
    obj["negative_loops"] = r.negativeLoops;

    QJsonArray comps;
    for (const FrustrationResult::Component &c : r.components) {
        QJsonObject o;
        o["size"] = c.size;
        o["ties"] = c.ties;
        o["frustrated"] = c.frustrated;
        o["frustrated_weight"] = d2s(c.frustratedWeight);
        o["exact"] = c.exact;
        o["core_size"] = c.coreSize;
        comps.append(o);
    }
    obj["components"] = comps;

    QJsonArray split;
    if (ok) {
        const QList<int> verts = g.verticesList();
        for (int v : verts) {
            GraphVertex *gv = g.vertexPtr(v);
            if (!gv) continue;
            QJsonObject o;
            o["id"] = v;
            o["side"] = gv->bestSplit();
            split.append(o);
        }
    }
    obj["split"] = split;
    return obj;
}

static QJsonObject buildGoldenJsonV10(
    const QString     &inputPath,
    int                fileFormat,
    const HeadlessLoadResult &load,
    Graph             &g,
    bool               negativeCycleDetected,
    const QVector<qreal> &potentials,
    bool               distancesNegativeCycleDetected)
{
    QJsonObject root;
    root["schema_version"] = 10;
    root["kernel"] = "signed";

    QJsonObject dataset;
    dataset["path"]     = inputPath;
    dataset["name"]     = QFileInfo(inputPath).fileName();
    dataset["filetype"] = fileFormat;
    root["dataset"] = dataset;

    const int ties_graph = load.tiesGraph;
    const int links_sna  = g.isDirected() ? ties_graph : (2 * ties_graph);

    QJsonObject counts;
    counts["nodes"]      = load.totalNodes;
    counts["links_sna"]  = links_sna;
    counts["ties_graph"] = ties_graph;
    root["counts"] = counts;

    QJsonObject graph;
    graph["directed"] = g.isDirected();
    graph["weighted"] = g.isWeighted();
    graph["symmetric"] = g.isSymmetric();
    root["graph"] = graph;

    QJsonObject potentialsObj;
    potentialsObj["negative_cycle_detected"] = negativeCycleDetected;

    QJsonArray perNode;
    const QList<int> verts = g.verticesList();
    for (int i = 0; i < verts.size(); ++i) {
        const int v = verts.at(i);
        GraphVertex *gv = g.vertexPtr(v);
        if (!gv) continue;
        QJsonObject o;
        o["id"]    = v;
        o["label"] = gv->label();
        // Not meaningful when negativeCycleDetected is true (Bellman-Ford's own contract) -
        // still emitted so the JSON shape is uniform across both outcomes, but callers must
        // check negative_cycle_detected before trusting any value here.
        o["potential"] = negativeCycleDetected ? 0.0 : static_cast<double>(potentials.value(i, 0.0));
        perNode.append(o);
    }
    potentialsObj["per_node"] = perNode;
    root["potentials"] = potentialsObj;

    // Distances/centralities from the actual negative-weight-safe SSSP path
    // (Graph::graphDistancesGeodesicSigned(), Johnson's algorithm), not just the standalone
    // potentials probe above - proves the reweighting is wired correctly end-to-end, not just
    // that bellmanFordPotentials() computes h(v) correctly in isolation.
    QJsonObject distancesObj;
    distancesObj["negative_cycle_detected"] = distancesNegativeCycleDetected;
    distancesObj["per_node"] = buildDistancesPerNodeArray(g, distancesNegativeCycleDetected);
    root["distances"] = distancesObj;

    root["structural_balance"] = buildStructuralBalanceObj(g);
    root["clusterizability"] = buildClusterizabilityObj(g);
    root["frustration"] = buildFrustrationObj(g);

    QJsonObject loadReport;
    loadReport["ok"]               = load.ok;
    loadReport["fileType_signal"]  = load.fileType;
    loadReport["load_ms"]          = static_cast<qint64>(load.elapsedTime);
    loadReport["load_msg"]         = load.message;
    loadReport["net_name"]         = load.netName;
    root["load_report"] = loadReport;

    return root;
}

static int compareGoldenV10(const QJsonObject &expected, const QJsonObject &actual)
{
    QTextStream err(stderr);

    if (expected.value("schema_version").toInt() != 10 ||
        actual.value("schema_version").toInt()   != 10)
    {
        err << "ERROR: schema_version mismatch or unsupported\n";
        return 2;
    }

    bool ok = true;

    ok &= cmpInt(expected.value("dataset").toObject(),
                 actual.value("dataset").toObject(),   "filetype", err);
    ok &= cmpStr(expected.value("dataset").toObject(),
                 actual.value("dataset").toObject(),   "name",     err);

    ok &= cmpInt(expected.value("counts").toObject(),
                 actual.value("counts").toObject(),    "nodes",      err);
    ok &= cmpInt(expected.value("counts").toObject(),
                 actual.value("counts").toObject(),    "ties_graph", err);

    ok &= cmpBool(expected.value("graph").toObject(),
                  actual.value("graph").toObject(),    "directed", err);
    ok &= cmpBool(expected.value("graph").toObject(),
                  actual.value("graph").toObject(),    "weighted", err);
    ok &= cmpBool(expected.value("graph").toObject(),
                  actual.value("graph").toObject(),    "symmetric", err);

    const QJsonObject ePot = expected.value("potentials").toObject();
    const QJsonObject aPot = actual.value("potentials").toObject();
    ok &= cmpBool(ePot, aPot, "negative_cycle_detected", err);

    const QJsonArray ePN = ePot.value("per_node").toArray();
    const QJsonArray aPN = aPot.value("per_node").toArray();
    if (ePN.size() != aPN.size()) {
        err << "MISMATCH potentials.per_node.size expected=" << ePN.size()
            << " got=" << aPN.size() << "\n";
        ok = false;
    } else {
        for (int i = 0; i < ePN.size(); ++i) {
            const QJsonObject e = ePN.at(i).toObject();
            const QJsonObject a = aPN.at(i).toObject();
            const int eid = e.value("id").toInt();
            const int aid = a.value("id").toInt();
            if (eid != aid) {
                err << "MISMATCH potentials.per_node ordering at index=" << i
                    << " expected_id=" << eid << " got_id=" << aid << "\n";
                ok = false;
                continue;
            }
            if (!almostEqual(e.value("potential").toDouble(), a.value("potential").toDouble())) {
                err << "MISMATCH potentials.per_node id=" << eid
                    << " potential expected=" << e.value("potential").toDouble()
                    << " got=" << a.value("potential").toDouble() << "\n";
                ok = false;
            }
        }
    }

    const QJsonObject eDist = expected.value("distances").toObject();
    const QJsonObject aDist = actual.value("distances").toObject();
    ok &= cmpBool(eDist, aDist, "negative_cycle_detected", err);
    const QJsonArray eDPN = eDist.value("per_node").toArray();
    const QJsonArray aDPN = aDist.value("per_node").toArray();
    if (eDPN.size() != aDPN.size()) {
        err << "MISMATCH distances.per_node.size expected=" << eDPN.size()
            << " got=" << aDPN.size() << "\n";
        ok = false;
    } else {
        const QStringList fields = {"BC", "CC", "distance_sum", "eccentricity"};
        for (int i = 0; i < eDPN.size(); ++i) {
            const QJsonObject e = eDPN.at(i).toObject();
            const QJsonObject a = aDPN.at(i).toObject();
            const int eid = e.value("id").toInt();
            const int aid = a.value("id").toInt();
            if (eid != aid) {
                err << "MISMATCH distances.per_node ordering at index=" << i
                    << " expected_id=" << eid << " got_id=" << aid << "\n";
                ok = false;
                continue;
            }
            for (const QString &f : fields)
                ok &= cmpNumStrTol(e, a, f, err, kGoldenRelTol);
        }
    }

    const QJsonObject eBal = expected.value("structural_balance").toObject();
    const QJsonObject aBal = actual.value("structural_balance").toObject();
    ok &= cmpBool(eBal, aBal, "balance_computed", err);
    ok &= cmpInt(eBal, aBal, "open_triads", err);
    ok &= cmpInt(eBal, aBal, "balanced_triads", err);
    ok &= cmpInt(eBal, aBal, "unbalanced_triads", err);
    ok &= cmpInt(eBal, aBal, "closed_triads", err);
    ok &= cmpNumStrTol(eBal, aBal, "balance_ratio", err, kGoldenRelTol);
    const QJsonObject eClasses = eBal.value("classes").toObject();
    const QJsonObject aClasses = aBal.value("classes").toObject();
    for (const QString &k : {"+++", "++-", "+--", "---"})
        ok &= cmpInt(eClasses, aClasses, k, err);

    // #303 fields, present on directed graphs only: both sides must agree on that, and on values.
    if (eBal.contains("undefined_triads") != aBal.contains("undefined_triads")) {
        err << "MISMATCH structural_balance: directed-graph fields present in only one side\n";
        ok = false;
    } else if (eBal.contains("undefined_triads")) {
        ok &= cmpStr(eBal, aBal, "balance_semantics", err);
        ok &= cmpInt(eBal, aBal, "undefined_triads", err);
        if (eBal.value("conflicted_pairs") != aBal.value("conflicted_pairs")) {
            err << "MISMATCH structural_balance.conflicted_pairs\n";
            ok = false;
        }
    }

    const QJsonObject eClu = expected.value("clusterizability").toObject();
    const QJsonObject aClu = actual.value("clusterizability").toObject();
    if (eClu.contains("conflicted_pairs") != aClu.contains("conflicted_pairs")) {
        err << "MISMATCH clusterizability: directed-graph fields present in only one side\n";
        ok = false;
    } else if (eClu.contains("conflicted_pairs")) {
        ok &= cmpInt(eClu, aClu, "conflicted_pairs", err);
        ok &= cmpInt(eClu, aClu, "negative_loops", err);
    }
    ok &= cmpStr(eClu, aClu, "refused_reason", err);
    ok &= cmpBool(eClu, aClu, "clusterizable", err);
    const QJsonArray eFac = eClu.value("factions").toArray();
    const QJsonArray aFac = aClu.value("factions").toArray();
    if (eFac.size() != aFac.size()) {
        err << "MISMATCH clusterizability.factions.size expected=" << eFac.size()
            << " got=" << aFac.size() << "\n";
        ok = false;
    } else {
        for (int i = 0; i < eFac.size(); ++i) {
            const QJsonObject e = eFac.at(i).toObject();
            const QJsonObject a = aFac.at(i).toObject();
            const int eid = e.value("id").toInt();
            const int aid = a.value("id").toInt();
            if (eid != aid) {
                err << "MISMATCH clusterizability.factions ordering at index=" << i
                    << " expected_id=" << eid << " got_id=" << aid << "\n";
                ok = false;
                continue;
            }
            ok &= cmpInt(e, a, "faction", err);
        }
    }

    const QJsonObject eFr = expected.value("frustration").toObject();
    const QJsonObject aFr = actual.value("frustration").toObject();
    ok &= cmpBool(eFr, aFr, "computed", err);
    ok &= cmpStr(eFr, aFr, "refused_reason", err);
    ok &= cmpBool(eFr, aFr, "exact", err);
    for (const QString &k : {"frustration_index", "signed_ties", "conflicted_pairs", "negative_loops"})
        ok &= cmpInt(eFr, aFr, k, err);
    for (const QString &k : {"degree_of_balance", "frustration_weighted", "total_weight",
                             "degree_of_balance_weighted"})
        ok &= cmpNumStrTol(eFr, aFr, k, err, kGoldenRelTol);
    const QJsonArray eFrC = eFr.value("components").toArray();
    const QJsonArray aFrC = aFr.value("components").toArray();
    if (eFrC.size() != aFrC.size()) {
        err << "MISMATCH frustration.components.size expected=" << eFrC.size()
            << " got=" << aFrC.size() << "\n";
        ok = false;
    } else {
        for (int i = 0; i < eFrC.size(); ++i) {
            const QJsonObject e = eFrC.at(i).toObject();
            const QJsonObject a = aFrC.at(i).toObject();
            for (const QString &k : {"size", "ties", "frustrated", "core_size"})
                ok &= cmpInt(e, a, k, err);
            ok &= cmpBool(e, a, "exact", err);
            ok &= cmpNumStrTol(e, a, "frustrated_weight", err, kGoldenRelTol);
        }
    }
    // The split is compared only when it was found exactly: a heuristic split may differ by
    // platform, and even then only the index above is a promise.
    if (eFr.value("exact").toBool(true)) {
        const QJsonArray eSp = eFr.value("split").toArray();
        const QJsonArray aSp = aFr.value("split").toArray();
        if (eSp.size() != aSp.size()) {
            err << "MISMATCH frustration.split.size expected=" << eSp.size()
                << " got=" << aSp.size() << "\n";
            ok = false;
        } else {
            for (int i = 0; i < eSp.size(); ++i) {
                const QJsonObject e = eSp.at(i).toObject();
                const QJsonObject a = aSp.at(i).toObject();
                ok &= cmpInt(e, a, "id", err);
                ok &= cmpInt(e, a, "side", err);
            }
        }
    }

    if (!ok) return 1;

    err << "OK: baseline match\n";
    return 0;
}

int runKernelSignedV10(const CliConfig &cfg,
                       const HeadlessLoadResult &load,
                       Graph &g)
{
    QVector<qreal> potentials;
    const bool ok = g.graphBellmanFordPotentials(cfg.inverseWeights, potentials);
    const bool negativeCycleDetected = !ok;

    printKV("NEGATIVE_CYCLE_DETECTED", negativeCycleDetected ? 1 : 0);

    // Also exercise the real negative-weight-safe SSSP path end-to-end (not just the standalone
    // potentials probe above), so BC/CC/etc. get golden coverage through the actual reweighting
    // wired into dijkstraSSSP()/runAllSources(). Its own negativeCycleDetected() should always
    // agree with the probe above (same graph, same algorithm) - both are reported, but the
    // distances section below reflects this call specifically.
    g.graphDistancesGeodesicSigned(/*computeCentralities=*/true, cfg.inverseWeights, cfg.dropIsolates);
    const bool distancesNegativeCycle = g.negativeCycleDetected();

    const QJsonObject actual = buildGoldenJsonV10(
        cfg.inputPath, cfg.fileFormat, load, g, negativeCycleDetected, potentials, distancesNegativeCycle);

    if (!cfg.dumpJsonPath.isEmpty()) {
        QString err;
        if (!writeJsonFile(cfg.dumpJsonPath, actual, &err)) {
            QTextStream(stderr) << "ERROR: " << err << "\n";
            return 2;
        }
        QTextStream(stderr) << "WROTE_JSON=" << cfg.dumpJsonPath << "\n";
    }

    if (!cfg.compareJsonPath.isEmpty()) {
        QJsonObject expected;
        QString err;
        if (!readJsonFile(cfg.compareJsonPath, &expected, &err)) {
            QTextStream(stderr) << "ERROR: " << err << "\n";
            return 2;
        }
        return compareGoldenV10(expected, actual);
    }

    return 0;
}

} // namespace cli
