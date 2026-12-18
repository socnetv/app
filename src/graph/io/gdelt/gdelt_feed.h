/**
 * @file gdelt_feed.h
 * @brief Declares GdeltFeed — names, URLs and index parsing for the GDELT 2.0 15-minute GKG files (WS20).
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
#include <QString>
#include <QVector>
#include <QtGlobal>

/**
 * @brief Pure functions on GDELT's 15-minute file slots. QtCore only, no network access.
 *
 * GDELT publishes one GKG file per 15 minutes, named by the slot's UTC start time:
 * `20261211181500.gkg.csv.zip` (English feed) and `20261211181500.translation.gkg.csv.zip`
 * (machine-translated feed). A slot is held here as whole minutes since 1970-01-01 00:00 UTC,
 * so no time-zone or locale API is involved and results cannot differ between platforms.
 */
namespace GdeltFeed {

enum class Feed {
    English,    ///< the main feed
    Translated  ///< the machine-translated feed
};

/// Which GDELT table a slot file belongs to.
enum class Table {
    Gkg,   ///< Global Knowledge Graph: `<ts>.gkg.csv.zip`
    Events ///< Event database: `<ts>.export.CSV.zip`
};

constexpr int SlotMinutes = 15;

/// Where the files and the index files live. Ends with a slash.
QString defaultBaseUrl();

/// The base URL to use: the environment variable SOCNETV_GDELT_BASE_URL if set (for tests that
/// serve files from a local server), else defaultBaseUrl(). Ends with a slash.
QString configuredBaseUrl();

/// The index file listing the newest slot of a feed: lastupdate.txt or lastupdate-translation.txt.
QString indexFileName(Feed feed);

/// "20261211181500" for a slot, or "20261211181530"-style for any minute count.
QString timestamp(qint64 minutes);

/// Parses a 14-digit UTC timestamp (YYYYMMDDHHMMSS) with zero seconds. False if it is not a real date.
bool parseTimestamp(const QString &digits, qint64 *minutes);

/// The slot containing @p minutes (the last :00, :15, :30 or :45 at or before it).
qint64 floorToSlot(qint64 minutes);

/// @p count consecutive slots starting at the slot containing @p startMinutes. Empty if count < 1.
QVector<qint64> slotRange(qint64 startMinutes, int count);

/// "20261211181500.gkg.csv.zip" or "20261211181500.translation.gkg.csv.zip" (Table::Gkg);
/// "20261211181500.export.CSV.zip" or "20261211181500.translation.export.CSV.zip" (Table::Events).
QString fileName(qint64 slot, Feed feed, Table table = Table::Gkg);

/// baseUrl (a slash is added if missing) plus fileName().
QString url(const QString &baseUrl, qint64 slot, Feed feed, Table table = Table::Gkg);

/// Reads the slot and feed out of a file name of @p table; false for any other name
/// (including a file name of the other table).
bool slotFromFileName(const QString &name, qint64 *slot, Feed *feed, Table table = Table::Gkg);

/**
 * Finds the newest slot of @p table's files for @p feed in the text of an index file (lines of
 * "size md5 url"). Files of other tables (mentions, the other of GKG and events) and the other
 * feed's files are ignored.
 */
bool latestSlotFromIndex(const QByteArray &indexText, Feed feed, qint64 *slot, Table table = Table::Gkg);

/// "2026-12-11 18:00-19:00 UTC" for the window from the first slot's start to the last slot's end
/// (same day) or "2026-12-11 23:00 - 2026-12-12 01:00 UTC" across days. Empty if slots is empty.
QString describeWindow(const QVector<qint64> &slotList);

} // namespace GdeltFeed
