/**
 * @file mainwindow_network_file.cpp
 * @brief Implements MainWindow Network menu: new/open/save/close/print, recent files, file dialog plumbing, and load/save status reactions.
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
#include "graph/io/format_registry.h"
#include "graph/io/format_detect.h"
#include "graph/io/text_decode.h"
#include "graph.h"
#include "graphicswidget.h"
#include "texteditor.h"
#include "webcrawler.h"
#include "forms/dialogopennetwork.h"
#include "forms/dialoggdeltimport.h"
#include "forms/dialogdatasetselect.h"
#include "forms/dialogranderdosrenyi.h"
#include "forms/dialograndsmallworld.h"
#include "forms/dialograndscalefree.h"
#include "forms/dialograndregular.h"
#include "forms/dialograndlattice.h"
#include "forms/dialogwebcrawler.h"
#include "forms/dialogexportimage.h"
#include "forms/dialogexportpdf.h"
#include "widgets/graphtablewidget.h"
#include "graph/io/table_export.h"

#include <QtWidgets>
#include <QTextStream>
#include <QNetworkReply>
#include <QNetworkAccessManager>
#include <QPrintDialog>

/**
 * @brief Updates the Recent Files QActions in the menu
 */
void MainWindow::slotNetworkFileRecentUpdateActions()
{

    int numRecentFiles = qMin(recentFiles.size(), (int)MaxRecentFiles);

    for (int i = 0; i < numRecentFiles; ++i)
    {
        QString text = tr("&%1  %2").arg(i + 1).arg(QFileInfo(recentFiles[i]).fileName());
        recentFileActs[i]->setText(text);
        recentFileActs[i]->setData(recentFiles[i]);
        recentFileActs[i]->setVisible(true);
    }
    for (int j = numRecentFiles; j < MaxRecentFiles; ++j)
        recentFileActs[j]->setVisible(false);

    // separatorAct->setVisible(numRecentFiles > 0);
}

/**
 * @brief Starts a new network (closing the current one).
 */
void MainWindow::slotNetworkNew()
{
    slotNetworkClose();
}

/**
 * @brief File > Open: asks for a network file, then for how to read it, then loads it.
 *
 * Calls openNetworkWithDialog() with no preset format: the dialog takes the format from the content.
 */
void MainWindow::slotNetworkOpen()
{
    openNetworkWithDialog();
}

/**
 * @brief Asks for a network file, then for how to read it in DialogOpenNetwork, then loads it.
 *
 * The one entry behind File > Open and the Import submenu. Shows the native file dialog, then
 * DialogOpenNetwork, which detects the format and encoding from the content and asks for the options of
 * the format (delimiter, node labels, two-mode import mode) on one page with a preview. Cancel in either
 * dialog ends the request. The choices go to loadNetworkFile().
 *
 * @param presetFormat a FileType chosen by the menu entry, or -1 (File > Open): the file dialog then lists
 *                     the filter of that format first, and DialogOpenNetwork preselects it. File > Open
 *                     also lists the two GDELT file filters, since a GDELT file continues in the GDELT
 *                     dialog
 * @param filters      file dialog filters to use instead of the default ones, for entries that cover
 *                     several formats (the edge lists); each as "Name (*.ext)"
 */
void MainWindow::openNetworkWithDialog(int presetFormat, const QStringList &filters)
{
    QString filter;
    if (!filters.isEmpty())
        filter = filters.join(QStringLiteral(";;")) + ";;" + tr("All (*)");
    else if (const SocNetV::IO::FormatInfo *info = SocNetV::IO::fileFormatInfo(presetFormat); info && info->viaFileDialog)
        filter = SocNetV::IO::importFilter(presetFormat) + ";;" + tr("All (*)");
    else
        filter = SocNetV::IO::allImportFilters() + ";;" + SocNetV::IO::importFilter(FileType::GDELT_GKG) + ";;" +
                 SocNetV::IO::importFilter(FileType::GDELT_EVENTS) + ";;" + tr("All (*)");

    statusMessage(tr("Choose a network file..."));
    const QString path = QFileDialog::getOpenFileName(this, tr("Open network"), getLastPath(), filter);
    if (path.isEmpty())
    {
        statusMessage(tr("Nothing to do..."));
        return;
    }

    openNetworkFile(path, QString(), presetFormat);
}

/**
 * @brief Opens a known network file: DialogOpenNetwork for the format and options, then the load.
 *
 * The part of every entry point that comes after the file is known: File > Open and the Import entries
 * (through openNetworkWithDialog()), a recent file and the startup file. It shows DialogOpenNetwork,
 * which detects the format and encoding and asks for the options of the format on one page; Cancel ends
 * the request. The choices go to loadNetworkFile().
 *
 * A file detection takes for a GDELT file cannot load through that dialog: its "Open with the GDELT
 * options..." button hands the file over. DialogGdeltImport opens in its from-disk mode, with the network
 * type and the file preset; its choices go to gdeltImportStart().
 *
 * The network being replaced is closed only after the user has confirmed everything (Open in
 * DialogOpenNetwork, or OK in DialogGdeltImport), through slotNetworkClose(): an unsaved network asks
 * whether to save it first, and Cancel there aborts the opening. Cancelling an earlier dialog costs
 * nothing. A script run with --interactive-script discards unsaved changes without asking.
 *
 * With @p encoding (`--encoding`), a format that has no options (GraphML, GML, Pajek, GraphViz, UCINET)
 * loads at once with that encoding and no dialog, as that option always did; any other format shows the
 * dialog with the encoding preset and locked. The format is the one detection finds in the content, else
 * the one the extension names.
 *
 * @param path         the network file; an unreadable one is reported in an error box
 * @param encoding     a text encoding the user fixed on the command line, or empty
 * @param presetFormat a FileType chosen by an Import entry, or -1 to take the detected one
 */
void MainWindow::openNetworkFile(const QString &path, const QString &encoding, int presetFormat)
{
    if (!QFileInfo(path).isFile())
    {
        slotHelpMessageToUserError(tr("Cannot read file %1").arg(path));
        return;
    }

    const bool encodingGiven = SocNetV::IO::isKnownTextEncoding(encoding);
    if (encodingGiven)
    {
        const SocNetV::IO::DetectionResult detected = SocNetV::IO::detectFormatFile(path);
        int type = presetFormat;
        if (type < 0 && detected.kind == SocNetV::IO::DetectionResult::Network && !detected.weak && !detected.candidates.isEmpty())
            type = detected.candidates.first().fileType;
        if (type < 0)
            type = SocNetV::IO::unambiguousFormatForFileName(path);
        if (type == FileType::GRAPHML || type == FileType::GML || type == FileType::PAJEK ||
            type == FileType::GRAPHVIZ || type == FileType::UCINET)
        {
            SocNetV::IO::OpenChoices choices;
            choices.codecName = encoding;
            choices.fileFormat = type;
            if (!slotNetworkClose())
            {
                statusMessage(tr("Opening aborted."));
                return;
            }
            loadNetworkFile(path, choices);
            return;
        }
    }

    DialogOpenNetwork dialog(path, this, presetFormat, encodingGiven ? encoding : QString());
    if (dialog.exec() != QDialog::Accepted)
    {
        statusMessage(tr("Opening aborted."));
        return;
    }
    if (dialog.gdeltRequested())
    {
        DialogGdeltImport gdeltDialog(this);
        gdeltDialog.presetLocalFiles(dialog.gdeltFileType() == FileType::GDELT_EVENTS ? DialogGdeltImport::Kind::Events
                                                                                       : DialogGdeltImport::Kind::CoMention,
                                     QStringList{path});
        if (gdeltDialog.exec() != QDialog::Accepted)
        {
            statusMessage(tr("Opening aborted."));
            return;
        }
        if (!slotNetworkClose())
        {
            statusMessage(tr("Opening aborted."));
            return;
        }
        gdeltImportStart(gdeltDialog.choices());
        return;
    }
    if (!slotNetworkClose())
    {
        statusMessage(tr("Opening aborted."));
        return;
    }
    loadNetworkFile(path, dialog.choices());
}

/**
 * @brief Saves the network to a file
 *
 * First, it checks if a fileName is currently set
 * If not, calls slotNetworkSaveAs (which prompts for a fileName before returning here)
 * If a fileName is set, it checks if fileFormat is supported and saves the network.
 * If not supported, or the file is new, just tries to save in GraphML
 * For other exporting options the user is informed to use the export menu.
 *
 * @param fileFormat
 */
void MainWindow::slotNetworkSave(const int &fileFormat)
{
    statusMessage(tr("Saving file..."));

    if (activeNodes() == 0)
    {
        statusMessage(QString(tr("Nothing to save. There are no vertices.")));
    }
    if (activeGraph->isSaved())
    {
        statusMessage(QString(tr("Graph already saved.")));
    }
    if (fileName.isEmpty())
    {
        slotNetworkSaveAs();
        return;
    }

    QFileInfo fileInfo(fileName);

    fileNameNoPath = fileInfo.fileName();

    bool saveZeroWeightEdges = appSettings["saveZeroWeightEdges"] == "true" ? true : false;

    bool saveEdgeWeights = true;

    // if the specified format is one of the supported ones, just save it.
    if (activeGraph->isFileFormatExportSupported(fileFormat))
    {
        activeGraph->saveToFile(fileName, fileFormat, saveEdgeWeights, saveZeroWeightEdges);
    }
    // else if it is GraphML or new file not saved yet, just save it.
    else if (activeGraph->getFileFormat() == FileType::GRAPHML ||
             (activeGraph->isSaved() && !activeGraph->isLoaded()))
    {
        activeGraph->saveToFile(fileName, FileType::GRAPHML, saveEdgeWeights, saveZeroWeightEdges);
    }
    // else check whether Graph thinks this is supported and save it
    else if (activeGraph->isFileFormatExportSupported(
                 activeGraph->getFileFormat()))
    {
        activeGraph->saveToFile(fileName, activeGraph->getFileFormat(), saveEdgeWeights, saveZeroWeightEdges);
    }
    // In any other case, save in GraphML.
    // First, inform the user that we will save in that format.
    else
    {
        switch (
            slotHelpMessageToUser(USER_MSG_QUESTION,
                                  tr("Save to GraphML?"),
                                  tr("Default File Format: GraphML "),
                                  tr("This network will be saved in GraphML format "
                                     "which is the default file format of SocNetV. \n\n"
                                     "Is this OK? \n\n"
                                     "If not, press Cancel, then go to Network > Export menu "
                                     "to see other supported formats to export your data to.")))
        {
        case QMessageBox::Yes:
            fileName = QFileInfo(fileName).absolutePath() + "/" + QFileInfo(fileName).baseName();
            fileName.append(".graphml");
            fileNameNoPath = QFileInfo(fileName).fileName();
            setLastPath(fileName); // store this path
            activeGraph->saveToFile(fileName, FileType::GRAPHML, saveEdgeWeights, saveZeroWeightEdges);
            break;
        case QMessageBox::Cancel:
        case QMessageBox::No:
            statusMessage(tr("Save aborted..."));
            break;
        }
    }
}

/**
 * @brief Prompts the user to save the network in a new file.
 * Always uses the GraphML format and extension.
 */
void MainWindow::slotNetworkSaveAs()
{
    qCDebug(lcMainWindow) << "User wants to save the file as a new name...";
    statusMessage(tr("Enter or select a filename to save the network..."));

    QString fn = QFileDialog::getSaveFileName(
        this,
        tr("Save Network to GraphML File Named..."),
        getLastPath(),
        SocNetV::IO::exportFilter(FileType::GRAPHML) + ";;" + tr("All (*)"));

    if (!fn.isEmpty())
    {

        if (QFileInfo(fn).suffix().isEmpty())
        {
            fn.append(".graphml");
            slotHelpMessageToUser(
                USER_MSG_INFO,
                tr("Appending .graphml extension."),
                tr("Missing file extension. \n"
                   "Appended the standard .graphml extension to the given filename."),
                tr("Final Filename: ") + QFileInfo(fn).fileName());
        }
        else if (!QFileInfo(fn).suffix().contains("graphml", Qt::CaseInsensitive) &&
                 !QFileInfo(fn).suffix().contains("xml", Qt::CaseInsensitive))
        {
            fn = QFileInfo(fn).absolutePath() + "/" + QFileInfo(fn).baseName();
            fn.append(".graphml");
            slotHelpMessageToUser(
                USER_MSG_INFO,
                tr("Using .graphml extension."),
                tr("Wrong file extension. \n"
                   "Appended the standard .graphml extension to the given filename."),
                tr("Final Filename: ") + QFileInfo(fn).fileName());
        }
        fileName = fn;
        QFileInfo fileInfo(fileName);
        fileNameNoPath = fileInfo.fileName();
        setLastPath(fileName); // store this path
        slotNetworkSave(FileType::GRAPHML);
    }
    else
    {
        statusMessage(tr("Saving aborted"));
        return;
    }
}

/**
 * @brief Makes filePath the current network's file name.
 *
 * Every save and export writes through Graph::saveToFile(), which makes the
 * written file the graph's file. This keeps the window's copy of the name
 * (used by the status message and window title) in step. Call it just before
 * saveToFile().
 */
void MainWindow::adoptSavedFileName(const QString &filePath)
{
    fileName = filePath;
    fileNameNoPath = QFileInfo(filePath).fileName();
    setLastPath(filePath);
}

/**
 * @brief Updates the 'save' status of the network
 *
 * Updates Save icon and window title (if saved)
 *  status > 0 means network has been saved
 *  status = 0 means network has changed and needs saving
 *  status < 0 means network has changed but there was an error saving it.
 *
 * @param status
 */
void MainWindow::slotNetworkSavedStatus(const int &status)
{

    if (status < 0)
    {
        statusMessage(tr("Error! Could not save this file: %1").arg(fileNameNoPath));
        networkSaveAct->setIcon(QIcon(":/images/file_download_48px_notsaved.svg"));
        networkSaveAct->setEnabled(true);
    }
    else if (status == 0)
    {
        // Network needs saving
        // UX: Maybe change it to a more prominent color for the user to see?
        networkSaveAct->setIcon(QIcon(":/images/file_download_48px_notsaved.svg"));
        networkSaveAct->setEnabled(true);
    }
    else
    {
        // Network is saved.
        networkSaveAct->setIcon(QIcon(":/images/file_download_48px.svg"));
        networkSaveAct->setEnabled(false);
        setWindowTitle(fileNameNoPath);
        statusMessage(tr("Network saved under filename: %1").arg(fileNameNoPath));
    }
}

/**
 * @brief Closes the current network, saving it if needed.
 */
bool MainWindow::slotNetworkClose()
{

    qCDebug(lcMainWindow) << "Request to close current network file. Check if it is saved...";

    statusMessage(tr("Closing network file..."));

    // An interactive script has no one to click the save-confirmation dialog below - treat
    // unsaved changes as discarded so the script can run unattended. See #261.
    if (!activeGraph->isSaved() && !m_interactiveScriptLines.isEmpty())
    {
        qCDebug(lcMainWindow) << "Interactive script active - discarding unsaved changes without prompting.";
    }
    else if (!activeGraph->isSaved())
    {
        switch (
            slotHelpMessageToUser(
                USER_MSG_QUESTION,
                tr("Closing Network..."),
                tr("Network has not been saved. \n"
                   "Do you want to save before closing it?")))
        {
        case QMessageBox::Yes:
            slotNetworkSave();
            break;
        case QMessageBox::No:
            break;
        case QMessageBox::Cancel:
            return false;
            break;
        }
    }
    qCDebug(lcMainWindow) << "Closing network file. Calling initApp ...";
    initApp();
    qCDebug(lcMainWindow) << "Network file closed...";
    statusMessage(tr("Ready."));
    return true;
}

/**
 * @brief Sends the active network to the printer
 */
void MainWindow::slotNetworkPrint()
{
    statusMessage(tr("Printing..."));
    QPrintDialog dialog(printer, this);
    if (dialog.exec() == QDialog::Accepted)
    {
        QPainter painter(printer);
        graphicsWidget->render(&painter);
    };
    statusMessage(tr("Ready."));
}

/**
 * @brief Opens a file chosen in the "Recent Files" menu, through openNetworkFile(): the Open network
 *        dialog, with the format and encoding detected from the content.
 */
void MainWindow::slotNetworkFileLoadRecent()
{

    QAction *action = qobject_cast<QAction *>(sender());
    if (action)
    {
        qCDebug(lcMainWindow) << "Loading recent file: " << action->data().toString();
        openNetworkFile(action->data().toString());
    }
}

/**
 * @brief Loads a network file with the given choices, without asking anything.
 *
 * Calls initApp() to reset the application, sets the wait cursor and calls Graph::loadFile(). The parse
 * runs on the graph thread; its result arrives in slotNetworkFileLoaded(). An empty delimiter of an
 * adjacency matrix or edge list is passed as a space (which the parsers read as space or tab).
 *
 * @param fileNameToLoad path of the file
 * @param choices        format, encoding, delimiter, two-mode import mode and adjacency labels flag
 */
void MainWindow::loadNetworkFile(const QString &fileNameToLoad, const SocNetV::IO::OpenChoices &choices)
{
    qCDebug(lcMainWindow) << "Request to to load the file:" << fileNameToLoad
                          << "codecName" << choices.codecName
                          << "fileFormat" << choices.fileFormat;

    initApp();

    // Columnar formats read an empty delimiter as space or tab.
    QString delimiter = choices.delimiter;
    if (delimiter.isEmpty() &&
        (choices.fileFormat == FileType::ADJACENCY ||
         choices.fileFormat == FileType::EDGELIST_SIMPLE ||
         choices.fileFormat == FileType::EDGELIST_WEIGHTED))
    {
        delimiter = QStringLiteral(" ");
    }

    // Change the cursor to wait cursor
    QApplication::setOverrideCursor(QCursor(Qt::WaitCursor));

    qCDebug(lcMainWindow) << "Calling graph to do the file load loading...";

    activeGraph->loadFile(
        fileNameToLoad,
        choices.codecName,
        choices.fileFormat,
        delimiter,
        choices.twoMode,
        choices.hasLabels ? 1 : 0);
}

/**
 * @brief Finishes a network load in the main window: reports an error or syncs the UI.
 *
 * Receives Graph::signalGraphLoaded, emitted once the parser thread has finished, whether the
 * load succeeded or not.
 *
 * Failure (`type <= 0` or an empty `fName`): restores the cursor, resets the application with initApp()
 * (before anything is shown: the parser may have created nodes, and the canvas behind the error box must be
 * empty) and reports the error. An ordinary load shows `message` in a critical dialog; under
 * `--interactive-script` (a modal box would stall the script) it goes to the log instead. A failed GDELT
 * build has its own wording, since a file-format hint does not apply to it.
 *
 * Success:
 *  - stores the file name and window title, and remembers the path as the last used one;
 *  - takes the human-readable format name for the status message from the format registry (a type
 *    with no registry entry ends in an "Unrecognized format" error, so a new FileType needs an entry);
 *  - updates the node, edge and density counters in the right panel and the status bar;
 *  - sets the Save action to "nothing to save", and refreshes the data table if it is visible.
 *
 * A GDELT network (FileType::GDELT_GKG or FileType::GDELT_EVENTS) is built from downloaded files that are deleted
 * afterwards, so it is treated as new: no file name, no last-path entry, the window title is the
 * network name without its source note, and Save stays enabled. The temporary download folder
 * and the "N of M files" note kept by MainWindow::gdeltImportStart() are consumed here, on
 * success and failure alike.
 *
 * The string arguments arrive by reference to values that initApp() destroys, so the function copies them first.
 *
 * A load started from the command line (openNetworkDirect()) also ends with directLoadFinished() on every
 * path, which prints the `SOCNETV_LOAD` line and starts the waiting script.
 *
 * @param type        FileType of the loaded network, or 0 or less if loading failed.
 * @param fName       Path of the file that was loaded (the main file, for a GDELT build).
 * @param netName     Network name set by the parser (from the file name, or built by the parser).
 * @param totalNodes  Number of nodes created.
 * @param totalEdges  Number of edges created.
 * @param density     Density of the loaded network.
 * @param elapsedTime Load time in milliseconds.
 * @param message     Error text from the parser; used only when the load failed.
 */
void MainWindow::slotNetworkFileLoaded(const int &type,
                                       const QString &fNameIn,
                                       const QString &netNameIn,
                                       const int &totalNodes,
                                       const int &totalEdges,
                                       const qreal &density,
                                       const qint64 &elapsedTime,
                                       const QString &messageIn)
{
    // The signal passes strings by reference, to values that initApp() below clears or destroys.
    // Keep copies, so that nothing is read from them afterwards.
    const QString fName = fNameIn;
    const QString netName = netNameIn;
    const QString message = messageIn;

    // Restore the cursor override
    QApplication::restoreOverrideCursor();

    const bool directLoad = m_directLoad;
    m_directLoad = false;

    // A GDELT build is done with its downloaded files once the parser has finished, either way.
    const bool gdeltLoad = m_gdeltLoading;
    m_gdeltLoading = false;
    m_gdeltTempDir.reset();
    const QString gdeltNote = m_gdeltNote;
    m_gdeltNote.clear();

    if ((type <= 0 || fName.isEmpty()) && gdeltLoad)
    {
        statusMessage(tr("GDELT import failed."));
        gdeltReportError(tr("Could not create the network from GDELT data"),
                         tr("The error message was: \n\n%1").arg(message));
        initApp();
        gdeltScriptStepDone();
        if (directLoad)
            directLoadFinished(false, type, 0, 0, fName, message);
        return;
    }

    if (type <= 0 || fName.isEmpty())
    {
        qCDebug(lcMainWindow) << "ERROR LOADING FILE. FILE UNRECOGNIZED. Message from Parser: "
                 << message
                 << "Calling initApp()";

        if (directLoad)
            directLoadFinished(false, type, 0, 0, fName, message);

        // The parser may have created some nodes before it failed: clear them before anything is shown,
        // so that the canvas behind the message box is empty.
        initApp();
        statusMessage(tr("Error loading requested file. Aborted."));

        if (m_scripted)
        {
            // A modal box would stall the script; the message is on stderr and in the log.
            qWarning() << "Error loading file:" << message;
            return;
        }

        slotHelpMessageToUser(USER_MSG_CRITICAL,
                              tr("Error loading file"),
                              tr("Error loading network file"),
                              tr("Sorry, the selected file is not in a supported format or encoding, "
                                 "or contains formatting errors. \n\n"
                                 "The error message was: \n\n"
                                 "%1"
                                 "\n\n"
                                 "What now? Review the message above to see if it helps you to fix the data file. "
                                 "Try a different codec in the preview window "
                                 "or if the file is of a legacy format (i.e. Pajek, UCINET, GraphViz, etc), "
                                 "please use the options in the Import sub menu. \n")
                                  .arg(message));

        return;
    }

    // A file has been loaded successfully.
    // Update our MW UI and save file path in settings

    qCDebug(lcMainWindow) << "Got signal that a file was loaded:"
             << " filename" << fName
             << " type " << type
             << " totalNodes" << totalNodes
             << " totalEdges" << totalEdges;

    if (type == FileType::GDELT_GKG || type == FileType::GDELT_EVENTS)
    {
        // Built from downloaded files that are about to disappear: no file to save back to, so
        // Save asks for a name (as for a new network).
        fileName.clear();
        previous_fileName.clear();
        fileNameNoPath = netName.section(QStringLiteral(" (source:"), 0, 0);
        setWindowTitle(fileNameNoPath);
    }
    else
    {
        fileName = fName;
        previous_fileName = fileName;
        QFileInfo fileInfo(fileName);
        fileNameNoPath = fileInfo.fileName();

        Q_ASSERT_X(!fileNameNoPath.isEmpty(), "not empty filename ", "empty filename ");

        setWindowTitle(fileNameNoPath);
        setLastPath(fileName); // store this path and file
    }

    QString fileFormatHuman;

    if (type != FileType::NOT_SAVED)
    {
        const SocNetV::IO::FormatInfo *format = SocNetV::IO::fileFormatInfo(type);
        if (format)
        {
            fileFormatHuman = format->statusName;
        }
        else
        {
            // A FileType with no registry entry.
            slotHelpMessageToUser(USER_MSG_CRITICAL,
                                  tr("Error"),
                                  tr("Error"),
                                  tr("Unrecognized format. Please specify the file-format using the Import Menu."));
        }
    }

    // Update LCDs
    rightPanelNodesLCD->setText(QString::number(totalNodes));
    rightPanelEdgesLCD->setText(QString::number(totalEdges));
    rightPanelDensityLCD->setText(QString::number(density));

    statusMessage(tr("%1 formatted network, named '%2', loaded. Nodes: %3, Edges: %4, Density: %5. Elapsed time: %6 ms")
                      .arg(fileFormatHuman)
                      .arg(netName)
                      .arg(totalNodes)
                      .arg(totalEdges)
                      .arg(density)
                      .arg(elapsedTime));

    if (type == FileType::GDELT_GKG || type == FileType::GDELT_EVENTS)
    {
        statusMessage(gdeltNote.isEmpty() ? tr("GDELT network created.")
                                          : tr("GDELT network created. %1").arg(gdeltNote));
        networkSaveAct->setIcon(QIcon(":/images/file_download_48px_notsaved.svg"));
        networkSaveAct->setEnabled(true);
    }
    else
    {
        networkSaveAct->setIcon(QIcon(":/images/file_download_48px.svg"));
        networkSaveAct->setEnabled(false);
    }

    // Refresh the data table panel if it is visible
    if (m_tableWidget && m_tableDock->isVisible())
        m_tableWidget->refresh(activeGraph);

    QApplication::restoreOverrideCursor();

    if (gdeltLoad)
        gdeltScriptStepDone();

    if (directLoad)
        directLoadFinished(true, type, totalNodes, totalEdges, fName, QString());
}

/**
 * @brief Refreshes LCD values and toggles the networkSave icon, when the network has been modified.
 *
 * @param directed
 * @param vertices
 * @param edges
 * @param density
 * @param needsSaving
 */
void MainWindow::slotNetworkChanged(const bool &directed,
                                    const int &vertices,
                                    const int &edges,
                                    const qreal &density, const bool &needsSaving)
{

    qCDebug(lcMainWindow) << "Got signal that network changed. Updating mainwindow UI (LCDs, save icon, etc). Params: "
             << "directed" << directed
             << "vertices" << vertices
             << "edges" << edges
             << "density" << density
             << "needsSaving" << needsSaving;

    if (needsSaving)
    {
        networkSaveAct->setIcon(QIcon(":/images/file_download_48px_notsaved.svg"));
        networkSaveAct->setEnabled(true);
    }
    else
    {
        networkSaveAct->setIcon(QIcon(":/images/file_download_48px.svg"));
        networkSaveAct->setEnabled(false);
    }

    rightPanelNodesLCD->setText(QString::number(vertices));
    if (!directed)
    {

        rightPanelEdgesLCD->setStatusTip(tr("Shows the total number of undirected edges in the network."));
        rightPanelEdgesLCD->setToolTip(tr("The total number of undirected edges in the network."));
        rightPanelNetworkTypeLCD->setStatusTip(tr("Undirected data mode. Toggle the menu option Edit->Edges->Undirected Edges to change it"));
        rightPanelNetworkTypeLCD->setToolTip(tr("The loaded network, if any, is undirected and \n"
                                                "any edge you add between nodes will be undirected.\n"
                                                "If you want to work with directed edges and/or \n"
                                                "transform the loaded network (if any) to directed \n"
                                                "disable the option Edit->Edges->Undirected \n"
                                                "or press CTRL+E+U"));
        rightPanelNetworkTypeLCD->setWhatsThis(tr("The loaded network, if any, is undirected and \n"
                                                  "any edge you add between nodes will be undirected.\n"
                                                  "If you want to work with directed edges and/or \n"
                                                  "transform the loaded network (if any) to directed \n"
                                                  "disable the option Edit->Edges->Undirected"));

        if (toolBoxEditEdgeModeSelect->currentIndex() == 0)
        {
            // Block signals: this is a UI-state sync, not a user edit-mode change. Without this,
            // setCurrentIndex() re-enters slotEditEdgeMode(), which calls setDirected/setUndirected
            // (mutating the graph) and triggers optionsEdgeArrowsAct->trigger(), which forces a
            // synchronous full-canvas repaint via statusMessage(). See #260.
            toolBoxEditEdgeModeSelect->blockSignals(true);
            toolBoxEditEdgeModeSelect->setCurrentIndex(1);
            toolBoxEditEdgeModeSelect->blockSignals(false);
        }
        rightPanelNetworkTypeLCD->setText("Undirected");

        rightPanelEdgesLabel->setText(tr("Edges:"));

        rightPanelSelectedEdgesLabel->setText(tr("Edges:"));
        editEdgeUndirectedAllAct->setChecked(true);
    }
    else
    {
        rightPanelEdgesLCD->setStatusTip(tr("Shows the total number of directed edges in the network."));
        rightPanelEdgesLCD->setToolTip(tr("The total number of directed edges in the network."));
        rightPanelNetworkTypeLCD->setStatusTip(tr("Directed data mode. Toggle the menu option Edit->Edges->Undirected Edges to change it"));
        rightPanelNetworkTypeLCD->setToolTip(tr("The loaded network, if any, is directed and \n"
                                                "any link you add between nodes will be a directed arc.\n"
                                                "If you want to work with undirected edges and/or \n"
                                                "transform the loaded network (if any) to undirected \n"
                                                "enable the option Edit->Edges->Undirected"));
        rightPanelNetworkTypeLCD->setWhatsThis(tr("The loaded network, if any, is directed and \n"
                                                  "any link you add between nodes will be a directed arc.\n"
                                                  "If you want to work with undirected edges and/or \n"
                                                  "transform the loaded network (if any) to undirected \n"
                                                  "enable the option Edit->Edges->Undirected"));

        rightPanelNetworkTypeLCD->setText("Directed");
        if (toolBoxEditEdgeModeSelect->currentIndex() == 1)
        {
            // See the matching comment in the "undirected" branch above.
            toolBoxEditEdgeModeSelect->blockSignals(true);
            toolBoxEditEdgeModeSelect->setCurrentIndex(0);
            toolBoxEditEdgeModeSelect->blockSignals(false);
        }
        rightPanelEdgesLabel->setText(tr("Arcs:"));

        rightPanelSelectedEdgesLabel->setText(tr("Arcs:"));
        editEdgeUndirectedAllAct->setChecked(false);
    }
    rightPanelEdgesLCD->setText(QString::number(edges));
    rightPanelDensityLCD->setText(QString::number(density, 'f', 3));

    qCDebug(lcMainWindow) << "Finished updating mainwindow.";
}

/**
 * @brief Opens a network from the command line without any dialog (`--format` was given).
 *
 * What the request leaves out comes from detection of the file's content, never from the options the
 * Open dialog remembers: the encoding, the delimiter and the node labels of an adjacency matrix, the
 * two-mode import mode (bipartite). `--format auto` takes the format from detection and stops, with an
 * error, when detection is weak, finds an unsupported format or finds no text. GDELT formats read every
 * file of the request into one network. The result is reported by directLoadFinished().
 *
 * @param request the files and the choices given on the command line
 */
void MainWindow::openNetworkDirect(const SocNetV::IO::OpenRequest &request)
{
    m_directLoad = true;
    const QString path = request.files.value(0);
    m_directLoadFile = path;
    m_directLoadType = request.fileType;

    // A failure before the parser runs has no other report: result line, then the box unless scripted.
    const auto fail = [this, &path](int type, const QString &message)
    {
        directLoadFinished(false, type, 0, 0, path, message);
        if (!m_scripted)
            slotHelpMessageToUser(USER_MSG_CRITICAL, tr("Error loading file"), tr("Error loading network file"), message);
    };

    if (!QFileInfo(path).isFile())
    {
        fail(request.fileType, tr("The file does not exist or is not a regular file."));
        return;
    }

    const SocNetV::IO::DetectionResult detected = SocNetV::IO::detectFormatFile(path);

    int fileType = request.fileType;
    if (request.autoDetect)
    {
        if (detected.kind != SocNetV::IO::DetectionResult::Network || detected.weak || detected.candidates.isEmpty())
        {
            const QString what = detected.kind == SocNetV::IO::DetectionResult::Network
                                     ? tr("the content matches no network format")
                                     : detected.unsupportedName.isEmpty() ? SocNetV::IO::detectionKindName(detected.kind)
                                                                          : detected.unsupportedName;
            fail(-1, tr("Cannot detect the format (%1). Give it with --format.").arg(what));
            return;
        }
        fileType = detected.candidates.first().fileType;
    }

    const SocNetV::IO::FormatInfo *format = SocNetV::IO::fileFormatInfo(fileType);
    if (!format || !format->canImport)
    {
        fail(fileType, tr("No parser for this format."));
        return;
    }

    if (fileType == FileType::GDELT_GKG || fileType == FileType::GDELT_EVENTS)
    {
        DialogGdeltImport::Choices choices;
        choices.kind = fileType == FileType::GDELT_EVENTS ? DialogGdeltImport::Kind::Events : DialogGdeltImport::Kind::CoMention;
        choices.useLocalFiles = true;
        choices.localFiles = request.files;
        choices.options = request.gdelt;
        choices.eventOptions = request.gdeltEvents;
        gdeltImportStart(choices);
        return;
    }

    if (request.files.size() > 1)
        qInfo() << "Only the first file is opened; the others are ignored:" << request.files.mid(1);
    if (request.gdeltOptionsGiven)
        qInfo() << "The --gdelt-* options apply only to the GDELT formats; ignored.";

    SocNetV::IO::OpenChoices choices;
    choices.fileFormat = fileType;
    choices.codecName = request.encoding;
    if (choices.codecName.isEmpty())
        choices.codecName = SocNetV::IO::isKnownTextEncoding(detected.encoding) ? detected.encoding : QStringLiteral("UTF-8");

    const bool columnar = fileType == FileType::ADJACENCY || fileType == FileType::EDGELIST_SIMPLE ||
                          fileType == FileType::EDGELIST_WEIGHTED;
    if (columnar)
    {
        choices.delimiter = request.delimiter;
        if (choices.delimiter.isEmpty() && detected.delimiterCertain && !detected.delimiter.isNull() &&
            (!detected.delimiter.isSpace() || detected.delimiter == QLatin1Char('\t')))
            choices.delimiter = QString(detected.delimiter);
        // An empty delimiter reads as space or tab, as everywhere else. A certain tab stays a tab: it keeps empty fields.
    }
    else if (!request.delimiter.isEmpty())
        qInfo() << "--delimiter applies only to adjacency matrices and edge lists; ignored.";

    if (fileType == FileType::ADJACENCY)
        choices.hasLabels = request.labels >= 0 ? request.labels == 1 : detected.firstLineIsLabels;
    else if (request.labels >= 0)
        qInfo() << "--labels applies only to adjacency matrices; ignored.";

    if (fileType == FileType::TWOMODE)
        choices.twoMode = request.twoMode > 0 ? request.twoMode : 1;
    else if (request.twoMode > 0)
        qInfo() << "--two-mode applies only to two-mode sociomatrices; ignored.";

    loadNetworkFile(path, choices);
}

/**
 * @brief Reports the end of a command-line load: one line on stderr, then starts the waiting script.
 *
 * `SOCNETV_LOAD ok=1 format=adjacency nodes=4 ties=5 file=/path` or `SOCNETV_LOAD ok=0 format=...
 * message=...` (the format is omitted when unknown). A failure outside a script also shows the error
 * box, as an ordinary load does; under `--interactive-script` it does not, since a modal box would
 * stall the script.
 */
void MainWindow::directLoadFinished(bool ok, int fileType, int nodes, int ties, const QString &file, const QString &message)
{
    m_directLoad = false;

    const SocNetV::IO::FormatInfo *format = SocNetV::IO::fileFormatInfo(fileType > 0 ? fileType : m_directLoadType);
    QTextStream err(stderr);
    err << "SOCNETV_LOAD ok=" << (ok ? 1 : 0);
    if (format)
        err << " format=" << format->id;
    if (ok)
        err << " nodes=" << nodes << " ties=" << ties;
    err << " file=" << (file.isEmpty() ? m_directLoadFile : file);
    if (!ok)
        err << " message=" << QString(message).replace(QLatin1Char('\n'), QLatin1Char(' ')).simplified();
    err << Qt::endl;

    if (!ok)
        qApp->setProperty("socnetvLoadFailed", true); // main() turns this into exit status 1

    if (!m_pendingScriptPath.isEmpty())
    {
        const QString script = m_pendingScriptPath;
        m_pendingScriptPath.clear();
        QTimer::singleShot(0, this, [this, script]() { runInteractiveScript(script); });
    }
}
