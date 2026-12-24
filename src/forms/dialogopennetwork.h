/**
 * @file dialogopennetwork.h
 * @brief Declares DialogOpenNetwork, the Open network dialog (WS8): format, encoding, per-format
 *        options and a preview of the file, on one page.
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
#include <QDialog>

#include "../graph/io/format_detect.h"
#include "../graph/io/open_options.h"
#include "../graph/io/open_preview.h"

class QButtonGroup;
class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QRadioButton;
class QStackedWidget;
class QTableWidget;

/**
 * @brief Asks how to open one network file: its format, text encoding and the options of that format,
 *        with a preview of the file as the parser will read it.
 *
 * Replaces, for File > Open, the preview dialog and the message boxes that followed it. The dialog
 * reads the first 64 KB of the file, detects its format and encoding (SocNetV::IO::detectFormat()),
 * preselects what it found and keeps the preview and the warnings in step with every change. It only
 * gathers choices; loading is done by the caller, with choices().
 *
 * A file detection takes for a GDELT file (events or GKG, also zipped) cannot be opened here: none of the
 * formats offered fits, and the dialog shows "Open with the GDELT options..." instead. The button closes the
 * dialog with gdeltRequested() true, and the caller hands the file to DialogGdeltImport.
 *
 * Open is disabled for a file detection finds binary (a PNG, a zip of something else) or empty, and for a
 * chosen format that detection rules out: the content is not weak, either the chosen or the detected
 * format is one with a signature (GraphML, GML, Pajek, GraphViz, UCINET, GDELT), and the chosen format is
 * not among the candidates (a GraphML file with Pajek chosen; a GDELT file, which none of the offered
 * formats fit). Among the delimited formats (adjacency, two-mode, the edge lists) detection only advises:
 * their shapes overlap, and any choice is allowed.
 * Open stays enabled for a recognised network format SocNetV cannot read (GEXF, ...), with a banner.
 *
 * Remembered between sessions, per format (QSettings): the delimiter, the labels checkbox and the
 * two-mode import mode. The encoding is not: it belongs to the file. What detection is certain of (a
 * delimiter, a labels comment line) wins over the remembered value.
 */
class DialogOpenNetwork : public QDialog
{
    Q_OBJECT
public:
    /**
     * @param filePath     the network file; it must be readable (an unreadable file shows an empty preview)
     * @param parent       the owner window
     * @param presetFormat a FileType the user already chose (an Import menu entry), or -1 to take the
     *                     detected one. A preset wins over detection, except that the two edge list
     *                     formats are one choice: a preset edge list takes the detected edge list
     *                     format if there is one. The banner still says if the content looks like
     *                     something else.
     * @param presetEncoding an encoding the user already chose (`--encoding`), or empty to take the
     *                     detected one. A preset encoding is locked: the combo is disabled.
     */
    explicit DialogOpenNetwork(const QString &filePath, QWidget *parent = nullptr, int presetFormat = -1,
                               const QString &presetEncoding = QString());

    /// What the user chose. Valid after the dialog is accepted.
    SocNetV::IO::OpenChoices choices() const;

    /**
     * @brief True if the user chose "Open with the GDELT options...": the dialog was closed (accepted)
     *        to hand the file to the Create from GDELT dialog, not to load it. choices() is not
     *        meaningful then; use gdeltFileType().
     */
    bool gdeltRequested() const { return m_gdeltRequested; }

    /// The detected GDELT format: FileType::GDELT_GKG or FileType::GDELT_EVENTS, or -1 if the file is
    /// not a GDELT file.
    int gdeltFileType() const;

    /// The formats offered, as FileType values, in combo order. For tests.
    QList<int> offeredFormats() const;

    /// The warning text now shown, one line per warning. For tests.
    QStringList shownWarnings() const;

public slots:
    void accept() override;

private slots:
    void gdeltHandOff();
    void formatChanged();
    void refresh();
    void delimiterChoiceChanged();

private:
    int currentFormat() const;
    bool formatMismatch(int fileType) const;
    QString currentDelimiter() const;
    int currentTwoMode() const;
    void rememberOptions() const;
    void loadRememberedOptions(int fileType);
    QStringList banners(int fileType) const;

    QString m_path;
    QByteArray m_sample;     ///< the first bytes of the file
    qint64 m_fileSize = 0;
    bool m_cut = false;      ///< the file is longer than the sample
    SocNetV::IO::DetectionResult m_detected;
    int m_detectedFormat = -1; ///< the top candidate, or -1 if detection is weak or finds no network
    SocNetV::IO::OpenPreview m_preview;
    bool m_encodingLockedNote = false; ///< the encoding was preset and the combo is disabled
    bool m_updating = false; ///< filling the widgets: no refresh

    QComboBox *m_formatCombo = nullptr;
    QLabel *m_detectedLabel = nullptr;
    QComboBox *m_encodingCombo = nullptr;
    QLabel *m_encodingLabel = nullptr;
    QStackedWidget *m_optionPages = nullptr;
    QCheckBox *m_labelsCheck = nullptr;
    QComboBox *m_adjDelimiterCombo = nullptr;
    QLineEdit *m_adjDelimiterEdit = nullptr;
    QComboBox *m_listDelimiterCombo = nullptr;
    QLineEdit *m_listDelimiterEdit = nullptr;
    QRadioButton *m_twoModeRadio[3] = {nullptr, nullptr, nullptr};
    QLabel *m_twoModeInfo = nullptr;
    QLabel *m_warningLabel = nullptr;
    QPushButton *m_gdeltButton = nullptr;
    bool m_gdeltRequested = false;
    QLabel *m_previewInfo = nullptr;
    QRadioButton *m_tableRadio = nullptr;
    QRadioButton *m_textRadio = nullptr;
    QStackedWidget *m_previewPages = nullptr;
    QTableWidget *m_table = nullptr;
    QPlainTextEdit *m_text = nullptr;
    QPushButton *m_openButton = nullptr;
};
