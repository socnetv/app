/**
 * @file gdelt_zip.h
 * @brief Declares GdeltZip — in-memory extraction of the single entry of a .zip archive.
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
#include <QtGlobal>

/**
 * @brief Free functions that read a zip archive held in memory (WS20).
 *
 * Built for downloaded data files (GDELT publishes every file as a one-entry .zip), so it is
 * deliberately strict:
 *  - the archive must contain exactly one entry, and that entry must be a plain file;
 *  - encrypted entries and unsupported compression methods are refused;
 *  - the declared uncompressed size is checked against a caller-supplied cap BEFORE any buffer is
 *    allocated, so a small hostile archive cannot exhaust memory;
 *  - the entry's CRC-32 and size are verified by the extraction;
 *  - the entry name is returned for display only and is never used as a path.
 *
 * Constraint: QtCore only — no widgets, no UI signals, no file or network access.
 */
namespace GdeltZip {

/** Outcome of an extraction attempt. */
enum class Status {
    Ok,               ///< @c data holds the verified entry contents
    NotAnArchive,     ///< input is empty, truncated before the directory, or not a zip
    UnexpectedLayout, ///< not exactly one entry, or the entry is a directory
    Unsupported,      ///< encrypted entry or compression method miniz cannot read
    TooLarge,         ///< declared uncompressed size exceeds the caller's cap
    CrcMismatch,      ///< contents do not match the stored CRC-32
    Corrupt           ///< damaged data, or declared size and actual size disagree
};

/**
 * @brief Result of extractDataFile().
 */
struct Result {
    Status     status = Status::NotAnArchive;
    QByteArray data;        ///< entry contents, filled only when status == Status::Ok
    QString    entryName;   ///< entry name as stored in the archive; display only, untrusted
    QString    errorString; ///< human-readable reason when status != Status::Ok

    bool ok() const { return status == Status::Ok; }
};

/** Default cap on the uncompressed size of an entry: 512 MiB. */
constexpr qint64 DefaultMaxUncompressedBytes = qint64(512) * 1024 * 1024;

/**
 * @brief Extracts the only entry of the zip archive in @p zipBytes into memory.
 *
 * @param zipBytes             the complete archive.
 * @param maxUncompressedBytes refuse entries whose declared uncompressed size is larger.
 *                             Values below zero are treated as zero.
 */
Result extractDataFile(const QByteArray &zipBytes,
                          qint64 maxUncompressedBytes = DefaultMaxUncompressedBytes);

} // namespace GdeltZip
