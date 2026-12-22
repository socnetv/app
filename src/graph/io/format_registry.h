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

} // namespace SocNetV::IO
