/**
 * @file mainwindow_edit_note.cpp
 * @brief Implements the MainWindow side of the text notes of a network: add, edit, move, restyle, delete (#22).
 * @author Dimitris B. Kalamaras
 * @copyright
 *   Copyright (C) 2005-2026 by Dimitris B. Kalamaras.
 *   This file is part of SocNetV (Social Network Visualizer).
 * @license
 *   GNU GPL v3 or later. See <http://www.gnu.org/licenses/>.
 * @see https://socnetv.org
 */

#include "mainwindow.h"
#include "graph.h"
#include "graphicswidget.h"

#include <QInputDialog>

// A note is a GraphNote of the Graph. The canvas draws it (GraphicsNote) and reports what the user does to it;
// these slots pass that to the Graph, which tells the canvas the result. A note is not a node: nothing here
// touches the vertices, the ties or any computed result.

/**
 * @brief Adds a text note in the middle of the visible canvas, after asking for its text in a dialog.
 *
 * Called from Edit > Add Text Note.
 */
void MainWindow::slotEditNoteAdd()
{
    const QPointF center = graphicsWidget->mapToScene(graphicsWidget->viewport()->rect().center());
    slotEditNoteAddAt(center);
}

/**
 * @brief Adds a text note at a canvas position, after asking for its text in a dialog.
 *
 * Does nothing if the dialog is cancelled or the text is empty. Called from Edit > Add Text Note
 * (the middle of the visible canvas) and from the canvas menu (the position of the right-click).
 *
 * @param pos the position of the top-left corner of the text, in canvas coordinates
 */
void MainWindow::slotEditNoteAddAt(const QPointF &pos)
{
    bool ok = false;
    const QString text = QInputDialog::getMultiLineText(this, tr("Add Text Note"),
                                                        tr("Text of the note (one or more lines):"), QString(), &ok);
    if (!ok || text.trimmed().isEmpty())
        return;
    activeGraph->noteAdd(text, pos);
    statusMessage(tr("Text note added. Drag it to move it; double-click it to edit; right-click it for more."));
}

/**
 * @brief Edits the text of a note in a dialog (the other way is to double-click the note and type in place).
 *
 * An empty text is refused, so that a note is never lost by a stray click; delete it from its menu.
 *
 * @param id the note id
 */
void MainWindow::slotEditNoteEditDialog(const int &id)
{
    const GraphNote *note = activeGraph->noteById(id);
    if (!note)
        return;
    bool ok = false;
    const QString text = QInputDialog::getMultiLineText(this, tr("Edit Text Note"),
                                                        tr("Text of the note (one or more lines):"), note->text, &ok);
    if (!ok)
        return;
    if (text.trimmed().isEmpty())
    {
        statusMessage(tr("A note needs some text. To remove it, choose Delete note from its menu."));
        return;
    }
    activeGraph->noteSetText(id, text);
}

/**
 * @brief The user moved a note on the canvas: records its new position in the Graph.
 *
 * @param id  the note id
 * @param pos the new position of the top-left corner, in canvas coordinates
 */
void MainWindow::slotEditNoteMoved(const int &id, const QPointF &pos)
{
    activeGraph->noteSetPos(id, pos);
}

/**
 * @brief The user finished editing the text of a note in place: records it in the Graph.
 *
 * @param id   the note id
 * @param text the new text
 */
void MainWindow::slotEditNoteTextEdited(const int &id, const QString &text)
{
    activeGraph->noteSetText(id, text);
}

/**
 * @brief The user changed the size or the color of a note: records it in the Graph.
 *
 * @param id       the note id
 * @param fontSize the new font size in points
 * @param color    the new text color
 */
void MainWindow::slotEditNoteStyleChanged(const int &id, const int &fontSize, const QString &color)
{
    activeGraph->noteSetStyle(id, fontSize, color);
}

/**
 * @brief Deletes a note, on the user's request from its menu, the Delete key, or an emptied text.
 *
 * @param id the note id
 */
void MainWindow::slotEditNoteDelete(const int &id)
{
    if (activeGraph->noteRemove(id))
        statusMessage(tr("Text note deleted."));
}

/**
 * @brief Tells the user that the text notes were left out of a saved file, because its format cannot hold them.
 *
 * Only GraphML files hold text notes. The notes stay on the canvas; save in GraphML to keep them.
 *
 * @param count    how many notes were left out
 * @param fileType the format of the file that was saved
 */
void MainWindow::slotNotesNotSaved(const int &count, const int &fileType)
{
    Q_UNUSED(fileType);
    slotHelpMessageToUserInfo(
        tr("The file was saved, but its format cannot hold text notes: %n text note(s) were left out of it.\n\n"
           "Notes are saved only in GraphML files. Use Network > Save, or Save As, to keep them.", "", count));
}
