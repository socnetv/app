/**
 * @file format_detect.h
 * @brief Declares detectFormat(): what a file probably is, from its first bytes and its name (WS8).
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
#include <QChar>
#include <QList>
#include <QString>
#include <QStringList>

namespace SocNetV::IO
{

/// How many bytes of a file detectFormat() looks at.
constexpr int DetectSampleBytes = 64 * 1024;

/// One format the file may be, with how sure the detection is (0-100) and why.
struct FormatCandidate
{
    int fileType = -1;
    int score = 0;
    QString why;
};

/**
 * @brief What detectFormat() found. Detection never refuses to answer and never blocks opening a
 *        file: when nothing fits, `weak` is set and the user chooses the format.
 */
struct DetectionResult
{
    enum Kind
    {
        Network,     ///< text that may be a network file; see `candidates`
        Unsupported, ///< a recognised network format SocNetV cannot read, or a zip of another kind
        NotText,     ///< binary or compressed: not a network file; `unsupportedName` says what
        Empty        ///< no bytes
    };

    Kind kind = Network;
    QList<FormatCandidate> candidates; ///< best first
    QString unsupportedName;           ///< "zip (notes.txt)", "gzip", "PNG", ... for Unsupported and NotText
    QString container;                 ///< "zip" if the file is an archive whose entry is a GDELT file
    QString encoding;                  ///< "UTF-8", "UTF-16LE", ...; "ISO-8859-1" is a suggestion for invalid UTF-8
    bool hasBom = false;
    QString lineEnding;                ///< "LF", "CRLF", "CR", "mixed" or "none"
    QChar delimiter;                   ///< filled by the delimited-text rules
    bool delimiterCertain = false;
    bool firstLineIsLabels = false;
    int columns = 0;                   ///< of the sampled rows
    int rows = 0;
    bool sampleCut = false;            ///< the file is longer than the sample
    bool weak = false;                 ///< matches no signature
    QStringList notes;                 ///< for the dialog's warning line
};

/**
 * @brief Detects the format of a file from its first bytes.
 *
 * @param sample    the first DetectSampleBytes bytes of the file (or all of it)
 * @param fileName  the file's name, used as a tie-break and for GDELT names; may be empty
 * @param sampleCut true if the file is longer than the sample
 */
DetectionResult detectFormat(const QByteArray &sample, const QString &fileName, bool sampleCut = false);

/**
 * @brief Reads the first DetectSampleBytes bytes of a file and calls detectFormat(). An unreadable
 *        file gives an Empty result with a note.
 */
DetectionResult detectFormatFile(const QString &path);

/// The kind as a word: "network", "unsupported", "not-text", "empty".
QString detectionKindName(DetectionResult::Kind kind);

} // namespace SocNetV::IO
