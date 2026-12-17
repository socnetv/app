/**
 * @file dialoggdeltimport.cpp
 * @brief Implements DialogGdeltImport — the "Create from GDELT" dialog (WS20).
 * @author Dimitris B. Kalamaras
 * @copyright
 *   Copyright (C) 2005-2026 by Dimitris B. Kalamaras.
 *   This file is part of SocNetV (Social Network Visualizer).
 * @license
 *   GNU GPL v3 or later. See <http://www.gnu.org/licenses/>.
 * @see https://socnetv.org
 */

#include "dialoggdeltimport.h"

#include "../graph/io/gdelt/gdelt_fetcher.h"
#include "../global.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDateTimeEdit>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QGroupBox>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QSpinBox>
#include <QVBoxLayout>

namespace {
// Typical size of one slot file, from sampled files: English 2-6 MB, translated about 15 MB.
constexpr double EnglishSlotMegabytes = 5.0;
constexpr double TranslatedSlotMegabytes = 15.0;
constexpr int DefaultSlotCount = 4;
constexpr int MaxSlotCount = 672; // one week
}

DialogGdeltImport::DialogGdeltImport(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Create network from GDELT"));
    setMinimumWidth(520);

    auto *intro = new QLabel(
        tr("Builds a co-mention network from the GDELT Global Knowledge Graph: two entities are "
           "tied when the same news article mentions both. The tie weight is the number of such "
           "articles."),
        this);
    intro->setWordWrap(true);

    // --- Source
    m_downloadRadio = new QRadioButton(tr("Download from GDELT"), this);
    m_localRadio = new QRadioButton(tr("Open GKG file(s) from disk"), this);
    m_downloadRadio->setChecked(true);

    // Download group
    m_languageCombo = new QComboBox(this);
    m_languageCombo->addItem(tr("English"), int(Language::English));
    m_languageCombo->addItem(tr("Translated (machine-translated sources)"), int(Language::Translated));
    m_languageCombo->addItem(tr("Both"), int(Language::Both));

    m_startEdit = new QDateTimeEdit(this);
    m_startEdit->setTimeSpec(Qt::UTC);
    m_startEdit->setDisplayFormat(QStringLiteral("yyyy-MM-dd HH:mm 'UTC'"));
    m_startEdit->setCalendarPopup(true);

    m_countSpin = new QSpinBox(this);
    m_countSpin->setRange(1, MaxSlotCount);
    m_countSpin->setValue(DefaultSlotCount);
    m_countSpin->setSuffix(tr(" x 15 min"));

    m_latestButton = new QPushButton(tr("Latest"), this);
    m_latestButton->setToolTip(tr("Ask GDELT for its newest file and end the window there"));

    m_windowLabel = new QLabel(this);
    m_estimateLabel = new QLabel(this);
    m_estimateLabel->setWordWrap(true);

    auto *downloadLayout = new QFormLayout();
    downloadLayout->addRow(tr("Language:"), m_languageCombo);
    auto *startRow = new QHBoxLayout();
    startRow->addWidget(m_startEdit, 1);
    startRow->addWidget(m_latestButton);
    downloadLayout->addRow(tr("Start (UTC):"), startRow);
    downloadLayout->addRow(tr("Length:"), m_countSpin);
    downloadLayout->addRow(tr("Window:"), m_windowLabel);
    downloadLayout->addRow(m_estimateLabel);

    // Local group
    m_chooseFilesButton = new QPushButton(tr("Choose files..."), this);
    m_filesLabel = new QLabel(tr("No files chosen."), this);
    m_filesLabel->setWordWrap(true);
    auto *localLayout = new QHBoxLayout();
    localLayout->addWidget(m_chooseFilesButton);
    localLayout->addWidget(m_filesLabel, 1);

    // --- Network options
    m_entityCombo = new QComboBox(this);
    m_entityCombo->addItem(tr("Persons"), QStringLiteral("persons"));
    m_entityCombo->addItem(tr("Organizations"), QStringLiteral("organizations"));
    m_entityCombo->addItem(tr("Themes"), QStringLiteral("themes"));
    m_entityCombo->addItem(tr("Locations"), QStringLiteral("locations"));

    m_minWeightSpin = new QSpinBox(this);
    m_minWeightSpin->setRange(1, 1000);
    m_minWeightSpin->setValue(1);
    m_minWeightSpin->setToolTip(tr("Keep only ties seen in at least this many articles"));

    m_maxEntitiesSpin = new QSpinBox(this);
    m_maxEntitiesSpin->setRange(0, 10000);
    m_maxEntitiesSpin->setValue(GdeltGkg::DefaultMaxEntitiesPerArticle);
    m_maxEntitiesSpin->setSpecialValueText(tr("No limit"));
    m_maxEntitiesSpin->setToolTip(
        tr("Skip articles listing more entities than this: one long list makes n(n-1)/2 ties"));

    m_toneColorCheck = new QCheckBox(tr("Color ties by tone (red = negative, blue = positive)"), this);

    auto *optionsLayout = new QFormLayout();
    optionsLayout->addRow(tr("Entities:"), m_entityCombo);
    optionsLayout->addRow(tr("Minimum tie weight:"), m_minWeightSpin);
    optionsLayout->addRow(tr("Max entities per article:"), m_maxEntitiesSpin);
    optionsLayout->addRow(m_toneColorCheck);

    auto *citation = new QLabel(
        tr("Data: <a href=\"https://www.gdeltproject.org/\">The GDELT Project</a>. "
           "Cite GDELT when you publish results."),
        this);
    citation->setOpenExternalLinks(true);
    citation->setWordWrap(true);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    m_okButton = buttons->button(QDialogButtonBox::Ok);
    m_okButton->setText(tr("Create"));

    auto *sourceBox = new QGroupBox(tr("Data"), this);
    auto *sourceLayout = new QVBoxLayout(sourceBox);
    sourceLayout->addWidget(m_downloadRadio);
    sourceLayout->addLayout(downloadLayout);
    sourceLayout->addWidget(m_localRadio);
    sourceLayout->addLayout(localLayout);

    auto *optionsBox = new QGroupBox(tr("Network"), this);
    optionsBox->setLayout(optionsLayout);

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->addWidget(intro);
    mainLayout->addWidget(sourceBox);
    mainLayout->addWidget(optionsBox);
    mainLayout->addWidget(citation);
    mainLayout->addWidget(buttons);

    // Default window: four slots ending a little before now (GDELT publishes a few minutes late).
    const qint64 nowMinutes = QDateTime::currentSecsSinceEpoch() / 60;
    const qint64 lastSlot = GdeltFeed::floorToSlot(nowMinutes - 30);
    m_startEdit->setDateTime(
        QDateTime::fromSecsSinceEpoch((lastSlot - (DefaultSlotCount - 1) * GdeltFeed::SlotMinutes) * 60,
                                      Qt::UTC));

    loadSettings();

    connect(m_downloadRadio, &QRadioButton::toggled, this, &DialogGdeltImport::onSourceChanged);
    connect(m_chooseFilesButton, &QPushButton::clicked, this, &DialogGdeltImport::onChooseFiles);
    connect(m_latestButton, &QPushButton::clicked, this, &DialogGdeltImport::onLatest);
    connect(m_languageCombo, &QComboBox::currentIndexChanged, this, &DialogGdeltImport::updateEstimate);
    connect(m_startEdit, &QDateTimeEdit::dateTimeChanged, this, &DialogGdeltImport::updateEstimate);
    connect(m_countSpin, &QSpinBox::valueChanged, this, &DialogGdeltImport::updateEstimate);
    connect(buttons, &QDialogButtonBox::accepted, this, &DialogGdeltImport::onAccept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    onSourceChanged();
}

DialogGdeltImport::~DialogGdeltImport() = default;

double DialogGdeltImport::estimatedMegabytes(int slotCount, Language language)
{
    double perSlot = EnglishSlotMegabytes;
    if (language == Language::Translated)
        perSlot = TranslatedSlotMegabytes;
    else if (language == Language::Both)
        perSlot = EnglishSlotMegabytes + TranslatedSlotMegabytes;
    return perSlot * slotCount;
}

QVector<qint64> DialogGdeltImport::slotList() const
{
    const qint64 start = GdeltFeed::floorToSlot(m_startEdit->dateTime().toSecsSinceEpoch() / 60);
    return GdeltFeed::slotRange(start, m_countSpin->value());
}

DialogGdeltImport::Choices DialogGdeltImport::choices() const
{
    Choices c;
    c.useLocalFiles = m_localRadio->isChecked();
    c.localFiles = m_localFiles;
    c.language = Language(m_languageCombo->currentData().toInt());
    const QVector<qint64> list = slotList();
    c.startSlot = list.isEmpty() ? 0 : list.first();
    c.slotCount = list.size();
    GdeltGkg::entityTypeFromString(m_entityCombo->currentData().toString(), &c.options.entity);
    c.options.minEdgeWeight = m_minWeightSpin->value();
    c.options.maxEntitiesPerArticle = m_maxEntitiesSpin->value();
    c.options.colorByTone = m_toneColorCheck->isChecked();
    return c;
}

void DialogGdeltImport::onSourceChanged()
{
    const bool download = m_downloadRadio->isChecked();
    m_languageCombo->setEnabled(download);
    m_startEdit->setEnabled(download);
    m_countSpin->setEnabled(download);
    m_latestButton->setEnabled(download);
    m_chooseFilesButton->setEnabled(!download);
    updateEstimate();
}

void DialogGdeltImport::onChooseFiles()
{
    const QStringList files = QFileDialog::getOpenFileNames(
        this, tr("Choose GDELT GKG files"), QString(),
        tr("GDELT GKG files (*.csv *.zip);;All files (*)"));
    if (files.isEmpty())
        return;
    m_localFiles = files;
    m_filesLabel->setText(files.size() == 1 ? QFileInfo(files.first()).fileName()
                                            : tr("%1 files").arg(files.size()));
    updateEstimate();
}

void DialogGdeltImport::onLatest()
{
    if (!m_fetcher)
    {
        m_fetcher = new GdeltFetcher(this);
        m_fetcher->setBaseUrl(GdeltFeed::configuredBaseUrl());
        m_fetcher->setUserAgent(QStringLiteral("SocNetV/%1 (https://socnetv.org)").arg(SocNetV::VERSION));
        connect(m_fetcher, &GdeltFetcher::latestSlotFound, this,
                [this](GdeltFeed::Feed, qint64 slot) {
                    const qint64 start = slot - (m_countSpin->value() - 1) * GdeltFeed::SlotMinutes;
                    m_startEdit->setDateTime(QDateTime::fromSecsSinceEpoch(start * 60, Qt::UTC));
                    m_latestButton->setEnabled(true);
                });
        connect(m_fetcher, &GdeltFetcher::latestSlotFailed, this,
                [this](GdeltFeed::Feed, const QString &error) {
                    m_latestButton->setEnabled(true);
                    QMessageBox::warning(this, tr("GDELT"),
                                         tr("Could not find GDELT's newest file: %1").arg(error));
                });
    }
    m_latestButton->setEnabled(false);
    m_fetcher->fetchLatestSlot(GdeltFeed::Feed::English);
}

void DialogGdeltImport::updateEstimate()
{
    if (m_localRadio->isChecked())
    {
        m_windowLabel->setText(QStringLiteral("-"));
        m_estimateLabel->setText(QString());
        m_okButton->setEnabled(!m_localFiles.isEmpty());
        return;
    }

    m_okButton->setEnabled(true);
    const QVector<qint64> list = slotList();
    m_windowLabel->setText(GdeltFeed::describeWindow(list));

    const double mb = estimatedMegabytes(list.size(), Language(m_languageCombo->currentData().toInt()));
    QString text = tr("%1 file(s) per feed, about %2 MB to download.")
                       .arg(list.size()).arg(qRound(mb));
    if (mb > WarnMegabytes)
        text += tr(" <b>This is a large download.</b>");
    m_estimateLabel->setText(text);
}

void DialogGdeltImport::onAccept()
{
    if (m_downloadRadio->isChecked())
    {
        const double mb = estimatedMegabytes(m_countSpin->value(),
                                             Language(m_languageCombo->currentData().toInt()));
        if (mb > WarnMegabytes)
        {
            const auto answer = QMessageBox::question(
                this, tr("Large download"),
                tr("This will download about %1 MB. Continue?").arg(qRound(mb)));
            if (answer != QMessageBox::Yes)
                return;
        }
    }
    saveSettings();
    accept();
}

void DialogGdeltImport::loadSettings()
{
    QSettings s;
    s.beginGroup(QStringLiteral("gdeltImport"));
    m_languageCombo->setCurrentIndex(
        qBound(0, s.value(QStringLiteral("language"), 0).toInt(), m_languageCombo->count() - 1));
    m_countSpin->setValue(s.value(QStringLiteral("slotCount"), DefaultSlotCount).toInt());
    const int entity = m_entityCombo->findData(s.value(QStringLiteral("entity"), QStringLiteral("persons")));
    m_entityCombo->setCurrentIndex(qMax(0, entity));
    m_minWeightSpin->setValue(s.value(QStringLiteral("minWeight"), 1).toInt());
    m_maxEntitiesSpin->setValue(
        s.value(QStringLiteral("maxEntities"), GdeltGkg::DefaultMaxEntitiesPerArticle).toInt());
    m_toneColorCheck->setChecked(s.value(QStringLiteral("colorByTone"), false).toBool());
}

void DialogGdeltImport::saveSettings() const
{
    QSettings s;
    s.beginGroup(QStringLiteral("gdeltImport"));
    s.setValue(QStringLiteral("language"), m_languageCombo->currentIndex());
    s.setValue(QStringLiteral("slotCount"), m_countSpin->value());
    s.setValue(QStringLiteral("entity"), m_entityCombo->currentData());
    s.setValue(QStringLiteral("minWeight"), m_minWeightSpin->value());
    s.setValue(QStringLiteral("maxEntities"), m_maxEntitiesSpin->value());
    s.setValue(QStringLiteral("colorByTone"), m_toneColorCheck->isChecked());
}
