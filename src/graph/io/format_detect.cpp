/**
 * @file format_detect.cpp
 * @brief Implements detectFormat(). Constraint: QtCore only.
 * @copyright
 *   Copyright (C) 2005-2026 by Dimitris B. Kalamaras.
 *   This file is part of SocNetV (Social Network Visualizer).
 * @license
 *   GNU GPL v3 or later. See <http://www.gnu.org/licenses/>.
 */

#include "format_detect.h"
#include "format_registry.h"
#include "global.h"

#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QStringConverter>

#include <algorithm>

namespace SocNetV::IO
{

namespace
{

bool startsWithBytes(const QByteArray &a, const char *bytes, int n)
{
    return a.size() >= n && memcmp(a.constData(), bytes, size_t(n)) == 0;
}

template <int N>
bool startsWith(const QByteArray &a, const char (&bytes)[N])
{
    return startsWithBytes(a, bytes, N - 1); // without the terminating NUL
}

/// A file name from inside an archive, for display: control characters become '?', and it is cut.
QString displayName(const QByteArray &raw)
{
    QString name = QString::fromUtf8(raw);
    for (QChar &c : name)
        if (c.unicode() < 0x20 || c.unicode() == 0x7f)
            c = QLatin1Char('?');
    return name.size() > 120 ? name.left(120) + QStringLiteral("...") : name;
}

/// The name of the first entry of a zip archive, read from its first local header, or empty.
QString zipFirstEntryName(const QByteArray &a)
{
    if (!startsWith(a, "PK\x03\x04") || a.size() < 30)
        return QString();
    const auto u8 = [&](int i) { return int(static_cast<unsigned char>(a.at(i))); };
    const int nameLength = u8(26) | (u8(27) << 8);
    if (nameLength == 0 || a.size() < 30 + nameLength)
        return QString();
    return displayName(a.mid(30, nameLength));
}

/// Archive, document, image and executable signatures. Returns the name, or an empty string.
QString binarySignatureName(const QByteArray &a)
{
    if (startsWith(a, "\x1f\x8b"))
        return QStringLiteral("gzip");
    if (startsWith(a, "\xfd" "7zXZ\x00"))
        return QStringLiteral("xz");
    if (startsWith(a, "7z\xbc\xaf\x27\x1c"))
        return QStringLiteral("7-zip");
    if (startsWith(a, "\x28\xb5\x2f\xfd"))
        return QStringLiteral("zstd");
    if (startsWith(a, "BZh") && a.size() >= 4 && a.at(3) >= '1' && a.at(3) <= '9')
        return QStringLiteral("bzip2");
    if (startsWith(a, "%PDF-"))
        return QStringLiteral("PDF");
    if (startsWith(a, "\x89PNG\r\n\x1a\n"))
        return QStringLiteral("PNG");
    if (startsWith(a, "\xff\xd8\xff"))
        return QStringLiteral("JPEG");
    if (startsWith(a, "GIF87a") || startsWith(a, "GIF89a"))
        return QStringLiteral("GIF");
    if (startsWithBytes(a, "SQLite format 3\0", 16))
        return QStringLiteral("SQLite database");
    if (startsWith(a, "\xd0\xcf\x11\xe0\xa1\xb1\x1a\xe1"))
        return QStringLiteral("OLE2 document (xls, doc)");
    if (startsWith(a, "\x7f" "ELF"))
        return QStringLiteral("executable (ELF)");
    // Mach-O, both byte orders, 32 and 64 bit; and a fat binary or Java class.
    if (startsWith(a, "\xcf\xfa\xed\xfe") || startsWith(a, "\xce\xfa\xed\xfe") ||
        startsWith(a, "\xfe\xed\xfa\xce") || startsWith(a, "\xfe\xed\xfa\xcf") ||
        startsWith(a, "\xca\xfe\xba\xbe"))
        return QStringLiteral("executable (Mach-O)");
    // "MZ" alone is also how a text file may begin; a DOS header has NUL bytes within its first 64.
    if (startsWith(a, "MZ") && a.left(64).contains('\0'))
        return QStringLiteral("executable (Windows)");
    return QString();
}

/// True if the bytes are valid UTF-8. With allowCutTail, an unfinished multibyte sequence at the very
/// end is accepted (a sample cut in the middle of a character).
bool isValidUtf8(const QByteArray &a, bool allowCutTail)
{
    const int n = a.size();
    int i = 0;
    const auto u8 = [&](int k) { return static_cast<unsigned char>(a.at(k)); };
    while (i < n)
    {
        const unsigned char c = u8(i);
        int need = 0;
        unsigned minimum = 0;
        unsigned code = 0;
        if (c < 0x80)
        {
            ++i;
            continue;
        }
        else if (c >= 0xc2 && c <= 0xdf)
        {
            need = 1;
            code = c & 0x1f;
            minimum = 0x80;
        }
        else if (c >= 0xe0 && c <= 0xef)
        {
            need = 2;
            code = c & 0x0f;
            minimum = 0x800;
        }
        else if (c >= 0xf0 && c <= 0xf4)
        {
            need = 3;
            code = c & 0x07;
            minimum = 0x10000;
        }
        else
            return false;
        if (i + need >= n)
        {
            // fewer bytes left than the sequence needs
            if (!allowCutTail)
                return false;
            for (int k = i + 1; k < n; ++k)
                if ((u8(k) & 0xc0) != 0x80)
                    return false;
            return true;
        }
        for (int k = 1; k <= need; ++k)
        {
            if ((u8(i + k) & 0xc0) != 0x80)
                return false;
            code = (code << 6) | (u8(i + k) & 0x3f);
        }
        if (code < minimum || code > 0x10ffff || (code >= 0xd800 && code <= 0xdfff))
            return false;
        i += need + 1;
    }
    return true;
}

/// "LF", "CRLF", "CR", "mixed" or "none".
QString lineEndingOf(const QString &text)
{
    int lf = 0, crlf = 0, cr = 0;
    for (int i = 0; i < text.size(); ++i)
    {
        const QChar c = text.at(i);
        if (c == QLatin1Char('\r'))
        {
            if (i + 1 < text.size() && text.at(i + 1) == QLatin1Char('\n'))
            {
                ++crlf;
                ++i;
            }
            else
                ++cr;
        }
        else if (c == QLatin1Char('\n'))
            ++lf;
    }
    const int kinds = (lf > 0) + (crlf > 0) + (cr > 0);
    if (kinds == 0)
        return QStringLiteral("none");
    if (kinds > 1)
        return QStringLiteral("mixed");
    return lf ? QStringLiteral("LF") : crlf ? QStringLiteral("CRLF") : QStringLiteral("CR");
}

DetectionResult notText(DetectionResult r, const QString &name)
{
    r.kind = DetectionResult::NotText;
    r.unsupportedName = name;
    return r;
}

QString decodeUtf(const QByteArray &bytes, QStringConverter::Encoding encoding, int unit)
{
    const int usable = bytes.size() - bytes.size() % unit;
    QStringDecoder decoder(encoding);
    QString text = decoder.decode(QByteArrayView(bytes.constData(), usable));
    // A surrogate pair cut by the end of the sample leaves a lone high surrogate.
    if (!text.isEmpty() && text.back().isHighSurrogate())
        text.chop(1);
    return text;
}


void addCandidate(DetectionResult &r, int fileType, int score, const QString &why)
{
    r.candidates.append({fileType, score, why});
    r.weak = false;
}

/// A line of the sample: as read, and as the parsers see it (simplified, so tabs become spaces).
struct SampleLine
{
    QString raw;
    QString simple;
};

/// The first `limit` lines that are neither blank nor a comment (as Parser::isComment() decides:
/// '#', '%', '//', '/*').
QList<SampleLine> significantLines(const QString &text, int limit)
{
    QList<SampleLine> lines;
    int start = 0;
    const int n = text.size();
    while (start <= n && lines.size() < limit)
    {
        int end = start;
        while (end < n && text.at(end) != QLatin1Char('\n') && text.at(end) != QLatin1Char('\r'))
            ++end;
        const QString raw = text.mid(start, end - start);
        const QString simple = raw.simplified();
        if (!(simple.isEmpty() || simple.startsWith(QLatin1Char('#')) || simple.startsWith(QLatin1Char('%')) ||
              simple.startsWith(QLatin1String("//")) || simple.startsWith(QLatin1String("/*"))))
            lines.append({raw, simple});
        if (end >= n)
            break;
        start = end + ((text.at(end) == QLatin1Char('\r') && end + 1 < n && text.at(end + 1) == QLatin1Char('\n')) ? 2 : 1);
    }
    return lines;
}

/// The first tokens of a DOT or GML file: words, quoted strings (kept with their quotes) and the
/// brackets '[' ']' '{' '}'. Comments are skipped: '//' and '/* */' anywhere, and '#' or '%' at the
/// start of a line.
QStringList leadingTokens(const QString &text, int count)
{
    QStringList tokens;
    const int n = text.size();
    int i = 0;
    bool lineStart = true;
    while (i < n && tokens.size() < count)
    {
        const QChar c = text.at(i);
        if (c == QLatin1Char('\n') || c == QLatin1Char('\r'))
        {
            lineStart = true;
            ++i;
            continue;
        }
        if (c.isSpace())
        {
            ++i;
            continue;
        }
        if (lineStart && (c == QLatin1Char('#') || c == QLatin1Char('%')))
        {
            while (i < n && text.at(i) != QLatin1Char('\n') && text.at(i) != QLatin1Char('\r'))
                ++i;
            continue;
        }
        lineStart = false;
        if (c == QLatin1Char('/') && i + 1 < n && text.at(i + 1) == QLatin1Char('/'))
        {
            while (i < n && text.at(i) != QLatin1Char('\n') && text.at(i) != QLatin1Char('\r'))
                ++i;
            continue;
        }
        if (c == QLatin1Char('/') && i + 1 < n && text.at(i + 1) == QLatin1Char('*'))
        {
            const int close = text.indexOf(QLatin1String("*/"), i + 2);
            if (close < 0)
                break;
            i = close + 2;
            continue;
        }
        if (c == QLatin1Char('[') || c == QLatin1Char(']') || c == QLatin1Char('{') || c == QLatin1Char('}'))
        {
            tokens << QString(c);
            ++i;
            continue;
        }
        if (c == QLatin1Char('"'))
        {
            int j = i + 1;
            while (j < n && text.at(j) != QLatin1Char('"'))
                j += (text.at(j) == QLatin1Char('\\') && j + 1 < n) ? 2 : 1;
            tokens << text.mid(i, qMin(j + 1, n) - i);
            i = j + 1;
            continue;
        }
        int j = i;
        while (j < n && !text.at(j).isSpace() && text.at(j) != QLatin1Char('[') && text.at(j) != QLatin1Char(']') &&
               text.at(j) != QLatin1Char('{') && text.at(j) != QLatin1Char('}') && text.at(j) != QLatin1Char('"'))
            ++j;
        tokens << text.mid(i, j - i);
        i = j;
    }
    return tokens;
}

bool tokenIs(const QStringList &tokens, int index, const char *word)
{
    return index < tokens.size() && tokens.at(index).compare(QLatin1String(word), Qt::CaseInsensitive) == 0;
}

/// XML: the root element's local name, or empty. Skips the XML declaration, comments, processing
/// instructions and the DOCTYPE. `declaredEncoding` receives the declaration's encoding, if any.
QString xmlRootElement(const QString &text, QString *declaredEncoding)
{
    int i = 0;
    const int n = text.size();
    while (i < n)
    {
        while (i < n && text.at(i).isSpace())
            ++i;
        if (i >= n || text.at(i) != QLatin1Char('<'))
            return QString();
        if (text.mid(i, 5) == QLatin1String("<?xml") && i + 5 < n && !text.at(i + 5).isLetterOrNumber())
        {
            const int close = text.indexOf(QLatin1String("?>"), i);
            if (close < 0)
                return QString();
            static const QRegularExpression enc(QStringLiteral("encoding\\s*=\\s*[\"']([^\"']+)[\"']"));
            const QRegularExpressionMatch m = enc.match(text.mid(i, close - i));
            if (m.hasMatch() && declaredEncoding)
                *declaredEncoding = m.captured(1);
            i = close + 2;
        }
        else if (text.mid(i, 2) == QLatin1String("<?"))
        {
            const int close = text.indexOf(QLatin1String("?>"), i);
            if (close < 0)
                return QString();
            i = close + 2;
        }
        else if (text.mid(i, 4) == QLatin1String("<!--"))
        {
            const int close = text.indexOf(QLatin1String("-->"), i + 4);
            if (close < 0)
                return QString();
            i = close + 3;
        }
        else if (text.mid(i, 9).compare(QLatin1String("<!DOCTYPE"), Qt::CaseInsensitive) == 0)
        {
            // The DOCTYPE may hold an internal subset in [ ... ].
            int j = i + 9;
            int depth = 0;
            while (j < n && !(text.at(j) == QLatin1Char('>') && depth == 0))
            {
                if (text.at(j) == QLatin1Char('['))
                    ++depth;
                else if (text.at(j) == QLatin1Char(']'))
                    --depth;
                ++j;
            }
            if (j >= n)
                return QString();
            i = j + 1;
        }
        else
        {
            int j = i + 1;
            while (j < n && !text.at(j).isSpace() && text.at(j) != QLatin1Char('>') && text.at(j) != QLatin1Char('/'))
                ++j;
            const QString name = text.mid(i + 1, j - i - 1);
            return name.mid(name.lastIndexOf(QLatin1Char(':')) + 1); // drop a namespace prefix
        }
    }
    return QString();
}

bool nameEndsWith(const QString &fileName, const char *suffix)
{
    return fileName.endsWith(QLatin1String(suffix), Qt::CaseInsensitive);
}

void setUnsupported(DetectionResult &r, const QString &name)
{
    r.kind = DetectionResult::Unsupported;
    r.unsupportedName = name;
    r.weak = false;
}

/// The signature rules of the text tier. Returns true if one decided the format.
bool detectBySignature(DetectionResult &r, const QString &text, const QString &fileName)
{
    // --- XML: GraphML, GEXF -------------------------------------------------
    {
        int k = 0;
        while (k < text.size() && text.at(k).isSpace())
            ++k;
        if (k < text.size() && text.at(k) == QLatin1Char('<'))
        {
            QString declared;
            const QString root = xmlRootElement(text, &declared);
            if (!declared.isEmpty())
            {
                const QString d = declared.toUpper().remove(QLatin1Char('-')).remove(QLatin1Char('_'));
                const QString e = r.encoding.toUpper().remove(QLatin1Char('-')).remove(QLatin1Char('_'));
                if (d != e && !(d == QLatin1String("UTF16") && e.startsWith(QLatin1String("UTF16"))) &&
                    !(d == QLatin1String("UTF32") && e.startsWith(QLatin1String("UTF32"))))
                    r.notes << QStringLiteral("the XML declaration says %1; the bytes look like %2").arg(declared, r.encoding);
            }
            if (root.compare(QLatin1String("graphml"), Qt::CaseInsensitive) == 0)
            {
                addCandidate(r, FileType::GRAPHML, 100, QStringLiteral("<graphml> root element"));
                return true;
            }
            if (root.compare(QLatin1String("gexf"), Qt::CaseInsensitive) == 0)
            {
                setUnsupported(r, QStringLiteral("GEXF"));
                return true;
            }
            if (!root.isEmpty())
            {
                setUnsupported(r, QStringLiteral("XML document (<%1>)").arg(root.left(40)));
                return true;
            }
            r.notes << QStringLiteral("looks like XML but no root element is in the sample");
            return false;
        }
    }

    // --- JSON ---------------------------------------------------------------
    {
        int k = 0;
        while (k < text.size() && text.at(k).isSpace())
            ++k;
        if (k < text.size() && (text.at(k) == QLatin1Char('{') || text.at(k) == QLatin1Char('[')))
        {
            bool json = false;
            if (!r.sampleCut)
                json = QJsonDocument::fromJson(text.toUtf8()).isNull() == false;
            else
            {
                int m = k + 1;
                while (m < text.size() && text.at(m).isSpace())
                    ++m;
                json = m < text.size() && (text.at(m) == QLatin1Char('"') || text.at(m) == QLatin1Char('{') ||
                                           text.at(m) == QLatin1Char('[') || text.at(m) == QLatin1Char(']') ||
                                           text.at(m) == QLatin1Char('}') || text.at(m).isDigit());
            }
            if (json)
            {
                setUnsupported(r, QStringLiteral("JSON"));
                return true;
            }
        }
    }

    const QList<SampleLine> lines = significantLines(text, 200);
    r.rows = lines.size();
    if (lines.isEmpty())
    {
        r.notes << QStringLiteral("only blank and comment lines");
        return false;
    }
    const QString &first = lines.first().simple;

    // --- Pajek, VNA, GDF, UCINET DL: the first significant line --------------
    if (first.startsWith(QLatin1String("*network"), Qt::CaseInsensitive) ||
        first.startsWith(QLatin1String("*vertices"), Qt::CaseInsensitive))
    {
        addCandidate(r, FileType::PAJEK, 100, QStringLiteral("first line starts with *Network or *Vertices"));
        return true;
    }
    if (first.startsWith(QLatin1String("*node data"), Qt::CaseInsensitive) ||
        first.startsWith(QLatin1String("*tie data"), Qt::CaseInsensitive))
    {
        setUnsupported(r, QStringLiteral("VNA (NetDraw)"));
        return true;
    }
    if (first.startsWith(QLatin1String("nodedef>"), Qt::CaseInsensitive))
    {
        setUnsupported(r, QStringLiteral("GDF (GUESS)"));
        return true;
    }
    static const QRegularExpression dlStart(QStringLiteral("^dl(?![A-Za-z0-9_])"), QRegularExpression::CaseInsensitiveOption);
    if (dlStart.match(first).hasMatch())
    {
        addCandidate(r, FileType::UCINET, 100, QStringLiteral("first line starts with DL"));
        static const QRegularExpression format(QStringLiteral("^format\\s*=\\s*([A-Za-z0-9]+)"),
                                               QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression dims(QStringLiteral("\\b(NR|NC)\\s*="), QRegularExpression::CaseInsensitiveOption);
        for (int i = 0; i < lines.size() && i < 30; ++i)
        {
            // The keyword is the first word after "FORMAT =": the words that follow
            // ("DIAGONAL PRESENT", "LABELS EMBEDDED") are options, not part of it.
            const QRegularExpressionMatch m = format.match(lines.at(i).simple);
            if (m.hasMatch() && m.captured(1).compare(QLatin1String("FULLMATRIX"), Qt::CaseInsensitive) != 0 &&
                m.captured(1).compare(QLatin1String("EDGELIST1"), Qt::CaseInsensitive) != 0)
                r.notes << QStringLiteral("DL format %1 is not supported (FULLMATRIX and EDGELIST1 are)").arg(m.captured(1));
        }
        if (dims.match(first).hasMatch())
            r.notes << QStringLiteral("two-mode UCINET file (NR and NC)");
        return true;
    }

    // --- GraphViz and GML: the first tokens ----------------------------------
    {
        const QStringList t = leadingTokens(text, 12);
        int i = 0;
        if (tokenIs(t, i, "strict"))
            ++i;
        if (tokenIs(t, i, "graph") || tokenIs(t, i, "digraph"))
        {
            const bool directed = tokenIs(t, i, "digraph");
            ++i;
            if (i < t.size() && t.at(i) != QLatin1String("{") && t.at(i) != QLatin1String("["))
                ++i; // the graph's name
            if (i < t.size() && t.at(i) == QLatin1String("{"))
            {
                addCandidate(r, FileType::GRAPHVIZ, 100,
                             directed ? QStringLiteral("digraph ... {") : QStringLiteral("graph ... {"));
                return true;
            }
        }
        i = 0;
        while ((tokenIs(t, i, "creator") || tokenIs(t, i, "version") || tokenIs(t, i, "comment")) && i + 1 < t.size())
            i += 2;
        if (tokenIs(t, i, "graph") && i + 1 < t.size() && t.at(i + 1) == QLatin1String("["))
        {
            addCandidate(r, FileType::GML, 100, QStringLiteral("graph ["));
            return true;
        }
    }

    // --- GDELT: tab-separated, no header --------------------------------------
    {
        const QString &raw = lines.first().raw;
        const int tabs = raw.count(QLatin1Char('\t'));
        const QStringList fields = raw.split(QLatin1Char('\t'));
        static const QRegularExpression gkgId(QStringLiteral("^\\d{14}-\\d+$"));
        static const QRegularExpression digits(QStringLiteral("^\\d+$"));
        static const QRegularExpression date8(QStringLiteral("^\\d{8}$"));
        const bool gkgName = nameEndsWith(fileName, ".gkg.csv");
        const bool eventsName = nameEndsWith(fileName, ".export.csv");
        const bool lineCut = r.sampleCut && lines.size() == 1;
        if (tabs >= 10 && gkgId.match(fields.first()).hasMatch() && (tabs >= 26 || lineCut))
        {
            addCandidate(r, FileType::GDELT_GKG, tabs >= 26 ? 100 : 85,
                         tabs >= 26 ? QStringLiteral("GKG record: %1 columns").arg(tabs + 1)
                                    : QStringLiteral("GKG record id; the line is longer than the sample"));
            return true;
        }
        if (tabs >= 60 && digits.match(fields.first()).hasMatch())
        {
            addCandidate(r, FileType::GDELT_EVENTS, 100, QStringLiteral("event record: %1 columns").arg(tabs + 1));
            return true;
        }
        if (lineCut && tabs >= 10 && digits.match(fields.first()).hasMatch() && fields.size() > 1 &&
            date8.match(fields.at(1)).hasMatch())
        {
            addCandidate(r, FileType::GDELT_EVENTS, 70, QStringLiteral("event record id and date; the line is longer than the sample"));
            return true;
        }
        if (gkgName || eventsName)
            r.notes << QStringLiteral("the name suggests a GDELT %1 file, the content does not match").arg(gkgName ? QStringLiteral("GKG") : QStringLiteral("events"));
    }
    return false;
}


// --- Delimited text: adjacency, two-mode and the two edge lists ------------------------------------

bool isNumber(const QString &field)
{
    if (field.isEmpty())
        return false;
    bool ok = false;
    field.toDouble(&ok);
    return ok;
}

/// The reserved-word test the edge-list and two-mode parsers apply to a line.
bool containsReservedWord(const QString &line)
{
    static const QStringList words = {QStringLiteral("vertices"), QStringLiteral("network"), QStringLiteral("graph"),
                                      QStringLiteral("digraph"),  QStringLiteral("DL n"),    QStringLiteral("list"),
                                      QStringLiteral("graphml"),  QStringLiteral("xml")};
    if (line == QLatin1String("DL") || line == QLatin1String("dl"))
        return true;
    for (const QString &w : words)
        if (line.contains(w, Qt::CaseInsensitive))
            return true;
    return false;
}

/// The reserved prefixes the adjacency parser rejects a line for.
bool startsWithReservedWord(const QString &line)
{
    static const QStringList words = {QStringLiteral("*Vertices"), QStringLiteral("*Arcs"),  QStringLiteral("*Edges"),
                                      QStringLiteral("*Network"),  QStringLiteral("graph"),  QStringLiteral("digraph"),
                                      QStringLiteral("DL n"),      QStringLiteral("DL"),     QStringLiteral("list"),
                                      QStringLiteral("<graphml"),  QStringLiteral("<?xml")};
    for (const QString &w : words)
        if (line.trimmed().startsWith(w, Qt::CaseInsensitive))
            return true;
    return false;
}

/// The fields of a line. A delimiter at the end of the line (one that is not a space) does not add a
/// field here: the user's table has the columns before it, and the parsers' refusal is the open
/// dialog's to explain (#302). `trailing`, if given, tells whether one was dropped.
QStringList splitFields(const SampleLine &line, QChar delimiter, bool *trailing = nullptr)
{
    QStringList fields = delimiter == QLatin1Char(' ') ? line.simple.split(QLatin1Char(' ')) : line.raw.split(delimiter);
    for (QString &f : fields)
        f = f.trimmed();
    const bool dropLast = delimiter != QLatin1Char(' ') && fields.size() > 2 && fields.last().isEmpty();
    if (dropLast)
        fields.removeLast();
    if (trailing)
        *trailing = dropLast;
    return fields;
}

struct Shape
{
    int modal = 0;       ///< the most common column count
    double agree = 0.0;  ///< fraction of rows with that count
};

Shape shapeFor(const QList<SampleLine> &lines, QChar delimiter)
{
    QHash<int, int> counts;
    for (const SampleLine &l : lines)
        ++counts[splitFields(l, delimiter).size()];
    Shape best;
    int bestRows = 0;
    for (auto it = counts.cbegin(); it != counts.cend(); ++it)
        if (it.value() > bestRows || (it.value() == bestRows && it.key() > best.modal))
        {
            bestRows = it.value();
            best.modal = it.key();
        }
    best.agree = lines.isEmpty() ? 0.0 : double(bestRows) / lines.size();
    return best;
}

void detectDelimited(DetectionResult &r, const QString &text, const QString &fileName)
{
    QList<SampleLine> lines = significantLines(text, 200);
    // A sample cut in the middle of a line: that line is incomplete.
    if (r.sampleCut && lines.size() > 1 && !text.endsWith(QLatin1Char('\n')) && !text.endsWith(QLatin1Char('\r')))
        lines.removeLast();
    if (lines.isEmpty())
        return;

    // --- The delimiter: the first of tab, semicolon, comma, space whose split gives most rows the
    //     same number (2 or more) of fields.
    QChar delimiter = QLatin1Char(' ');
    bool certain = false;
    Shape shape = shapeFor(lines, delimiter);
    for (const QChar d : {QLatin1Char('\t'), QLatin1Char(';'), QLatin1Char(','), QLatin1Char(' ')})
    {
        const Shape sh = shapeFor(lines, d);
        if (sh.modal >= 2 && sh.agree >= 0.9)
        {
            delimiter = d;
            shape = sh;
            certain = d != QLatin1Char(' ') || sh.agree >= 0.9;
            break;
        }
    }
    r.delimiter = delimiter;
    r.delimiterCertain = certain && shape.modal >= 2;
    r.rows = lines.size();
    r.columns = shape.modal;

    QList<QStringList> rows;
    bool allNumeric = true, binary = true, emptyField = false;
    int shortRows = 0, maxColumns = 0, proseFields = 0, totalFields = 0, longField = 0, trailingRows = 0;
    for (const SampleLine &l : lines)
    {
        bool trailing = false;
        const QStringList f = splitFields(l, delimiter, &trailing);
        trailingRows += trailing;
        rows << f;
        maxColumns = qMax(maxColumns, int(f.size()));
        shortRows += f.size() < 2;
        for (const QString &x : f)
        {
            ++totalFields;
            emptyField |= x.isEmpty();
            if (x.isEmpty())
                continue; // an empty cell leaves the table numeric; the parsers refuse it, and the preview says where
            if (!isNumber(x))
                allNumeric = false;
            else if (x != QLatin1String("0") && x != QLatin1String("1"))
                binary = false;
            proseFields += x.endsWith(QLatin1Char('.')) || x.endsWith(QLatin1Char(':')) || x.endsWith(QLatin1Char('!')) ||
                           x.endsWith(QLatin1Char('?')) || x.endsWith(QLatin1Char(','));
            longField += x.size() > 40;
        }
    }
    if (emptyField)
        r.notes << QStringLiteral("empty fields: the parsers refuse them");
    if (trailingRows)
        r.notes << QStringLiteral("%1 of %2 rows end with the delimiter, which adds an empty column").arg(trailingRows).arg(lines.size());

    const int R = rows.size();
    const int C = shape.modal;
    const bool consistent = shape.agree >= 0.999;

    // Node labels in a first comment line, as the adjacency parser reads them.
    {
        int k = 0;
        while (k < text.size() && text.at(k).isSpace() && text.at(k) != QLatin1Char('\n') && text.at(k) != QLatin1Char('\r'))
            ++k;
        if (k < text.size() && text.at(k) == QLatin1Char('#'))
        {
            QString label = text.mid(k, text.indexOf(QRegularExpression(QStringLiteral("[\r\n]")), k) - k);
            label.remove(QRegularExpression(QStringLiteral("^#\\s*")));
            const int labels = delimiter == QLatin1Char(' ') ? label.simplified().split(QLatin1Char(' ')).size()
                                                              : label.split(delimiter).size();
            if (labels == C && C >= 2)
            {
                r.firstLineIsLabels = true;
                r.notes << QStringLiteral("the first line holds %1 node labels").arg(labels);
            }
        }
    }
    bool headerTable = false;
    if (!allNumeric && consistent && C >= 2 && R >= 2)
    {
        bool headerOnly = !rows.first().isEmpty();
        for (const QString &x : rows.first())
            headerOnly &= !isNumber(x);
        bool restNumeric = R > 1;
        for (int i = 1; i < R && restNumeric; ++i)
            for (const QString &x : rows.at(i))
                restNumeric &= isNumber(x);
        if (headerOnly && restNumeric)
        {
            headerTable = true;
            r.notes << QStringLiteral("the first row looks like a header of names above a numeric table");
        }
    }

    const bool reservedEdgeList = containsReservedWord(lines.first().simple);
    bool reservedAdjacency = false;
    for (int i = 0; i < qMin(11, R); ++i)
        reservedAdjacency |= startsWithReservedWord(lines.at(i).simple);
    bool reservedTwoMode = false;
    for (const SampleLine &l : lines)
        reservedTwoMode |= containsReservedWord(l.simple);
    if (reservedEdgeList || (reservedAdjacency && allNumeric))
        r.notes << QStringLiteral("a line holds a word reserved by another format (graph, list, DL, xml, ...)");

    // --- The rules ----------------------------------------------------------
    const bool cutRows = r.sampleCut; // the number of rows is only a lower bound
    if (headerTable)
    {
        // No SocNetV parser reads a header row above a numeric table: the user has to choose.
    }
    else if (allNumeric && consistent && C >= 2)
    {
        if (!reservedAdjacency && R == C)
            addCandidate(r, FileType::ADJACENCY, C <= 3 ? 70 : 80, QStringLiteral("%1 x %2 numeric matrix").arg(R).arg(C));
        else if (!reservedAdjacency && cutRows && R < C)
            addCandidate(r, FileType::ADJACENCY, 60, QStringLiteral("numeric matrix with %1 columns; the sample holds %2 rows").arg(C).arg(R));
        if (!reservedTwoMode && R != C)
            addCandidate(r, FileType::TWOMODE, (cutRows && R < C) ? 50 : (C == 3 && !binary ? 50 : (C == 2 && binary ? 40 : 80)),
                         QStringLiteral("%1 x %2 numeric matrix").arg(R).arg(C));
        if (!reservedEdgeList && C == 3)
            addCandidate(r, FileType::EDGELIST_WEIGHTED, R == C ? 60 : (binary ? 55 : 80),
                         QStringLiteral("three columns, the last numeric"));
        if (!reservedEdgeList)
            addCandidate(r, FileType::EDGELIST_SIMPLE, C == 2 ? (R == C ? 65 : 80) : 25,
                         C == 2 ? QStringLiteral("two columns") : QStringLiteral("a node followed by neighbours"));
    }
    else if (consistent && C == 3 && R >= 1 && isNumber(rows.first().at(2)) && !reservedEdgeList)
    {
        bool thirdNumeric = true;
        for (const QStringList &row : rows)
            thirdNumeric &= isNumber(row.at(2));
        if (thirdNumeric)
            addCandidate(r, FileType::EDGELIST_WEIGHTED, 80, QStringLiteral("source, target, numeric weight"));
        addCandidate(r, FileType::EDGELIST_SIMPLE, 30, QStringLiteral("a node followed by neighbours"));
    }
    else if (!reservedEdgeList && C >= 2 && consistent && C == 2)
    {
        addCandidate(r, FileType::EDGELIST_SIMPLE, 80, QStringLiteral("two columns"));
    }
    else if (!reservedEdgeList && R >= 2 && shortRows * 10 <= R && maxColumns >= 2)
    {
        // Rows of different lengths: a node followed by its neighbours, if the fields look like
        // names or numbers and not like sentences.
        const bool prose = proseFields * 10 > totalFields || longField > 0;
        if (!prose)
            addCandidate(r, FileType::EDGELIST_SIMPLE, allNumeric ? 70 : 60, QStringLiteral("rows of different lengths: a node followed by neighbours"));
    }

    // A square numeric table in which a few rows have another number of columns: most likely an
    // adjacency matrix with a damaged row, which is what the user needs to be told about. It outranks
    // the "node followed by neighbours" reading of the same rows, so that the Open dialog preselects
    // Adjacency and shows which row is wrong.
    if (!headerTable && allNumeric && !consistent && !cutRows && !reservedAdjacency && C >= 2 && R >= 3 && R == C &&
        shape.agree >= 0.6)
    {
        addCandidate(r, FileType::ADJACENCY, 72, QStringLiteral("%1 rows, most of %2 columns: an adjacency matrix with rows of another length").arg(R).arg(C));
        r.notes << QStringLiteral("a square table whose rows do not all have %1 columns").arg(C);
    }

    // --- The extension breaks ties -------------------------------------------
    if (!fileName.isEmpty())
    {
        const int byName = defaultFormatForFileName(fileName);
        const QList<int> claimed = fileFormatsForFileName(fileName);
        for (FormatCandidate &c : r.candidates)
        {
            if (c.fileType == byName)
                c.score = qMin(95, c.score + 15);
            else if (claimed.contains(c.fileType))
                c.score = qMin(95, c.score + 8);
        }
    }
    std::stable_sort(r.candidates.begin(), r.candidates.end(),
                     [](const FormatCandidate &a, const FormatCandidate &b) { return a.score > b.score; });

    r.weak = r.candidates.isEmpty() || r.candidates.first().score < 50;
    if (r.candidates.isEmpty() && !reservedEdgeList)
        r.candidates.append({FileType::EDGELIST_SIMPLE, 20, QStringLiteral("plain text; no format fits")});
}

/// Notes when the extension suggests another format than the content does.
void noteExtensionConflict(DetectionResult &r, const QString &fileName)
{
    if (r.candidates.isEmpty() || r.candidates.first().score < 90 || fileName.isEmpty())
        return;
    // GDELT names are not in the registry's extension defaults: compare them here.
    const bool gkgName = nameEndsWith(fileName, ".gkg.csv");
    const bool eventsName = nameEndsWith(fileName, ".export.csv");
    if (gkgName || eventsName)
    {
        const int named = gkgName ? FileType::GDELT_GKG : FileType::GDELT_EVENTS;
        if (r.candidates.first().fileType != named)
            r.notes << QStringLiteral("the name suggests a GDELT %1 file; the content looks like %2")
                           .arg(gkgName ? QStringLiteral("GKG") : QStringLiteral("events"),
                                fileFormatInfo(r.candidates.first().fileType)->filterName);
        return;
    }
    const int byName = defaultFormatForFileName(fileName);
    if (byName == FileType::UNRECOGNIZED || byName == r.candidates.first().fileType)
        return;
    const FormatInfo *name = fileFormatInfo(byName);
    const FormatInfo *content = fileFormatInfo(r.candidates.first().fileType);
    if (name && content)
        r.notes << QStringLiteral("the extension suggests %1; the content looks like %2").arg(name->filterName, content->filterName);
}

} // namespace

QString detectionKindName(DetectionResult::Kind kind)
{
    switch (kind)
    {
    case DetectionResult::Network:
        return QStringLiteral("network");
    case DetectionResult::Unsupported:
        return QStringLiteral("unsupported");
    case DetectionResult::NotText:
        return QStringLiteral("not-text");
    case DetectionResult::Empty:
        return QStringLiteral("empty");
    }
    return QString();
}

DetectionResult detectFormat(const QByteArray &sample, const QString &fileName, bool sampleCut)
{
    DetectionResult r;
    r.sampleCut = sampleCut;

    if (sample.isEmpty())
    {
        r.kind = DetectionResult::Empty;
        return r;
    }

    // --- Byte order marks --------------------------------------------------
    QByteArray body = sample;
    QStringConverter::Encoding utf = QStringConverter::Utf8;
    int unit = 1;
    bool decodeAsUtf = false; // UTF-16 and UTF-32 go through the converter
    if (startsWith(sample, "\xef\xbb\xbf"))
    {
        r.hasBom = true;
        r.encoding = QStringLiteral("UTF-8");
        body = sample.mid(3);
    }
    else if (startsWith(sample, "\xff\xfe\x00\x00"))
    {
        r.hasBom = true;
        r.encoding = QStringLiteral("UTF-32LE");
        utf = QStringConverter::Utf32LE;
        unit = 4;
        decodeAsUtf = true;
        body = sample.mid(4);
    }
    else if (startsWith(sample, "\x00\x00\xfe\xff"))
    {
        r.hasBom = true;
        r.encoding = QStringLiteral("UTF-32BE");
        utf = QStringConverter::Utf32BE;
        unit = 4;
        decodeAsUtf = true;
        body = sample.mid(4);
    }
    else if (startsWith(sample, "\xff\xfe"))
    {
        r.hasBom = true;
        r.encoding = QStringLiteral("UTF-16LE");
        utf = QStringConverter::Utf16LE;
        unit = 2;
        decodeAsUtf = true;
        body = sample.mid(2);
    }
    else if (startsWith(sample, "\xfe\xff"))
    {
        r.hasBom = true;
        r.encoding = QStringLiteral("UTF-16BE");
        utf = QStringConverter::Utf16BE;
        unit = 2;
        decodeAsUtf = true;
        body = sample.mid(2);
    }

    // --- Archives, documents, images, executables --------------------------
    if (!r.hasBom)
    {
        if (startsWith(sample, "PK\x03\x04") || startsWith(sample, "PK\x05\x06") ||
            startsWith(sample, "PK\x07\x08"))
        {
            const QString entry = zipFirstEntryName(sample);
            if (nameEndsWith(entry, ".export.csv") || nameEndsWith(entry, ".gkg.csv"))
            {
                const bool gkg = nameEndsWith(entry, ".gkg.csv");
                r.container = QStringLiteral("zip");
                addCandidate(r, gkg ? FileType::GDELT_GKG : FileType::GDELT_EVENTS, 100,
                             QStringLiteral("zip archive holding %1").arg(entry));
                r.notes << QStringLiteral("zip archive holding a GDELT %1 file").arg(gkg ? QStringLiteral("GKG") : QStringLiteral("events"));
                return r;
            }
            r.unsupportedName = entry.isEmpty() ? QStringLiteral("zip") : QStringLiteral("zip (%1)").arg(entry);
            r.kind = DetectionResult::Unsupported;
            return r;
        }
        const QString binary = binarySignatureName(sample);
        if (!binary.isEmpty())
            return notText(r, binary);
    }

    // --- UTF-16 without a byte order mark ----------------------------------
    if (!r.hasBom && sample.size() >= 4)
    {
        const int pairs = qMin(sample.size(), 4096) / 2;
        int nulOdd = 0, nulEven = 0;
        for (int i = 0; i < pairs; ++i)
        {
            nulEven += sample.at(2 * i) == '\0';
            nulOdd += sample.at(2 * i + 1) == '\0';
        }
        if (nulOdd * 10 > pairs * 8 && nulEven * 100 <= pairs)
        {
            r.encoding = QStringLiteral("UTF-16LE");
            utf = QStringConverter::Utf16LE;
            unit = 2;
            decodeAsUtf = true;
        }
        else if (nulEven * 10 > pairs * 8 && nulOdd * 100 <= pairs)
        {
            r.encoding = QStringLiteral("UTF-16BE");
            utf = QStringConverter::Utf16BE;
            unit = 2;
            decodeAsUtf = true;
        }
    }

    // --- Binary: NUL bytes, or many control characters ---------------------
    if (!decodeAsUtf)
    {
        const QByteArray head = body.left(4096);
        int control = 0;
        for (char ch : head)
        {
            const unsigned char c = static_cast<unsigned char>(ch);
            if (c == 0)
                return notText(r, QStringLiteral("binary data"));
            if (c < 0x20 && c != '\t' && c != '\n' && c != '\r' && c != '\f')
                ++control;
        }
        if (control * 10 > head.size())
            return notText(r, QStringLiteral("binary data"));
    }

    // --- Decode ------------------------------------------------------------
    QString text;
    if (decodeAsUtf)
    {
        text = decodeUtf(body, utf, unit);
    }
    else if (isValidUtf8(body, sampleCut))
    {
        if (r.encoding.isEmpty())
            r.encoding = QStringLiteral("UTF-8");
        text = QString::fromUtf8(body);
    }
    else
    {
        r.encoding = QStringLiteral("ISO-8859-1");
        r.notes << QStringLiteral("not valid UTF-8; ISO-8859-1 suggested");
        text = QString::fromLatin1(body);
    }
    if (text.contains(QChar(0)))
        return notText(r, QStringLiteral("binary data"));

    r.lineEnding = lineEndingOf(text);
    r.weak = true; // until a text rule recognises the content
    if (!detectBySignature(r, text, fileName) && r.kind == DetectionResult::Network)
        detectDelimited(r, text, fileName);
    noteExtensionConflict(r, fileName);
    return r;
}

DetectionResult detectFormatFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
    {
        DetectionResult r;
        r.kind = DetectionResult::Empty;
        r.notes << QStringLiteral("cannot read the file");
        return r;
    }
    const QByteArray sample = file.read(DetectSampleBytes);
    const bool cut = !file.atEnd();
    return detectFormat(sample, QFileInfo(path).fileName(), cut);
}

} // namespace SocNetV::IO
