/**
 * @file gdelt_events.h
 * @brief Declares GdeltEvents — builds an actor-to-actor network from GDELT 2.0 Event database
 *        files (WS20 P3).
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
 * @brief Actor networks from GDELT 2.0 Event database files.
 *
 * Input is the tab-separated Event text (61 columns, one event per row, no header) of one or more
 * 15-minute `export` files, already unzipped. An event has an Actor1 (the actor that acts: the
 * subject of the reported action) and an Actor2 (the actor it is directed at: the object). The
 * network ties Actor1 to Actor2, one tie per ordered pair of actors, aggregating all their events.
 *
 * The actors are CAMEO actor codes ("USA", "CHN", "GOV", "USAGOV"): countries, organizations and
 * role categories, not named individuals. The same code appears with many names in the data.
 *
 * Direction means "A acted towards B". For one-sided actions (criticize, threaten, aid, sanction,
 * attack) it is meaningful. For mutual events (meetings, negotiations, joint statements) which
 * actor is listed first mostly follows the wording of the report, so the order carries little
 * information; Options::directed = false merges both directions for that use.
 *
 * Constraint: QtCore only — no widgets, no UI signals, no network access. Reading a file from disk
 * and unzipping it use GdeltGkg::readFile() and GdeltGkg::textFromFileBytes().
 */
namespace GdeltEvents {

/** What identifies an actor (a node). */
enum class ActorLevel {
    Full,   ///< the whole CAMEO actor code, e.g. "USAGOV" (country plus role)
    Country ///< the actor's country code only, e.g. "USA"; events with no country are dropped
};

/** What the tie weight is. */
enum class WeightMode {
    EventCount,   ///< the number of events (always positive)
    MeanGoldstein ///< the mean Goldstein scale of the events (signed: cooperation > 0, conflict < 0)
};

/** Which events are used, by their CAMEO quad class. */
enum class EventClass {
    All,
    Cooperation, ///< quad class 1 (verbal cooperation) and 2 (material cooperation)
    Conflict     ///< quad class 3 (verbal conflict) and 4 (material conflict)
};

bool actorLevelFromString(const QString &text, ActorLevel *out);   ///< "full" or "country"
QString actorLevelToString(ActorLevel level);
bool weightModeFromString(const QString &text, WeightMode *out);   ///< "events" or "goldstein"
QString weightModeToString(WeightMode mode);
bool eventClassFromString(const QString &text, EventClass *out);   ///< "all", "cooperation", "conflict"
QString eventClassToString(EventClass eventClass);

/** Network-building options. */
struct Options {
    ActorLevel actors = ActorLevel::Full;
    WeightMode weight = WeightMode::EventCount;
    EventClass eventClass = EventClass::All;

    /// Use only root events (the IsRootEvent flag: the main event of an article).
    bool rootOnly = false;

    /// Keep only ties made of at least this many events. Values below 1 mean 1.
    int minEdgeWeight = 1;

    /// One tie per ordered pair (Actor1 -> Actor2) if true; one per unordered pair, merging both
    /// directions, if false.
    bool directed = true;

    /// Further Event files (unzipped or .zip) read after the main one into the same network.
    /// An event that appears in more than one file (same GlobalEventID) is counted once.
    QStringList additionalFiles;

    /// Color each tie by its mean Goldstein scale (see goldsteinColor()).
    bool colorByGoldstein = false;
};

/// "#rrggbb" for a mean Goldstein scale: grey at 0, towards red for conflict and blue for
/// cooperation, fully saturated at +-GdeltGkg::ToneColorLimit (the same scale as the tone color).
QString goldsteinColor(double goldstein);

/// A tie weight or mean as stored and shown: rounded to 3 decimals (exact binary ties round half up).
double round3(double value);

/** What happened to the input rows. */
struct Stats {
    int rows = 0;                 ///< well-formed rows read (61 or more columns)
    int badRows = 0;              ///< non-empty lines with too few columns, skipped
    int duplicateEvents = 0;      ///< rows whose GlobalEventID was already counted, skipped
    int filteredEvents = 0;       ///< rows left out by Options::rootOnly or Options::eventClass
    int missingActor = 0;         ///< rows with no Actor1 or no Actor2 (at the chosen level), skipped
    int selfEvents = 0;           ///< rows whose two actors are the same, skipped
    int eventsUsed = 0;           ///< events that contributed to ties
    int tiesBeforeFilter = 0;     ///< distinct ties, before Options::minEdgeWeight
    int eventsWithoutGoldstein = 0; ///< used events whose Goldstein scale is empty or not a number
    int eventsWithoutTone = 0;    ///< used events whose average tone is empty or not a number
    int eventsWithoutMentions = 0;///< used events whose NumMentions is empty or not a whole number
};

/** A tie between two actors (numbers start at 1). */
struct Edge {
    int source = 0; ///< Actor1 (the smaller number if the network is not directed)
    int target = 0;
    int events = 0;   ///< number of events
    qint64 mentions = 0; ///< sum of NumMentions over the events
    double weight = 0.0; ///< events, or meanGoldstein (0 if there is none), per Options::weight

    double meanGoldstein = 0.0; ///< mean over the events with a usable Goldstein scale
    bool hasGoldstein = false;
    double meanTone = 0.0;      ///< mean of AvgTone over the events with a usable tone
    bool hasTone = false;
};

/** A node: an actor. */
struct Actor {
    QString code;    ///< the actor code at the chosen level (the node's name)
    int events = 0;  ///< contributing events in which the actor takes part (either side)
    QString name;    ///< the most frequent actor name (ties: the smaller text); empty at Country level
    QString country; ///< the most frequent non-empty country code; empty at Country level
    QString type;    ///< the most frequent non-empty first type code; empty at Country level
};

/** The finished network. */
struct Network {
    QVector<Actor> actors; ///< actors[i] is node number i+1
    QVector<Edge> edges;   ///< sorted by (source, target)
    Stats stats;
};

/**
 * @brief Accumulates Event files and produces the network.
 *
 * Node numbering is deterministic: nodes are the actors that have at least one tie that survives
 * Options::minEdgeWeight, ordered by event count (most first), then by code.
 */
class NetworkBuilder
{
public:
    explicit NetworkBuilder(const Options &options = Options());

    /**
     * Adds the rows of one Event file. Returns false and sets @p error if the first non-empty
     * line of the first file does not have the 61 columns of an Event file. May be called
     * repeatedly; an event (GlobalEventID) seen in an earlier call is counted once.
     */
    bool addData(const QByteArray &eventText, QString *error = nullptr);

    /** The network of everything added so far. */
    Network build() const;

    const Stats &stats() const { return m_stats; }

private:
    struct ModeCounter
    {
        QHash<QString, int> counts;
        void add(const QString &value) { if (!value.isEmpty()) ++counts[value]; }
        QString mode() const;
    };
    struct ActorStat
    {
        int events = 0;
        ModeCounter names, countries, types;
    };
    struct PairStat
    {
        int events = 0;
        qint64 mentions = 0;
        int goldsteinCount = 0;
        double goldsteinSum = 0.0;
        int toneCount = 0;
        double toneSum = 0.0;
    };

    Options m_options;
    Stats m_stats;
    bool m_formatChecked = false;

    QSet<QString> m_seenEvents;
    QHash<QString, int> m_actorIds;
    QVector<QString> m_actorCodes;
    QVector<ActorStat> m_actorStats;
    QHash<quint64, PairStat> m_pairStats; ///< key: (source id << 32) | target id
};

} // namespace GdeltEvents
