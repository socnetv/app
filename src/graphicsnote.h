/**
 * @file graphicsnote.h
 * @brief Declares GraphicsNote, the canvas item of a text note (#22).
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

#ifndef GRAPHICSNOTE_H
#define GRAPHICSNOTE_H

#include <QGraphicsTextItem>
#include <QPointF>
#include <QFont>
#include <QColor>

static const int TypeNote = QGraphicsItem::UserType + 8;
static const int ZValueNote = 20; // above the guides (10), below the edges (50) and nodes (100)

/**
 * @brief A free-floating text on the canvas: movable, selectable, editable in place.
 *
 * The item only draws and edits. The note itself is a GraphNote of the Graph, which GraphicsWidget keeps in
 * step through apply(); every change made on the canvas is reported by a signal and reaches the Graph through
 * MainWindow, which sends it back, so the model stays the one source of truth.
 */
class GraphicsNote : public QGraphicsTextItem
{
    Q_OBJECT

public:
    GraphicsNote(const int &id, const QString &text, const QPointF &pos, const int &fontSize, const QString &color);

    enum { Type = TypeNote };
    int type() const override { return Type; }

    int id() const { return m_id; }
    int fontSize() const { return font().pointSize(); }
    QString colorName() const { return defaultTextColor().name(); }
    bool isEditing() const { return m_editing; }

    void apply(const QString &text, const QPointF &pos, const int &fontSize, const QString &color);
    void startEditing();

signals:
    void moved(const int &id, const QPointF &pos);
    void textCommitted(const int &id, const QString &text);
    void styleChanged(const int &id, const int &fontSize, const QString &color);
    void editDialogRequested(const int &id);
    void deleteRequested(const int &id);

protected:
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent *event) override;
    void contextMenuEvent(QGraphicsSceneContextMenuEvent *event) override;
    void focusOutEvent(QFocusEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    QVariant itemChange(GraphicsItemChange change, const QVariant &value) override;

private:
    void finishEditing(const bool &commit);

    int m_id;
    bool m_editing = false;
    bool m_applying = false; // apply() is running: do not report its own changes
    QString m_textBeforeEditing;
};

#endif // GRAPHICSNOTE_H
