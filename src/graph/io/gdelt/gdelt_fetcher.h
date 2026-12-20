/**
 * @file gdelt_fetcher.h
 * @brief Declares GdeltFetcher — downloads GDELT 15-minute GKG files to a directory (WS20).
 * @author Dimitris B. Kalamaras
 * @copyright
 *   Copyright (C) 2005-2026 by Dimitris B. Kalamaras.
 *   This file is part of SocNetV (Social Network Visualizer).
 * @license
 *   GNU GPL v3 or later. See <http://www.gnu.org/licenses/>.
 * @see https://socnetv.org
 */

#pragma once

#include "gdelt_feed.h"

#include <QHash>
#include <QList>
#include <QNetworkAccessManager>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVector>

class QFile;
class QNetworkReply;
class QProcess;
class QTimer;

/**
 * @brief Downloads the zip files of a list of GDELT slots, a few at a time.
 *
 * QtNetwork only, no widgets; it needs the event loop of the thread it lives in. Each file is
 * streamed to targetDir under its slot file name. The fetcher never touches the directory
 * beyond writing (and, for a failed file, removing its partial copy); the caller owns it.
 *
 * A listed file is sometimes not downloadable yet (HTTP 404 that later turns 200), so a 404 is
 * retried a few times with a delay and then reported as "not available", not as a failure of
 * the whole fetch. Other errors (timeouts, 5xx, connection loss) are retried and then reported
 * as failed. Either way the remaining files are still fetched.
 *
 * GDELT's server accepts TLS 1.3 only, and Qt's macOS TLS backend (Secure Transport) cannot do
 * TLS 1.3. On macOS a request that fails with an SSL handshake error is therefore repeated with
 * the system curl, and the remaining requests of the fetcher go straight to curl. Other
 * platforms, and any other error, never use curl.
 */
class GdeltFetcher : public QObject
{
    Q_OBJECT

public:
    /// One file to fetch.
    struct Item {
        qint64 slot = 0;
        GdeltFeed::Feed feed = GdeltFeed::Feed::English;
        GdeltFeed::Table table = GdeltFeed::Table::Gkg;
    };

    /// What a finished fetch produced.
    struct Result {
        QStringList files;        ///< paths of the downloaded files, in request order
        QStringList notAvailable; ///< file names that still returned 404 after the retries
        QStringList failed;       ///< file names that failed for another reason
        bool cancelled = false;
        QString lastError;        ///< the reason of the last failure (empty if none), for the user
    };

    explicit GdeltFetcher(QObject *parent = nullptr);
    ~GdeltFetcher() override;

    /// Where the files are served; ends with a slash. Default GdeltFeed::defaultBaseUrl().
    void setBaseUrl(const QString &baseUrl);
    void setUserAgent(const QString &userAgent);
    /// Files downloaded at the same time (1 to 4). Default 2.
    void setMaxParallel(int n);
    /// How many times a 404 is retried, and the wait before each retry. Defaults 3 and 5000 ms.
    void setNotFoundRetries(int retries, int delayMs);
    /// How many times another error is retried, and the wait. Defaults 2 and 2000 ms.
    void setErrorRetries(int retries, int delayMs);
    /// Seconds without data before a transfer is abandoned. Default 60.
    void setTransferTimeoutSeconds(int seconds);

    /**
     * Repeat requests that fail with an SSL handshake error with the curl program at @p curlPath.
     * On by default on macOS only (path /usr/bin/curl). @p extraArgs are added to every curl
     * command line (used by tests, e.g. to trust a test certificate).
     */
    void setCurlFallback(bool enabled, const QString &curlPath = QStringLiteral("/usr/bin/curl"),
                         const QStringList &extraArgs = QStringList());

    /// True once a request has been handed to curl (Qt's TLS could not connect).
    bool usesCurl() const { return m_useCurl; }

    bool isRunning() const { return m_running; }

    /// Starts fetching. Does nothing if already running. Emits finished() when done.
    void start(const QVector<Item> &items, const QString &targetDir);

    /// Aborts the transfers and removes the partial files; finished() follows with cancelled set.
    void cancel();

    /// Reads the index file of @p feed and reports the newest slot it lists.
    void fetchLatestSlot(GdeltFeed::Feed feed, GdeltFeed::Table table = GdeltFeed::Table::Gkg);

signals:
    /// @p filesDone of @p filesTotal resolved so far (downloaded, not available or failed);
    /// @p bytes received in all transfers.
    void progress(int filesDone, int filesTotal, qint64 bytes);
    void finished(const GdeltFetcher::Result &result);
    void latestSlotFound(GdeltFeed::Feed feed, qint64 slot);
    void latestSlotFailed(GdeltFeed::Feed feed, const QString &error);

private:
    enum class State { Pending, Running, Waiting, Done, NotAvailable, Failed };

    struct Job {
        Item item;
        QString name;
        QString path;
        State state = State::Pending;
        int notFoundTries = 0;
        int errorTries = 0;
        qint64 received = 0;
        QNetworkReply *reply = nullptr;
        QProcess *proc = nullptr; ///< curl, when the file is fetched that way
        QFile *file = nullptr;
    };

    QNetworkRequest makeRequest(const QString &url) const;
    void pump();
    void startJob(int index);
    void onReadyRead(int index);
    void onProgress(int index, qint64 received);
    void onJobFinished(int index);
    void scheduleRetry(int index, int delayMs);
    void resolve(int index, State state);
    void closeFile(Job &job, bool remove);
    void maybeFinish();
    void handleFailure(int index, int status);
    bool curlUsable() const;
    QStringList curlArguments(const QString &url, const QString &outputPath, qint64 maxBytes) const;
    void startJobCurl(int index);
    void onCurlFinished(int index, int exitCode, int exitStatus);
    void pollCurlProgress();
    void fetchLatestSlotCurl(GdeltFeed::Feed feed, GdeltFeed::Table table);
    qint64 totalBytes() const;

    QNetworkAccessManager m_nam;
    QString m_baseUrl;
    QString m_userAgent;
    int m_maxParallel = 2;
    int m_notFoundRetries = 3;
    int m_notFoundDelayMs = 5000;
    int m_errorRetries = 2;
    int m_errorDelayMs = 2000;
    int m_timeoutSeconds = 60;

    QVector<Job> m_jobs;
    QList<int> m_pending;
    QList<QTimer *> m_timers;
    QString m_targetDir;
    bool m_running = false;
    bool m_cancelled = false;
    int m_resolved = 0;
    QList<QNetworkReply *> m_indexReplies;

    bool m_curlFallback = false;
    QString m_curlPath;
    QStringList m_curlExtraArgs;
    bool m_useCurl = false;
    QString m_lastError;
    QTimer *m_curlPollTimer = nullptr;
};
