/**
 * @file graphicsnote.cpp
 * @brief Implements GraphicsNote, the canvas item of a text note (#22).
 * @author Dimitris B. Kalamaras
 * @copyright
 *   Copyright (C) 2005-2026 by Dimitris B. Kalamaras.
 *   This file is part of SocNetV (Social Network Visualizer).
 * @license
 *   This program is free software: you can redistribute it and/or modify
 *   it under the terms of the GNU General Public License as published by
 *   the Free Software Foundation, version 3 or later.
 *   For more details, see <http://www.gnu.org/licenses/>.
 * @see https://socnetv.org
 */

#include "graphicsnote.h"

#include <QAction>
#include <QColor>
#include <QColorDialog>
#include <QFocusEvent>
#include <QFont>
#include <QGraphicsScene>
#include <QGraphicsSceneContextMenuEvent>
#include <QGraphicsSceneMouseEvent>
#include <QGraphicsView>
#include <QKeyEvent>
#include <QMenu>
#include <QTextCursor>

/**
 * Creates the item of a note. It is movable, selectable and shows plain text; double-clicking it edits the
 * text in place.
 *
 * @param id       the id of the note in the Graph
 * @param text     the text
 * @param pos      the position of the top-left corner, in canvas coordinates
 * @param fontSize the font size in points
 * @param color    the text color
 */
GraphicsNote::GraphicsNote(const int &id, const QString &text, const QPointF &pos, const int &fontSize, const QString &color)
    : QGraphicsTextItem(nullptr), m_id(id)
{
    setFlags(QGraphicsItem::ItemIsMovable | QGraphicsItem::ItemIsSelectable | QGraphicsItem::ItemSendsGeometryChanges |
             QGraphicsItem::ItemIsFocusable);
    setZValue(ZValueNote);
    setTextInteractionFlags(Qt::NoTextInteraction);
    setCursor(Qt::SizeAllCursor);
    apply(text, pos, fontSize, color);
}

/**
 * Sets what the item shows from the note of the Graph. Nothing is reported back by a signal. The text is
 * left alone while it is being edited.
 *
 * @param text     the text
 * @param pos      the position of the top-left corner, in canvas coordinates
 * @param fontSize the font size in points
 * @param color    the text color
 */
void GraphicsNote::apply(const QString &text, const QPointF &pos, const int &fontSize, const QString &color)
{
    m_applying = true;
    if (!m_editing && toPlainText() != text)
        setPlainText(text);
    if (this->pos() != pos)
        setPos(pos);
    QFont f = font();
    if (f.pointSize() != fontSize)
    {
        f.setPointSize(fontSize);
        setFont(f);
    }
    const QColor c(color);
    if (c.isValid() && defaultTextColor() != c)
        setDefaultTextColor(c);
    m_applying = false;
}

/**
 * Starts editing the text in place: the text can be typed into. Focus leaving the note, or Ctrl+Return,
 * keeps the change; Escape drops it; an empty text removes the note.
 */
void GraphicsNote::startEditing()
{
    if (m_editing)
        return;
    m_editing = true;
    m_textBeforeEditing = toPlainText();
    setFlag(QGraphicsItem::ItemIsMovable, false); // a drag must select text, not move the note
    setCursor(Qt::IBeamCursor);
    setTextInteractionFlags(Qt::TextEditorInteraction);
    setFocus(Qt::MouseFocusReason);
    QTextCursor cursor = textCursor();
    cursor.select(QTextCursor::Document);
    setTextCursor(cursor);
}

/**
 * Ends the in-place editing. With `commit`, a changed text is reported (an empty one asks for the note to be
 * deleted); without it, the text from before the editing is restored.
 *
 * @param commit true to keep the typed text, false to drop it
 */
void GraphicsNote::finishEditing(const bool &commit)
{
    if (!m_editing)
        return;
    m_editing = false;
    const QString typed = toPlainText();
    setTextInteractionFlags(Qt::NoTextInteraction);
    QTextCursor cursor = textCursor();
    cursor.clearSelection();
    setTextCursor(cursor);
    setFlag(QGraphicsItem::ItemIsMovable, true);
    setCursor(Qt::SizeAllCursor);
    if (!commit)
    {
        setPlainText(m_textBeforeEditing);
        return;
    }
    if (typed.trimmed().isEmpty())
    {
        setPlainText(m_textBeforeEditing);
        emit deleteRequested(m_id);
    }
    else if (typed != m_textBeforeEditing)
        emit textCommitted(m_id, typed);
}

/**
 * A double-click edits the text in place (it does not create a node, as a double-click on an empty
 * canvas does).
 */
void GraphicsNote::mouseDoubleClickEvent(QGraphicsSceneMouseEvent *event)
{
    if (!m_editing)
    {
        startEditing();
        event->accept();
        return;
    }
    QGraphicsTextItem::mouseDoubleClickEvent(event);
}

/**
 * The menu of a note: edit in place or in a dialog, larger or smaller text, color, delete. While the text is
 * being edited, the standard text menu (cut, copy, paste) is shown instead.
 */
void GraphicsNote::contextMenuEvent(QGraphicsSceneContextMenuEvent *event)
{
    if (m_editing)
    {
        QGraphicsTextItem::contextMenuEvent(event);
        return;
    }
    setSelected(true);
    QWidget *parent = scene() && !scene()->views().isEmpty() ? scene()->views().first() : nullptr;
    QMenu menu(parent);
    QAction *editHere = menu.addAction(tr("Edit text"));
    QAction *editDialog = menu.addAction(tr("Edit text in a dialog..."));
    menu.addSeparator();
    QAction *larger = menu.addAction(tr("Larger text"));
    QAction *smaller = menu.addAction(tr("Smaller text"));
    QAction *color = menu.addAction(tr("Text color..."));
    menu.addSeparator();
    QAction *remove = menu.addAction(tr("Delete note"));

    QAction *chosen = menu.exec(event->screenPos());
    if (chosen == editHere)
        startEditing();
    else if (chosen == editDialog)
        emit editDialogRequested(m_id);
    else if (chosen == larger)
        emit styleChanged(m_id, qMin(200, fontSize() + 2), colorName());
    else if (chosen == smaller)
        emit styleChanged(m_id, qMax(6, fontSize() - 2), colorName());
    else if (chosen == color)
    {
        const QColor picked = QColorDialog::getColor(defaultTextColor(), parent, tr("Text color"));
        if (picked.isValid())
            emit styleChanged(m_id, fontSize(), picked.name());
    }
    else if (chosen == remove)
        emit deleteRequested(m_id);
    event->accept();
}

/**
 * Keeps the typed text when the note loses focus. A pop-up (the text menu) taking focus is not leaving.
 */
void GraphicsNote::focusOutEvent(QFocusEvent *event)
{
    QGraphicsTextItem::focusOutEvent(event);
    if (m_editing && event->reason() != Qt::PopupFocusReason)
        finishEditing(true);
}

/**
 * While editing: Escape drops the change and Ctrl+Return keeps it. Otherwise Delete or Backspace on the selected
 * note deletes it.
 */
void GraphicsNote::keyPressEvent(QKeyEvent *event)
{
    if (m_editing)
    {
        if (event->key() == Qt::Key_Escape)
        {
            finishEditing(false);
            clearFocus();
            event->accept();
            return;
        }
        if ((event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) && (event->modifiers() & Qt::ControlModifier))
        {
            finishEditing(true);
            clearFocus();
            event->accept();
            return;
        }
        QGraphicsTextItem::keyPressEvent(event);
        return;
    }
    if (event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace)
    {
        emit deleteRequested(m_id);
        event->accept();
        return;
    }
    QGraphicsTextItem::keyPressEvent(event);
}

/**
 * Reports a move made on the canvas (a drag, or a move together with other selected items).
 */
QVariant GraphicsNote::itemChange(GraphicsItemChange change, const QVariant &value)
{
    if (change == ItemPositionHasChanged && !m_applying && scene())
        emit moved(m_id, pos());
    return QGraphicsTextItem::itemChange(change, value);
}
