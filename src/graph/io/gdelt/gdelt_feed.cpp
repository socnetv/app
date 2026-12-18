/**
 * @file gdelt_feed.cpp
 * @brief Implements GdeltFeed (WS20).
 * @author Dimitris B. Kalamaras
 * @copyright
 *   Copyright (C) 2005-2026 by Dimitris B. Kalamaras.
 *   This file is part of SocNetV (Social Network Visualizer).
 * @license
 *   GNU GPL v3 or later. See <http://www.gnu.org/licenses/>.
 * @see https://socnetv.org
 */

#include "gdelt_feed.h"

#include <QProcessEnvironment>
#include <QRegularExpression>

#include <algorithm>

namespace GdeltFeed {

namespace {

constexpr qint64 kMinutesPerDay = 24 * 60;

// Days since 1970-01-01 of a proleptic Gregorian date (Howard Hinnant's days_from_civil).
qint64 daysFromCivil(int y, int m, int d)
{
    y -= m <= 2;
    const qint64 era = (y >= 0 ? y : y - 399) / 400;
    const qint64 yoe = y - era * 400;
    const qint64 doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const qint64 doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

// Inverse of daysFromCivil.
void civilFromDays(qint64 z, int *y, int *m, int *d)
{
    z += 719468;
    const qint64 era = (z >= 0 ? z : z - 146096) / 146097;
    const qint64 doe = z - era * 146097;
    const qint64 yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const qint64 yy = yoe + era * 400;
    const qint64 doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const qint64 mp = (5 * doy + 2) / 153;
    *d = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
    *m = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
    *y = static_cast<int>(yy + (*m <= 2));
}

qint64 floorDiv(qint64 a, qint64 b)
{
    qint64 q = a / b;
    if ((a % b != 0) && ((a < 0) != (b < 0)))
        --q;
    return q;
}

void fields(qint64 minutes, int *y, int *mo, int *d, int *h, int *mi)
{
    const qint64 days = floorDiv(minutes, kMinutesPerDay);
    const qint64 rest = minutes - days * kMinutesPerDay;
    civilFromDays(days, y, mo, d);
    *h = static_cast<int>(rest / 60);
    *mi = static_cast<int>(rest % 60);
}

QString two(int v) { return QStringLiteral("%1").arg(v, 2, 10, QLatin1Char('0')); }

QString dateText(int y, int mo, int d)
{
    return QStringLiteral("%1-%2-%3").arg(y, 4, 10, QLatin1Char('0')).arg(two(mo)).arg(two(d));
}

} // namespace

QString defaultBaseUrl()
{
    return QStringLiteral("https://data.gdeltproject.org/gdeltv2/");
}

QString configuredBaseUrl()
{
    QString base = QProcessEnvironment::systemEnvironment()
                       .value(QStringLiteral("SOCNETV_GDELT_BASE_URL"), defaultBaseUrl())
                       .trimmed();
    if (base.isEmpty())
        base = defaultBaseUrl();
    if (!base.endsWith(QLatin1Char('/')))
        base += QLatin1Char('/');
    return base;
}

QString indexFileName(Feed feed)
{
    return feed == Feed::English ? QStringLiteral("lastupdate.txt")
                                 : QStringLiteral("lastupdate-translation.txt");
}

QString timestamp(qint64 minutes)
{
    int y, mo, d, h, mi;
    fields(minutes, &y, &mo, &d, &h, &mi);
    return QStringLiteral("%1%2%3%4%5%6")
        .arg(y, 4, 10, QLatin1Char('0'))
        .arg(two(mo)).arg(two(d)).arg(two(h)).arg(two(mi))
        .arg(QStringLiteral("00"));
}

bool parseTimestamp(const QString &digits, qint64 *minutes)
{
    if (digits.size() != 14)
        return false;
    for (const QChar c : digits)
        if (!c.isDigit() || c.unicode() > '9')
            return false;

    const int y = digits.mid(0, 4).toInt();
    const int mo = digits.mid(4, 2).toInt();
    const int d = digits.mid(6, 2).toInt();
    const int h = digits.mid(8, 2).toInt();
    const int mi = digits.mid(10, 2).toInt();
    const int s = digits.mid(12, 2).toInt();
    if (s != 0 || h > 23 || mi > 59 || mo < 1 || mo > 12 || d < 1 || y < 1)
        return false;

    const qint64 days = daysFromCivil(y, mo, d);
    int y2, m2, d2;
    civilFromDays(days, &y2, &m2, &d2); // rejects 31 Feb, 29 Feb in a common year, ...
    if (y2 != y || m2 != mo || d2 != d)
        return false;

    if (minutes)
        *minutes = days * kMinutesPerDay + h * 60 + mi;
    return true;
}

qint64 floorToSlot(qint64 minutes)
{
    return floorDiv(minutes, SlotMinutes) * SlotMinutes;
}

QVector<qint64> slotRange(qint64 startMinutes, int count)
{
    QVector<qint64> out;
    if (count < 1)
        return out;
    out.reserve(count);
    const qint64 first = floorToSlot(startMinutes);
    for (int i = 0; i < count; ++i)
        out.append(first + static_cast<qint64>(i) * SlotMinutes);
    return out;
}

QString fileName(qint64 slot, Feed feed, Table table)
{
    const QString kind = table == Table::Gkg ? QStringLiteral("gkg.csv.zip")
                                             : QStringLiteral("export.CSV.zip");
    return timestamp(slot) + (feed == Feed::English ? QStringLiteral(".") : QStringLiteral(".translation."))
           + kind;
}

QString url(const QString &baseUrl, qint64 slot, Feed feed, Table table)
{
    QString base = baseUrl;
    if (!base.endsWith(QLatin1Char('/')))
        base += QLatin1Char('/');
    return base + fileName(slot, feed, table);
}

bool slotFromFileName(const QString &name, qint64 *slot, Feed *feed, Table table)
{
    static const QRegularExpression gkg(
        QStringLiteral("^(\\d{14})\\.(translation\\.)?gkg\\.csv\\.zip$"));
    static const QRegularExpression events(
        QStringLiteral("^(\\d{14})\\.(translation\\.)?export\\.CSV\\.zip$"));
    const QRegularExpressionMatch m = (table == Table::Gkg ? gkg : events).match(name);
    if (!m.hasMatch())
        return false;
    qint64 minutes = 0;
    if (!parseTimestamp(m.captured(1), &minutes))
        return false;
    if (slot)
        *slot = minutes;
    if (feed)
        *feed = m.captured(2).isEmpty() ? Feed::English : Feed::Translated;
    return true;
}

bool latestSlotFromIndex(const QByteArray &indexText, Feed feed, qint64 *slot, Table table)
{
    bool found = false;
    qint64 best = 0;
    const QList<QByteArray> lines = indexText.split('\n');
    for (const QByteArray &raw : lines)
    {
        const QString line = QString::fromUtf8(raw).trimmed();
        if (line.isEmpty())
            continue;
        // "size md5 url": the file name is the last path segment of the last field.
        const QString last = line.section(QLatin1Char(' '), -1);
        const QString name = last.section(QLatin1Char('/'), -1);
        qint64 s = 0;
        Feed f = Feed::English;
        if (!slotFromFileName(name, &s, &f, table) || f != feed)
            continue;
        if (!found || s > best)
        {
            best = s;
            found = true;
        }
    }
    if (found && slot)
        *slot = best;
    return found;
}

QString describeWindow(const QVector<qint64> &slotList)
{
    if (slotList.isEmpty())
        return QString();
    const qint64 first = *std::min_element(slotList.begin(), slotList.end());
    const qint64 end = *std::max_element(slotList.begin(), slotList.end()) + SlotMinutes;

    int y1, mo1, d1, h1, mi1, y2, mo2, d2, h2, mi2;
    fields(first, &y1, &mo1, &d1, &h1, &mi1);
    fields(end, &y2, &mo2, &d2, &h2, &mi2);

    const QString t1 = two(h1) + QLatin1Char(':') + two(mi1);
    const QString t2 = two(h2) + QLatin1Char(':') + two(mi2);
    if (y1 == y2 && mo1 == mo2 && d1 == d2)
        return dateText(y1, mo1, d1) + QLatin1Char(' ') + t1 + QStringLiteral("-") + t2
               + QStringLiteral(" UTC");
    return dateText(y1, mo1, d1) + QLatin1Char(' ') + t1 + QStringLiteral(" - ")
           + dateText(y2, mo2, d2) + QLatin1Char(' ') + t2 + QStringLiteral(" UTC");
}

} // namespace GdeltFeed
