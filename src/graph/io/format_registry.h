/**
 * @file format_registry.h
 * @brief Declares the registry of network file formats: one entry per FileType, with the metadata
 *        the import and export code and the file dialogs need (WS8).
 * @author Dimitris B. Kalamaras
 * @copyright
 *   Copyright (C) 2005-2026 by Dimitris B. Kalamaras.
 *   This file is part of SocNetV (Social Network Visualizer).
 * @license
 *   GNU GPL v3 or later. See <http://www.gnu.org/licenses/>.
 * @see https://socnetv.org
 */

#pragma once

#include <QList>
#include <QString>
#include <QStringList>

namespace SocNetV::IO
{

/**
 * @brief What is known about one network file format. Plain data; the values record what the file
 *        dialogs and the import and export code use today.
 *
 * Constraint: QtCore only, no dependency on Parser or Graph. The functions that parse and save a
 * format stay with Parser and Graph.
 *
 * Strings are English and untranslated; the dialogs translate what they show.
 * Extensions are lower case, without the dot, and may have several parts ("gkg.csv").
 */
struct FormatInfo
{
    int fileType = 0;                  ///< a FileType value; this is also the number `socnetv-cli -f` takes
    QString id;                        ///< stable lower-case identifier ("graphml", "edgelist_weighted")
    QString filterName;                ///< label in the Import file dialogs ("Weighted Edge List")
    QString exportFilterName;          ///< label in the Export file dialogs ("GraphViz DOT")
    QString statusName;                ///< word in the status message after a load ("Weighted list")
    QStringList importExtensions;      ///< shown in the Import file dialog filter, in display order
    QStringList otherExtensions;       ///< recognised on a file name but not shown in the Import filter
    QStringList defaultForExtensions;  ///< extensions that open as this format when nothing else decides
                                       ///< (startup file, recent file, dataset menu); see defaultFormatForFileName()
    QStringList exportExtensions;      ///< shown in the Export file dialog filter; empty if not exportable
    QString defaultExportExtension;    ///< appended when the user types a name without extension
    bool canImport = false;            ///< a parser exists
    bool canExport = false;            ///< Graph::saveToFile() writes it
    bool singleRelationOnly = false;   ///< exports only the active relation of a multi-relation network
    bool preservesCustomAttributes = false; ///< keeps custom node and edge attributes on export
    bool viaFileDialog = true;         ///< opened with the Import file dialogs; false for GDELT, which
                                       ///< has its own dialog
};

/**
 * @brief All formats, in FileType order. Built once; the reference stays valid for the life of
 *        the program.
 */
const QList<FormatInfo> &fileFormats();

/**
 * @brief The entry for a FileType, or nullptr if there is none (NOT_SAVED, UNRECOGNIZED, unknown).
 */
const FormatInfo *fileFormatInfo(int fileType);

/**
 * @brief The formats whose extensions (importExtensions or otherExtensions) match the end of a file
 *        name, case-insensitively, in registry order.
 *
 * Several formats share extensions: ".txt" matches Adjacency and both edge lists, ".csv" Adjacency,
 * ".xml" GraphML. An empty list means the name has no known extension. A multi-part extension
 * ("x.gkg.csv") matches only the formats that list it, not the formats listing its last part.
 */
QList<int> fileFormatsForFileName(const QString &fileName);

/**
 * @brief The format a file name opens as when nothing else decides, or FileType::UNRECOGNIZED.
 *
 * Unlike fileFormatsForFileName(), which lists every format that claims an extension, this picks
 * one: ".txt" and ".csv" are Adjacency, ".lst" and ".list" the simple edge list, ".wlst" and
 * ".wlist" the weighted one, ".xml" GraphML. ".edgelist", the GDELT names and unknown extensions
 * are not resolved (GDELT files are opened through their own dialog). Case-insensitive.
 */
int defaultFormatForFileName(const QString &fileName);

/**
 * @brief One filter entry for the Import file dialog, without "All": "Pajek (*.net *.paj *.pajek)".
 *        Empty if fileType has no entry.
 */
QString importFilter(int fileType);

/**
 * @brief The format a file name opens as without asking the user: the one format of the Import
 *        dialogs that claims its extension, or FileType::UNRECOGNIZED.
 *
 * UNRECOGNIZED means the user has to choose: the extension is unknown or shared (".txt", ".lst",
 * ".list", ".edgelist" are claimed by several formats), or the name is a GDELT file, which has its
 * own dialog. Case-insensitive.
 */
int unambiguousFormatForFileName(const QString &fileName);

/**
 * @brief The formats the Import dialog that offers every format lists, in the order of its dropdown:
 *        GraphML, GML, Pajek, UCINET, Adjacency, GraphViz, both edge lists, Two-Mode. The formats
 *        opened through their own dialog (GDELT) are not in it.
 */
QList<int> importDialogFormats();

/**
 * @brief The entries of the Import dialog that offers every format, without "All", separated by
 *        ";;": GraphML, GML, Pajek, UCINET, Adjacency, GraphViz, both edge lists, Two-Mode.
 *        Formats opened through their own dialog (GDELT) are not in it.
 */
QString allImportFilters();

/**
 * @brief The formats a file dialog offers for saving, in the order Save Subgraph lists them:
 *        GraphML, Pajek, Adjacency, GraphViz, UCINET, Weighted Edge List, Simple Edge List.
 */
QList<int> exportDialogFormats();

/**
 * @brief The entries of exportDialogFormats(), without "All", separated by ";;".
 */
QString allExportFilters();

/**
 * @brief One filter entry for the Export file dialog, without "All": "GraphViz DOT (*.dot)".
 *        Empty if the format cannot be exported.
 */
QString exportFilter(int fileType);

/**
 * @brief The extension, with its dot, appended to an export file name that has none (".paj"), or an
 *        empty string if the format cannot be exported.
 */
QString defaultExportSuffix(int fileType);

/**
 * @brief The file type numbers and their names as one line of text, in number order:
 *        "1 GraphML, 2 Pajek, 3 Adjacency, ...". The help of the command-line tool's -f option.
 */
QString fileTypeNumbersHelp();

/**
 * @brief The FileType a selected filter entry belongs to, or FileType::UNRECOGNIZED.
 *
 * @param filter    the text of the selected entry, as QFileDialog reports it ("Pajek (*.net)"; a
 *                  trailing ";;All (*)" or different extensions do not matter, only the label)
 * @param forExport true to match the export labels ("GraphViz DOT"), false for the import labels
 *                  ("GraphViz")
 */
int fileFormatForFilter(const QString &filter, bool forExport);

} // namespace SocNetV::IO
