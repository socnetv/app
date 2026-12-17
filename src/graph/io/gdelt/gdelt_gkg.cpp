/**
 * @file gdelt_gkg.cpp
 * @brief Implements GdeltGkg::CoMentionBuilder (WS20).
 * @author Dimitris B. Kalamaras
 * @copyright
 *   Copyright (C) 2005-2026 by Dimitris B. Kalamaras.
 *   This file is part of SocNetV (Social Network Visualizer).
 * @license
 *   GNU GPL v3 or later. See <http://www.gnu.org/licenses/>.
 * @see https://socnetv.org
 */

#include "gdelt_gkg.h"
#include "gdelt_zip.h"

#include <QFile>

#include <QByteArrayView>
#include <QList>

#include <algorithm>

namespace GdeltGkg {

namespace {

// GKG 2.1 layout (0-based). See the GDELT 2.1 GKG codebook.
constexpr int kColumns = 27;
constexpr int kColUrl = 4;           // DocumentIdentifier
constexpr int kColTone = 15;         // V2Tone  tone,positive,negative,polarity,activityDensity,groupDensity,wordCount
constexpr int kColThemes = 8;        // V2EnhancedThemes     THEME,charOffset;...
constexpr int kColLocations = 10;    // V2EnhancedLocations  type#name#country#adm1#adm2#lat#lon#id#charOffset;...
constexpr int kColPersons = 12;      // V2EnhancedPersons    Name,charOffset;...
constexpr int kColOrganizations = 14;// V2EnhancedOrganizations

int entityColumn(EntityType type)
{
    switch (type)
    {
    case EntityType::Persons:       return kColPersons;
    case EntityType::Organizations: return kColOrganizations;
    case EntityType::Themes:        return kColThemes;
    case EntityType::Locations:     return kColLocations;
    }
    return kColPersons;
}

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

// "Name,1234" -> "Name". The offset is the last comma-separated part and is all digits; a name
// that merely contains a comma is left alone.
QString stripOffset(const QString &token)
{
    const qsizetype comma = token.lastIndexOf(QLatin1Char(','));
    if (comma < 0 || comma == token.size() - 1)
        return token;
    for (qsizetype i = comma + 1; i < token.size(); ++i)
    {
        if (!token.at(i).isDigit())
            return token;
    }
    return token.left(comma);
}

// The distinct entity names listed in one GKG entity field.
QSet<QString> entityNames(QByteArrayView field, EntityType type)
{
    QSet<QString> names;
    if (field.isEmpty())
        return names;

    const QStringList tokens = QString::fromUtf8(field).split(QLatin1Char(';'), Qt::SkipEmptyParts);
    for (const QString &raw : tokens)
    {
        QString name;
        if (type == EntityType::Locations)
        {
            const QStringList parts = raw.split(QLatin1Char('#'));
            if (parts.size() < 2)
                continue;
            name = parts.at(1).trimmed();
        }
        else
        {
            name = stripOffset(raw.trimmed()).trimmed();
        }
        if (!name.isEmpty())
            names.insert(name);
    }
    return names;
}

// The article tone: the first of the seven comma-separated V2Tone numbers. False if the field is
// empty or the first value is not a finite number.
bool articleTone(QByteArrayView field, double *tone)
{
    const qsizetype comma = field.indexOf(',');
    const QByteArrayView first = (comma < 0) ? field : field.first(comma);
    bool ok = false;
    const double value = QString::fromLatin1(first.toByteArray().trimmed()).toDouble(&ok);
    if (!ok || !qIsFinite(value))
        return false;
    *tone = value;
    return true;
}

constexpr quint64 pairKey(int a, int b) // a < b
{
    return (static_cast<quint64>(static_cast<quint32>(a)) << 32) | static_cast<quint32>(b);
}

} // namespace

bool entityTypeFromString(const QString &text, EntityType *out)
{
    const QString t = text.trimmed().toLower();
    EntityType type;
    if (t == QLatin1String("persons"))
        type = EntityType::Persons;
    else if (t == QLatin1String("organizations"))
        type = EntityType::Organizations;
    else if (t == QLatin1String("themes"))
        type = EntityType::Themes;
    else if (t == QLatin1String("locations"))
        type = EntityType::Locations;
    else
        return false;
    if (out)
        *out = type;
    return true;
}

QString entityTypeToString(EntityType type)
{
    switch (type)
    {
    case EntityType::Persons:       return QStringLiteral("persons");
    case EntityType::Organizations: return QStringLiteral("organizations");
    case EntityType::Themes:        return QStringLiteral("themes");
    case EntityType::Locations:     return QStringLiteral("locations");
    }
    return QStringLiteral("persons");
}

QString toneColor(double tone)
{
    // RdBu end points with a grey middle: red = negative, blue = positive.
    static const int neutral[3] = {0x8c, 0x8c, 0x8c};
    static const int negative[3] = {0xb2, 0x18, 0x2b};
    static const int positive[3] = {0x21, 0x66, 0xac};

    double t = tone / ToneColorLimit;
    t = qBound(-1.0, t, 1.0);
    const int *end = (t < 0) ? negative : positive;
    const double w = qAbs(t);

    QString out = QStringLiteral("#");
    for (int i = 0; i < 3; ++i)
    {
        const int v = qRound(neutral[i] + (end[i] - neutral[i]) * w);
        out += QStringLiteral("%1").arg(v, 2, 16, QLatin1Char('0'));
    }
    return out;
}

bool textFromFileBytes(const QByteArray &fileBytes, QByteArray *text, QString *error)
{
    if (!fileBytes.startsWith("PK\x03\x04"))
    {
        *text = fileBytes;
        return true;
    }
    const GdeltZip::Result unzipped = GdeltZip::extractDataFile(fileBytes);
    if (!unzipped.ok())
    {
        if (error)
            *error = QStringLiteral("Cannot read the GDELT zip file: %1").arg(unzipped.errorString);
        return false;
    }
    *text = unzipped.data;
    return true;
}

bool readFile(const QString &path, QByteArray *text, QString *error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
    {
        if (error)
            *error = QStringLiteral("Cannot open %1").arg(path);
        return false;
    }
    return textFromFileBytes(file.readAll(), text, error);
}

CoMentionBuilder::CoMentionBuilder(const Options &options)
    : m_options(options)
{
}

/**
 * @brief Reads the rows of one GKG file into the accumulators.
 *
 * Per row, in order: a row with fewer than 27 columns is a bad row; an article whose document URL
 * was already counted is a duplicate; the distinct entity names of the chosen type are collected;
 * fewer than 2 names, or more than Options::maxEntitiesPerArticle, and the article is set aside.
 * Otherwise each name's article count goes up by one and each pair of names gets one more
 * co-mention. Names are compared exactly (trimmed, no case folding, no alias merging).
 */
bool CoMentionBuilder::addData(const QByteArray &gkgText, QString *error)
{
    const int column = entityColumn(m_options.entity);
    const QByteArrayView all(gkgText);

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
                    *error = QStringLiteral("Not a GDELT GKG 2.1 file: expected %1 tab-separated "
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

        const QString url = QString::fromUtf8(fields.at(kColUrl));
        if (!url.isEmpty())
        {
            if (m_seenArticles.contains(url))
            {
                ++m_stats.duplicateArticles;
                continue;
            }
            m_seenArticles.insert(url);
        }

        const QSet<QString> names = entityNames(fields.at(column), m_options.entity);
        if (names.size() < 2)
        {
            ++m_stats.tooFewEntities;
            continue;
        }
        if (m_options.maxEntitiesPerArticle > 0 && names.size() > m_options.maxEntitiesPerArticle)
        {
            ++m_stats.oversizedArticles;
            continue;
        }

        double tone = 0.0;
        const bool hasTone = articleTone(fields.at(kColTone), &tone);
        if (!hasTone)
            ++m_stats.articlesWithoutTone;

        QVector<int> ids;
        ids.reserve(names.size());
        for (const QString &name : names)
        {
            auto it = m_entityIds.constFind(name);
            int id;
            if (it == m_entityIds.constEnd())
            {
                id = m_entityNames.size();
                m_entityIds.insert(name, id);
                m_entityNames.append(name);
                m_entityArticles.append(0);
            }
            else
            {
                id = it.value();
            }
            ids.append(id);
            ++m_entityArticles[id];
        }
        std::sort(ids.begin(), ids.end());
        for (int i = 0; i < ids.size(); ++i)
            for (int j = i + 1; j < ids.size(); ++j)
            {
                PairStat &pair = m_pairStats[pairKey(ids.at(i), ids.at(j))];
                ++pair.count;
                if (hasTone)
                {
                    ++pair.toneCount;
                    pair.toneSum += tone;
                }
            }

        ++m_stats.articlesUsed;
    }
    return true;
}

/**
 * @brief Applies Options::minEdgeWeight and numbers the nodes.
 *
 * Nodes are the entities with at least one surviving tie, ordered by article count (most first),
 * then by name (code-unit order, so the result does not depend on locale or platform).
 */
Network CoMentionBuilder::build() const
{
    Network net;
    net.stats = m_stats;
    net.stats.tiesBeforeFilter = m_pairStats.size();

    const int minWeight = std::max(1, m_options.minEdgeWeight);

    struct Kept { int a; int b; PairStat stat; };
    QVector<Kept> kept;
    QVector<char> hasTie(m_entityNames.size(), 0);
    for (auto it = m_pairStats.constBegin(); it != m_pairStats.constEnd(); ++it)
    {
        if (it.value().count < minWeight)
            continue;
        const int a = static_cast<int>(it.key() >> 32);
        const int b = static_cast<int>(it.key() & 0xFFFFFFFFu);
        kept.append({a, b, it.value()});
        hasTie[a] = 1;
        hasTie[b] = 1;
    }

    QVector<int> order;
    for (int id = 0; id < m_entityNames.size(); ++id)
        if (hasTie.at(id))
            order.append(id);
    std::sort(order.begin(), order.end(), [this](int x, int y) {
        if (m_entityArticles.at(x) != m_entityArticles.at(y))
            return m_entityArticles.at(x) > m_entityArticles.at(y);
        return QString::compare(m_entityNames.at(x), m_entityNames.at(y)) < 0;
    });

    QVector<int> numberOf(m_entityNames.size(), 0);
    for (int i = 0; i < order.size(); ++i)
    {
        numberOf[order.at(i)] = i + 1;
        net.names.append(m_entityNames.at(order.at(i)));
        net.articles.append(m_entityArticles.at(order.at(i)));
    }

    net.edges.reserve(kept.size());
    for (const Kept &k : kept)
    {
        const int na = numberOf.at(k.a);
        const int nb = numberOf.at(k.b);
        Edge e;
        e.source = std::min(na, nb);
        e.target = std::max(na, nb);
        e.weight = k.stat.count;
        if (k.stat.toneCount > 0)
        {
            e.hasTone = true;
            e.meanTone = k.stat.toneSum / k.stat.toneCount;
        }
        net.edges.append(e);
    }
    std::sort(net.edges.begin(), net.edges.end(), [](const Edge &x, const Edge &y) {
        return x.source != y.source ? x.source < y.source : x.target < y.target;
    });
    return net;
}

} // namespace GdeltGkg
