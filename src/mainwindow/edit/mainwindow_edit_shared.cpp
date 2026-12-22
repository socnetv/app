/**
 * @file mainwindow_edit_shared.cpp
 * @brief Implements small MainWindow Edit-menu-adjacent helpers: saving a subgraph selection to file, and active node/edge counts.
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
#include "forms/dialogsettings.h"
#include "graph/io/format_registry.h"

#include <QtWidgets>

/**
 * @brief Shows a format-selection save dialog for @p sub, writes the file, then
 *        deletes the graph object.
 *
 * Offered formats: GraphML (full fidelity), Pajek, Adjacency.
 * Warns the user when the chosen format cannot preserve custom attributes or
 * when only the active relation will be written.
 *
 * Takes ownership of @p sub — the pointer is invalid after this call.
 */
void MainWindow::saveSubgraphToFile(Graph *sub, const QString &subgraphName)
{
    // Build filesystem-safe default base name.
    QString sanitized = subgraphName;
    sanitized.replace(QRegularExpression("[/\\\\:*?\"<>|\\s]+"), "_");

    // Default to GraphML (preserves all attributes and relations).
    const QString defaultPath =
        QFileInfo(getLastPath()).dir().filePath(sanitized + ".graphml");

    const QString allFormats = SocNetV::IO::allExportFilters() + ";;" + tr("All (*)");

    QString selectedFilter;
    QString fn = QFileDialog::getSaveFileName(
        this,
        tr("Save Subgraph As…"),
        defaultPath,
        allFormats,
        &selectedFilter);

    if (fn.isEmpty())
    {
        statusMessage(tr("Saving aborted."));
        delete sub;
        return;
    }

    // Map the selected filter to a format; "All (*)" keeps GraphML.
    int fileType = SocNetV::IO::fileFormatForFilter(selectedFilter, true);
    if (fileType == FileType::UNRECOGNIZED)
        fileType = FileType::GRAPHML;
    const SocNetV::IO::FormatInfo *format = SocNetV::IO::fileFormatInfo(fileType);

    if (QFileInfo(fn).suffix().isEmpty())
        fn.append(SocNetV::IO::defaultExportSuffix(fileType));

    setLastPath(fn);

    // --- Fidelity warnings -------------------------------------------------
    const bool hasCustomAttrs =
        !sub->graphHasVertexCustomAttributes().isEmpty() ||
        !sub->graphHasEdgeCustomAttributes().isEmpty();
    const bool multiRelation = sub->relations() > 1;

    const bool loseCustomAttrs = !format->preservesCustomAttributes && hasCustomAttrs;

    if (loseCustomAttrs)
    {
        const int answer = slotHelpMessageToUser(
            USER_MSG_QUESTION,
            tr("Custom attributes will not be saved"),
            tr("Format limitation: custom node/edge attributes"),
            tr("The chosen format does not support custom node or edge attributes. "
               "Those attributes will be lost in the exported file.\n\n"
               "Use GraphML to preserve all attributes.\n\n"
               "Continue with the chosen format?"));
        if (answer != QMessageBox::Yes)
        {
            statusMessage(tr("Saving aborted."));
            delete sub;
            return;
        }
    }

    if (format->singleRelationOnly && multiRelation)
    {
        const QString fmtName = format->exportFilterName;
        slotHelpMessageToUser(
            USER_MSG_INFO,
            tr("Only active relation will be exported"),
            tr("Multi-relation graph — %1 format").arg(fmtName),
            tr("The %1 format supports a single relation. "
               "Only the currently active relation \"%2\" will be written.")
                .arg(fmtName)
                .arg(sub->relationCurrentName()));
    }

    // --- Format-specific options -------------------------------------------
    bool saveEdgeWeights = true;
    if (fileType == FileType::ADJACENCY && sub->isWeighted())
    {
        const int answer = slotHelpMessageToUser(
            USER_MSG_QUESTION,
            tr("Save edge weights?"),
            tr("Weighted graph"),
            tr("This graph has weighted edges. "
               "Include edge weights in the adjacency file?\n\n"
               "Select Yes to save weights, No to write 0/1 values only."));
        saveEdgeWeights = (answer == QMessageBox::Yes);
    }

    // --- Write -------------------------------------------------------------
    sub->saveToFile(fn, fileType, saveEdgeWeights);

    const int n = sub->vertices();
    const int e = sub->edgesEnabled();
    delete sub;

    statusMessage(tr("Subgraph saved: %1 nodes, %2 edges → %3")
                      .arg(n)
                      .arg(e)
                      .arg(QFileInfo(fn).fileName()));
}

/**
 *	Returns the amount of enabled/active edges on the scene.
 */
int MainWindow::activeEdges()
{
    qCDebug(lcMainWindow) << "MW::activeEdges()";
    return activeGraph->edgesEnabled();
}

/**
 *	Returns the number of active nodes on the scene.
 */
int MainWindow::activeNodes()
{
    return activeGraph->vertices();
}
