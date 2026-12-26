/**
 * @file gml_tree.cpp
 * @brief Implements the GML text reader. Constraint: QtCore only, no parser state.
 * @copyright
 *   Copyright (C) 2005-2026 by Dimitris B. Kalamaras.
 *   This file is part of SocNetV (Social Network Visualizer).
 * @license
 *   GNU GPL v3 or later. See <http://www.gnu.org/licenses/>.
 */

#include "gml_tree.h"

#include <QRegularExpression>

namespace SocNetV::IO
{

namespace
{

struct Token
{
    enum Kind { Word, String, Open, Close, End } kind = End;
    QString text;
    int line = 0;
};

// Splits GML text into words, "strings", '[' and ']'. A '#' at the start of a line (also '%', '//' and
// '/*', as the other parsers treat them) makes the line a comment. A string may span lines.
class Lexer
{
public:
    explicit Lexer(const QString &text) : m_text(text) {}

    Token next()
    {
        skipSpaceAndComments();
        Token t;
        t.line = m_line;
        if (m_pos >= m_text.size())
            return t;
        const QChar c = m_text.at(m_pos);
        if (c == QLatin1Char('['))
        {
            ++m_pos;
            t.kind = Token::Open;
            return t;
        }
        if (c == QLatin1Char(']'))
        {
            ++m_pos;
            t.kind = Token::Close;
            return t;
        }
        if (c == QLatin1Char('"'))
        {
            ++m_pos;
            const int start = m_pos;
            while (m_pos < m_text.size() && m_text.at(m_pos) != QLatin1Char('"'))
            {
                if (m_text.at(m_pos) == QLatin1Char('\n'))
                    ++m_line;
                ++m_pos;
            }
            t.kind = Token::String;
            t.text = m_text.mid(start, m_pos - start);
            if (m_pos < m_text.size())
                ++m_pos; // the closing quote
            return t;
        }
        const int start = m_pos;
        while (m_pos < m_text.size())
        {
            const QChar d = m_text.at(m_pos);
            if (d.isSpace() || d == QLatin1Char('[') || d == QLatin1Char(']') || d == QLatin1Char('"'))
                break;
            ++m_pos;
        }
        t.kind = Token::Word;
        t.text = m_text.mid(start, m_pos - start);
        return t;
    }

private:
    void skipSpaceAndComments()
    {
        for (;;)
        {
            while (m_pos < m_text.size() && m_text.at(m_pos).isSpace())
            {
                if (m_text.at(m_pos) == QLatin1Char('\n'))
                {
                    ++m_line;
                    m_lineStart = true;
                }
                ++m_pos;
            }
            if (m_pos >= m_text.size())
                return;
            const QChar c = m_text.at(m_pos);
            const bool comment = m_lineStart && (c == QLatin1Char('#') || c == QLatin1Char('%') ||
                                                 m_text.mid(m_pos, 2) == QLatin1String("//") ||
                                                 m_text.mid(m_pos, 2) == QLatin1String("/*"));
            if (!comment)
            {
                m_lineStart = false;
                return;
            }
            while (m_pos < m_text.size() && m_text.at(m_pos) != QLatin1Char('\n'))
                ++m_pos;
        }
    }

    const QString &m_text;
    int m_pos = 0;
    int m_line = 1;
    bool m_lineStart = true;
};

// Reads pairs until the matching ']' (or the end of the text, at the top level).
bool readList(Lexer &lx, QList<GmlItem> *items, bool topLevel, QString *error, int depth)
{
    if (depth > 64)
    {
        *error = QStringLiteral("lists are nested too deeply");
        return false;
    }
    for (;;)
    {
        const Token key = lx.next();
        if (key.kind == Token::End)
        {
            if (!topLevel)
            {
                *error = QStringLiteral("a list opened with '[' is not closed");
                return false;
            }
            return true;
        }
        if (key.kind == Token::Close)
        {
            if (topLevel)
            {
                *error = QStringLiteral("line %1: ']' without a matching '['").arg(key.line);
                return false;
            }
            return true;
        }
        if (key.kind != Token::Word)
        {
            *error = QStringLiteral("line %1: a key was expected").arg(key.line);
            return false;
        }

        GmlItem item;
        item.key = key.text;
        item.line = key.line;
        const Token value = lx.next();
        if (value.kind == Token::Open)
        {
            item.isList = true;
            if (!readList(lx, &item.items, false, error, depth + 1))
                return false;
        }
        else if (value.kind == Token::Word || value.kind == Token::String)
        {
            item.text = value.text;
            item.quoted = value.kind == Token::String;
        }
        else
        {
            *error = QStringLiteral("line %1: the key '%2' has no value").arg(key.line).arg(key.text);
            return false;
        }
        items->append(item);
    }
}

} // namespace

const GmlItem *GmlItem::find(const QString &name) const
{
    for (const GmlItem &i : items)
        if (i.key.compare(name, Qt::CaseInsensitive) == 0)
            return &i;
    return nullptr;
}

bool GmlItem::isKey(const QString &name) const
{
    return key.compare(name, Qt::CaseInsensitive) == 0;
}

/**
 * Reads GML text into a tree of key/value pairs.
 *
 * GML is a list of `key value` pairs, where a value is a number, a "string", or a `[ ... ]` list of
 * pairs. Whitespace, including line breaks, only separates tokens, so the compact form
 * (`node [ id 1 label "a" ]`) and the expanded one read alike. A list the caller does not know is
 * read like any other and can simply be skipped.
 *
 * @param text  the decoded text of the file
 * @param root  receives a list item without a key, whose items are the top-level pairs
 * @param error receives the reason, with a line number where there is one, if the text is not GML
 * @return true on success
 */
bool readGmlTree(const QString &text, GmlItem *root, QString *error)
{
    root->items.clear();
    root->isList = true;
    Lexer lx(text);
    return readList(lx, &root->items, true, error, 0);
}

/**
 * Decodes a GML string: the entities &quot; &amp; &lt; &gt; and &#N; (decimal). A string without an
 * ampersand is returned as it is.
 *
 * @param s the text between the quotes
 * @return the decoded text
 */
QString gmlDecodeString(const QString &s)
{
    if (!s.contains(QLatin1Char('&')))
        return s;
    // &amp; goes last, so that "&amp;quot;" decodes to the text "&quot;".
    static const QRegularExpression numericEntity(QStringLiteral("&#(\\d+);"));
    QString decoded;
    int pos = 0;
    QRegularExpressionMatchIterator it = numericEntity.globalMatch(s);
    while (it.hasNext())
    {
        const QRegularExpressionMatch m = it.next();
        decoded += s.mid(pos, m.capturedStart() - pos);
        const uint code = m.captured(1).toUInt();
        decoded += (code > 0 && code <= 0x10FFFF) ? QString::fromUcs4(&code, 1) : m.captured(0);
        pos = m.capturedEnd();
    }
    decoded += s.mid(pos);
    decoded.replace(QStringLiteral("&quot;"), QStringLiteral("\""));
    decoded.replace(QStringLiteral("&lt;"), QStringLiteral("<"));
    decoded.replace(QStringLiteral("&gt;"), QStringLiteral(">"));
    decoded.replace(QStringLiteral("&amp;"), QStringLiteral("&"));
    return decoded;
}

} // namespace SocNetV::IO
