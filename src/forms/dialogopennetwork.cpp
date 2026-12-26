/**
 * @file dialogopennetwork.cpp
 * @brief Implements DialogOpenNetwork, the Open network dialog (WS8).
 * @author Dimitris B. Kalamaras
 * @copyright
 *   Copyright (C) 2005-2026 by Dimitris B. Kalamaras.
 *   This file is part of SocNetV (Social Network Visualizer).
 * @license
 *   GNU GPL v3 or later. See <http://www.gnu.org/licenses/>.
 * @see https://socnetv.org
 */

#include "dialogopennetwork.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QStackedWidget>
#include <QTableWidget>
#include <QVBoxLayout>

#include "../global.h"
#include "../graph/io/format_registry.h"
#include "../graph/io/text_decode.h"

SOCNETV_USE_NAMESPACE
using namespace SocNetV::IO;

namespace
{
// Pages of the options stack.
enum Page { PageNone = 0, PageAdjacency = 1, PageList = 2, PageTwoMode = 3 };

int pageFor(int fileType)
{
    switch (fileType)
    {
    case FileType::ADJACENCY:
        return PageAdjacency;
    case FileType::EDGELIST_SIMPLE:
    case FileType::EDGELIST_WEIGHTED:
        return PageList;
    case FileType::TWOMODE:
        return PageTwoMode;
    default:
        return PageNone;
    }
}

// Fills a column delimiter list: space or tab, tab, comma, semicolon, pipe and a custom text. Its tool tip
// explains the two whitespace entries and the trailing delimiter pitfall (#302, #315).
void fillDelimiterCombo(QComboBox *combo)
{
    const QString help = QObject::tr("How the columns of a row are separated.\n"
                                     "Space or tab: any run of spaces or tabs separates two columns, so a cell cannot be empty.\n"
                                     "Tab: each tab starts a column, and an empty cell is kept.\n"
                                     "A delimiter at the start or the end of a row adds an empty column: "
                                     "every row must have one, or none.");
    combo->setToolTip(help);
    combo->setWhatsThis(help);
    // "Space or tab" splits on runs of whitespace; "Tab" splits on each tab and keeps empty fields (#315).
    combo->addItem(QObject::tr("Space or tab"), QStringLiteral(" "));
    combo->addItem(QObject::tr("Tab"), QStringLiteral("\t"));
    combo->addItem(QObject::tr("Comma"), QStringLiteral(","));
    combo->addItem(QObject::tr("Semicolon"), QStringLiteral(";"));
    combo->addItem(QObject::tr("Pipe"), QStringLiteral("|"));
    combo->addItem(QObject::tr("Custom..."), QString());
}

// Selects the entry for a delimiter, or "Custom..." with the text in the edit.
void setDelimiter(QComboBox *combo, QLineEdit *edit, const QString &delimiter)
{
    const QString d = delimiter.isEmpty() ? QStringLiteral(" ") : delimiter;
    for (int i = 0; i < combo->count() - 1; ++i)
    {
        if (combo->itemData(i).toString() == d)
        {
            combo->setCurrentIndex(i);
            edit->clear();
            edit->setEnabled(false);
            return;
        }
    }
    combo->setCurrentIndex(combo->count() - 1);
    edit->setText(d);
    edit->setEnabled(true);
}

QString delimiterOf(const QComboBox *combo, const QLineEdit *edit)
{
    const QString d = combo->currentData().toString();
    return d.isEmpty() ? edit->text() : d;
}

QString humanSize(qint64 bytes)
{
    return QLocale().formattedDataSize(bytes);
}
} // namespace

DialogOpenNetwork::DialogOpenNetwork(const QString &filePath, QWidget *parent, int presetFormat, const QString &presetEncoding)
    : QDialog(parent), m_path(filePath)
{
    setWindowTitle(tr("Open network"));

    // The first bytes of the file, and what detection makes of them.
    QFile file(m_path);
    if (file.open(QIODevice::ReadOnly))
    {
        m_fileSize = file.size();
        m_sample = file.read(DetectSampleBytes);
        m_cut = m_fileSize > m_sample.size();
    }
    m_detected = detectFormat(m_sample, QFileInfo(m_path).fileName(), m_cut);
    if (m_detected.kind == DetectionResult::Network && !m_detected.weak && !m_detected.candidates.isEmpty())
        m_detectedFormat = m_detected.candidates.first().fileType;

    // ---- widgets ----
    const QFileInfo info(m_path);
    auto *fileName = new QLabel(QStringLiteral("<b>%1</b> &nbsp; %2<br><small>%3</small>")
                                    .arg(info.fileName().toHtmlEscaped(), humanSize(m_fileSize),
                                         info.absolutePath().toHtmlEscaped()));
    fileName->setTextFormat(Qt::RichText);
    fileName->setTextInteractionFlags(Qt::TextSelectableByMouse);

    m_formatCombo = new QComboBox;
    for (int type : importDialogFormats())
        m_formatCombo->addItem(fileFormatInfo(type)->filterName, type);
    m_detectedLabel = new QLabel;

    m_encodingCombo = new QComboBox;
    m_encodingCombo->addItems(availableTextEncodings());
    m_encodingLabel = new QLabel;

    // Options: one page per kind of format.
    m_optionPages = new QStackedWidget;
    auto *noOptions = new QLabel(tr("No options. The file declares its own structure; only the encoding applies."));
    noOptions->setWordWrap(true);
    m_optionPages->addWidget(noOptions);

    auto *adjacencyPage = new QWidget;
    m_labelsCheck = new QCheckBox(tr("The first line is a # comment that holds the node labels"));
    m_adjDelimiterCombo = new QComboBox;
    fillDelimiterCombo(m_adjDelimiterCombo);
    m_adjDelimiterEdit = new QLineEdit;
    m_adjDelimiterEdit->setMaximumWidth(120);
    auto *adjacencyDelimiterRow = new QHBoxLayout;
    adjacencyDelimiterRow->addWidget(new QLabel(tr("Column delimiter")));
    adjacencyDelimiterRow->addWidget(m_adjDelimiterCombo);
    adjacencyDelimiterRow->addWidget(new QLabel(tr("Custom")));
    adjacencyDelimiterRow->addWidget(m_adjDelimiterEdit);
    adjacencyDelimiterRow->addStretch();
    auto *adjacencyLayout = new QVBoxLayout(adjacencyPage);
    adjacencyLayout->setContentsMargins(0, 0, 0, 0);
    adjacencyLayout->addWidget(m_labelsCheck);
    adjacencyLayout->addLayout(adjacencyDelimiterRow);
    m_optionPages->addWidget(adjacencyPage);

    auto *listPage = new QWidget;
    m_listDelimiterCombo = new QComboBox;
    fillDelimiterCombo(m_listDelimiterCombo);
    m_listDelimiterEdit = new QLineEdit;
    m_listDelimiterEdit->setMaximumWidth(120);
    auto *listLayout = new QHBoxLayout(listPage);
    listLayout->setContentsMargins(0, 0, 0, 0);
    listLayout->addWidget(new QLabel(tr("Column delimiter")));
    listLayout->addWidget(m_listDelimiterCombo);
    listLayout->addWidget(new QLabel(tr("Custom")));
    listLayout->addWidget(m_listDelimiterEdit);
    listLayout->addStretch();
    m_optionPages->addWidget(listPage);

    auto *twoModePage = new QWidget;
    m_twoModeInfo = new QLabel;
    m_twoModeRadio[0] = new QRadioButton(tr("Bipartite graph (recommended): both sets of nodes, a tie for each membership"));
    m_twoModeRadio[1] = new QRadioButton(tr("Person network: the rows only, tied when they share a column"));
    m_twoModeRadio[2] = new QRadioButton(tr("Event network: the columns only, tied when they share a row"));
    m_twoModeRadio[0]->setChecked(true);
    auto *twoModeLayout = new QVBoxLayout(twoModePage);
    twoModeLayout->setContentsMargins(0, 0, 0, 0);
    twoModeLayout->addWidget(m_twoModeInfo);
    for (QRadioButton *r : m_twoModeRadio)
        twoModeLayout->addWidget(r);
    m_optionPages->addWidget(twoModePage);

    auto *optionsBox = new QGroupBox(tr("Options"));
    auto *optionsLayout = new QVBoxLayout(optionsBox);
    optionsLayout->addWidget(m_optionPages);

    m_warningLabel = new QLabel;
    m_warningLabel->setWordWrap(true);
    m_warningLabel->setTextFormat(Qt::RichText);

    m_gdeltButton = new QPushButton(tr("Open with the GDELT options..."));
    m_gdeltButton->setToolTip(tr("Build the network with the options of Network > Create from GDELT..., from this file"));
    m_gdeltButton->setVisible(false);
    connect(m_gdeltButton, &QPushButton::clicked, this, &DialogOpenNetwork::gdeltHandOff);

    m_previewInfo = new QLabel;
    m_tableRadio = new QRadioButton(tr("Table"));
    m_textRadio = new QRadioButton(tr("Text"));
    auto *previewButtons = new QButtonGroup(this);
    previewButtons->addButton(m_tableRadio);
    previewButtons->addButton(m_textRadio);
    auto *previewHeader = new QHBoxLayout;
    previewHeader->addWidget(m_previewInfo, 1);
    previewHeader->addWidget(m_tableRadio);
    previewHeader->addWidget(m_textRadio);

    m_table = new QTableWidget;
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setAlternatingRowColors(true);
    m_text = new QPlainTextEdit;
    m_text->setReadOnly(true);
    m_text->setLineWrapMode(QPlainTextEdit::NoWrap);
    m_text->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_previewPages = new QStackedWidget;
    m_previewPages->addWidget(m_table);
    m_previewPages->addWidget(m_text);
    m_previewPages->setMinimumHeight(200);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel);
    m_openButton = buttons->addButton(tr("Open"), QDialogButtonBox::AcceptRole);
    m_openButton->setDefault(true);
    connect(buttons, &QDialogButtonBox::accepted, this, &DialogOpenNetwork::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &DialogOpenNetwork::reject);

    // ---- layout ----
    auto *top = new QGridLayout;
    top->addWidget(new QLabel(tr("Format")), 0, 0);
    top->addWidget(m_formatCombo, 0, 1);
    top->addWidget(m_detectedLabel, 0, 2);
    top->addWidget(new QLabel(tr("Encoding")), 1, 0);
    top->addWidget(m_encodingCombo, 1, 1);
    top->addWidget(m_encodingLabel, 1, 2);
    top->setColumnStretch(2, 1);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(fileName);
    layout->addLayout(top);
    layout->addWidget(optionsBox);
    layout->addWidget(m_warningLabel);
    layout->addWidget(m_gdeltButton, 0, Qt::AlignLeft);
    layout->addLayout(previewHeader);
    layout->addWidget(m_previewPages, 1);
    layout->addWidget(buttons);
    resize(760, 640);

    // ---- initial state, from detection ----
    m_updating = true;
    const auto isEdgeList = [](int t) { return t == FileType::EDGELIST_SIMPLE || t == FileType::EDGELIST_WEIGHTED; };
    int format = m_detectedFormat;
    if (presetFormat >= 0 && m_formatCombo->findData(presetFormat) >= 0)
        format = (isEdgeList(presetFormat) && isEdgeList(m_detectedFormat)) ? m_detectedFormat : presetFormat;
    if (format < 0)
        format = unambiguousFormatForFileName(m_path);
    if (format < 0 || m_formatCombo->findData(format) < 0)
        format = defaultFormatForFileName(m_path);
    if (format < 0 || m_formatCombo->findData(format) < 0)
        format = FileType::GRAPHML;
    m_formatCombo->setCurrentIndex(qMax(0, m_formatCombo->findData(format)));

    QString encoding = isKnownTextEncoding(m_detected.encoding) ? m_detected.encoding : QStringLiteral("UTF-8");
    const bool encodingLocked = isKnownTextEncoding(presetEncoding);
    if (encodingLocked)
        encoding = presetEncoding;
    if (m_encodingCombo->findText(encoding) < 0)
        m_encodingCombo->addItem(encoding);
    m_encodingCombo->setCurrentIndex(m_encodingCombo->findText(encoding));
    m_encodingCombo->setEnabled(!encodingLocked);
    m_encodingLockedNote = encodingLocked;

    loadRememberedOptions(currentFormat());
    m_updating = false;

    connect(m_formatCombo, &QComboBox::currentIndexChanged, this, &DialogOpenNetwork::formatChanged);
    connect(m_encodingCombo, &QComboBox::currentIndexChanged, this, &DialogOpenNetwork::refresh);
    connect(m_labelsCheck, &QCheckBox::toggled, this, &DialogOpenNetwork::refresh);
    connect(m_adjDelimiterCombo, &QComboBox::currentIndexChanged, this, &DialogOpenNetwork::delimiterChoiceChanged);
    connect(m_listDelimiterCombo, &QComboBox::currentIndexChanged, this, &DialogOpenNetwork::delimiterChoiceChanged);
    connect(m_adjDelimiterEdit, &QLineEdit::textChanged, this, &DialogOpenNetwork::refresh);
    connect(m_listDelimiterEdit, &QLineEdit::textChanged, this, &DialogOpenNetwork::refresh);
    connect(m_tableRadio, &QRadioButton::toggled, this, &DialogOpenNetwork::refresh);

    refresh();
}

int DialogOpenNetwork::currentFormat() const
{
    return m_formatCombo->currentData().toInt();
}

QString DialogOpenNetwork::currentDelimiter() const
{
    switch (pageFor(currentFormat()))
    {
    case PageAdjacency:
        return delimiterOf(m_adjDelimiterCombo, m_adjDelimiterEdit);
    case PageList:
        return delimiterOf(m_listDelimiterCombo, m_listDelimiterEdit);
    default:
        return QString();
    }
}

int DialogOpenNetwork::currentTwoMode() const
{
    for (int i = 0; i < 3; ++i)
        if (m_twoModeRadio[i]->isChecked())
            return i + 1;
    return 1;
}

QList<int> DialogOpenNetwork::offeredFormats() const
{
    QList<int> types;
    for (int i = 0; i < m_formatCombo->count(); ++i)
        types << m_formatCombo->itemData(i).toInt();
    return types;
}

QStringList DialogOpenNetwork::shownWarnings() const
{
    return m_warningLabel->text().isEmpty() ? QStringList() : m_warningLabel->text().split(QStringLiteral("<br>"));
}

SocNetV::IO::OpenChoices DialogOpenNetwork::choices() const
{
    OpenChoices c;
    c.codecName = m_encodingCombo->currentText();
    c.fileFormat = currentFormat();
    c.delimiter = currentDelimiter();
    c.hasLabels = c.fileFormat == FileType::ADJACENCY && m_labelsCheck->isChecked();
    c.twoMode = c.fileFormat == FileType::TWOMODE ? currentTwoMode() : 0;
    return c;
}

void DialogOpenNetwork::loadRememberedOptions(int fileType)
{
    const FormatInfo *info = fileFormatInfo(fileType);
    if (!info)
        return;
    QSettings s;
    const QString key = QStringLiteral("openNetwork/%1/").arg(info->id);

    // What detection is certain of beats what was remembered.
    QString delimiter = s.value(key + QStringLiteral("delimiter"), QStringLiteral(" ")).toString();
    if (m_detected.delimiterCertain && !m_detected.delimiter.isNull())
        delimiter = (m_detected.delimiter.isSpace() && m_detected.delimiter != QLatin1Char('\t')) ? QStringLiteral(" ") : QString(m_detected.delimiter);
    setDelimiter(m_adjDelimiterCombo, m_adjDelimiterEdit, delimiter);
    setDelimiter(m_listDelimiterCombo, m_listDelimiterEdit, delimiter);

    bool labels = s.value(key + QStringLiteral("labels"), false).toBool();
    if (m_detected.firstLineIsLabels)
        labels = true;
    m_labelsCheck->setChecked(fileType == FileType::ADJACENCY && labels);

    const int mode = qBound(1, s.value(key + QStringLiteral("twoMode"), 1).toInt(), 3);
    m_twoModeRadio[mode - 1]->setChecked(true);
}

void DialogOpenNetwork::rememberOptions() const
{
    const FormatInfo *info = fileFormatInfo(currentFormat());
    if (!info)
        return;
    QSettings s;
    const QString key = QStringLiteral("openNetwork/%1/").arg(info->id);
    switch (pageFor(info->fileType))
    {
    case PageAdjacency:
        s.setValue(key + QStringLiteral("delimiter"), currentDelimiter());
        s.setValue(key + QStringLiteral("labels"), m_labelsCheck->isChecked());
        break;
    case PageList:
        s.setValue(key + QStringLiteral("delimiter"), currentDelimiter());
        break;
    case PageTwoMode:
        s.setValue(key + QStringLiteral("twoMode"), currentTwoMode());
        break;
    default:
        break;
    }
}

int DialogOpenNetwork::gdeltFileType() const
{
    return (m_detectedFormat == FileType::GDELT_GKG || m_detectedFormat == FileType::GDELT_EVENTS) ? m_detectedFormat : -1;
}

void DialogOpenNetwork::gdeltHandOff()
{
    // Base accept(): nothing to remember, the options of the formats of this dialog do not apply.
    m_gdeltRequested = true;
    QDialog::accept();
}

void DialogOpenNetwork::accept()
{
    rememberOptions();
    QDialog::accept();
}

void DialogOpenNetwork::formatChanged()
{
    if (m_updating)
        return;
    m_updating = true;
    loadRememberedOptions(currentFormat());
    m_updating = false;
    refresh();
}

void DialogOpenNetwork::delimiterChoiceChanged()
{
    auto *combo = qobject_cast<QComboBox *>(sender());
    QLineEdit *edit = combo == m_adjDelimiterCombo ? m_adjDelimiterEdit : m_listDelimiterEdit;
    edit->setEnabled(combo && combo->currentData().toString().isEmpty());
    if (edit->isEnabled())
        edit->setFocus();
    refresh();
}

bool DialogOpenNetwork::formatMismatch(int fileType) const
{
    if (m_detected.kind != DetectionResult::Network || m_detected.weak || m_detectedFormat < 0)
        return false;
    // Only the formats with a signature (a keyword or tag that no other format has) rule each other out.
    // The shapes of the delimited ones overlap: a square binary matrix may be an adjacency matrix or a
    // two-mode one, and only the user knows.
    const auto hasSignature = [](int t)
    {
        return t == FileType::GRAPHML || t == FileType::PAJEK || t == FileType::GML || t == FileType::GRAPHVIZ ||
               t == FileType::UCINET || t == FileType::GDELT_GKG || t == FileType::GDELT_EVENTS;
    };
    if (!hasSignature(fileType) && !hasSignature(m_detectedFormat))
        return false;
    for (const FormatCandidate &c : m_detected.candidates)
        if (c.fileType == fileType)
            return false;
    return true;
}

QStringList DialogOpenNetwork::banners(int fileType) const
{
    QStringList out;
    const DetectionResult &d = m_detected;
    if (d.kind == DetectionResult::Empty)
        out << tr("The file is empty. There is nothing to open.");
    else if (d.kind == DetectionResult::Unsupported)
        out << tr("This looks like %1, which SocNetV cannot read. Open stays enabled.").arg(d.unsupportedName.toHtmlEscaped());
    else if (d.kind == DetectionResult::NotText)
        out << tr("This is %1, not a network file. It cannot be opened.").arg(d.unsupportedName.toHtmlEscaped());
    else if (m_detectedFormat < 0)
        out << tr("The format could not be told from the content. Choose it above.");
    else if (m_detectedFormat == FileType::GDELT_GKG || m_detectedFormat == FileType::GDELT_EVENTS)
        out << tr("This looks like a GDELT %1 file. It opens with the GDELT options: use the button below. Open is disabled here.")
                   .arg(m_detectedFormat == FileType::GDELT_EVENTS ? tr("events") : tr("GKG"));
    else if (formatMismatch(fileType))
        out << tr("The content is %1, not %2. Choose %1 above to open it; Open is disabled until the format fits.")
                   .arg(fileFormatInfo(m_detectedFormat)->filterName.toHtmlEscaped(),
                        fileFormatInfo(fileType)->filterName.toHtmlEscaped());
    else if (fileType != m_detectedFormat)
        out << tr("The content looks more like %1 than %2.")
                   .arg(fileFormatInfo(m_detectedFormat)->filterName.toHtmlEscaped(),
                        fileFormatInfo(fileType)->filterName.toHtmlEscaped());
    for (const QString &note : d.notes)
        out << note.toHtmlEscaped();
    return out;
}

void DialogOpenNetwork::refresh()
{
    if (m_updating)
        return;

    const int type = currentFormat();
    const QString encoding = m_encodingCombo->currentText();
    const QString decoded = decodeText(m_sample, encoding);
    m_preview = buildOpenPreview(decoded, type, currentDelimiter(), m_labelsCheck->isChecked(), m_cut);

    m_optionPages->setCurrentIndex(pageFor(type));
    if (const FormatInfo *info = fileFormatInfo(type))
        if (pageFor(type) == PageNone)
            qobject_cast<QLabel *>(m_optionPages->widget(PageNone))->setText(
                tr("%1: no options. The file declares its own structure; only the encoding applies.").arg(info->filterName));

    m_detectedLabel->setText(type == m_detectedFormat ? tr("Detected from the content") : QString());
    m_encodingLabel->setText(m_encodingLockedNote ? tr("Set on the command line (--encoding)")
                             : m_detected.hasBom ? tr("Byte-order mark found")
                                               : (encoding == m_detected.encoding ? tr("Detected from the content") : QString()));

    if (type == FileType::TWOMODE)
        m_twoModeInfo->setText(tr("%1 rows (persons) x %2 columns (events or groups)")
                                   .arg(m_preview.dataRows).arg(m_preview.columns));

    // Warnings: the preview's, then the banners.
    QStringList lines;
    for (const QString &w : m_preview.warnings)
        lines << QStringLiteral("(!) ") + w.toHtmlEscaped();
    for (const QString &b : banners(type))
        lines << QStringLiteral("(i) ") + b;
    if (m_preview.certainFailure)
        lines << QStringLiteral("(i) ") + tr("The parser will refuse this content as the chosen format, so Open is disabled. "
                                              "Fix the file, or choose the format or the delimiter that fits it.");
    m_warningLabel->setText(lines.join(QStringLiteral("<br>")));
    m_warningLabel->setVisible(!lines.isEmpty());
    m_gdeltButton->setVisible(gdeltFileType() >= 0);

    // A binary or empty file cannot load whatever the format, and neither can a file whose content
    // detection is sure of (no candidate) when another format is chosen, and a file whose rows the chosen
    // format's parser is sure to refuse (an empty cell, rows of another length, a matrix that is not square). A recognised but unsupported
    // one (GEXF, ...) stays openable, since the user may know better.
    m_openButton->setEnabled(m_detected.kind != DetectionResult::NotText && m_detected.kind != DetectionResult::Empty &&
                             !formatMismatch(type) && !m_preview.certainFailure);

    // Preview: the table for tabular formats, the text otherwise.
    m_tableRadio->setEnabled(m_preview.tabular);
    m_textRadio->setEnabled(true);
    if (!m_preview.tabular)
        m_textRadio->setChecked(true);
    else if (!m_tableRadio->isChecked() && !m_textRadio->isChecked())
        m_tableRadio->setChecked(true);
    const bool showTable = m_preview.tabular && m_tableRadio->isChecked();
    m_previewPages->setCurrentIndex(showTable ? 0 : 1);

    m_table->clear();
    int columns = 0;
    for (const QStringList &row : m_preview.rows)
        columns = qMax(columns, int(row.size()));
    m_table->setRowCount(m_preview.rows.size());
    m_table->setColumnCount(columns);
    for (int r = 0; r < m_preview.rows.size(); ++r)
        for (int c = 0; c < m_preview.rows.at(r).size(); ++c)
            m_table->setItem(r, c, new QTableWidgetItem(m_preview.rows.at(r).at(c)));
    if (type == FileType::ADJACENCY && !m_preview.labels.isEmpty())
        m_table->setHorizontalHeaderLabels(m_preview.labels.mid(0, columns));
    m_table->resizeColumnsToContents();
    m_text->setPlainText(m_preview.text);

    QString info;
    if (m_preview.tabular)
        info = tr("%1 rows, %2 columns").arg(m_preview.dataRows).arg(m_preview.columns);
    else
        info = tr("Text");
    info += m_cut ? tr(" (first %1 of %2)").arg(humanSize(m_sample.size()), humanSize(m_fileSize)) : tr(" (whole file)");
    if (m_preview.rowsCut || m_preview.columnsCut)
        info += tr("; the table shows at most %1 x %2").arg(PreviewMaxRows).arg(PreviewMaxColumns);
    m_previewInfo->setText(info);
}
