// SPDX-License-Identifier: GPL-3.0-or-later
// SocNetV - Social Network Visualizer
//
// Format detection kernel (schema v12) for socnetv-cli. See the header.

#include "kernel_format_detect_v12.h"

#include "global.h"
#include "graph/io/format_detect.h"
#include "graph/io/format_registry.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTextStream>

using namespace SocNetV::IO;

namespace cli
{
namespace
{

QString idOf(int fileType)
{
    const FormatInfo *info = fileFormatInfo(fileType);
    return info ? info->id : QStringLiteral("type%1").arg(fileType);
}

QByteArray binary(std::initializer_list<unsigned char> bytes)
{
    QByteArray a;
    for (unsigned char b : bytes)
        a.append(char(b));
    return a;
}

QByteArray repeat(const QByteArray &a, int times)
{
    QByteArray out;
    for (int i = 0; i < times; ++i)
        out += a;
    return out;
}

/// A zip local file header for an entry of that name, then a few content bytes.
QByteArray zipWithEntry(const QByteArray &name, int cutAt = -1)
{
    QByteArray z = binary({'P', 'K', 3, 4, 20, 0, 0, 0, 0, 0, 0, 0, 0, 0});
    z += QByteArray(12, '\0'); // crc, sizes
    z.append(char(name.size() & 0xff));
    z.append(char(name.size() >> 8));
    z += QByteArray(2, '\0'); // extra length
    z += name;
    z += QByteArray("x\ty\n");
    return cutAt >= 0 ? z.left(cutAt) : z;
}

QByteArray utf16(const QString &text, bool bigEndian, bool bom)
{
    QByteArray out;
    if (bom)
        out += bigEndian ? binary({0xfe, 0xff}) : binary({0xff, 0xfe});
    for (QChar c : text)
    {
        const ushort u = c.unicode();
        out.append(char(bigEndian ? u >> 8 : u & 0xff));
        out.append(char(bigEndian ? u & 0xff : u >> 8));
    }
    return out;
}

QByteArray utf32(const QString &text, bool bigEndian, bool bom)
{
    QByteArray out;
    if (bom)
        out += bigEndian ? binary({0, 0, 0xfe, 0xff}) : binary({0xff, 0xfe, 0, 0});
    for (uint u : text.toUcs4())
    {
        const char b[4] = {char(u & 0xff), char((u >> 8) & 0xff), char((u >> 16) & 0xff), char(u >> 24)};
        for (int i = 0; i < 4; ++i)
            out.append(b[bigEndian ? 3 - i : i]);
    }
    return out;
}

DetectionResult detectBytes(const QByteArray &data, const QString &fileName)
{
    return detectFormat(data.left(DetectSampleBytes), fileName, data.size() > DetectSampleBytes);
}

QJsonObject describe(const DetectionResult &d)
{
    QJsonObject o;
    o["kind"] = detectionKindName(d.kind);
    QJsonArray cands;
    for (const FormatCandidate &c : d.candidates)
        cands.append(QStringLiteral("%1:%2").arg(idOf(c.fileType)).arg(c.score));
    o["candidates"] = cands;
    o["name"] = d.unsupportedName;
    o["container"] = d.container;
    o["encoding"] = d.encoding;
    o["bom"] = d.hasBom;
    o["line_ending"] = d.lineEnding;
    o["delimiter"] = d.delimiter == QLatin1Char('\t') ? QStringLiteral("tab") : QString(d.delimiter);
    o["delimiter_certain"] = d.delimiterCertain;
    o["columns"] = d.columns;
    o["rows"] = d.rows;
    o["labels"] = d.firstLineIsLabels;
    o["sample_cut"] = d.sampleCut;
    o["weak"] = d.weak;
    o["notes"] = d.notes.join(QStringLiteral("; "));
    return o;
}

QString topId(const DetectionResult &d)
{
    return d.candidates.isEmpty() ? QString() : idOf(d.candidates.first().fileType);
}

bool hasCandidate(const DetectionResult &d, const QString &id)
{
    for (const FormatCandidate &c : d.candidates)
        if (idOf(c.fileType) == id)
            return true;
    return false;
}

// ---------------------------------------------------------------------------------------------
// Byte-level cases
// ---------------------------------------------------------------------------------------------

struct ByteCase
{
    const char *name;
    QByteArray data;
    const char *kind;
    QString unsupportedName;
    QString encoding;
    bool bom;
    const char *lineEnding;
    bool cut = false; ///< the data stands for a longer file
};

QList<ByteCase> byteCases()
{
    const QByteArray gml = QByteArrayLiteral("graph [\n node [ id 1 ]\n]\n");
    const QString gmlText = QString::fromLatin1(gml);
    const QByteArray bigAs = QByteArray(65535, 'a') + binary({0xc3, 0xa9}); // 'é' cut after its first byte
    return {
        {"empty", QByteArray(), "empty", "", "", false, ""},
        {"utf8", gml, "network", "", "UTF-8", false, "LF"},
        {"utf8_bom", binary({0xef, 0xbb, 0xbf}) + gml, "network", "", "UTF-8", true, "LF"},
        {"utf16le_bom", utf16(gmlText, false, true), "network", "", "UTF-16LE", true, "LF"},
        {"utf16be_bom", utf16(gmlText, true, true), "network", "", "UTF-16BE", true, "LF"},
        {"utf32le_bom", utf32(gmlText, false, true), "network", "", "UTF-32LE", true, "LF"},
        {"utf32be_bom", utf32(gmlText, true, true), "network", "", "UTF-32BE", true, "LF"},
        {"utf16le_nobom", utf16(gmlText, false, false), "network", "", "UTF-16LE", false, "LF"},
        {"utf16be_nobom", utf16(gmlText, true, false), "network", "", "UTF-16BE", false, "LF"},
        {"utf16le_crlf", utf16(QStringLiteral("a\r\nb\r\n"), false, false), "network", "", "UTF-16LE", false, "CRLF"},
        {"latin1", QByteArray("caf") + binary({0xe9}) + QByteArray("\n1 2\n"), "network", "", "ISO-8859-1", false, "LF"},
        {"utf8_accents", QString::fromUtf8("caf\xc3\xa9 \xc3\xbc\n1 2\n").toUtf8(), "network", "", "UTF-8", false, "LF"},
        {"utf8_overlong", QByteArray("a") + binary({0xc0, 0x80}) + QByteArray("\n"), "network", "", "ISO-8859-1", false, "LF"},
        {"utf8_surrogate", QByteArray("a") + binary({0xed, 0xa0, 0x80}) + QByteArray("\n"), "network", "", "ISO-8859-1", false, "LF"},
        {"utf8_above_10ffff", QByteArray("a") + binary({0xf4, 0x90, 0x80, 0x80}) + QByteArray("\n"), "network", "", "ISO-8859-1", false, "LF"},
        {"crlf", QByteArray("1 2\r\n2 3\r\n"), "network", "", "UTF-8", false, "CRLF"},
        {"cr", QByteArray("1 2\r2 3\r"), "network", "", "UTF-8", false, "CR"},
        {"mixed", QByteArray("1 2\r\n2 3\n3 4\r"), "network", "", "UTF-8", false, "mixed"},
        {"no_newline", QByteArray("1 2"), "network", "", "UTF-8", false, "none"},
        {"zip_gdelt_events", zipWithEntry("20261211.export.CSV"), "network", "", "", false, ""},
        {"zip_gdelt_gkg", zipWithEntry("20261211.translation.GKG.CSV"), "network", "", "", false, ""},
        {"zip_other", zipWithEntry("notes.txt"), "unsupported", "zip (notes.txt)", "", false, ""},
        {"zip_control_name", zipWithEntry(QByteArray("a\x01" "b\x7f" "c.txt")), "unsupported", "zip (a?b?c.txt)", "", false, ""},
        {"zip_header_only", QByteArray("PK") + binary({3, 4}), "unsupported", "zip", "", false, ""},
        {"zip_empty_archive", QByteArray("PK") + binary({5, 6}) + QByteArray(18, '\0'), "unsupported", "zip", "", false, ""},
        {"zip_name_cut", zipWithEntry("abcdefghijkl.csv", 34), "unsupported", "zip", "", false, ""},
        {"gzip", binary({0x1f, 0x8b, 8, 0, 0, 0, 0, 0, 0, 3, 0x33, 0x34}), "not-text", "gzip", "", false, ""},
        {"bzip2", QByteArray("BZh9") + binary({0x31, 0x41, 0x59, 0x26, 0x53, 0x59, 0, 0, 0}), "not-text", "bzip2", "", false, ""},
        {"xz", binary({0xfd, '7', 'z', 'X', 'Z', 0, 0, 4, 0xe6, 0xd6}), "not-text", "xz", "", false, ""},
        {"7z", binary({'7', 'z', 0xbc, 0xaf, 0x27, 0x1c, 0, 4}) + QByteArray(20, '\0'), "not-text", "7-zip", "", false, ""},
        {"zstd", binary({0x28, 0xb5, 0x2f, 0xfd, 4, 0, 0}), "not-text", "zstd", "", false, ""},
        {"pdf", QByteArray("%PDF-1.4\n1 0 obj\n"), "not-text", "PDF", "", false, ""},
        {"png", binary({0x89, 'P', 'N', 'G', 13, 10, 0x1a, 10, 0, 0, 0, 13}) + QByteArray("IHDR"), "not-text", "PNG", "", false, ""},
        {"jpeg", binary({0xff, 0xd8, 0xff, 0xe0, 0, 0x10}) + QByteArray("JFIF") + binary({0}), "not-text", "JPEG", "", false, ""},
        {"gif89", QByteArray("GIF89a") + binary({1, 0, 1, 0}), "not-text", "GIF", "", false, ""},
        {"gif87", QByteArray("GIF87a") + binary({1, 0, 1, 0}), "not-text", "GIF", "", false, ""},
        {"sqlite", QByteArray("SQLite format 3") + QByteArray(1, '\0') + QByteArray(100, '\0'), "not-text", "SQLite database", "", false, ""},
        {"ole2", binary({0xd0, 0xcf, 0x11, 0xe0, 0xa1, 0xb1, 0x1a, 0xe1}) + QByteArray(100, '\0'), "not-text", "OLE2 document (xls, doc)", "", false, ""},
        {"elf", binary({0x7f, 'E', 'L', 'F', 2, 1, 1, 0}) + QByteArray(50, '\0'), "not-text", "executable (ELF)", "", false, ""},
        {"mach_o_64", binary({0xcf, 0xfa, 0xed, 0xfe, 7, 0, 0, 1}) + QByteArray(20, '\0'), "not-text", "executable (Mach-O)", "", false, ""},
        {"mz", binary({'M', 'Z', 0x90, 0, 3, 0, 0, 0}) + QByteArray(60, '\0'), "not-text", "executable (Windows)", "", false, ""},
        {"mz_text", QByteArray("MZ 1\nMZ 2\n"), "network", "", "UTF-8", false, "LF"},
        {"bzh_text", QByteArray("BZh label\n1 2\n"), "network", "", "UTF-8", false, "LF"},
        {"pdf_like_comment", QByteArray("%PDF notes\n1 2\n"), "network", "", "UTF-8", false, "LF"},
        {"nul_binary", repeat(QByteArray("1 2\n") + binary({0, 1, 2, 3}), 10), "not-text", "binary data", "", false, ""},
        {"control_binary", repeat(binary({1, 2, 3, 4, 5, 6, 7, 8}), 40), "not-text", "binary data", "", false, ""},
        {"one_byte", QByteArray("x"), "network", "", "UTF-8", false, "none"},
        {"lone_ff", binary({0xff}), "network", "", "ISO-8859-1", false, "none"},
        {"bom_only_utf16", binary({0xff, 0xfe}), "network", "", "UTF-16LE", true, "none"},
        {"cut_utf8_tail", bigAs, "network", "", "UTF-8", false, "none", true},
    };
}

// ---------------------------------------------------------------------------------------------
// Text-level cases
// ---------------------------------------------------------------------------------------------

struct TextCase
{
    const char *name;
    QByteArray data;
    const char *fileName = "x.txt";
    const char *top = "";       ///< expected top candidate; "" for none (or the weak fallback)
    const char *kind = "network";
    int weak = -1;              ///< 0 or 1 to check, -1 not to
    const char *unsupportedName = nullptr;
    const char *note = nullptr; ///< must occur in the notes
    const char *delimiter = nullptr;
    int columns = -1;
    int labels = -1;
    const char *among = nullptr; ///< must be a candidate
};

QByteArray mat(const QList<QStringList> &rows, const QString &delimiter = QStringLiteral(" "))
{
    QStringList lines;
    for (const QStringList &r : rows)
        lines << r.join(delimiter);
    return (lines.join(QLatin1Char('\n')) + QLatin1Char('\n')).toUtf8();
}

QList<QStringList> sq4()
{
    return {{"0", "1", "0", "1"}, {"1", "0", "1", "0"}, {"0", "1", "0", "1"}, {"1", "0", "1", "0"}};
}

QByteArray tabs(int n, const QString &first)
{
    QStringList f;
    f << first;
    for (int i = 0; i < n; ++i)
        f << QStringLiteral("x");
    return (f.join(QLatin1Char('\t')) + QLatin1Char('\n')).toUtf8();
}

QList<TextCase> textCases()
{
    QList<TextCase> c;
    auto add = [&c](TextCase t) { c << t; };
    const QByteArray dot = QByteArrayLiteral("digraph G {\n 1 -> 2;\n}\n");

    add({"dot", dot, "x.txt", "graphviz"});
    add({"dot_strict_graph", QByteArrayLiteral("strict graph \"a b\" {\n}\n"), "x.txt", "graphviz"});
    add({"dot_no_space", QByteArrayLiteral("graph{1--2;}"), "x.txt", "graphviz"});
    add({"dot_no_name", QByteArrayLiteral("digraph\n{\n}\n"), "x.txt", "graphviz"});
    add({"dot_upper", QByteArrayLiteral("DiGraph X { }"), "x.txt", "graphviz"});
    add({"dot_comments", QByteArrayLiteral("// c\n/* block\n over lines */\n# hash\ndigraph G {}"), "x.txt", "graphviz"});
    add({"gml", QByteArrayLiteral("graph [\n node [ id 1 ]\n]\n"), "x.txt", "gml"});
    add({"gml_creator", QByteArrayLiteral("Creator \"me\"\nVersion 2\ngraph\n[\n]\n"), "x.txt", "gml"});
    add({"gml_comment", QByteArrayLiteral("# hi\ncomment \"x y\"\ngraph [ ]"), "x.txt", "gml"});
    add({"graph_brace_is_dot", QByteArrayLiteral("graph {\n}\n"), "x.txt", "graphviz"});
    add({"pajek", QByteArrayLiteral("*Vertices 2\n1 \"a\"\n"), "x.txt", "pajek"});
    add({"pajek_network", QByteArrayLiteral("% c\n*Network x\n*Vertices 2\n"), "x.txt", "pajek"});
    add({"pajek_lower", QByteArrayLiteral("*vertices 3\n"), "x.txt", "pajek"});
    add({"dl", QByteArrayLiteral("DL N=3\nDATA:\n0 1 0\n"), "x.txt", "ucinet"});
    add({"dl_lower", QByteArrayLiteral("dl n = 3\n"), "x.txt", "ucinet"});
    add({"dl_alone", QByteArrayLiteral("DL\nN=3\n"), "x.txt", "ucinet"});
    add({"dl_comma", QByteArrayLiteral("DL, N=3\n"), "x.txt", "ucinet"});
    {
        TextCase t{"dl_two_mode", QByteArrayLiteral("DL NR=3 NC=3\nFORMAT=FULLMATRIX\n"), "x.txt", "ucinet"};
        t.note = "two-mode";
        add(t);
    }
    {
        TextCase t{"dl_format_unsupported", QByteArrayLiteral("DL N=3\nFORMAT=NODELIST1\n"), "x.txt", "ucinet"};
        t.note = "NODELIST1";
        add(t);
    }
    {
        TextCase t{"dl_prefix_is_not_dl", QByteArrayLiteral("DLevel 1 2\n3 4\n"), "x.txt", "edgelist_simple"};
        t.weak = 0;
        add(t);
    }
    add({"graphml", QByteArrayLiteral("<?xml version=\"1.0\"?>\n<graphml xmlns=\"http://graphml.graphdrawing.org/xmlns\">\n</graphml>"), "x.txt", "graphml"});
    add({"graphml_doctype", QByteArrayLiteral("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<!-- c -->\n<!DOCTYPE graphml [ <!ENTITY a \"b\"> ]>\n<graphml/>"), "x.txt", "graphml"});
    add({"graphml_prefix", QByteArrayLiteral("<g:graphml xmlns:g=\"x\"/>"), "x.txt", "graphml"});
    add({"graphml_no_prolog", QByteArrayLiteral("<graphml></graphml>"), "x.txt", "graphml"});
    {
        TextCase t{"graphml_declared_latin1", QByteArrayLiteral("<?xml version=\"1.0\" encoding=\"ISO-8859-1\"?>\n<graphml/>"), "x.txt", "graphml"};
        t.note = "declaration says ISO-8859-1";
        add(t);
    }
    {
        TextCase t{"gexf", QByteArrayLiteral("<?xml version=\"1.0\"?><gexf version=\"1.2\"></gexf>"), "x.txt", "", "unsupported"};
        t.unsupportedName = "GEXF";
        add(t);
    }
    {
        TextCase t{"html", QByteArrayLiteral("<html><body></body></html>"), "x.txt", "", "unsupported"};
        t.unsupportedName = "XML document (<html>)";
        add(t);
    }
    {
        TextCase t{"xml_unclosed_comment", QByteArrayLiteral("<!-- never closed"), "x.txt", ""};
        t.weak = 1;
        add(t);
    }
    {
        TextCase t{"json_object", QByteArrayLiteral("{\"nodes\": [], \"links\": []}"), "x.txt", "", "unsupported"};
        t.unsupportedName = "JSON";
        add(t);
    }
    {
        TextCase t{"json_array", QByteArrayLiteral("[1, 2, 3]"), "x.txt", "", "unsupported"};
        t.unsupportedName = "JSON";
        add(t);
    }
    {
        TextCase t{"vna_node", QByteArrayLiteral("*Node data\nID age\n"), "x.txt", "", "unsupported"};
        t.unsupportedName = "VNA (NetDraw)";
        add(t);
    }
    {
        TextCase t{"vna_tie", QByteArrayLiteral("*Tie data\nfrom to\n"), "x.txt", "", "unsupported"};
        t.unsupportedName = "VNA (NetDraw)";
        add(t);
    }
    {
        TextCase t{"gdf", QByteArrayLiteral("nodedef>name VARCHAR\n1\n"), "x.txt", "", "unsupported"};
        t.unsupportedName = "GDF (GUESS)";
        add(t);
    }

    // GDELT
    const QByteArray gkg = tabs(26, QStringLiteral("20261211180000-1"));
    add({"gkg", gkg, "x.txt", "gdelt_gkg"});
    {
        TextCase t{"gkg_25_columns", tabs(24, QStringLiteral("20261211180000-1")), "x.txt", ""};
        t.weak = 1;
        add(t);
    }
    {
        TextCase t{"gkg_cut_line", tabs(12, QStringLiteral("20261211180000-1")).chopped(1) + QByteArray(70000, 'y'), "y.gkg.csv", "gdelt_gkg"};
        add(t);
    }
    {
        TextCase t{"gkg_10_style_date_only", tabs(10, QStringLiteral("20261211")), "x.txt", ""};
        t.weak = 1;
        add(t);
    }
    add({"events", tabs(60, QStringLiteral("1")).replace("x", "20261211"), "x.txt", "gdelt_events"});
    {
        TextCase t{"events_60_columns", tabs(59, QStringLiteral("1")), "x.txt", ""};
        t.weak = 1;
        add(t);
    }
    {
        TextCase t{"gkg_named_as_events", gkg, "a.export.CSV", "gdelt_gkg"};
        t.note = "the name suggests a GDELT events file; the content looks like GDELT GKG";
        add(t);
    }
    {
        QByteArray line = QByteArray("1\t20261211");
        for (int i = 0; i < 12; ++i)
            line += "\tx";
        TextCase t{"events_cut_line", line + QByteArray(70000, 'y'), "x.txt", "gdelt_events"};
        add(t);
    }
    {
        TextCase t{"events_name_without_content", QByteArrayLiteral("a\tb\tc\n"), "a.export.CSV", ""};
        t.weak = 1;
        t.note = "the name suggests a GDELT events file";
        add(t);
    }

    // The extension against the content
    {
        TextCase t{"graphml_named_csv", QByteArrayLiteral("<graphml/>"), "x.csv", "graphml"};
        t.note = "the extension suggests Adjacency";
        add(t);
    }
    {
        TextCase t{"pajek_named_graphml", QByteArrayLiteral("*Vertices 1\n"), "x.graphml", "pajek"};
        t.note = "the extension suggests GraphML";
        add(t);
    }
    add({"pajek_named_paj", QByteArrayLiteral("*Vertices 1\n"), "x.paj", "pajek"});
    {
        TextCase t{"only_comments", QByteArrayLiteral("# a\n% b\n// c\n"), "x.txt", ""};
        t.weak = 1;
        add(t);
    }
    {
        TextCase t{"only_blank_lines", QByteArrayLiteral("\n\n   \n"), "x.txt", ""};
        t.weak = 1;
        add(t);
    }

    // Delimited text
    {
        TextCase t{"matrix_space", mat(sq4()), "x.txt", "adjacency"};
        t.delimiter = " ";
        t.columns = 4;
        add(t);
    }
    {
        TextCase t{"matrix_comma", mat(sq4(), QStringLiteral(",")), "m.csv", "adjacency"};
        t.delimiter = ",";
        t.columns = 4;
        add(t);
    }
    {
        TextCase t{"matrix_semicolon", mat(sq4(), QStringLiteral(";")), "x.txt", "adjacency"};
        t.delimiter = ";";
        t.columns = 4;
        add(t);
    }
    {
        TextCase t{"matrix_tab", mat(sq4(), QStringLiteral("\t")), "x.txt", "adjacency"};
        t.delimiter = "tab";
        t.columns = 4;
        add(t);
    }
    {
        TextCase t{"matrix_comma_space", mat(sq4(), QStringLiteral(", ")), "x.txt", "adjacency"};
        t.delimiter = ",";
        t.columns = 4;
        add(t);
    }
    add({"matrix_crlf", QByteArray(mat(sq4())).replace("\n", "\r\n"), "x.txt", "adjacency"});
    {
        TextCase t{"matrix_labels", QByteArray("# a b c d\n") + mat(sq4()), "x.txt", "adjacency"};
        t.labels = 1;
        t.note = "4 node labels";
        add(t);
    }
    {
        TextCase t{"matrix_labels_comma", QByteArray("# a,b,c,d\n") + mat(sq4(), QStringLiteral(",")), "x.txt", "adjacency"};
        t.labels = 1;
        add(t);
    }
    {
        TextCase t{"matrix_note_is_not_labels", QByteArray("# just a note\n") + mat(sq4()), "x.txt", "adjacency"};
        t.labels = 0;
        add(t);
    }
    add({"matrix_valued", mat({{"0", "2.5", "0", "1"}, {"1", "0", "1.5", "0"}, {"0", "1", "0", "1"}, {"1", "0", "1", "0"}}), "x.txt", "adjacency"});
    add({"matrix_negative", mat({{"0", "-1", "0", "1"}, {"1", "0", "1", "0"}, {"0", "1", "0", "1"}, {"1", "0", "1", "0"}}), "x.txt", "adjacency"});
    add({"matrix_scientific", mat({{"0", "1e-3", "0", "1"}, {"1", "0", "1", "0"}, {"0", "1", "0", "1"}, {"1", "0", "1", "0"}}), "x.txt", "adjacency"});
    {
        TextCase t{"matrix_named_lst", mat(sq4()), "m.lst", "adjacency"};
        t.among = "edgelist_simple";
        add(t);
    }
    add({"twomode_5x3", mat({{"1", "0", "1"}, {"0", "1", "1"}, {"1", "1", "0"}, {"0", "0", "1"}, {"1", "0", "0"}}), "x.txt", "twomode"});
    add({"twomode_named_lst", mat({{"1", "0", "1"}, {"0", "1", "1"}, {"1", "1", "0"}, {"0", "0", "1"}, {"1", "0", "0"}}), "m.lst", "twomode"});
    add({"twomode_3x5", mat({{"1", "0", "1", "0", "1"}, {"0", "1", "1", "1", "0"}, {"1", "1", "0", "0", "0"}}), "x.txt", "twomode"});
    {
        TextCase t{"twomode_comma", mat({{"1", "0", "1", "0"}, {"0", "1", "1", "1"}, {"1", "1", "0", "0"}}, QStringLiteral(",")), "x.txt", "twomode"};
        t.delimiter = ",";
        add(t);
    }
    add({"weighted_numeric_ids", mat({{"1", "2", "0.5"}, {"2", "3", "1.5"}, {"3", "4", "2"}, {"4", "1", "3"}, {"1", "3", "1"}}), "x.txt", "edgelist_weighted"});
    add({"weighted_labels", mat({{"alice", "bob", "2.5"}, {"bob", "carol", "1"}, {"carol", "alice", "3"}}), "x.txt", "edgelist_weighted"});
    {
        TextCase t{"weighted_3x3_named_wlst", mat({{"0", "1", "1"}, {"1", "0", "1"}, {"1", "1", "0"}}), "w.wlst", "edgelist_weighted"};
        t.among = "adjacency";
        add(t);
    }
    {
        TextCase t{"matrix_3x3_named_adj", mat({{"0", "1", "1"}, {"1", "0", "1"}, {"1", "1", "0"}}), "a.adj", "adjacency"};
        t.among = "edgelist_weighted";
        add(t);
    }
    add({"simple_labels", mat({{"alice", "bob"}, {"bob", "carol"}, {"carol", "dave"}}), "x.txt", "edgelist_simple"});
    add({"simple_numeric", mat({{"1", "2"}, {"2", "3"}, {"3", "4"}, {"4", "5"}, {"5", "1"}}), "x.txt", "edgelist_simple"});
    add({"simple_ragged", mat({{"1", "2", "3"}, {"2", "1"}, {"3", "1", "2", "4"}, {"4", "3"}}), "x.txt", "edgelist_simple"});
    add({"simple_ragged_labels", QByteArrayLiteral("a b c d\nb a\nc a d\nd a c\n"), "x.txt", "edgelist_simple"});
    {
        TextCase t{"simple_2x2_named_lst", mat({{"1", "2"}, {"2", "1"}}), "x.lst", "edgelist_simple"};
        t.among = "adjacency";
        add(t);
    }
    {
        // Square by row count, one row longer: an adjacency matrix with a damaged row.
        TextCase t{"ragged_matrix", mat({{"0", "1", "0"}, {"1", "0", "1"}, {"0", "1", "0", "1"}}), "x.txt", "adjacency"};
        t.among = "edgelist_simple";
        add(t);
    }
    {
        TextCase t{"ragged_matrix_short_row", mat({{"0", "1", "0", "1"}, {"1", "0", "1", "0"}, {"0", "1", "0"}, {"1", "0", "1", "0"}}), "m.adj", "adjacency"};
        t.among = "edgelist_simple";
        add(t);
    }
    {
        TextCase t{"ragged_matrix_comma", mat({{"0", "1", "0", "1", "0", "1", "0", "1", "0", "1", "0", "1"}, {"1", "0", "1", "0", "1", "0", "1", "0", "1", "0", "1", "0"},
                                              {"0", "1", "0", "1", "0", "1", "0", "1", "0", "1", "0", "1"}, {"1", "0", "1", "0", "1", "0", "1", "0", "1", "0", "1", "0"},
                                              {"0", "1", "0", "1", "0", "1", "0", "1", "0", "1", "0", "1"}, {"1", "0", "1", "0", "1", "0", "1", "0", "1", "0", "1"},
                                              {"0", "1", "0", "1", "0", "1", "0", "1", "0", "1", "0", "1"}, {"1", "0", "1", "0", "1", "0", "1", "0", "1", "0", "1", "0"},
                                              {"0", "1", "0", "1", "0", "1", "0", "1", "0", "1", "0", "1"}, {"1", "0", "1", "0", "1", "0", "1", "0", "1", "0", "1", "0"},
                                              {"0", "1", "0", "1", "0", "1", "0", "1", "0", "1", "0", "1"}, {"1", "0", "1", "0", "1", "0", "1", "0", "1", "0", "1", "0"}},
                                             QStringLiteral(",")),
                      "m.csv", "adjacency"};
        t.among = "edgelist_simple";
        add(t);
    }
    // Not square: the rows stay a node followed by neighbours.
    add({"ragged_not_square", mat({{"0", "1", "0", "1", "0"}, {"1", "0", "1", "0", "1"}, {"0", "1", "0"}, {"1", "0", "1", "0", "1"}, {"1", "1", "0", "1", "0"}, {"0", "1", "1", "1", "0"}}), "x.txt", "edgelist_simple"});
    {
        TextCase t{"prose", QByteArrayLiteral("The quick brown fox jumps over the lazy dog.\nIt was the best of times, it was the worst of times.\nCall me Ishmael.\n"), "x.txt", ""};
        t.weak = 1;
        add(t);
    }
    {
        TextCase t{"table_with_header_row", QByteArrayLiteral("a,b,c\n1,2,3\n4,5,6\n"), "x.txt", ""};
        t.weak = 1;
        t.note = "header";
        add(t);
    }
    {
        // A square table with an empty cell: a matrix the Adjacency parser will refuse at that cell.
        TextCase t{"empty_field", QByteArrayLiteral("1,,3\n4,5,6\n7,8,9\n"), "x.txt", "adjacency"};
        t.weak = 0;
        t.note = "empty fields";
        add(t);
    }
    {
        TextCase t{"tab_matrix_empty_cell", QByteArrayLiteral("0\t1\t0\n1\t\t1\n0\t1\t0\n"), "x.txt", "adjacency"};
        t.weak = 0;
        t.note = "empty fields";
        add(t);
    }
    {
        // A comma at the end of some rows only (#302): still the 3 x 3 matrix, and the note says why it fails to load.
        TextCase t{"matrix_trailing_comma_some_rows", QByteArrayLiteral("0,1,0,\n1,0,1\n0,1,0,\n"), "x.txt", "adjacency"};
        t.weak = 0;
        t.note = "end with the delimiter";
        add(t);
    }
    {
        TextCase t{"matrix_after_reserved_word", QByteArray("graph\n") + mat(sq4()), "x.txt", ""};
        t.weak = 1;
        add(t);
    }
    {
        QList<QStringList> wide;
        for (int i = 0; i < 30; ++i)
        {
            QStringList row;
            for (int j = 0; j < 3000; ++j)
                row << (j == (i * 7) % 3000 ? QStringLiteral("1") : QStringLiteral("0"));
            wide << row;
        }
        TextCase t{"matrix_cut_by_sample", mat(wide), "x.txt", "adjacency"};
        t.among = "twomode";
        add(t);
    }
    {
        TextCase t{"single_column", QByteArrayLiteral("a\nb\nc\n"), "x.txt", ""};
        t.weak = 1;
        add(t);
    }
    return c;
}

// ---------------------------------------------------------------------------------------------
// Run-time variants of the manifest files
// ---------------------------------------------------------------------------------------------

struct Variant
{
    const char *name;
    QByteArray (*make)(const QByteArray &raw);
};

QByteArray eol(const QByteArray &raw, const char *to)
{
    QByteArray a = raw;
    a.replace("\r\n", "\n");
    a.replace("\n", to);
    return a;
}

const QList<Variant> &variants()
{
    static const QList<Variant> v = {
        {"utf8_bom", [](const QByteArray &r) { return binary({0xef, 0xbb, 0xbf}) + r; }},
        {"utf16le_bom", [](const QByteArray &r) { return utf16(QString::fromUtf8(r), false, true); }},
        {"utf16be_bom", [](const QByteArray &r) { return utf16(QString::fromUtf8(r), true, true); }},
        {"utf16le", [](const QByteArray &r) { return utf16(QString::fromUtf8(r), false, false); }},
        {"utf16be", [](const QByteArray &r) { return utf16(QString::fromUtf8(r), true, false); }},
        {"utf32le_bom", [](const QByteArray &r) { return utf32(QString::fromUtf8(r), false, true); }},
        {"utf32be_bom", [](const QByteArray &r) { return utf32(QString::fromUtf8(r), true, true); }},
        {"crlf", [](const QByteArray &r) { return eol(r, "\r\n"); }},
        {"cr", [](const QByteArray &r) { return eol(r, "\r"); }},
    };
    return v;
}

// ---------------------------------------------------------------------------------------------
// The kernel
// ---------------------------------------------------------------------------------------------

struct Manifest
{
    struct Row
    {
        QString file, expected;
        QStringList ambiguous;
    };
    QList<Row> rows;
};

bool readManifest(const QString &path, Manifest *m, QString *err)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
    {
        *err = QStringLiteral("cannot read manifest %1").arg(path);
        return false;
    }
    for (const QString &line : QString::fromUtf8(f.readAll()).split(QLatin1Char('\n')))
    {
        if (line.trimmed().isEmpty() || line.startsWith(QLatin1Char('#')))
            continue;
        const QStringList p = line.split(QLatin1Char('\t'));
        if (p.size() < 2)
        {
            *err = QStringLiteral("bad manifest line: %1").arg(line);
            return false;
        }
        m->rows.append({p.at(0), p.at(1), p.value(2).split(QLatin1Char(','), Qt::SkipEmptyParts)});
    }
    return true;
}

/// Compares two JSON values, reporting the path of every difference.
bool compareJson(const QString &path, const QJsonValue &e, const QJsonValue &a, QTextStream &err, int &reported)
{
    if (e.type() != a.type())
    {
        if (reported++ < 40)
            err << "MISMATCH " << path << " type differs\n";
        return false;
    }
    bool ok = true;
    if (e.isObject())
    {
        const QJsonObject eo = e.toObject(), ao = a.toObject();
        for (auto it = eo.begin(); it != eo.end(); ++it)
        {
            if (!ao.contains(it.key()))
            {
                if (reported++ < 40)
                    err << "MISMATCH " << path << "." << it.key() << " missing\n";
                ok = false;
            }
            else
                ok &= compareJson(path + "." + it.key(), it.value(), ao.value(it.key()), err, reported);
        }
        for (auto it = ao.begin(); it != ao.end(); ++it)
            if (!eo.contains(it.key()))
            {
                if (reported++ < 40)
                    err << "MISMATCH " << path << "." << it.key() << " unexpected\n";
                ok = false;
            }
    }
    else if (e.isArray())
    {
        const QJsonArray ea = e.toArray(), aa = a.toArray();
        if (ea.size() != aa.size())
        {
            if (reported++ < 40)
                err << "MISMATCH " << path << " size expected=" << ea.size() << " got=" << aa.size() << "\n";
            ok = false;
        }
        for (int i = 0; i < qMin(ea.size(), aa.size()); ++i)
            ok &= compareJson(path + "[" + QString::number(i) + "]", ea.at(i), aa.at(i), err, reported);
    }
    else if (e != a)
    {
        if (reported++ < 40)
            err << "MISMATCH " << path << " expected=" << QString::fromUtf8(QJsonDocument(QJsonArray{e}).toJson(QJsonDocument::Compact))
                << " got=" << QString::fromUtf8(QJsonDocument(QJsonArray{a}).toJson(QJsonDocument::Compact)) << "\n";
        ok = false;
    }
    return ok;
}

class Lcg
{
public:
    explicit Lcg(quint32 seed) : m_state(seed) {}
    quint32 next()
    {
        m_state = m_state * 1664525u + 1013904223u;
        return m_state >> 8;
    }

private:
    quint32 m_state;
};

} // namespace

int runKernelFormatDetectV12(const CliConfig &cfg)
{
    QTextStream err(stderr);
    Manifest manifest;
    QString error;
    if (!readManifest(cfg.inputPath, &manifest, &error))
    {
        err << "ERROR: " << error << "\n";
        return 2;
    }
    QString dataDir = cfg.detectDataDir;
    if (dataDir.isEmpty())
        dataDir = QFileInfo(cfg.inputPath).absoluteDir().filePath(QStringLiteral("../../../data"));

    int failures = 0;
    QJsonObject root;
    root["kernel"] = QStringLiteral("format_detect");
    root["schema"] = 12;

    // --- 1. The manifest files ------------------------------------------------------------
    QJsonArray entries;
    QStringList manifestFailed;
    QHash<QString, QByteArray> contents; // file name -> bytes, for the variants and the sweep
    for (const Manifest::Row &row : manifest.rows)
    {
        QFile f(QDir(dataDir).filePath(row.file));
        if (!f.open(QIODevice::ReadOnly))
        {
            err << "ERROR: cannot read " << f.fileName() << "\n";
            return 2;
        }
        const QByteArray raw = f.readAll();
        contents.insert(row.file, raw);
        const DetectionResult d = detectBytes(raw, row.file);
        QJsonObject e = describe(d);
        e["file"] = row.file;
        e["expected"] = row.expected;
        // The label must be top-1; for a file whose parsers also accept other formats, it must at
        // least be among the candidates.
        const bool ok = d.kind == DetectionResult::Network && !d.weak &&
                        (topId(d) == row.expected || (!row.ambiguous.isEmpty() && hasCandidate(d, row.expected)));
        e["ok"] = ok;
        if (!ok)
        {
            manifestFailed << row.file;
            err << "FAIL manifest " << row.file << ": expected " << row.expected << ", top " << topId(d) << "\n";
        }
        entries.append(e);
    }
    failures += manifestFailed.size();
    QJsonObject manifestObj;
    manifestObj["files"] = manifest.rows.size();
    manifestObj["failures"] = manifestFailed.size();
    manifestObj["entries"] = entries;
    root["manifest"] = manifestObj;

    // --- 2. Byte-level cases ----------------------------------------------------------------
    {
        QJsonArray results;
        int bad = 0;
        const QList<ByteCase> cases = byteCases();
        for (const ByteCase &c : cases)
        {
            const DetectionResult d = detectFormat(c.data.left(DetectSampleBytes), QString(), c.cut || c.data.size() > DetectSampleBytes);
            const bool ok = detectionKindName(d.kind) == QLatin1String(c.kind) && d.unsupportedName == c.unsupportedName &&
                            d.encoding == c.encoding && d.hasBom == c.bom && d.lineEnding == QLatin1String(c.lineEnding);
            if (!ok)
            {
                ++bad;
                err << "FAIL bytes " << c.name << ": kind " << detectionKindName(d.kind) << ", name '" << d.unsupportedName << "', encoding "
                    << d.encoding << ", bom " << d.hasBom << ", line ending " << d.lineEnding << "\n";
            }
            QJsonObject o = describe(d);
            o["case"] = QLatin1String(c.name);
            o["ok"] = ok;
            results.append(o);
        }
        // The sample-cut flag
        {
            const QByteArray big = repeat(QByteArray("1 2\n"), 40000);
            const DetectionResult cutResult = detectBytes(big, QString());
            const DetectionResult smallResult = detectBytes(QByteArray("1 2\n"), QString());
            if (!cutResult.sampleCut || smallResult.sampleCut)
            {
                ++bad;
                err << "FAIL bytes sample_cut flag\n";
            }
        }
        // A file that does not exist
        if (detectFormatFile(QDir(dataDir).filePath(QStringLiteral("no such file"))).kind != DetectionResult::Empty)
        {
            ++bad;
            err << "FAIL bytes missing file\n";
        }
        failures += bad;
        QJsonObject o;
        o["cases"] = cases.size() + 2;
        o["failures"] = bad;
        o["results"] = results;
        root["bytes"] = o;
    }

    // --- 3. Text-level cases ----------------------------------------------------------------
    {
        QJsonArray results;
        int bad = 0;
        const QList<TextCase> cases = textCases();
        for (const TextCase &c : cases)
        {
            const DetectionResult d = detectBytes(c.data, QString::fromLatin1(c.fileName));
            const QString top = topId(d);
            bool ok = detectionKindName(d.kind) == QLatin1String(c.kind);
            if (QLatin1String(c.top).size() > 0)
                ok &= top == QLatin1String(c.top);
            else if (QLatin1String(c.kind) == QLatin1String("network"))
                ok &= top.isEmpty() || top == QLatin1String("edgelist_simple"); // the weak fallback
            if (c.weak >= 0)
                ok &= d.weak == (c.weak == 1);
            if (c.unsupportedName)
                ok &= d.unsupportedName == QLatin1String(c.unsupportedName);
            if (c.note)
                ok &= d.notes.join(QStringLiteral("; ")).contains(QLatin1String(c.note));
            if (c.delimiter)
                ok &= (d.delimiter == QLatin1Char('\t') ? QStringLiteral("tab") : QString(d.delimiter)) == QLatin1String(c.delimiter);
            if (c.columns >= 0)
                ok &= d.columns == c.columns;
            if (c.labels >= 0)
                ok &= d.firstLineIsLabels == (c.labels == 1);
            if (c.among)
                ok &= hasCandidate(d, QLatin1String(c.among));
            if (!ok)
            {
                ++bad;
                err << "FAIL text " << c.name << ": kind " << detectionKindName(d.kind) << ", top '" << top << "', weak " << d.weak
                    << ", name '" << d.unsupportedName << "', notes '" << d.notes.join(QStringLiteral("; ")) << "'\n";
            }
            QJsonObject o = describe(d);
            o["case"] = QLatin1String(c.name);
            o["ok"] = ok;
            results.append(o);
        }
        failures += bad;
        QJsonObject o;
        o["cases"] = cases.size();
        o["failures"] = bad;
        o["results"] = results;
        root["text"] = o;
    }

    // --- 4. Variants of every manifest file ------------------------------------------------
    {
        QJsonObject summary;
        int total = 0, bad = 0;
        auto expectLabel = [&](const Manifest::Row &row, const QByteArray &bytes, const QString &name) {
            const DetectionResult d = detectBytes(bytes, name);
            ++total;
            const bool numeric = !row.ambiguous.isEmpty() || row.expected == QLatin1String("adjacency") || row.expected == QLatin1String("twomode") ||
                                 row.expected == QLatin1String("edgelist_simple") || row.expected == QLatin1String("edgelist_weighted");
            const bool ok = d.kind == DetectionResult::Network && (numeric ? hasCandidate(d, row.expected) : topId(d) == row.expected);
            if (!ok)
            {
                ++bad;
                err << "FAIL variant " << row.file << " as " << name << ": expected " << row.expected << ", got " << topId(d) << "\n";
            }
            return ok;
        };
        QHash<QString, int> perVariant, perVariantBad;
        for (const Manifest::Row &row : manifest.rows)
        {
            const QByteArray &raw = contents[row.file];
            const bool utf8Ok = QString::fromUtf8(raw).toUtf8() == raw;
            for (const Variant &v : variants())
            {
                if (!utf8Ok && QLatin1String(v.name).startsWith(QLatin1String("utf")) && QLatin1String(v.name) != QLatin1String("utf8_bom"))
                    continue;
                ++perVariant[QLatin1String(v.name)];
                if (!expectLabel(row, v.make(raw), row.file))
                    ++perVariantBad[QLatin1String(v.name)];
            }
            QStringList exts = {QStringLiteral(".csv"), QStringLiteral(".txt"), QStringLiteral(".xyz"), QString()};
            const bool matrixLike = row.expected == QLatin1String("adjacency") || row.expected == QLatin1String("twomode") ||
                                    row.expected == QLatin1String("edgelist_simple") || row.expected == QLatin1String("edgelist_weighted");
            if (matrixLike)
                exts << QStringLiteral(".adj") << QStringLiteral(".lst") << QStringLiteral(".wlst") << QStringLiteral(".2sm");
            for (const QString &ext : exts)
            {
                ++perVariant[QStringLiteral("extension")];
                if (!expectLabel(row, raw, QStringLiteral("renamed") + ext))
                    ++perVariantBad[QStringLiteral("extension")];
            }
        }
        QStringList names;
        for (auto it = perVariant.cbegin(); it != perVariant.cend(); ++it)
            names << it.key();
        names.sort();
        for (const QString &n : names)
        {
            QJsonObject o;
            o["cases"] = perVariant.value(n);
            o["failures"] = perVariantBad.value(n);
            summary[n] = o;
        }
        failures += bad;
        QJsonObject o;
        o["cases"] = total;
        o["failures"] = bad;
        o["by_variant"] = summary;
        root["variants"] = o;
    }

    // --- 5. Robustness: every prefix of every file, and random bytes --------------------------
    {
        int prefixes = 0, unstable = 0;
        QHash<QString, int> kinds;
        auto probe = [&](const QByteArray &bytes, const QString &name, bool cut) {
            const DetectionResult a = detectFormat(bytes, name, cut);
            const DetectionResult b = detectFormat(bytes, name, cut);
            if (QJsonDocument(describe(a)).toJson() != QJsonDocument(describe(b)).toJson())
                ++unstable;
            ++kinds[detectionKindName(a.kind)];
        };
        for (const Manifest::Row &row : manifest.rows)
        {
            const QByteArray &raw = contents[row.file];
            const int limit = qMin(raw.size(), DetectSampleBytes);
            for (int n = 0; n <= limit; n += (n < 256 ? 1 : 97))
            {
                probe(raw.left(n), row.file, n < raw.size());
                ++prefixes;
            }
        }
        const int prefixKinds = prefixes;
        Q_UNUSED(prefixKinds);
        Lcg rng(12345);
        const QByteArray alphabet = QByteArrayLiteral(" \t\n\r,;0123456789ab.-#*<>[]{}\"/%");
        int random = 0;
        for (int i = 0; i < 400; ++i)
        {
            QByteArray any, texty;
            const int length = 1 + int(rng.next() % 4096);
            for (int k = 0; k < length; ++k)
            {
                any.append(char(rng.next() & 0xff));
                texty.append(alphabet.at(int(rng.next() % quint32(alphabet.size()))));
            }
            probe(any, QString(), false);
            probe(texty, QStringLiteral("r.txt"), false);
            random += 2;
        }
        failures += unstable;
        QJsonObject k;
        QStringList names = kinds.keys();
        names.sort();
        for (const QString &n : names)
            k[n] = kinds.value(n);
        QJsonObject o;
        o["prefixes"] = prefixes;
        o["random_buffers"] = random;
        o["unstable"] = unstable;
        o["kinds"] = k;
        root["sweep"] = o;
    }

    printKV("FORMAT_DETECT_MANIFEST_FILES", int(manifest.rows.size()));
    printKV("FORMAT_DETECT_BYTE_CASES", root.value("bytes").toObject().value("cases").toInt());
    printKV("FORMAT_DETECT_TEXT_CASES", root.value("text").toObject().value("cases").toInt());
    printKV("FORMAT_DETECT_VARIANT_CASES", root.value("variants").toObject().value("cases").toInt());
    printKV("FORMAT_DETECT_SWEEP_PREFIXES", root.value("sweep").toObject().value("prefixes").toInt());
    printKV("FORMAT_DETECT_SWEEP_RANDOM", root.value("sweep").toObject().value("random_buffers").toInt());
    printKV("FORMAT_DETECT_FAILURES", failures);
    printKV("FORMAT_DETECT_OK", failures == 0 ? 1 : 0);

    int exitCode = failures == 0 ? 0 : 1;

    if (!cfg.dumpJsonPath.isEmpty())
    {
        QString werr;
        if (!writeJsonFile(cfg.dumpJsonPath, root, &werr))
        {
            err << "ERROR: " << werr << "\n";
            return 2;
        }
        err << "WROTE_JSON=" << cfg.dumpJsonPath << "\n";
    }
    if (!cfg.compareJsonPath.isEmpty())
    {
        QJsonObject expected;
        QString rerr;
        if (!readJsonFile(cfg.compareJsonPath, &expected, &rerr))
        {
            err << "ERROR: " << rerr << "\n";
            return 2;
        }
        int reported = 0;
        if (!compareJson(QStringLiteral("$"), expected, root, err, reported))
        {
            err << "MISMATCH: baseline differs\n";
            return 1;
        }
        err << "OK: baseline match\n";
    }
    return exitCode;
}

} // namespace cli
