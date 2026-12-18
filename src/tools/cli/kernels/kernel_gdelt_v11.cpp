// SPDX-License-Identifier: GPL-3.0-or-later
// SocNetV - Social Network Visualizer
//
// GDELT kernel (schema v11) for socnetv-cli: GKG co-mention networks (-f 10) and event actor
// networks (-f 11). See kernel_gdelt_v11.h.
//
// Sections of the JSON:
//   options       the GdeltGkg::Options the run used
//   stats         row statistics of the build (GdeltGkg::Stats)
//   network       nodes and ties read from the loaded Graph - what a user gets
//   consistency   whether CoMentionBuilder's network equals the loaded Graph (must be true)
//   zip_fixtures  status of GdeltZip::extractDataFile() per .zip in --gdelt-zip-dir (optional)
//
// Everything is an integer or a string, compared exactly: weights are counts, and avg_tone is
// written with 3 decimals by the parser.

#include "kernel_gdelt_v11.h"

#include "graph.h"
#include "graphvertex.h"
#include "graph/io/gdelt/gdelt_feed.h"
#include "graph/io/gdelt/gdelt_events.h"
#include "graph/io/gdelt/gdelt_gkg.h"
#include "graph/io/gdelt/gdelt_zip.h"
#include "tools/headless_graph_loader.h"
#include "tools/cli/cli_common.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTextStream>

#include <algorithm>

namespace cli {

namespace {

const char *statusName(GdeltZip::Status s)
{
    switch (s)
    {
    case GdeltZip::Status::Ok:               return "Ok";
    case GdeltZip::Status::NotAnArchive:     return "NotAnArchive";
    case GdeltZip::Status::UnexpectedLayout: return "UnexpectedLayout";
    case GdeltZip::Status::Unsupported:      return "Unsupported";
    case GdeltZip::Status::TooLarge:         return "TooLarge";
    case GdeltZip::Status::CrcMismatch:      return "CrcMismatch";
    case GdeltZip::Status::Corrupt:          return "Corrupt";
    }
    return "Unknown";
}

QString sha256Hex(const QByteArray &data)
{
    return QString::fromLatin1(QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex());
}

QJsonValue stringOrNull(const QString &s)
{
    return s.isEmpty() ? QJsonValue() : QJsonValue(s);
}

// The network as the loaded Graph holds it: nodes by number, ties once each (smaller number
// first), with avg_tone read from both arcs of the tie.
QJsonObject networkFromGraph(Graph &g, bool withColors)
{
    QList<int> order = g.verticesList();
    std::sort(order.begin(), order.end());

    QJsonArray nodes;
    for (int id : order)
    {
        QJsonObject o;
        o["id"] = id;
        o["label"] = g.vertexLabel(id);
        o["articles"] = g.vertexCustomAttributes(id).value("articles").toInt();
        nodes.append(o);
    }

    QJsonArray edges;
    for (int u : order)
    {
        GraphVertex *gv = g.vertexPtr(u);
        if (!gv)
            continue;
        const QHash<int, qreal> out = gv->outEdgesEnabledHash(false);
        QList<int> targets = out.keys();
        std::sort(targets.begin(), targets.end());
        for (int v : targets)
        {
            if (v <= u)
                continue;
            QJsonObject o;
            o["u"] = u;
            o["v"] = v;
            o["weight"] = d2s(static_cast<double>(out.value(v)));
            o["avg_tone"] = stringOrNull(g.edgeCustomAttributes(u, v).value("avg_tone"));
            o["avg_tone_rev"] = stringOrNull(g.edgeCustomAttributes(v, u).value("avg_tone"));
            // Colors are recorded for ties that have a tone; the others keep the default color.
            if (withColors && !g.edgeCustomAttributes(u, v).value("avg_tone").isEmpty())
            {
                o["color"] = g.edgeColor(u, v);
                o["color_rev"] = g.edgeColor(v, u);
            }
            edges.append(o);
        }
    }

    QJsonObject net;
    net["nodes"] = nodes;
    net["edges"] = edges;
    return net;
}

// The same network straight from the builder, formatted as the parser formats it.
QJsonObject networkFromBuilder(const GdeltGkg::Network &n, bool withColors)
{
    QJsonArray nodes;
    for (int i = 0; i < n.names.size(); ++i)
    {
        QJsonObject o;
        o["id"] = i + 1;
        o["label"] = n.names.at(i);
        o["articles"] = n.articles.at(i);
        nodes.append(o);
    }

    QJsonArray edges;
    for (const GdeltGkg::Edge &e : n.edges)
    {
        const QJsonValue tone = e.hasTone ? QJsonValue(QString::number(e.meanTone, 'f', 3))
                                          : QJsonValue();
        QJsonObject o;
        o["u"] = e.source;
        o["v"] = e.target;
        o["weight"] = d2s(static_cast<double>(e.weight));
        o["avg_tone"] = tone;
        o["avg_tone_rev"] = tone;
        if (withColors && e.hasTone)
        {
            const QString color = GdeltGkg::toneColor(e.meanTone);
            o["color"] = color;
            o["color_rev"] = color;
        }
        edges.append(o);
    }

    QJsonObject net;
    net["nodes"] = nodes;
    net["edges"] = edges;
    return net;
}

QJsonObject statsToJson(const GdeltGkg::Stats &s)
{
    QJsonObject o;
    o["rows"] = s.rows;
    o["bad_rows"] = s.badRows;
    o["duplicate_articles"] = s.duplicateArticles;
    o["too_few_entities"] = s.tooFewEntities;
    o["oversized_articles"] = s.oversizedArticles;
    o["articles_used"] = s.articlesUsed;
    o["articles_without_tone"] = s.articlesWithoutTone;
    o["ties_before_filter"] = s.tiesBeforeFilter;
    return o;
}

// ---- Event files (-f 11) ------------------------------------------------------------------------

// The actor network as the loaded Graph holds it. Directed: every arc. Undirected: each tie once
// (smaller number first), plus whether the reverse arc carries the same attributes and color.
QJsonObject eventsNetworkFromGraph(Graph &g, bool directed, bool withColors)
{
    QList<int> order = g.verticesList();
    std::sort(order.begin(), order.end());

    QJsonArray nodes;
    for (int id : order)
    {
        const QHash<QString, QString> a = g.vertexCustomAttributes(id);
        QJsonObject o;
        o["id"] = id;
        o["label"] = g.vertexLabel(id);
        o["events"] = a.value("events").toInt();
        o["name"] = stringOrNull(a.value("name"));
        o["country"] = stringOrNull(a.value("country"));
        o["type"] = stringOrNull(a.value("type"));
        nodes.append(o);
    }

    auto edgeJson = [&](int u, int v, const QHash<int, qreal> &out) {
        const QHash<QString, QString> a = g.edgeCustomAttributes(u, v);
        QJsonObject o;
        o["u"] = u;
        o["v"] = v;
        o["weight"] = d2s(static_cast<double>(out.value(v)));
        o["events"] = a.value("events").toInt();
        o["mentions"] = a.value("mentions");
        o["avg_goldstein"] = stringOrNull(a.value("avg_goldstein"));
        o["avg_tone"] = stringOrNull(a.value("avg_tone"));
        // A weight-0 edge takes the zero-weight color from the settings, not the tie's color.
        if (withColors && !a.value("avg_goldstein").isEmpty() && out.value(v) != 0)
            o["color"] = g.edgeColor(u, v);
        return o;
    };

    QJsonArray edges;
    for (int u : order)
    {
        GraphVertex *gv = g.vertexPtr(u);
        if (!gv)
            continue;
        const QHash<int, qreal> out = gv->outEdgesEnabledHash(false);
        QList<int> targets = out.keys();
        std::sort(targets.begin(), targets.end());
        for (int v : targets)
        {
            if (!directed && v <= u)
                continue;
            QJsonObject o = edgeJson(u, v, out);
            if (!directed)
            {
                GraphVertex *gw = g.vertexPtr(v);
                const QHash<int, qreal> back = gw ? gw->outEdgesEnabledHash(false) : QHash<int, qreal>();
                const QJsonObject r = edgeJson(v, u, back);
                o["reverse_same"] = (r.value("weight") == o.value("weight")
                                     && r.value("events") == o.value("events")
                                     && r.value("mentions") == o.value("mentions")
                                     && r.value("avg_goldstein") == o.value("avg_goldstein")
                                     && r.value("avg_tone") == o.value("avg_tone")
                                     && r.value("color") == o.value("color"));
            }
            edges.append(o);
        }
    }

    QJsonObject net;
    net["nodes"] = nodes;
    net["edges"] = edges;
    return net;
}

// The same network straight from the builder, formatted as the parser formats it.
QJsonObject eventsNetworkFromBuilder(const GdeltEvents::Network &n, bool directed, bool withColors)
{
    QJsonArray nodes;
    for (int i = 0; i < n.actors.size(); ++i)
    {
        const GdeltEvents::Actor &a = n.actors.at(i);
        QJsonObject o;
        o["id"] = i + 1;
        o["label"] = a.code;
        o["events"] = a.events;
        o["name"] = stringOrNull(a.name);
        o["country"] = stringOrNull(a.country);
        o["type"] = stringOrNull(a.type);
        nodes.append(o);
    }

    QJsonArray edges;
    for (const GdeltEvents::Edge &e : n.edges)
    {
        QJsonObject o;
        o["u"] = e.source;
        o["v"] = e.target;
        o["weight"] = d2s(GdeltEvents::round3(e.weight));
        o["events"] = e.events;
        o["mentions"] = QString::number(e.mentions);
        o["avg_goldstein"] = e.hasGoldstein ? QJsonValue(QString::number(e.meanGoldstein, 'f', 3))
                                            : QJsonValue();
        o["avg_tone"] = e.hasTone ? QJsonValue(QString::number(e.meanTone, 'f', 3)) : QJsonValue();
        if (withColors && e.hasGoldstein && GdeltEvents::round3(e.weight) != 0)
            o["color"] = GdeltEvents::goldsteinColor(e.meanGoldstein);
        if (!directed)
            o["reverse_same"] = true;
        edges.append(o);
    }

    QJsonObject net;
    net["nodes"] = nodes;
    net["edges"] = edges;
    return net;
}

QJsonObject eventsStatsToJson(const GdeltEvents::Stats &s)
{
    QJsonObject o;
    o["rows"] = s.rows;
    o["bad_rows"] = s.badRows;
    o["duplicate_events"] = s.duplicateEvents;
    o["filtered_events"] = s.filteredEvents;
    o["missing_actor"] = s.missingActor;
    o["self_events"] = s.selfEvents;
    o["events_used"] = s.eventsUsed;
    o["events_without_goldstein"] = s.eventsWithoutGoldstein;
    o["events_without_tone"] = s.eventsWithoutTone;
    o["events_without_mentions"] = s.eventsWithoutMentions;
    o["ties_before_filter"] = s.tiesBeforeFilter;
    return o;
}

QJsonArray zipFixtures(const QString &dirPath)
{
    QJsonArray arr;
    QDir dir(dirPath);
    const QStringList names = dir.entryList(QStringList() << "*.zip", QDir::Files, QDir::Name);
    for (const QString &name : names)
    {
        QFile f(dir.filePath(name));
        QJsonObject o;
        o["file"] = name;
        if (!f.open(QIODevice::ReadOnly))
        {
            o["status"] = "CannotOpen";
            arr.append(o);
            continue;
        }
        const GdeltZip::Result r = GdeltZip::extractDataFile(f.readAll());
        o["status"] = statusName(r.status);
        if (r.ok())
        {
            o["entry"] = r.entryName;
            o["size"] = static_cast<qint64>(r.data.size());
            o["sha256"] = sha256Hex(r.data);
        }
        arr.append(o);
    }
    return arr;
}

// Compact text of any JSON value, for mismatch messages.
QString jsonText(const QJsonValue &v)
{
    if (v.isArray())
        return QString::fromUtf8(QJsonDocument(v.toArray()).toJson(QJsonDocument::Compact));
    if (v.isObject())
        return QString::fromUtf8(QJsonDocument(v.toObject()).toJson(QJsonDocument::Compact));
    if (v.isNull() || v.isUndefined())
        return QStringLiteral("null");
    return v.toVariant().toString();
}

QJsonArray namesOf(const QVector<qint64> &list, GdeltFeed::Feed feed,
                   GdeltFeed::Table table = GdeltFeed::Table::Gkg)
{
    QJsonArray a;
    for (qint64 slot : list)
        a.append(GdeltFeed::fileName(slot, feed, table));
    return a;
}

// "START,COUNT" -> the slot file names of both feeds, the slot START falls in, and the window text.
bool slotsSection(const QString &spec, QJsonObject *out, QString *error)
{
    const QStringList parts = spec.split(QLatin1Char(','));
    qint64 start = 0;
    bool countOk = false;
    const int count = parts.size() == 2 ? parts.at(1).trimmed().toInt(&countOk) : 0;
    if (parts.size() != 2 || !GdeltFeed::parseTimestamp(parts.at(0).trimmed(), &start) || !countOk || count < 0)
    {
        *error = QStringLiteral("--gdelt-slots expects START,COUNT with START = YYYYMMDDHHMMSS (UTC, "
                                "seconds 00) and COUNT >= 0");
        return false;
    }
    const QVector<qint64> list = GdeltFeed::slotRange(start, count);
    QJsonObject o;
    o["start"] = parts.at(0).trimmed();
    o["count"] = count;
    o["first_slot"] = GdeltFeed::timestamp(GdeltFeed::floorToSlot(start));
    o["english"] = namesOf(list, GdeltFeed::Feed::English);
    o["translated"] = namesOf(list, GdeltFeed::Feed::Translated);
    o["english_events"] = namesOf(list, GdeltFeed::Feed::English, GdeltFeed::Table::Events);
    o["translated_events"] = namesOf(list, GdeltFeed::Feed::Translated, GdeltFeed::Table::Events);
    o["window"] = GdeltFeed::describeWindow(list);
    o["first_url"] = list.isEmpty() ? QString()
                                    : GdeltFeed::url(GdeltFeed::defaultBaseUrl(), list.first(),
                                                     GdeltFeed::Feed::English);
    *out = o;
    return true;
}

// The newest slot of each feed in every *.txt of a directory, in name order.
QJsonArray indexSection(const QString &dirPath)
{
    QJsonArray arr;
    QDir dir(dirPath);
    for (const QString &name : dir.entryList(QStringList() << "*.txt", QDir::Files, QDir::Name))
    {
        QFile f(dir.filePath(name));
        QJsonObject o;
        o["file"] = name;
        const QByteArray text = f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
        qint64 slot = 0;
        o["english"] = GdeltFeed::latestSlotFromIndex(text, GdeltFeed::Feed::English, &slot)
                           ? QJsonValue(GdeltFeed::timestamp(slot)) : QJsonValue();
        o["translated"] = GdeltFeed::latestSlotFromIndex(text, GdeltFeed::Feed::Translated, &slot)
                              ? QJsonValue(GdeltFeed::timestamp(slot)) : QJsonValue();
        o["english_events"] = GdeltFeed::latestSlotFromIndex(text, GdeltFeed::Feed::English, &slot,
                                                             GdeltFeed::Table::Events)
                                  ? QJsonValue(GdeltFeed::timestamp(slot)) : QJsonValue();
        o["translated_events"] = GdeltFeed::latestSlotFromIndex(text, GdeltFeed::Feed::Translated, &slot,
                                                                GdeltFeed::Table::Events)
                                     ? QJsonValue(GdeltFeed::timestamp(slot)) : QJsonValue();
        arr.append(o);
    }
    return arr;
}

// Reports the first differing element of a section, so a mismatch names what changed.
bool compareSection(const QJsonObject &e, const QJsonObject &a, const QString &key, QTextStream &err)
{
    const QJsonValue ev = e.value(key);
    const QJsonValue av = a.value(key);
    if (ev == av)
        return true;

    if (ev.isObject() && av.isObject())
    {
        const QJsonObject eo = ev.toObject(), ao = av.toObject();
        QStringList keys = eo.keys();
        for (const QString &k : ao.keys())
            if (!keys.contains(k))
                keys << k;
        keys.sort();
        for (const QString &k : keys)
        {
            if (eo.value(k) == ao.value(k))
                continue;
            if (eo.value(k).isArray() && ao.value(k).isArray())
            {
                const QJsonArray ea = eo.value(k).toArray(), aa = ao.value(k).toArray();
                if (ea.size() != aa.size())
                    err << "MISMATCH " << key << "." << k << ".size expected=" << ea.size()
                        << " got=" << aa.size() << "\n";
                const int n = qMin(ea.size(), aa.size());
                for (int i = 0; i < n; ++i)
                    if (ea.at(i) != aa.at(i))
                    {
                        err << "MISMATCH " << key << "." << k << "[" << i << "] expected="
                            << jsonText(ea.at(i)) << " got=" << jsonText(aa.at(i)) << "\n";
                        break;
                    }
            }
            else
            {
                err << "MISMATCH " << key << "." << k << " expected=" << jsonText(eo.value(k))
                    << " got=" << jsonText(ao.value(k)) << "\n";
            }
        }
        return false;
    }

    if (ev.isArray() && av.isArray())
    {
        const QJsonArray ea = ev.toArray(), aa = av.toArray();
        if (ea.size() != aa.size())
            err << "MISMATCH " << key << ".size expected=" << ea.size() << " got=" << aa.size() << "\n";
        for (int i = 0; i < qMin(ea.size(), aa.size()); ++i)
            if (ea.at(i) != aa.at(i))
            {
                err << "MISMATCH " << key << "[" << i << "] expected=" << jsonText(ea.at(i))
                    << " got=" << jsonText(aa.at(i)) << "\n";
                break;
            }
        return false;
    }

    err << "MISMATCH " << key << " differs\n";
    return false;
}

} // namespace

static void addSharedSections(QJsonObject &root, const CliConfig &cfg)
{
    if (!cfg.gdeltZipDir.isEmpty())
        root["zip_fixtures"] = zipFixtures(cfg.gdeltZipDir);

    if (!cfg.gdeltSlots.isEmpty())
    {
        QJsonObject slotInfo;
        QString error;
        if (slotsSection(cfg.gdeltSlots, &slotInfo, &error))
            root["slots"] = slotInfo;
    }

    if (!cfg.gdeltIndexDir.isEmpty())
        root["index_files"] = indexSection(cfg.gdeltIndexDir);
}

static QJsonObject buildEventsGoldenJson(const CliConfig &cfg,
                                         const HeadlessLoadResult &load,
                                         Graph &g,
                                         const GdeltEvents::Options &opt,
                                         const GdeltEvents::Network &built)
{
    QJsonObject root;
    root["schema_version"] = 11;
    root["kernel"] = "gdelt";

    QJsonObject dataset;
    dataset["path"] = cfg.inputPath;
    dataset["name"] = QFileInfo(cfg.inputPath).fileName();
    dataset["filetype"] = cfg.fileFormat;
    root["dataset"] = dataset;

    QJsonObject counts;
    counts["nodes"] = load.totalNodes;
    counts["ties_graph"] = load.tiesGraph;
    root["counts"] = counts;

    QJsonObject options;
    options["actors"] = GdeltEvents::actorLevelToString(opt.actors);
    options["weight"] = GdeltEvents::weightModeToString(opt.weight);
    options["event_class"] = GdeltEvents::eventClassToString(opt.eventClass);
    options["root_only"] = opt.rootOnly;
    options["min_weight"] = std::max(1, opt.minEdgeWeight);
    options["directed"] = opt.directed;
    if (!opt.additionalFiles.isEmpty())
        options["files"] = 1 + opt.additionalFiles.size();
    if (opt.colorByGoldstein)
        options["color_by_goldstein"] = true;
    root["options"] = options;

    root["network_name"] = load.netName;
    root["stats"] = eventsStatsToJson(built.stats);
    root["network"] = eventsNetworkFromGraph(g, opt.directed, opt.colorByGoldstein);

    QJsonObject consistency;
    consistency["builder_matches_graph"] =
        (root.value("network").toObject()
         == eventsNetworkFromBuilder(built, opt.directed, opt.colorByGoldstein));
    root["consistency"] = consistency;

    addSharedSections(root, cfg);
    return root;
}

static QJsonObject buildGoldenJsonV11(const CliConfig &cfg,
                                      const HeadlessLoadResult &load,
                                      Graph &g,
                                      const GdeltGkg::Network &built)
{
    QJsonObject root;
    root["schema_version"] = 11;
    root["kernel"] = "gdelt";

    QJsonObject dataset;
    dataset["path"] = cfg.inputPath;
    dataset["name"] = QFileInfo(cfg.inputPath).fileName();
    dataset["filetype"] = cfg.fileFormat;
    root["dataset"] = dataset;

    QJsonObject counts;
    counts["nodes"] = load.totalNodes;
    counts["ties_graph"] = load.tiesGraph;
    root["counts"] = counts;

    QJsonObject options;
    options["entity"] = cfg.gdeltEntity;
    options["min_weight"] = cfg.gdeltMinWeight;
    options["max_entities"] = cfg.gdeltMaxEntities;
    // Present only when not at their defaults, so single-file baselines stay as they were.
    if (!cfg.gdeltAddFiles.isEmpty())
        options["files"] = 1 + cfg.gdeltAddFiles.size();
    if (cfg.gdeltColorByTone)
        options["color_by_tone"] = true;
    root["options"] = options;

    root["network_name"] = load.netName;

    root["stats"] = statsToJson(built.stats);

    const QJsonObject net = networkFromGraph(g, cfg.gdeltColorByTone);
    root["network"] = net;

    QJsonObject consistency;
    consistency["builder_matches_graph"] =
        (net == networkFromBuilder(built, cfg.gdeltColorByTone));
    root["consistency"] = consistency;

    addSharedSections(root, cfg);

    return root;
}

static int compareGoldenV11(const QJsonObject &expected, const QJsonObject &actual)
{
    QTextStream err(stderr);

    if (expected.value("schema_version").toInt() != 11 || actual.value("schema_version").toInt() != 11)
    {
        err << "ERROR: schema_version mismatch or unsupported\n";
        return 2;
    }

    bool ok = true;
    ok &= cmpInt(expected.value("dataset").toObject(), actual.value("dataset").toObject(), "filetype", err);
    ok &= cmpStr(expected.value("dataset").toObject(), actual.value("dataset").toObject(), "name", err);
    ok &= cmpStr(expected, actual, "network_name", err);
    ok &= compareSection(expected, actual, "counts", err);
    ok &= compareSection(expected, actual, "options", err);
    ok &= compareSection(expected, actual, "stats", err);
    ok &= compareSection(expected, actual, "network", err);
    ok &= compareSection(expected, actual, "consistency", err);
    ok &= compareSection(expected, actual, "slots", err);
    ok &= compareSection(expected, actual, "index_files", err);

    if (expected.contains("zip_fixtures") != actual.contains("zip_fixtures"))
    {
        err << "MISMATCH zip_fixtures present expected=" << expected.contains("zip_fixtures")
            << " got=" << actual.contains("zip_fixtures") << "\n";
        ok = false;
    }
    else if (expected.contains("zip_fixtures"))
    {
        const QJsonArray ea = expected.value("zip_fixtures").toArray();
        const QJsonArray aa = actual.value("zip_fixtures").toArray();
        if (ea.size() != aa.size())
        {
            err << "MISMATCH zip_fixtures.size expected=" << ea.size() << " got=" << aa.size() << "\n";
            ok = false;
        }
        for (int i = 0; i < qMin(ea.size(), aa.size()); ++i)
            if (ea.at(i) != aa.at(i))
            {
                err << "MISMATCH zip_fixtures[" << i << "] file="
                    << ea.at(i).toObject().value("file").toString() << " expected status="
                    << ea.at(i).toObject().value("status").toString() << " got status="
                    << aa.at(i).toObject().value("status").toString() << "\n";
                ok = false;
            }
    }

    if (!ok)
        return 1;

    err << "OK: baseline match\n";
    return 0;
}

// Writes and/or compares the golden JSON as asked on the command line.
static int dumpAndCompare(const CliConfig &cfg, const QJsonObject &actual)
{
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
        return compareGoldenV11(expected, actual);
    }

    return 0;
}

static int runEventsV11(const CliConfig &cfg, const HeadlessLoadResult &load, Graph &g)
{
    GdeltEvents::Options options;
    GdeltEvents::actorLevelFromString(cfg.gdeltActors, &options.actors);
    GdeltEvents::weightModeFromString(cfg.gdeltWeight, &options.weight);
    GdeltEvents::eventClassFromString(cfg.gdeltEventClass, &options.eventClass);
    options.rootOnly = cfg.gdeltRootOnly;
    options.minEdgeWeight = cfg.gdeltMinWeight;
    options.directed = !cfg.gdeltUndirected;
    options.additionalFiles = cfg.gdeltAddFiles;
    options.colorByGoldstein = cfg.gdeltColorByGoldstein;

    // Rebuild from the same files to get the row statistics, which the Graph does not keep.
    // A file that cannot be read is skipped, as the parser does when there are several.
    GdeltEvents::NetworkBuilder builder(options);
    QString error;
    int readable = 0;
    QStringList paths;
    paths << cfg.inputPath << cfg.gdeltAddFiles;
    for (const QString &path : paths)
    {
        QByteArray text;
        QString fileError;
        if (GdeltGkg::readFile(path, &text, &fileError) && builder.addData(text, &fileError))
            ++readable;
        else if (error.isEmpty())
            error = fileError;
    }
    if (readable == 0)
    {
        QTextStream(stderr) << "ERROR: " << error << "\n";
        return 2;
    }
    const GdeltEvents::Network built = builder.build();

    const QJsonObject actual = buildEventsGoldenJson(cfg, load, g, options, built);

    printKV("GDELT_EVENTS_USED", built.stats.eventsUsed);
    const bool matches = actual.value("consistency").toObject().value("builder_matches_graph").toBool();
    printKV("GDELT_BUILDER_MATCHES_GRAPH", matches ? 1 : 0);
    if (!matches)
    {
        QTextStream(stderr) << "ERROR: the loaded graph differs from the builder's network\n";
        return 1;
    }
    return dumpAndCompare(cfg, actual);
}

int runKernelGdeltV11(const CliConfig &cfg,
                      const HeadlessLoadResult &load,
                      Graph &g)
{
    if (cfg.fileFormat != FileType::GDELT_GKG && cfg.fileFormat != FileType::GDELT_EVENTS)
    {
        QTextStream(stderr) << "ERROR: --kernel gdelt requires -f " << static_cast<int>(FileType::GDELT_GKG)
                            << " (GDELT GKG file) or -f " << static_cast<int>(FileType::GDELT_EVENTS)
                            << " (GDELT event file)\n";
        return 2;
    }

    if (!cfg.gdeltSlots.isEmpty())
    {
        QJsonObject unused;
        QString error;
        if (!slotsSection(cfg.gdeltSlots, &unused, &error))
        {
            QTextStream(stderr) << "ERROR: " << error << "\n";
            return 2;
        }
    }

    if (cfg.fileFormat == FileType::GDELT_EVENTS)
        return runEventsV11(cfg, load, g);

    // Rebuild from the same files to get the row statistics, which the Graph does not keep.
    // A file that cannot be read is skipped, as the parser does when there are several.
    GdeltGkg::Options options;
    GdeltGkg::entityTypeFromString(cfg.gdeltEntity, &options.entity);
    options.minEdgeWeight = cfg.gdeltMinWeight;
    options.maxEntitiesPerArticle = cfg.gdeltMaxEntities;

    GdeltGkg::CoMentionBuilder builder(options);
    QString error;
    int readable = 0;
    QStringList paths;
    paths << cfg.inputPath << cfg.gdeltAddFiles;
    for (const QString &path : paths)
    {
        QByteArray text;
        QString fileError;
        if (GdeltGkg::readFile(path, &text, &fileError) && builder.addData(text, &fileError))
            ++readable;
        else if (error.isEmpty())
            error = fileError;
    }
    if (readable == 0)
    {
        QTextStream(stderr) << "ERROR: " << error << "\n";
        return 2;
    }
    const GdeltGkg::Network built = builder.build();

    const QJsonObject actual = buildGoldenJsonV11(cfg, load, g, built);

    printKV("GDELT_ARTICLES_USED", built.stats.articlesUsed);
    printKV("GDELT_BUILDER_MATCHES_GRAPH",
            actual.value("consistency").toObject().value("builder_matches_graph").toBool() ? 1 : 0);

    if (!actual.value("consistency").toObject().value("builder_matches_graph").toBool())
    {
        QTextStream(stderr) << "ERROR: the loaded graph differs from the builder's network\n";
        return 1;
    }

    return dumpAndCompare(cfg, actual);
}

} // namespace cli
