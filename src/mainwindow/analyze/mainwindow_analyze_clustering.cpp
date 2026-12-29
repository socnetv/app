/**
 * @file mainwindow_analyze_clustering.cpp
 * @brief Implements MainWindow Analyze menu clustering coefficient, triad census, and reciprocity reports.
 * @author Dimitris B. Kalamaras (http://dimitris.apeiro.gr)
 * @copyright
 *   Copyright (C) 2005-2026 by Dimitris B. Kalamaras.
 *   This file is part of SocNetV (Social Network Visualizer).
 * @license
 *   This program is free software: you can redistribute it and/or modify
 *   it under the terms of the GNU General Public License as published by
 *   the Free Software Foundation, version 3 or later.
 *   For more details, see <http://www.gnu.org/licenses/>.
 * @see https://socnetv.org
 */

#include "mainwindow.h"
#include "graph.h"
#include "graphicswidget.h"
#include "texteditor.h"
#include "chart.h"
#include "widgets/graphtablewidget.h"
#include "forms/dialogsimilaritypearson.h"
#include "forms/dialogsimilaritymatches.h"
#include "forms/dialogdissimilarities.h"
#include "forms/dialogclusteringhierarchical.h"
#include "forms/dialogcommunitydetection.h"

#include <QtWidgets>
#include <QtCharts>

/**
 *  Report format (HTML or CSV) follows the Settings > Reports > Output format preference.
 */
void MainWindow::slotAnalyzeReciprocity()
{

    if (!activeNodes())
    {
        slotHelpMessageToUser(USER_MSG_CRITICAL_NO_NETWORK);
        return;
    }
    const int reportFormat = appSettings["initReportsOutputFormat"].toInt();
    const QString ext = (reportFormat == ReportFormat::Csv) ? ".csv" : ".html";
    QString dateTime = QDateTime::currentDateTime().toString(QString("yy-MM-dd-hhmmss"));
    QString fn = appSettings["dataDir"] + "socnetv-report-reciprocity-" + dateTime + ext;

    askAboutEdgeWeights();

    bool considerWeights = optionsEdgeWeightConsiderAct->isChecked();
    auto success = std::make_shared<bool>(false);

    runGraphOperationAsync(
        [this, fn, considerWeights, reportFormat, success]() {
            *success = activeGraph->writeReciprocity(fn, considerWeights, reportFormat);
        },
        tr("Computing Reciprocity. Please wait..."),
        [this, fn, reportFormat, success]() {
            if (!*success)
            {
                statusMessage(tr("Computation canceled, or could not write to file."));
                return;
            }
            if (reportFormat == ReportFormat::Csv || appSettings["viewReportsInSystemBrowser"] == "true")
            {
                QDesktopServices::openUrl(QUrl::fromLocalFile(fn));
            }
            else
            {
                TextEditor *ed = new TextEditor(fn, this, true);
                ed->show();
                m_textEditors << ed;
            }
            statusMessage(tr("Reciprocity report saved as: ") + QDir::toNativeSeparators(fn));
        });
}

/**
 * @brief Calls Graph::writeClusteringCoefficient() to write Clustering Coefficients
 * into a file, and displays it.
 *
 * Report format (HTML or CSV) follows the Settings > Reports > Output format preference.
 */
void MainWindow::slotAnalyzeClusteringCoefficient()
{
    if (!activeNodes())
    {
        slotHelpMessageToUser(USER_MSG_CRITICAL_NO_NETWORK);
        return;
    }

    const int reportFormat = appSettings["initReportsOutputFormat"].toInt();
    const QString ext = (reportFormat == ReportFormat::Csv) ? ".csv" : ".html";
    QString dateTime = QDateTime::currentDateTime().toString(QString("yy-MM-dd-hhmmss"));
    QString fn = appSettings["dataDir"] + "socnetv-report-clustering-coefficient-" + dateTime + ext;

    bool considerWeights = true;
    auto success = std::make_shared<bool>(false);

    runGraphOperationAsync(
        [this, fn, considerWeights, reportFormat, success]() {
            *success = activeGraph->writeClusteringCoefficient(fn, considerWeights, reportFormat);
        },
        tr("Computing Clustering Coefficients. Please wait..."),
        [this, fn, reportFormat, success]() {
            if (!*success)
            {
                return;
            }
            if (reportFormat == ReportFormat::Csv || appSettings["viewReportsInSystemBrowser"] == "true")
            {
                QDesktopServices::openUrl(QUrl::fromLocalFile(fn));
            }
            else
            {
                TextEditor *ed = new TextEditor(fn, this, true);
                ed->show();
                m_textEditors << ed;
            }
            statusMessage(tr("Clustering Coefficients saved as: ") + QDir::toNativeSeparators(fn));
        });
}

/**
 *	Calls Graph to compute and write a triad census into a file, then displays it.
 *
 *  Report format (HTML or CSV) follows the Settings > Reports > Output format preference.
 */
void MainWindow::slotAnalyzeCommunitiesTriadCensus()
{

    if (!activeNodes())
    {
        slotHelpMessageToUser(USER_MSG_CRITICAL_NO_NETWORK);
        return;
    }

    const int reportFormat = appSettings["initReportsOutputFormat"].toInt();
    const QString ext = (reportFormat == ReportFormat::Csv) ? ".csv" : ".html";
    QString dateTime = QDateTime::currentDateTime().toString(QString("yy-MM-dd-hhmmss"));
    QString fn = appSettings["dataDir"] + "socnetv-report-triad-census-" + dateTime + ext;

    bool considerWeights = true;
    auto success = std::make_shared<bool>(false);

    runGraphOperationAsync(
        [this, fn, considerWeights, reportFormat, success]() {
            *success = activeGraph->writeTriadCensus(fn, considerWeights, reportFormat);
        },
        tr("Computing Triad Census. Please wait..."),
        [this, fn, reportFormat, success]() {
            if (!*success)
            {
                return;
            }
            if (reportFormat == ReportFormat::Csv || appSettings["viewReportsInSystemBrowser"] == "true")
            {
                QDesktopServices::openUrl(QUrl::fromLocalFile(fn));
            }
            else
            {
                TextEditor *ed = new TextEditor(fn, this, true);
                ed->show();
                m_textEditors << ed;
            }
            statusMessage(tr("Triad Census saved as: ") + QDir::toNativeSeparators(fn));
        });
}

/**
 * @brief Menu / toolbox entry of the community detection: shows DialogCommunityDetection for the
 * resolution, the use of the tie weights and the optional "community" attribute; the dialog's
 * choices go to slotAnalyzeCommunitiesLouvainRun().
 *
 * A network with a negative tie is refused here with a message, because the modularity is
 * defined for non-negative weights; the user is pointed to the faction coloring.
 */
void MainWindow::slotAnalyzeCommunitiesLouvain()
{
    if (!activeNodes())
    {
        slotHelpMessageToUser(USER_MSG_CRITICAL_NO_NETWORK);
        return;
    }

    if (activeGraph->hasNegativeWeight())
    {
        slotHelpMessageToUserError(
            tr("Community detection by modularity needs ties with non-negative weights. "
               "This network has negative ties. For a signed network, see Layout > Color by Faction."));
        return;
    }

    DialogCommunityDetection *dialog = new DialogCommunityDetection(this, activeGraph->isWeighted(), false);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(dialog, &DialogCommunityDetection::userChoices,
            this, &MainWindow::slotAnalyzeCommunitiesLouvainRun);
    dialog->exec();
}

/**
 * @brief Finds the communities and shows the report: called with the choices of
 * DialogCommunityDetection. Runs Graph::writeCommunities() in the background and displays the
 * file as the other reports do.
 *
 * Report format (HTML or CSV) follows the Settings > Reports > Output format preference.
 *
 * @param considerWeights Use the tie weights.
 * @param resolution The resolution of the method.
 * @param storeAttribute Also store each actor's community as the attribute "community".
 */
void MainWindow::slotAnalyzeCommunitiesLouvainRun(const bool &considerWeights,
                                                  const qreal &resolution,
                                                  const bool &storeAttribute)
{
    const int reportFormat = appSettings["initReportsOutputFormat"].toInt();
    const QString ext = (reportFormat == ReportFormat::Csv) ? ".csv" : ".html";
    QString dateTime = QDateTime::currentDateTime().toString(QString("yy-MM-dd-hhmmss"));
    QString fn = appSettings["dataDir"] + "socnetv-report-communities-" + dateTime + ext;

    auto success = std::make_shared<bool>(false);

    runGraphOperationAsync(
        [this, fn, considerWeights, resolution, storeAttribute, reportFormat, success]() {
            *success = activeGraph->writeCommunities(fn, considerWeights, resolution, storeAttribute, reportFormat);
        },
        tr("Finding communities. Please wait..."),
        [this, fn, reportFormat, success]() {
            if (!*success)
            {
                return;
            }
            if (reportFormat == ReportFormat::Csv || appSettings["viewReportsInSystemBrowser"] == "true")
            {
                QDesktopServices::openUrl(QUrl::fromLocalFile(fn));
            }
            else
            {
                TextEditor *ed = new TextEditor(fn, this, true);
                ed->show();
                m_textEditors << ed;
            }
            statusMessage(tr("Communities saved as: ") + QDir::toNativeSeparators(fn));
        });
}

/**
 *	Calls Graph to compute and write structural balance into a file, then displays it.
 *
 *  Report format (HTML or CSV) follows the Settings > Reports > Output format preference.
 *
 *  Pre-checks hasNegativeWeight() itself (rather than relying on
 *  writeStructuralBalance()'s plain bool return, which doesn't distinguish a refusal from a write
 *  failure - see its own doc comment) so the user gets a precise, actionable message instead of
 *  a silent no-op. Directed networks are accepted: balance is read on the semicycles (#303), and
 *  the report says so.
 */
void MainWindow::slotAnalyzeCommunitiesStructuralBalance()
{

    if (!activeNodes())
    {
        slotHelpMessageToUser(USER_MSG_CRITICAL_NO_NETWORK);
        return;
    }

    if (!activeGraph->hasNegativeWeight())
    {
        slotHelpMessageToUserError(
            tr("Structural balance requires a signed network (at least one negative-weight edge). "
               "This network has no negative ties."));
        return;
    }

    const int reportFormat = appSettings["initReportsOutputFormat"].toInt();
    const QString ext = (reportFormat == ReportFormat::Csv) ? ".csv" : ".html";
    QString dateTime = QDateTime::currentDateTime().toString(QString("yy-MM-dd-hhmmss"));
    QString fn = appSettings["dataDir"] + "socnetv-report-structural-balance-" + dateTime + ext;

    auto success = std::make_shared<bool>(false);

    runGraphOperationAsync(
        [this, fn, reportFormat, success]() {
            *success = activeGraph->writeStructuralBalance(fn, reportFormat);
        },
        tr("Computing Structural Balance. Please wait..."),
        [this, fn, reportFormat, success]() {
            if (!*success)
            {
                return;
            }
            if (reportFormat == ReportFormat::Csv || appSettings["viewReportsInSystemBrowser"] == "true")
            {
                QDesktopServices::openUrl(QUrl::fromLocalFile(fn));
            }
            else
            {
                TextEditor *ed = new TextEditor(fn, this, true);
                ed->show();
                m_textEditors << ed;
            }
            statusMessage(tr("Structural Balance saved as: ") + QDir::toNativeSeparators(fn));
        });
}

/**
 *	Calls Graph to compute and write the clusterizability / two-faction test into a file, then
 *  displays it.
 *
 *  Report format (HTML or CSV) follows the Settings > Reports > Output format preference.
 *
 *  Same pre-check shape as slotAnalyzeCommunitiesStructuralBalance() - hasNegativeWeight()
 *  checked here rather than relying on writeClusterizability()'s plain bool
 *  return, which doesn't distinguish refused/not-clusterizable/clusterizable (see its own doc
 *  comment).
 */
void MainWindow::slotAnalyzeCommunitiesClusterizability()
{

    if (!activeNodes())
    {
        slotHelpMessageToUser(USER_MSG_CRITICAL_NO_NETWORK);
        return;
    }

    if (!activeGraph->hasNegativeWeight())
    {
        slotHelpMessageToUserError(
            tr("Clusterizability requires a signed network (at least one negative-weight edge). "
               "This network has no negative ties."));
        return;
    }

    const int reportFormat = appSettings["initReportsOutputFormat"].toInt();
    const QString ext = (reportFormat == ReportFormat::Csv) ? ".csv" : ".html";
    QString dateTime = QDateTime::currentDateTime().toString(QString("yy-MM-dd-hhmmss"));
    QString fn = appSettings["dataDir"] + "socnetv-report-clusterizability-" + dateTime + ext;

    auto success = std::make_shared<bool>(false);

    runGraphOperationAsync(
        [this, fn, reportFormat, success]() {
            *success = activeGraph->writeClusterizability(fn, reportFormat);
        },
        tr("Testing Clusterizability. Please wait..."),
        [this, fn, reportFormat, success]() {
            if (!*success)
            {
                return;
            }
            if (reportFormat == ReportFormat::Csv || appSettings["viewReportsInSystemBrowser"] == "true")
            {
                QDesktopServices::openUrl(QUrl::fromLocalFile(fn));
            }
            else
            {
                TextEditor *ed = new TextEditor(fn, this, true);
                ed->show();
                m_textEditors << ed;
            }
            statusMessage(tr("Clusterizability saved as: ") + QDir::toNativeSeparators(fn));
        });
}

/**
 *	Calls Graph to compute and write the frustration index of a signed network into a file, then
 *  displays it.
 *
 *  Report format (HTML or CSV) follows the Settings > Reports > Output format preference.
 *
 *  Pre-checks hasNegativeWeight() itself, like slotAnalyzeCommunitiesStructuralBalance(), so the
 *  user gets a precise message instead of a silent no-op. Directed networks are accepted: the
 *  direction of ties is ignored (#303) and the report says so. On a big network the search can
 *  take a while; the progress dialog offers Cancel, which stops it.
 */
void MainWindow::slotAnalyzeCommunitiesFrustration()
{

    if (!activeNodes())
    {
        slotHelpMessageToUser(USER_MSG_CRITICAL_NO_NETWORK);
        return;
    }

    if (!activeGraph->hasNegativeWeight())
    {
        slotHelpMessageToUserError(
            tr("The frustration index requires a signed network (at least one negative-weight edge). "
               "This network has no negative ties."));
        return;
    }

    const int reportFormat = appSettings["initReportsOutputFormat"].toInt();
    const QString ext = (reportFormat == ReportFormat::Csv) ? ".csv" : ".html";
    QString dateTime = QDateTime::currentDateTime().toString(QString("yy-MM-dd-hhmmss"));
    QString fn = appSettings["dataDir"] + "socnetv-report-frustration-" + dateTime + ext;

    auto success = std::make_shared<bool>(false);

    runGraphOperationAsync(
        [this, fn, reportFormat, success]() {
            *success = activeGraph->writeFrustration(fn, reportFormat);
        },
        tr("Computing the frustration index. Please wait..."),
        [this, fn, reportFormat, success]() {
            if (!*success)
            {
                return;
            }
            if (reportFormat == ReportFormat::Csv || appSettings["viewReportsInSystemBrowser"] == "true")
            {
                QDesktopServices::openUrl(QUrl::fromLocalFile(fn));
            }
            else
            {
                TextEditor *ed = new TextEditor(fn, this, true);
                ed->show();
                m_textEditors << ed;
            }
            statusMessage(tr("Frustration index saved as: ") + QDir::toNativeSeparators(fn));
        });
}
