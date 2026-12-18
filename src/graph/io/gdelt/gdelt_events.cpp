/**
 * @file gdelt_events.cpp
 * @brief Implements GdeltEvents::NetworkBuilder (WS20 P3).
 * @author Dimitris B. Kalamaras
 * @copyright
 *   Copyright (C) 2005-2026 by Dimitris B. Kalamaras.
 *   This file is part of SocNetV (Social Network Visualizer).
 * @license
 *   GNU GPL v3 or later. See <http://www.gnu.org/licenses/>.
 * @see https://socnetv.org
 */

#include "gdelt_events.h"
#include "gdelt_gkg.h"

#include <QByteArrayView>
#include <QList>

#include <algorithm>

namespace GdeltEvents {

namespace {

// GDELT 2.0 Event table layout (0-based). See the GDELT 2.0 event codebook.
constexpr int kColumns = 61;
constexpr int kColEventId = 0;       // GlobalEventID
constexpr int kColActor1Code = 5;    // Actor1Code
constexpr int kColActor1Name = 6;    // Actor1Name
constexpr int kColActor1Country = 7; // Actor1CountryCode
constexpr int kColActor1Type = 12;   // Actor1Type1Code
constexpr int kColActor2Code = 15;   // Actor2Code
constexpr int kColActor2Name = 16;
constexpr int kColActor2Country = 17;
constexpr int kColActor2Type = 22;
constexpr int kColIsRoot = 25;       // IsRootEvent
constexpr int kColQuadClass = 29;    // QuadClass 1..4
constexpr int kColGoldstein = 30;    // GoldsteinScale, -10 to +10
constexpr int kColMentions = 31;     // NumMentions
constexpr int kColTone = 34;         // AvgTone

// Splits one line at tabs into views of the line's bytes.
QList<QByteArrayView> splitTabs(QByteArrayView line)
{
    QList<QByteArrayView> fields;
    fields.reserve(kColumns);
    qsizetype start = 0;
    while (true)
    {
        const qsizetype tab = line.indexOf('\t', start);
        if (tab < 0)
        {
            fields.append(line.sliced(start));
            break;
        }
        fields.append(line.sliced(start, tab - start));
        start = tab + 1;
    }
    return fields;
}

QString text(QByteArrayView field)
{
    return QString::fromUtf8(field).trimmed();
}

// A finite number from a field; false if it is empty or not a number.
bool number(QByteArrayView field, double *value)
{
    bool ok = false;
    const double v = QString::fromLatin1(field.toByteArray().trimmed()).toDouble(&ok);
    if (!ok || !qIsFinite(v))
        return false;
    *value = v;
    return true;
}

bool wholeNumber(QByteArrayView field, qint64 *value)
{
    bool ok = false;
    const qint64 v = QString::fromLatin1(field.toByteArray().trimmed()).toLongLong(&ok);
    if (!ok)
        return false;
    *value = v;
    return true;
}

constexpr quint64 pairKey(int a, int b)
{
    return (static_cast<quint64>(static_cast<quint32>(a)) << 32) | static_cast<quint32>(b);
}

} // namespace

bool actorLevelFromString(const QString &text, ActorLevel *out)
{
    const QString t = text.trimmed().toLower();
    ActorLevel v;
    if (t == QLatin1String("full"))
        v = ActorLevel::Full;
    else if (t == QLatin1String("country"))
        v = ActorLevel::Country;
    else
        return false;
    if (out)
        *out = v;
    return true;
}

QString actorLevelToString(ActorLevel level)
{
    return level == ActorLevel::Country ? QStringLiteral("country") : QStringLiteral("full");
}

bool weightModeFromString(const QString &text, WeightMode *out)
{
    const QString t = text.trimmed().toLower();
    WeightMode v;
    if (t == QLatin1String("events"))
        v = WeightMode::EventCount;
    else if (t == QLatin1String("goldstein"))
        v = WeightMode::MeanGoldstein;
    else
        return false;
    if (out)
        *out = v;
    return true;
}

QString weightModeToString(WeightMode mode)
{
    return mode == WeightMode::MeanGoldstein ? QStringLiteral("goldstein") : QStringLiteral("events");
}

bool eventClassFromString(const QString &text, EventClass *out)
{
    const QString t = text.trimmed().toLower();
    EventClass v;
    if (t == QLatin1String("all"))
        v = EventClass::All;
    else if (t == QLatin1String("cooperation"))
        v = EventClass::Cooperation;
    else if (t == QLatin1String("conflict"))
        v = EventClass::Conflict;
    else
        return false;
    if (out)
        *out = v;
    return true;
}

QString eventClassToString(EventClass eventClass)
{
    switch (eventClass)
    {
    case EventClass::Cooperation: return QStringLiteral("cooperation");
    case EventClass::Conflict:    return QStringLiteral("conflict");
    case EventClass::All:         break;
    }
    return QStringLiteral("all");
}

double round3(double value)
{
    return QString::number(value, 'f', 3).toDouble();
}

QString goldsteinColor(double goldstein)
{
    return GdeltGkg::toneColor(goldstein);
}

QString NetworkBuilder::ModeCounter::mode() const
{
    QString best;
    int bestCount = 0;
    for (auto it = counts.constBegin(); it != counts.constEnd(); ++it)
    {
        if (it.value() > bestCount || (it.value() == bestCount && it.key() < best))
        {
            best = it.key();
            bestCount = it.value();
        }
    }
    return best;
}

NetworkBuilder::NetworkBuilder(const Options &options)
    : m_options(options)
{
}

/**
 * @brief Reads the rows of one Event file into the accumulators.
 *
 * Per row, in order: a row with fewer than 61 columns is a bad row; an event whose GlobalEventID
 * was already counted is a duplicate; Options::rootOnly and Options::eventClass leave rows out;
 * the two actors are read at the chosen level, and a row without both, or with the same actor on
 * both sides, is set aside. Otherwise the event counts for the actors and for the tie from Actor1
 * to Actor2 (or between them, if the network is not directed). Actor codes are compared exactly
 * (trimmed, no case folding).
 */
bool NetworkBuilder::addData(const QByteArray &eventText, QString *error)
{
    const bool country = m_options.actors == ActorLevel::Country;
    const QByteArrayView all(eventText);

    qsizetype pos = 0;
    if (all.startsWith("\xEF\xBB\xBF")) // UTF-8 byte order mark
        pos = 3;

    while (pos < all.size())
    {
        qsizetype end = all.indexOf('\n', pos);
        if (end < 0)
            end = all.size();
        QByteArrayView line = all.sliced(pos, end - pos);
        pos = end + 1;

        if (line.endsWith('\r'))
            line.chop(1);
        if (line.isEmpty())
            continue;

        const QList<QByteArrayView> fields = splitTabs(line);
        if (fields.size() < kColumns)
        {
            if (!m_formatChecked)
            {
                if (error)
                    *error = QStringLiteral("Not a GDELT 2.0 event file: expected %1 tab-separated "
                                            "columns, the first line has %2")
                                 .arg(kColumns)
                                 .arg(fields.size());
                return false;
            }
            ++m_stats.badRows;
            continue;
        }
        m_formatChecked = true;
        ++m_stats.rows;

        const QString eventId = text(fields.at(kColEventId));
        if (!eventId.isEmpty())
        {
            if (m_seenEvents.contains(eventId))
            {
                ++m_stats.duplicateEvents;
                continue;
            }
            m_seenEvents.insert(eventId);
        }

        if (m_options.rootOnly && text(fields.at(kColIsRoot)) != QLatin1String("1"))
        {
            ++m_stats.filteredEvents;
            continue;
        }
        if (m_options.eventClass != EventClass::All)
        {
            const QString quad = text(fields.at(kColQuadClass));
            const bool cooperation = quad == QLatin1String("1") || quad == QLatin1String("2");
            const bool conflict = quad == QLatin1String("3") || quad == QLatin1String("4");
            if (m_options.eventClass == EventClass::Cooperation ? !cooperation : !conflict)
            {
                ++m_stats.filteredEvents;
                continue;
            }
        }

        const QString code1 = text(fields.at(country ? kColActor1Country : kColActor1Code));
        const QString code2 = text(fields.at(country ? kColActor2Country : kColActor2Code));
        if (code1.isEmpty() || code2.isEmpty())
        {
            ++m_stats.missingActor;
            continue;
        }
        if (code1 == code2)
        {
            ++m_stats.selfEvents;
            continue;
        }

        double goldstein = 0.0;
        const bool hasGoldstein = number(fields.at(kColGoldstein), &goldstein);
        double tone = 0.0;
        const bool hasTone = number(fields.at(kColTone), &tone);
        qint64 mentions = 0;
        const bool hasMentions = wholeNumber(fields.at(kColMentions), &mentions);
        if (!hasGoldstein)
            ++m_stats.eventsWithoutGoldstein;
        if (!hasTone)
            ++m_stats.eventsWithoutTone;
        if (!hasMentions)
            ++m_stats.eventsWithoutMentions;

        int ids[2];
        const QString codes[2] = {code1, code2};
        for (int side = 0; side < 2; ++side)
        {
            auto it = m_actorIds.constFind(codes[side]);
            int id;
            if (it == m_actorIds.constEnd())
            {
                id = m_actorCodes.size();
                m_actorIds.insert(codes[side], id);
                m_actorCodes.append(codes[side]);
                m_actorStats.append(ActorStat());
            }
            else
            {
                id = it.value();
            }
            ids[side] = id;

            ActorStat &stat = m_actorStats[id];
            ++stat.events;
            if (!country)
            {
                stat.names.add(text(fields.at(side == 0 ? kColActor1Name : kColActor2Name)));
                stat.countries.add(text(fields.at(side == 0 ? kColActor1Country : kColActor2Country)));
                stat.types.add(text(fields.at(side == 0 ? kColActor1Type : kColActor2Type)));
            }
        }

        const quint64 key = m_options.directed ? pairKey(ids[0], ids[1])
                                               : pairKey(std::min(ids[0], ids[1]), std::max(ids[0], ids[1]));
        PairStat &pair = m_pairStats[key];
        ++pair.events;
        pair.mentions += hasMentions ? mentions : 0;
        if (hasGoldstein)
        {
            ++pair.goldsteinCount;
            pair.goldsteinSum += goldstein;
        }
        if (hasTone)
        {
            ++pair.toneCount;
            pair.toneSum += tone;
        }
        ++m_stats.eventsUsed;
    }
    return true;
}

/**
 * @brief Applies Options::minEdgeWeight and numbers the nodes.
 *
 * Nodes are the actors with at least one surviving tie, ordered by event count (most first), then
 * by code (code-unit order, so the result does not depend on locale or platform).
 */
Network NetworkBuilder::build() const
{
    Network net;
    net.stats = m_stats;
    net.stats.tiesBeforeFilter = m_pairStats.size();

    const int minEvents = std::max(1, m_options.minEdgeWeight);

    struct Kept { int a; int b; PairStat stat; };
    QVector<Kept> kept;
    QVector<char> hasTie(m_actorCodes.size(), 0);
    for (auto it = m_pairStats.constBegin(); it != m_pairStats.constEnd(); ++it)
    {
        if (it.value().events < minEvents)
            continue;
        const int a = static_cast<int>(it.key() >> 32);
        const int b = static_cast<int>(it.key() & 0xFFFFFFFFu);
        kept.append({a, b, it.value()});
        hasTie[a] = 1;
        hasTie[b] = 1;
    }

    QVector<int> order;
    for (int id = 0; id < m_actorCodes.size(); ++id)
        if (hasTie.at(id))
            order.append(id);
    std::sort(order.begin(), order.end(), [this](int x, int y) {
        if (m_actorStats.at(x).events != m_actorStats.at(y).events)
            return m_actorStats.at(x).events > m_actorStats.at(y).events;
        return m_actorCodes.at(x) < m_actorCodes.at(y);
    });

    QVector<int> number(m_actorCodes.size(), 0);
    net.actors.reserve(order.size());
    for (int i = 0; i < order.size(); ++i)
    {
        const int id = order.at(i);
        number[id] = i + 1;
        const ActorStat &stat = m_actorStats.at(id);
        Actor actor;
        actor.code = m_actorCodes.at(id);
        actor.events = stat.events;
        actor.name = stat.names.mode();
        actor.country = stat.countries.mode();
        actor.type = stat.types.mode();
        net.actors.append(actor);
    }

    net.edges.reserve(kept.size());
    for (const Kept &k : kept)
    {
        Edge e;
        e.source = number.at(k.a);
        e.target = number.at(k.b);
        if (!m_options.directed && e.source > e.target)
            std::swap(e.source, e.target);
        e.events = k.stat.events;
        e.mentions = k.stat.mentions;
        if (k.stat.goldsteinCount > 0)
        {
            e.hasGoldstein = true;
            e.meanGoldstein = k.stat.goldsteinSum / k.stat.goldsteinCount;
        }
        if (k.stat.toneCount > 0)
        {
            e.hasTone = true;
            e.meanTone = k.stat.toneSum / k.stat.toneCount;
        }
        e.weight = (m_options.weight == WeightMode::MeanGoldstein) ? (e.hasGoldstein ? e.meanGoldstein : 0.0)
                                                                    : static_cast<double>(e.events);
        net.edges.append(e);
    }
    std::sort(net.edges.begin(), net.edges.end(), [](const Edge &x, const Edge &y) {
        return x.source != y.source ? x.source < y.source : x.target < y.target;
    });
    return net;
}

} // namespace GdeltEvents
