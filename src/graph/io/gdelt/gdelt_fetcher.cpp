/**
 * @file gdelt_fetcher.cpp
 * @brief Implements GdeltFetcher (WS20).
 * @author Dimitris B. Kalamaras
 * @copyright
 *   Copyright (C) 2005-2026 by Dimitris B. Kalamaras.
 *   This file is part of SocNetV (Social Network Visualizer).
 * @license
 *   GNU GPL v3 or later. See <http://www.gnu.org/licenses/>.
 * @see https://socnetv.org
 */

#include "gdelt_fetcher.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QTimer>
#include <QUrl>

namespace {
// A GKG zip is a few MB; anything this large is not one (captive portal, wrong server).
constexpr qint64 kMaxFileBytes = 256LL * 1024 * 1024;
// An index file is a few hundred bytes.
constexpr qint64 kMaxIndexBytes = 1024 * 1024;
}

GdeltFetcher::GdeltFetcher(QObject *parent)
    : QObject(parent),
      m_baseUrl(GdeltFeed::defaultBaseUrl()),
      m_userAgent(QStringLiteral("SocNetV (https://socnetv.org)"))
{
#ifdef Q_OS_MACOS
    m_curlFallback = true;
#endif
    m_curlPath = QStringLiteral("/usr/bin/curl");
}

GdeltFetcher::~GdeltFetcher()
{
    if (m_running)
        cancel();
}

void GdeltFetcher::setCurlFallback(bool enabled, const QString &curlPath, const QStringList &extraArgs)
{
    m_curlFallback = enabled;
    m_curlPath = curlPath;
    m_curlExtraArgs = extraArgs;
}

bool GdeltFetcher::curlUsable() const
{
    return m_curlFallback && QFileInfo(m_curlPath).isExecutable();
}

void GdeltFetcher::setBaseUrl(const QString &baseUrl)
{
    m_baseUrl = baseUrl;
    if (!m_baseUrl.endsWith(QLatin1Char('/')))
        m_baseUrl += QLatin1Char('/');
}

void GdeltFetcher::setUserAgent(const QString &userAgent) { m_userAgent = userAgent; }
void GdeltFetcher::setMaxParallel(int n) { m_maxParallel = qBound(1, n, 4); }
void GdeltFetcher::setNotFoundRetries(int retries, int delayMs)
{
    m_notFoundRetries = qMax(0, retries);
    m_notFoundDelayMs = qMax(0, delayMs);
}
void GdeltFetcher::setErrorRetries(int retries, int delayMs)
{
    m_errorRetries = qMax(0, retries);
    m_errorDelayMs = qMax(0, delayMs);
}
void GdeltFetcher::setTransferTimeoutSeconds(int seconds) { m_timeoutSeconds = qMax(1, seconds); }

QNetworkRequest GdeltFetcher::makeRequest(const QString &url) const
{
    QNetworkRequest request{QUrl(url)};
    request.setRawHeader("User-Agent", m_userAgent.toUtf8());
    request.setTransferTimeout(m_timeoutSeconds * 1000);
    // Follow redirects, but never from https down to http.
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);
    return request;
}

void GdeltFetcher::start(const QVector<Item> &items, const QString &targetDir)
{
    if (m_running)
        return;

    m_jobs.clear();
    m_pending.clear();
    m_timers.clear();
    m_targetDir = targetDir;
    m_cancelled = false;
    m_resolved = 0;
    m_lastError.clear();
    m_running = true;

    QDir().mkpath(targetDir);
    for (int i = 0; i < items.size(); ++i)
    {
        Job job;
        job.item = items.at(i);
        job.name = GdeltFeed::fileName(job.item.slot, job.item.feed, job.item.table);
        job.path = QDir(targetDir).filePath(job.name);
        m_jobs.append(job);
        m_pending.append(i);
    }

    if (m_jobs.isEmpty())
    {
        maybeFinish();
        return;
    }
    emit progress(0, m_jobs.size(), 0);
    pump();
}

void GdeltFetcher::pump()
{
    if (!m_running || m_cancelled)
        return;
    int running = 0;
    for (const Job &j : std::as_const(m_jobs))
        if (j.state == State::Running)
            ++running;
    while (running < m_maxParallel && !m_pending.isEmpty())
    {
        startJob(m_pending.takeFirst());
        ++running;
    }
    maybeFinish();
}

void GdeltFetcher::startJob(int index)
{
    Job &job = m_jobs[index];
    job.received = 0;

    if (m_useCurl)
    {
        startJobCurl(index);
        return;
    }

    job.file = new QFile(job.path, this);
    if (!job.file->open(QIODevice::WriteOnly | QIODevice::Truncate))
    {
        delete job.file;
        job.file = nullptr;
        resolve(index, State::Failed);
        return;
    }

    job.state = State::Running;
    job.reply = m_nam.get(makeRequest(GdeltFeed::url(m_baseUrl, job.item.slot, job.item.feed, job.item.table)));
    connect(job.reply, &QNetworkReply::readyRead, this, [this, index]() { onReadyRead(index); });
    connect(job.reply, &QNetworkReply::downloadProgress, this,
            [this, index](qint64 received, qint64) { onProgress(index, received); });
    connect(job.reply, &QNetworkReply::finished, this, [this, index]() { onJobFinished(index); });
}

void GdeltFetcher::onReadyRead(int index)
{
    Job &job = m_jobs[index];
    if (!job.reply || !job.file)
        return;
    // Only a successful response is kept; an error page for a 404 is not written.
    const int status = job.reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status != 200)
        return;
    job.file->write(job.reply->readAll());
    if (job.file->size() > kMaxFileBytes)
        job.reply->abort();
}

void GdeltFetcher::onProgress(int index, qint64 received)
{
    m_jobs[index].received = received;
    emit progress(m_resolved, m_jobs.size(), totalBytes());
}

qint64 GdeltFetcher::totalBytes() const
{
    qint64 sum = 0;
    for (const Job &j : m_jobs)
        sum += j.received;
    return sum;
}

void GdeltFetcher::onJobFinished(int index)
{
    Job &job = m_jobs[index];
    QNetworkReply *reply = job.reply;
    job.reply = nullptr;
    if (!reply)
        return;
    reply->deleteLater();
    if (m_cancelled || job.state != State::Running)
        return;

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const bool ok = reply->error() == QNetworkReply::NoError && status == 200;
    if (ok && job.file)
        job.file->write(reply->readAll());

    if (ok)
    {
        const bool nonEmpty = job.file && job.file->size() > 0;
        closeFile(job, !nonEmpty);
        resolve(index, nonEmpty ? State::Done : State::Failed);
        return;
    }

    closeFile(job, true);

    // Qt's TLS cannot connect (no TLS 1.3 on macOS): hand this file, and the rest, to curl.
    if (reply->error() == QNetworkReply::SslHandshakeFailedError)
    {
        m_lastError = reply->errorString();
        if (curlUsable())
        {
            m_useCurl = true;
            startJobCurl(index);
            return;
        }
        m_lastError += tr(" This build of Qt may not support the TLS version the server requires.");
    }
    else if (reply->error() != QNetworkReply::NoError)
        m_lastError = reply->errorString();

    handleFailure(index, status);
}

/// Retry or resolve a file whose fetch did not give a usable 200 (404: not available yet).
void GdeltFetcher::handleFailure(int index, int status)
{
    Job &job = m_jobs[index];
    if (status == 404)
    {
        if (job.notFoundTries++ < m_notFoundRetries)
            scheduleRetry(index, m_notFoundDelayMs);
        else
            resolve(index, State::NotAvailable);
        return;
    }
    if (job.errorTries++ < m_errorRetries)
        scheduleRetry(index, m_errorDelayMs);
    else
        resolve(index, State::Failed);
}

QStringList GdeltFetcher::curlArguments(const QString &url, const QString &outputPath,
                                        qint64 maxBytes) const
{
    QStringList args{QStringLiteral("--silent"),
                     QStringLiteral("--show-error"),
                     QStringLiteral("--location"),
                     QStringLiteral("--max-redirs"), QStringLiteral("5"),
                     QStringLiteral("--proto-redir"), QStringLiteral("=https"),
                     QStringLiteral("--connect-timeout"), QStringLiteral("30"),
                     QStringLiteral("--speed-limit"), QStringLiteral("1"),
                     QStringLiteral("--speed-time"), QString::number(m_timeoutSeconds),
                     QStringLiteral("--max-filesize"), QString::number(maxBytes),
                     QStringLiteral("--user-agent"), m_userAgent};
    args += m_curlExtraArgs;
    if (!outputPath.isEmpty())
    {
        // The HTTP status goes to stdout; the body is written to the file.
        args << QStringLiteral("--write-out") << QStringLiteral("%{http_code}")
             << QStringLiteral("--output") << outputPath;
    }
    else
    {
        // The body goes to stdout; the HTTP status goes to stderr.
        args << QStringLiteral("--write-out") << QStringLiteral("%{stderr}%{http_code}");
    }
    args << url;
    return args;
}

void GdeltFetcher::startJobCurl(int index)
{
    Job &job = m_jobs[index];
    job.received = 0;
    job.state = State::Running;
    QFile::remove(job.path);

    QProcess *proc = new QProcess(this);
    job.proc = proc;
    proc->setProgram(m_curlPath);
    proc->setArguments(curlArguments(GdeltFeed::url(m_baseUrl, job.item.slot, job.item.feed, job.item.table),
                                     job.path, kMaxFileBytes));
    connect(proc, &QProcess::finished, this,
            [this, index](int code, QProcess::ExitStatus st) { onCurlFinished(index, code, int(st)); });
    connect(proc, &QProcess::errorOccurred, this, [this, index](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart)
            onCurlFinished(index, -1, int(QProcess::CrashExit));
    });
    proc->start();

    if (!m_curlPollTimer)
    {
        m_curlPollTimer = new QTimer(this);
        m_curlPollTimer->setInterval(300);
        connect(m_curlPollTimer, &QTimer::timeout, this, &GdeltFetcher::pollCurlProgress);
    }
    m_curlPollTimer->start();
}

/// curl writes the file itself, so progress is the size on disk.
void GdeltFetcher::pollCurlProgress()
{
    bool any = false;
    for (Job &job : m_jobs)
    {
        if (!job.proc)
            continue;
        any = true;
        job.received = QFileInfo(job.path).size();
        if (job.received > kMaxFileBytes)
            job.proc->kill();
    }
    if (!any)
    {
        m_curlPollTimer->stop();
        return;
    }
    emit progress(m_resolved, m_jobs.size(), totalBytes());
}

void GdeltFetcher::onCurlFinished(int index, int exitCode, int exitStatus)
{
    Job &job = m_jobs[index];
    QProcess *proc = job.proc;
    if (!proc)
        return;
    job.proc = nullptr;
    const int status = QString::fromLatin1(proc->readAllStandardOutput()).trimmed().toInt();
    const QString errorText = QString::fromLocal8Bit(proc->readAllStandardError()).trimmed();
    proc->deleteLater();
    if (m_cancelled || job.state != State::Running)
        return;

    const qint64 size = QFileInfo(job.path).size();
    if (exitStatus == int(QProcess::NormalExit) && exitCode == 0 && status == 200 && size > 0
        && size <= kMaxFileBytes)
    {
        job.received = size;
        resolve(index, State::Done);
        return;
    }

    QFile::remove(job.path);
    if (exitCode != 0)
        m_lastError = errorText.isEmpty() ? tr("curl failed (exit code %1)").arg(exitCode) : errorText;
    else if (status != 404)
        m_lastError = tr("HTTP status %1").arg(status);
    handleFailure(index, status);
}

void GdeltFetcher::scheduleRetry(int index, int delayMs)
{
    m_jobs[index].state = State::Waiting;
    QTimer *timer = new QTimer(this);
    timer->setSingleShot(true);
    m_timers.append(timer);
    connect(timer, &QTimer::timeout, this, [this, index, timer]() {
        m_timers.removeAll(timer);
        timer->deleteLater();
        if (!m_running || m_cancelled)
            return;
        m_jobs[index].state = State::Pending;
        m_pending.append(index);
        pump();
    });
    timer->start(delayMs);
    pump(); // the waiting job does not hold a download slot
}

void GdeltFetcher::resolve(int index, State state)
{
    m_jobs[index].state = state;
    ++m_resolved;
    emit progress(m_resolved, m_jobs.size(), totalBytes());
    pump();
}

void GdeltFetcher::closeFile(Job &job, bool remove)
{
    if (!job.file)
        return;
    job.file->close();
    if (remove)
        job.file->remove();
    job.file->deleteLater();
    job.file = nullptr;
}

void GdeltFetcher::maybeFinish()
{
    if (!m_running)
        return;
    if (m_resolved < m_jobs.size() && !m_cancelled)
        return;

    m_running = false;
    Result result;
    result.cancelled = m_cancelled;
    result.lastError = m_lastError;
    for (const Job &job : std::as_const(m_jobs))
    {
        switch (job.state)
        {
        case State::Done:         result.files << job.path; break;
        case State::NotAvailable: result.notAvailable << job.name; break;
        case State::Failed:       result.failed << job.name; break;
        default: break;
        }
    }
    emit finished(result);
}

void GdeltFetcher::cancel()
{
    if (!m_running)
        return;
    m_cancelled = true;
    for (QTimer *timer : std::as_const(m_timers))
    {
        timer->stop();
        timer->deleteLater();
    }
    m_timers.clear();
    m_pending.clear();
    for (Job &job : m_jobs)
    {
        if (job.reply)
        {
            QNetworkReply *reply = job.reply;
            job.reply = nullptr;
            reply->disconnect(this);
            reply->abort();
            reply->deleteLater();
        }
        if (job.proc)
        {
            QProcess *proc = job.proc;
            job.proc = nullptr;
            proc->disconnect(this);
            proc->kill();
            proc->waitForFinished(2000);
            proc->deleteLater();
            QFile::remove(job.path);
        }
        if (job.state == State::Running || job.state == State::Waiting)
            closeFile(job, true);
    }
    maybeFinish();
}

void GdeltFetcher::fetchLatestSlot(GdeltFeed::Feed feed, GdeltFeed::Table table)
{
    if (m_useCurl && curlUsable())
    {
        fetchLatestSlotCurl(feed, table);
        return;
    }
    QNetworkReply *reply = m_nam.get(makeRequest(m_baseUrl + GdeltFeed::indexFileName(feed)));
    m_indexReplies.append(reply);
    connect(reply, &QNetworkReply::readyRead, this, [reply]() {
        if (reply->bytesAvailable() > kMaxIndexBytes)
            reply->abort();
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, feed, table]() {
        m_indexReplies.removeAll(reply);
        reply->deleteLater();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (reply->error() == QNetworkReply::SslHandshakeFailedError && curlUsable())
        {
            m_useCurl = true;
            fetchLatestSlotCurl(feed, table);
            return;
        }
        if (reply->error() != QNetworkReply::NoError || status != 200)
        {
            emit latestSlotFailed(feed, reply->error() != QNetworkReply::NoError
                                            ? reply->errorString()
                                            : tr("HTTP status %1").arg(status));
            return;
        }
        qint64 slot = 0;
        if (GdeltFeed::latestSlotFromIndex(reply->readAll(), feed, &slot, table))
            emit latestSlotFound(feed, slot);
        else
            emit latestSlotFailed(feed, tr("The index file lists no file of the requested kind"));
    });
}

void GdeltFetcher::fetchLatestSlotCurl(GdeltFeed::Feed feed, GdeltFeed::Table table)
{
    QProcess *proc = new QProcess(this);
    proc->setProgram(m_curlPath);
    proc->setArguments(curlArguments(m_baseUrl + GdeltFeed::indexFileName(feed), QString(), kMaxIndexBytes));
    auto done = [this, proc, feed, table](int code, QProcess::ExitStatus st) {
        const QByteArray body = proc->readAllStandardOutput();
        const QString err = QString::fromLocal8Bit(proc->readAllStandardError()).trimmed();
        proc->deleteLater();
        const int status = err.right(3).toInt();
        if (st != QProcess::NormalExit || code != 0 || status != 200)
        {
            emit latestSlotFailed(feed, code != 0 ? tr("curl failed (exit code %1)").arg(code)
                                                  : tr("HTTP status %1").arg(status));
            return;
        }
        qint64 slot = 0;
        if (GdeltFeed::latestSlotFromIndex(body, feed, &slot, table))
            emit latestSlotFound(feed, slot);
        else
            emit latestSlotFailed(feed, tr("The index file lists no file of the requested kind"));
    };
    connect(proc, &QProcess::finished, this, done);
    connect(proc, &QProcess::errorOccurred, this, [this, proc, feed](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart)
            return;
        proc->deleteLater();
        emit latestSlotFailed(feed, tr("Could not start curl"));
    });
    proc->start();
}
