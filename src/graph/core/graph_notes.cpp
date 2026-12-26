/**
 * @file graph_notes.cpp
 * @brief Implements the text notes of a network: Graph::noteAdd() and friends (#22).
 * @author Dimitris B. Kalamaras
 * @copyright
 *   Copyright (C) 2005-2026 by Dimitris B. Kalamaras.
 *   This file is part of SocNetV (Social Network Visualizer).
 * @license
 *   GNU GPL v3 or later. See <http://www.gnu.org/licenses/>.
 * @see https://socnetv.org
 */

#include "graph.h"

#include <QColor>

// A note is kept in m_notes, apart from the vertices (m_graph): no count, measure, layout or report
// reads it. A change marks the network as unsaved (ModStatus::Notes) without invalidating any
// computed result.

namespace
{
// A text color as "#rrggbb"; anything QColor cannot read becomes black.
QString noteColor(const QString &color)
{
    const QColor c(color);
    return c.isValid() ? c.name() : QStringLiteral("#000000");
}

int noteFontSize(const int &size)
{
    return qBound(6, size, 200);
}
} // namespace

/**
 * Adds a text note to the network and tells the canvas to draw it.
 *
 * The note is not a vertex: it does not change the number of nodes or ties, any measure, or the layout.
 * Its id is unique within the network and is not reused until the network is cleared.
 *
 * @param text         the text, one or more lines
 * @param pos          the position of its top-left corner, in canvas coordinates
 * @param fontSize     the font size in points (6 to 200)
 * @param color        the text color; an unreadable value gives black
 * @param markModified true (default) to mark the network as unsaved; false while a file is being loaded
 * @return the id of the new note
 */
int Graph::noteAdd(const QString &text, const QPointF &pos, const int &fontSize, const QString &color,
                   const bool &markModified)
{
    GraphNote n;
    n.id = m_noteNextId++;
    n.text = text;
    n.pos = pos;
    n.fontSize = noteFontSize(fontSize);
    n.color = noteColor(color);
    m_notes.append(n);
    emit signalNoteDraw(n.id, n.text, n.pos, n.fontSize, n.color);
    if (markModified)
        setModStatus(ModStatus::Notes, false);
    return n.id;
}

/**
 * Finds a note.
 *
 * @param id the note id
 * @return the note, or nullptr if there is none with that id
 */
const GraphNote *Graph::noteById(const int &id) const
{
    for (const GraphNote &n : m_notes)
        if (n.id == id)
            return &n;
    return nullptr;
}

/**
 * Changes the text of a note and tells the canvas.
 *
 * @param id   the note id
 * @param text the new text
 * @return false if there is no such note
 */
bool Graph::noteSetText(const int &id, const QString &text)
{
    for (GraphNote &n : m_notes)
        if (n.id == id)
        {
            n.text = text;
            emit signalNoteUpdate(n.id, n.text, n.pos, n.fontSize, n.color);
            setModStatus(ModStatus::Notes, false);
            return true;
        }
    return false;
}

/**
 * Moves a note and tells the canvas (which ignores the signal if the item is already there).
 *
 * @param id  the note id
 * @param pos the new position of its top-left corner, in canvas coordinates
 * @return false if there is no such note
 */
bool Graph::noteSetPos(const int &id, const QPointF &pos)
{
    for (GraphNote &n : m_notes)
        if (n.id == id)
        {
            n.pos = pos;
            emit signalNoteUpdate(n.id, n.text, n.pos, n.fontSize, n.color);
            setModStatus(ModStatus::Notes, false);
            return true;
        }
    return false;
}

/**
 * Changes the font size and the color of a note and tells the canvas.
 *
 * @param id       the note id
 * @param fontSize the font size in points (6 to 200)
 * @param color    the text color; an unreadable value gives black
 * @return false if there is no such note
 */
bool Graph::noteSetStyle(const int &id, const int &fontSize, const QString &color)
{
    for (GraphNote &n : m_notes)
        if (n.id == id)
        {
            n.fontSize = noteFontSize(fontSize);
            n.color = noteColor(color);
            emit signalNoteUpdate(n.id, n.text, n.pos, n.fontSize, n.color);
            setModStatus(ModStatus::Notes, false);
            return true;
        }
    return false;
}

/**
 * Removes a note and tells the canvas.
 *
 * @param id the note id
 * @return false if there is no such note
 */
bool Graph::noteRemove(const int &id)
{
    for (qsizetype i = 0; i < m_notes.size(); ++i)
        if (m_notes.at(i).id == id)
        {
            m_notes.removeAt(i);
            emit signalNoteRemove(id);
            setModStatus(ModStatus::Notes, false);
            return true;
        }
    return false;
}

/**
 * Removes every note and tells the canvas. The network is marked as unsaved if there was one.
 */
void Graph::notesClear()
{
    if (m_notes.isEmpty())
        return;
    const QList<GraphNote> old = m_notes;
    m_notes.clear();
    for (const GraphNote &n : old)
        emit signalNoteRemove(n.id);
    setModStatus(ModStatus::Notes, false);
}
