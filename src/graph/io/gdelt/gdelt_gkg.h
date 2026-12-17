/**
 * @file gdelt_gkg.h
 * @brief Declares GdeltGkg — builds a co-mention network from GDELT Global Knowledge Graph
 *        (GKG 2.1) files (WS20).
 * @author Dimitris B. Kalamaras
 * @copyright
 *   Copyright (C) 2005-2026 by Dimitris B. Kalamaras.
 *   This file is part of SocNetV (Social Network Visualizer).
 * @license
 *   GNU GPL v3 or later. See <http://www.gnu.org/licenses/>.
 * @see https://socnetv.org
 */

#pragma once

#include <QByteArray>
#include <QHash>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVector>

/**
 * @brief Co-mention networks from GDELT GKG files.
 *
 * Input is the tab-separated GKG 2.1 text (27 columns, one article per row), from one or more
 * 15-minute files, already unzipped. Two entities are tied when the same article mentions both;
 * the tie's weight is the number of such articles. A co-mention network shows how news coverage
 * brings actors together, not that the actors interact.
 *
 * Constraint: QtCore only — no widgets, no UI signals, no network access. The only file access
 * is readFile(), which reads one local file.
 */
namespace GdeltGkg {

/** Which GKG entity list the network is built from. */
enum class EntityType {
    Persons,       ///< V2 enhanced persons
    Organizations, ///< V2 enhanced organizations
    Themes,        ///< V2 enhanced themes
    Locations      ///< V2 enhanced locations (full place name)
};

/** Parses "persons", "organizations", "themes" or "locations" (case-insensitive). */
bool entityTypeFromString(const QString &text, EntityType *out);

/** The lower-case name entityTypeFromString() accepts. */
QString entityTypeToString(EntityType type);

constexpr int DefaultMaxEntitiesPerArticle = 40;

/** Network-building options. */
struct Options {
    EntityType entity = EntityType::Persons;

    /// Keep only ties seen in at least this many articles. Values below 1 mean 1.
    int minEdgeWeight = 1;

    /// Skip articles that list more distinct entities than this (one long list makes
    /// n*(n-1)/2 ties). 0 means no limit.
    int maxEntitiesPerArticle = DefaultMaxEntitiesPerArticle;

    /// Further GKG files (unzipped or .zip) read after the main one into the same network.
    /// An article that appears in more than one file is counted once.
    QStringList additionalFiles;

    /// Color each tie by its mean tone (see toneColor()); ties without a tone keep the default.
    bool colorByTone = false;
};

/// Tone at which toneColor() is fully saturated, in either direction.
constexpr double ToneColorLimit = 5.0;

/// "#rrggbb" for a mean tone: neutral grey at 0, towards red for negative and blue for positive,
/// fully saturated at +-ToneColorLimit and beyond.
QString toneColor(double tone);

/**
 * The GKG text inside the bytes of a file as saved: the bytes themselves, or, if they start with
 * the zip signature, the single entry of the archive. False, with @p error set, for an archive
 * GdeltZip refuses.
 */
bool textFromFileBytes(const QByteArray &fileBytes, QByteArray *text, QString *error);

/// Reads a local file and returns its GKG text as textFromFileBytes() does.
bool readFile(const QString &path, QByteArray *text, QString *error);

/** What happened to the input rows. */
struct Stats {
    int rows = 0;                     ///< well-formed rows read (27 or more columns)
    int badRows = 0;                  ///< non-empty lines with too few columns, skipped
    int duplicateArticles = 0;        ///< rows whose document URL was already counted, skipped
    int tooFewEntities = 0;           ///< articles with fewer than 2 distinct entities
    int oversizedArticles = 0;        ///< articles over Options::maxEntitiesPerArticle, skipped
    int articlesUsed = 0;             ///< articles that contributed ties
    int tiesBeforeFilter = 0;         ///< distinct entity pairs, before Options::minEdgeWeight
    int articlesWithoutTone = 0;      ///< used articles whose tone field is empty or not a number
};

/** An undirected tie between two nodes (numbers start at 1; source < target). */
struct Edge {
    int source = 0;
    int target = 0;
    int weight = 0; ///< number of articles mentioning both

    /// Mean of the article tones (GKG tone: positive score minus negative score, roughly -10 to
    /// +10) over the articles mentioning both that have a usable tone. Valid only if hasTone.
    double meanTone = 0.0;
    bool hasTone = false; ///< false if none of the tie's articles has a usable tone
};

/** The finished network. */
struct Network {
    QStringList names;     ///< names[i] is node number i+1
    QVector<int> articles; ///< articles[i]: contributing articles mentioning node i+1
    QVector<Edge> edges;   ///< sorted by (source, target)
    Stats stats;
};

/**
 * @brief Accumulates GKG files and produces the network.
 *
 * Node numbering is deterministic: nodes are the entities that have at least one tie of
 * weight >= minEdgeWeight, ordered by article count (most first), then by name.
 */
class CoMentionBuilder
{
public:
    explicit CoMentionBuilder(const Options &options = Options());

    /**
     * Adds the rows of one GKG file. Returns false and sets @p error if the first non-empty line
     * of the first file does not have the GKG 2.1 column count. May be called repeatedly; an
     * article (document URL) seen in an earlier call is counted once.
     */
    bool addData(const QByteArray &gkgText, QString *error = nullptr);

    /** The network of everything added so far. */
    Network build() const;

    const Stats &stats() const { return m_stats; }

private:
    Options m_options;
    Stats m_stats;
    bool m_formatChecked = false;

    QSet<QString> m_seenArticles;
    QHash<QString, int> m_entityIds;
    QStringList m_entityNames;
    QVector<int> m_entityArticles;
    /// Per entity pair: articles mentioning both, and the sum and count of their usable tones.
    struct PairStat
    {
        int count = 0;
        int toneCount = 0;
        double toneSum = 0.0;
    };
    QHash<quint64, PairStat> m_pairStats; ///< key: (smaller id << 32) | larger id
};

} // namespace GdeltGkg
