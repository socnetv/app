/**
 * @file gml_tree.h
 * @brief Declares the GML text reader: GmlItem, readGmlTree() and gmlDecodeString() (WS8, #8).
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

namespace SocNetV::IO
{

/**
 * @brief One "key value" pair of a GML file. The value is either a scalar (`text`) or a list of pairs
 *        (`items`, when `isList`). The root returned by readGmlTree() is a list without a key.
 */
struct GmlItem
{
    QString key;            ///< the key, as written
    QString text;           ///< a scalar value; quotes removed from a string, entities not decoded
    bool isList = false;    ///< the value is a [ ... ] list
    bool quoted = false;    ///< the scalar was a "string"
    int line = 0;           ///< the line of the key, counted from 1
    QList<GmlItem> items;   ///< the pairs of a list

    /// The first item with this key (case-insensitive), or nullptr.
    const GmlItem *find(const QString &name) const;
    /// True if the item is a scalar or list with this key (case-insensitive).
    bool isKey(const QString &name) const;
};

bool readGmlTree(const QString &text, GmlItem *root, QString *error);
QString gmlDecodeString(const QString &s);

} // namespace SocNetV::IO
