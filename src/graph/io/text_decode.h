/**
 * @file text_decode.h
 * @brief Declares decodeText(), the list of text encodings the file dialogs offer, and splitRow() (WS8).
 * @author Dimitris B. Kalamaras
 * @copyright
 *   Copyright (C) 2005-2026 by Dimitris B. Kalamaras.
 *   This file is part of SocNetV (Social Network Visualizer).
 * @license
 *   GNU GPL v3 or later. See <http://www.gnu.org/licenses/>.
 * @see https://socnetv.org
 */

#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>

namespace SocNetV::IO
{

/**
 * @brief Decodes the bytes of a text file with the named encoding.
 *
 * An empty or unknown name decodes as UTF-8. Invalid bytes become U+FFFD; a byte order mark is not
 * removed (UTF-16 and UTF-32 names that detect one do consume it, as QTextCodec does).
 *
 * Uses QTextCodec (the Core5Compat module): QStringConverter offers 8 encodings on the official macOS
 * build, QTextCodec 59. This function is the one place to change if that ever moves.
 *
 * @param codecName the encoding name, as listed by availableTextEncodings() ("UTF-8", "ISO-8859-1", ...)
 * @param known     if not null, receives whether the name was a known encoding
 */
QString decodeText(const QByteArray &rawData, const QString &codecName, bool *known = nullptr);

/// True if decodeText() knows the encoding name.
bool isKnownTextEncoding(const QString &codecName);

/**
 * @brief The encodings the open dialog offers, by name: UTF-8 first, then the UTF-16 family, the
 *        single-digit ISO-8859 parts, the ISO-8859 parts with two digits, then the rest, each group in
 *        alphabetical order.
 */
QStringList availableTextEncodings();

QStringList splitRow(const QString &rawLine, const QString &delimiter);
bool delimiterKeepsEmptyFields(const QString &delimiter);
int firstEmptyField(const QStringList &fields);
QString delimiterEdgeHint(const QString &rawLine, const QString &delimiter);

} // namespace SocNetV::IO
