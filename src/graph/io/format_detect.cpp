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
#include "global.h"

#include <QFile>
#include <QFileInfo>
#include <QStringConverter>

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
    Q_UNUSED(fileName); // used by the text rules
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
