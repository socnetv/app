/**
 * @file mainwindow_network_gdelt.cpp
 * @brief MainWindow: "Create from GDELT" — downloads GKG slot files and builds the network (WS20).
 * @author Dimitris B. Kalamaras
 * @copyright
 *   Copyright (C) 2005-2026 by Dimitris B. Kalamaras.
 *   This file is part of SocNetV (Social Network Visualizer).
 * @license
 *   GNU GPL v3 or later. See <http://www.gnu.org/licenses/>.
 * @see https://socnetv.org
 */

#include "mainwindow.h"
#include "graph.h"
#include "forms/dialoggdeltimport.h"
#include "graph/io/gdelt/gdelt_feed.h"
#include "graph/io/gdelt/gdelt_fetcher.h"

#include <QApplication>
#include <QCursor>
#include <QProgressDialog>
#include <QTimer>
#include <QTemporaryDir>

/**
 * @brief Asks the user what to build from GDELT, then builds it.
 *
 * The current network is closed first, as for the web crawler.
 */
void MainWindow::slotNetworkGdeltDialog()
{
    if (!slotNetworkClose())
        return;

    DialogGdeltImport dialog(this);
    if (dialog.exec() != QDialog::Accepted)
        return;

    gdeltImportStart(dialog.choices());
}

void MainWindow::gdeltReportError(const QString &title, const QString &text)
{
    if (!m_interactiveScriptLines.isEmpty())
    {
        qWarning() << "GDELT import:" << title << text;
        return;
    }
    slotHelpMessageToUser(USER_MSG_CRITICAL, tr("GDELT import"), title, text);
}

void MainWindow::gdeltScriptStepDone()
{
    if (!m_gdeltScriptStep)
        return;
    m_gdeltScriptStep = false;
    QTimer::singleShot(0, this, &MainWindow::processNextInteractiveCommand);
}

/**
 * @brief Downloads the requested slot files (or takes the local files) and loads them as one network.
 *
 * Downloads go to a temporary directory that lives until the parser has read them. The first
 * file becomes the main file of the load; the others are passed in Options::additionalFiles.
 */
void MainWindow::gdeltImportStart(const DialogGdeltImport::Choices &choices)
{
    m_gdeltChoices = choices;
    m_gdeltNote.clear();

    auto loadFiles = [this](const QStringList &files)
    {
        if (files.isEmpty())
            return;
        initApp();
        const bool events = m_gdeltChoices.kind == DialogGdeltImport::Kind::Events;
        if (events)
        {
            GdeltEvents::Options options = m_gdeltChoices.eventOptions;
            options.additionalFiles = files.mid(1);
            activeGraph->gdeltEventOptionsSet(options);
        }
        else
        {
            GdeltGkg::Options options = m_gdeltChoices.options;
            options.additionalFiles = files.mid(1);
            activeGraph->gdeltOptionsSet(options);
        }
        m_gdeltLoading = true;
        QApplication::setOverrideCursor(QCursor(Qt::WaitCursor));
        statusMessage(tr("Building the GDELT network..."));
        activeGraph->loadFile(files.first(), QStringLiteral("UTF-8"),
                              events ? FileType::GDELT_EVENTS : FileType::GDELT_GKG,
                              QString(), 0, false);
    };

    if (choices.useLocalFiles)
    {
        if (choices.localFiles.isEmpty())
            gdeltScriptStepDone();
        else
            loadFiles(choices.localFiles);
        return;
    }

    m_gdeltTempDir = std::make_unique<QTemporaryDir>();
    if (!m_gdeltTempDir->isValid())
    {
        m_gdeltTempDir.reset();
        gdeltReportError(tr("Cannot download the GDELT files"),
                         tr("Could not create a temporary folder for the download."));
        gdeltScriptStepDone();
        return;
    }

    QVector<GdeltFetcher::Item> items;
    const QVector<qint64> slotList = GdeltFeed::slotRange(choices.startSlot, choices.slotCount);
    const GdeltFeed::Table table = choices.kind == DialogGdeltImport::Kind::Events
                                       ? GdeltFeed::Table::Events : GdeltFeed::Table::Gkg;
    auto addFeed = [&](GdeltFeed::Feed feed)
    {
        for (qint64 slot : slotList)
            items.push_back({slot, feed, table});
    };
    if (choices.language != DialogGdeltImport::Language::Translated)
        addFeed(GdeltFeed::Feed::English);
    if (choices.language != DialogGdeltImport::Language::English)
        addFeed(GdeltFeed::Feed::Translated);

    if (!m_gdeltFetcher)
    {
        m_gdeltFetcher = new GdeltFetcher(this);
        m_gdeltFetcher->setUserAgent(QStringLiteral("SocNetV/%1 (https://socnetv.org)").arg(SocNetV::VERSION));
    }
    m_gdeltFetcher->setBaseUrl(GdeltFeed::configuredBaseUrl());
    m_gdeltFetcher->disconnect(this);

    delete m_gdeltProgress;
    m_gdeltProgress = new QProgressDialog(tr("Downloading GDELT files..."), tr("Cancel"),
                                          0, items.size(), this);
    m_gdeltProgress->setWindowTitle(tr("Create from GDELT"));
    m_gdeltProgress->setWindowModality(Qt::WindowModal);
    m_gdeltProgress->setMinimumDuration(0);
    m_gdeltProgress->setAutoClose(false);
    m_gdeltProgress->setAutoReset(false);
    m_gdeltProgress->setValue(0);

    connect(m_gdeltProgress, &QProgressDialog::canceled, this, [this]()
            {
        if (m_gdeltFetcher && m_gdeltFetcher->isRunning())
            m_gdeltFetcher->cancel(); });

    connect(m_gdeltFetcher, &GdeltFetcher::progress, this,
            [this](int done, int total, qint64 bytes)
            {
                // QProgressDialog::setValue() runs the event loop on a modal dialog and then
                // reads its own progress bar again. Another transfer can end in that window and
                // finished() would delete the dialog under it. So: no nested updates, and a
                // dialog that finished() retires while an update is running is deleted here,
                // after setValue() returns.
                if (!m_gdeltProgress || m_gdeltProgressBusy)
                    return;
                QProgressDialog *dialog = m_gdeltProgress;
                m_gdeltProgressBusy = true;
                dialog->setMaximum(total);
                dialog->setLabelText(
                    tr("Downloading GDELT files... %1 of %2 (%3 MB)")
                        .arg(done).arg(total).arg(bytes / 1048576.0, 0, 'f', 1));
                dialog->setValue(done);
                m_gdeltProgressBusy = false;
                if (m_gdeltProgressRetired == dialog)
                {
                    m_gdeltProgressRetired = nullptr;
                    dialog->deleteLater();
                }
            });

    connect(m_gdeltFetcher, &GdeltFetcher::finished, this,
            [this, loadFiles, total = int(items.size())](const GdeltFetcher::Result &result)
            {
                if (m_gdeltProgress)
                {
                    m_gdeltProgress->hide();
                    if (m_gdeltProgressBusy)
                        m_gdeltProgressRetired = m_gdeltProgress; // deleted by the progress handler
                    else
                        m_gdeltProgress->deleteLater();
                    m_gdeltProgress = nullptr;
                }

                if (result.cancelled)
                {
                    m_gdeltTempDir.reset();
                    statusMessage(tr("GDELT download cancelled."));
                    gdeltScriptStepDone();
                    return;
                }

                if (result.files.isEmpty())
                {
                    m_gdeltTempDir.reset();
                    QString detail = tr("None of the %1 requested files could be downloaded.").arg(total);
                    if (!result.notAvailable.isEmpty())
                        detail += tr("\n\nNot available at GDELT (yet or any more): %1")
                                      .arg(result.notAvailable.join(QStringLiteral(", ")));
                    if (!result.failed.isEmpty())
                        detail += tr("\n\nFailed: %1").arg(result.failed.join(QStringLiteral(", ")));
                    if (!result.lastError.isEmpty())
                        detail += tr("\n\nReason: %1").arg(result.lastError);
                    if (!result.failed.isEmpty())
                        detail += tr("\n\nYou can download the files in a browser and use "
                                     "the \"Open ... file(s) from disk\" option of this dialog.");
                    gdeltReportError(tr("Nothing to build the network from"), detail);
                    gdeltScriptStepDone();
                    return;
                }

                m_gdeltNote = tr("%1 of %2 files downloaded").arg(result.files.size()).arg(total);
                if (!result.notAvailable.isEmpty())
                    m_gdeltNote += tr(", %1 not available").arg(result.notAvailable.size());
                if (!result.failed.isEmpty())
                    m_gdeltNote += tr(", %1 failed").arg(result.failed.size());
                m_gdeltNote += QLatin1Char('.');

                loadFiles(result.files);
            });

    statusMessage(tr("Downloading %1 GDELT file(s)...").arg(items.size()));
    m_gdeltFetcher->start(items, m_gdeltTempDir->path());
}
