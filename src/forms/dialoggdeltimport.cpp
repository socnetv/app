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
#include <QShowEvent>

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
#include <QStackedWidget>
#include <QVBoxLayout>

namespace {
// Typical size of one slot file, from sampled files: English 2-6 MB, translated about 15 MB.
constexpr double EnglishSlotMegabytes = 5.0;
constexpr double TranslatedSlotMegabytes = 15.0;
// An event file is about 35-60 KB zipped in both feeds.
constexpr double EventSlotMegabytes = 0.06;
constexpr int DefaultSlotCount = 4;
constexpr int MaxSlotCount = 672; // one week
}

DialogGdeltImport::DialogGdeltImport(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Create network from GDELT"));
    setMinimumWidth(520);

    // --- What to build
    m_kindCombo = new QComboBox(this);
    m_kindCombo->addItem(tr("Co-mention of entities (from articles)"), int(Kind::CoMention));
    m_kindCombo->addItem(tr("Actor interactions (from events)"), int(Kind::Events));
    m_kindCombo->setToolTip(
        tr("<p><b>Co-mention:</b> people, organizations, themes or places are tied when the same "
           "news article mentions both. Uses the Global Knowledge Graph (GKG) files.</p>"
           "<p><b>Actor interactions:</b> actors (countries, organizations, roles such as "
           "government or military) are tied by the events between them, as coded in the GDELT "
           "Event database: who acted towards whom, and how cooperative or conflictual it was.</p>"));
    m_introLabel = new QLabel(this);
    m_introLabel->setWordWrap(true);
    m_kindNote = new QLabel(this);
    m_kindNote->setWordWrap(true);
    m_kindNote->setTextFormat(Qt::RichText);

    auto *kindLayout = new QFormLayout();
    kindLayout->addRow(tr("Network type:"), m_kindCombo);

    // --- Source
    m_downloadRadio = new QRadioButton(tr("Download from GDELT"), this);
    m_localRadio = new QRadioButton(tr("Open GKG file(s) from disk"), this);
    m_downloadRadio->setChecked(true);
    m_downloadRadio->setToolTip(
        tr("<p>Download GDELT's 15-minute files for the window below. GDELT publishes a new file "
           "every 15 minutes, in UTC.</p>"));
    m_localRadio->setToolTip(
        tr("<p>Build the network from GDELT files you already have on disk, as published (<i>.zip</i>) "
           "or unzipped. Several files are combined into one network.</p>"));

    // Download group
    m_languageCombo = new QComboBox(this);
    m_languageCombo->addItem(tr("English"), int(Language::English));
    m_languageCombo->addItem(tr("Translated (machine-translated sources)"), int(Language::Translated));
    m_languageCombo->addItem(tr("Both"), int(Language::Both));

    m_languageCombo->setToolTip(
        tr("<p>Which of GDELT's two feeds to read:</p>"
           "<p><b>English:</b> the main feed, sources in English.<br>"
           "<b>Translated:</b> sources in about 65 other languages, machine-translated by GDELT.<br>"
           "<b>Both:</b> the two feeds together; an article or event listed twice counts once.</p>"));

    m_startEdit = new QDateTimeEdit(this);
    m_startEdit->setToolTip(
        tr("<p>Start of the time window, in UTC. GDELT's files cover 15 minutes each, so the start "
           "is rounded down to a quarter of an hour. Use the calendar button to pick a day.</p>"
           "<p>Files for the last few minutes may not be published yet; missing files are skipped.</p>"));
    m_startEdit->setTimeSpec(Qt::UTC);
    m_startEdit->setDisplayFormat(QStringLiteral("yyyy-MM-dd HH:mm 'UTC'"));
    m_startEdit->setCalendarPopup(true);

    m_countSpin = new QSpinBox(this);
    m_countSpin->setRange(1, MaxSlotCount);
    m_countSpin->setValue(DefaultSlotCount);
    m_countSpin->setSuffix(tr(" x 15 min"));
    m_countSpin->setToolTip(
        tr("<p>How many consecutive 15-minute files to read, starting at the start time "
           "(4 = one hour, 96 = one day).</p>"
           "<p>The window and an estimate of the download size are shown below. A large window "
           "takes longer to download and to build, and gives a larger network.</p>"));
    m_latestButton = new QPushButton(tr("Latest"), this);
    m_latestButton->setToolTip(tr("Ask GDELT for its newest file and end the window there"));

    m_windowLabel = new QLabel(this);
    m_windowLabel->setToolTip(tr("The time window the chosen start and length cover, in UTC"));
    m_estimateLabel = new QLabel(this);
    m_estimateLabel->setToolTip(
        tr("<p>Rough size of the download. File sizes vary a lot between times of day. Above about "
           "100 MB you are asked to confirm; there is no hard limit.</p>"));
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
    m_chooseFilesButton->setToolTip(tr("Choose one or more GDELT files from disk"));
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
    m_entityCombo->setToolTip(
        tr("<p>Which kind of entity becomes a node, as GDELT extracts them from each article:</p>"
           "<p><b>Persons</b> (names of people), <b>Organizations</b>, <b>Themes</b> (GDELT's topic "
           "codes, e.g. taxation, protest) or <b>Locations</b> (places).</p>"
           "<p>The extraction is automatic: some places are tagged as persons and the same entity "
           "can appear under more than one spelling.</p>"));

    m_minWeightSpin = new QSpinBox(this);
    m_minWeightSpin->setRange(1, 1000);
    m_minWeightSpin->setValue(1);
    m_minWeightSpin->setToolTip(
        tr("<p>Keep only ties seen in at least this many articles. A tie's weight is the number "
           "of articles that mention both entities.</p>"
           "<p>Raising it removes most of the noise and shrinks the network a lot.</p>"));

    m_maxEntitiesSpin = new QSpinBox(this);
    m_maxEntitiesSpin->setRange(0, 10000);
    m_maxEntitiesSpin->setValue(GdeltGkg::DefaultMaxEntitiesPerArticle);
    m_maxEntitiesSpin->setSpecialValueText(tr("No limit"));
    m_maxEntitiesSpin->setToolTip(
        tr("Skip articles listing more entities than this: one long list makes n(n-1)/2 ties"));

    m_toneColorCheck = new QCheckBox(tr("Color ties by tone (red = negative, blue = positive)"), this);
    m_toneColorCheck->setToolTip(
        tr("<p>Color each tie by the mean tone of the articles that mention both entities: red for "
           "negative coverage, grey for neutral, blue for positive. Fully saturated at a mean tone "
           "of &plusmn;5.</p>"
           "<p>The mean tone is stored as the edge attribute <i>avg_tone</i> whether or not you "
           "color.</p>"));

    auto *optionsLayout = new QFormLayout();
    optionsLayout->addRow(tr("Entities:"), m_entityCombo);
    optionsLayout->addRow(tr("Minimum tie weight:"), m_minWeightSpin);
    optionsLayout->addRow(tr("Max entities per article:"), m_maxEntitiesSpin);
    optionsLayout->addRow(m_toneColorCheck);
    auto *coMentionPage = new QWidget(this);
    coMentionPage->setLayout(optionsLayout);
    optionsLayout->setContentsMargins(0, 0, 0, 0);

    // --- Event network options
    m_actorsCombo = new QComboBox(this);
    m_actorsCombo->addItem(tr("Actor codes (USA, GOV, USAGOV...)"), QStringLiteral("full"));
    m_actorsCombo->addItem(tr("Countries"), QStringLiteral("country"));
    m_actorsCombo->setToolTip(
        tr("<p><b>Actor codes:</b> the CAMEO actor code of each event, e.g. <i>USA</i> (a country), "
           "<i>GOV</i> (a government, no country given), <i>USAGOV</i> (the US government). "
           "Actors are categories, not named individuals.</p>"
           "<p><b>Countries:</b> only the country part of the actor. Events whose actor has no "
           "country are skipped.</p>"));

    m_weightCombo = new QComboBox(this);
    m_weightCombo->addItem(tr("Number of events"), QStringLiteral("events"));
    m_weightCombo->addItem(tr("Mean Goldstein scale (signed)"), QStringLiteral("goldstein"));
    m_weightCombo->setToolTip(
        tr("<p><b>Number of events:</b> how many events link the two actors (always positive).</p>"
           "<p><b>Mean Goldstein scale:</b> the average of the events' Goldstein scores, from -10 "
           "(most conflictual) to +10 (most cooperative). The weight is signed.</p>"
           "<p>Many events have a Goldstein score of exactly 0 (for example plain statements), so "
           "some ties get weight 0. SocNetV draws them in the zero-weight edge color, or hides them "
           "if zero-weight edges are turned off in Settings; they are not counted as ties in "
           "measures.</p>"));

    m_eventClassCombo = new QComboBox(this);
    m_eventClassCombo->addItem(tr("All events"), QStringLiteral("all"));
    m_eventClassCombo->addItem(tr("Cooperation only"), QStringLiteral("cooperation"));
    m_eventClassCombo->addItem(tr("Conflict only"), QStringLiteral("conflict"));
    m_eventClassCombo->setToolTip(
        tr("<p><b>Cooperation:</b> verbal or material cooperation events (CAMEO quad classes 1 and 2).</p>"
           "<p><b>Conflict:</b> verbal or material conflict events (quad classes 3 and 4).</p>"
           "<p>Conflict only, directed, gives a network of who acts against whom. Cooperation only, "
           "undirected, gives a network of who works with whom.</p>"));

    m_rootOnlyCheck = new QCheckBox(tr("Root events only"), this);
    m_rootOnlyCheck->setToolTip(
        tr("Use only the root event of each article (the main event it reports). Reduces the "
           "repeated events a single report can produce."));

    m_directionCombo = new QComboBox(this);
    m_directionCombo->addItem(tr("Directed: Actor1 \u2192 Actor2"), true);
    m_directionCombo->addItem(tr("Undirected"), false);
    m_directionCombo->setToolTip(
        tr("<p><b>Directed:</b> an arc A \u2192 B means that A is the actor that acts (the subject "
           "of the report, GDELT's Actor1) and B the actor the action is directed at (Actor2). "
           "For one-sided actions (criticize, threaten, give aid, sanction, attack) the direction "
           "is meaningful. For mutual events (meetings, negotiations, joint statements) which actor "
           "comes first mostly follows the wording of the report, so the order carries little "
           "information. A \u2192 B does not mean influence or power.</p>"
           "<p><b>Undirected:</b> one tie per pair of actors, merging both directions. Use it when "
           "you care who interacts with whom, not who acts on whom.</p>"));

    m_evMinSpin = new QSpinBox(this);
    m_evMinSpin->setRange(1, 1000);
    m_evMinSpin->setValue(1);
    m_evMinSpin->setToolTip(tr("Keep only ties made of at least this many events"));

    m_goldsteinColorCheck = new QCheckBox(
        tr("Color ties by Goldstein scale (red = conflict, blue = cooperation)"), this);

    auto *eventsLayout = new QFormLayout();
    eventsLayout->addRow(tr("Actors:"), m_actorsCombo);
    eventsLayout->addRow(tr("Events used:"), m_eventClassCombo);
    eventsLayout->addRow(m_rootOnlyCheck);
    eventsLayout->addRow(tr("Ties:"), m_directionCombo);
    eventsLayout->addRow(tr("Tie weight:"), m_weightCombo);
    eventsLayout->addRow(tr("Minimum events per tie:"), m_evMinSpin);
    eventsLayout->addRow(m_goldsteinColorCheck);
    eventsLayout->setContentsMargins(0, 0, 0, 0);
    auto *eventsPage = new QWidget(this);
    eventsPage->setLayout(eventsLayout);

    m_optionsStack = new QStackedWidget(this);
    m_optionsStack->addWidget(coMentionPage);
    m_optionsStack->addWidget(eventsPage);
    auto *optionsBoxLayout = new QVBoxLayout();
    optionsBoxLayout->addWidget(m_optionsStack);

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
    optionsBox->setLayout(optionsBoxLayout);

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->addWidget(m_introLabel);
    mainLayout->addLayout(kindLayout);
    mainLayout->addWidget(m_kindNote);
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

    connect(m_kindCombo, &QComboBox::currentIndexChanged, this, &DialogGdeltImport::onKindChanged);
    connect(m_downloadRadio, &QRadioButton::toggled, this, &DialogGdeltImport::onSourceChanged);
    connect(m_chooseFilesButton, &QPushButton::clicked, this, &DialogGdeltImport::onChooseFiles);
    connect(m_latestButton, &QPushButton::clicked, this, &DialogGdeltImport::onLatest);
    connect(m_languageCombo, &QComboBox::currentIndexChanged, this, &DialogGdeltImport::updateEstimate);
    connect(m_startEdit, &QDateTimeEdit::dateTimeChanged, this, &DialogGdeltImport::updateEstimate);
    connect(m_countSpin, &QSpinBox::valueChanged, this, &DialogGdeltImport::updateEstimate);
    connect(buttons, &QDialogButtonBox::accepted, this, &DialogGdeltImport::onAccept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    onKindChanged();
}

DialogGdeltImport::~DialogGdeltImport() = default;

DialogGdeltImport::Kind DialogGdeltImport::kind() const
{
    return Kind(m_kindCombo->currentData().toInt());
}

void DialogGdeltImport::onKindChanged()
{
    const bool events = kind() == Kind::Events;
    m_optionsStack->setCurrentIndex(events ? 1 : 0);
    m_localRadio->setText(events ? tr("Open GDELT event file(s) from disk")
                                 : tr("Open GKG file(s) from disk"));
    if (events)
    {
        m_introLabel->setText(
            tr("Builds a network of actors from the GDELT Event database: GDELT codes who did what "
               "to whom in every news event it finds, and the tie weight counts those events or "
               "averages how cooperative or conflictual they were."));
        m_kindNote->setText(
            tr("<b>Reading the network:</b> an arc A \u2192 B means that A is the actor that acts "
               "(the subject of the report) and B the actor it is directed at. For mutual events "
               "such as meetings and negotiations the order mostly follows the wording of the "
               "report; choose undirected ties to ignore it. The actors are CAMEO categories "
               "(countries, roles, organizations), not named individuals."));
        m_chooseFilesButton->setToolTip(tr("Event files: <i>.export.CSV</i> or <i>.export.CSV.zip</i>"));
    }
    else
    {
        m_introLabel->setText(
            tr("Builds a co-mention network from the GDELT Global Knowledge Graph: two entities are "
               "tied when the same news article mentions both. The tie weight is the number of such "
               "articles."));
        m_kindNote->setText(
            tr("<b>Reading the network:</b> a co-mention network shows patterns of media "
               "representation, not direct relationships or interactions between the entities."));
        m_chooseFilesButton->setToolTip(tr("GKG files: <i>.gkg.csv</i> or <i>.gkg.csv.zip</i>"));
    }
    onSourceChanged();
    fitHeight();
}

/// The two network types have different texts and option pages: keep the dialog tall enough
/// for the current one (word-wrapped labels grow as the dialog narrows, so ask the layout for
/// the height at the minimum width, the tallest case).
void DialogGdeltImport::fitHeight()
{
    layout()->activate();
    const int needed = layout()->totalHeightForWidth(qMax(width(), minimumWidth()));
    setMinimumHeight(layout()->totalHeightForWidth(minimumWidth()));
    if (height() < needed)
        resize(width(), needed);
}

void DialogGdeltImport::showEvent(QShowEvent *event)
{
    QDialog::showEvent(event);
    fitHeight();
}

double DialogGdeltImport::estimatedMegabytes(int slotCount, Language language, Kind kind)
{
    if (kind == Kind::Events)
        return EventSlotMegabytes * slotCount * (language == Language::Both ? 2 : 1);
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
    c.kind = kind();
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

    GdeltEvents::actorLevelFromString(m_actorsCombo->currentData().toString(), &c.eventOptions.actors);
    GdeltEvents::weightModeFromString(m_weightCombo->currentData().toString(), &c.eventOptions.weight);
    GdeltEvents::eventClassFromString(m_eventClassCombo->currentData().toString(),
                                      &c.eventOptions.eventClass);
    c.eventOptions.rootOnly = m_rootOnlyCheck->isChecked();
    c.eventOptions.directed = m_directionCombo->currentData().toBool();
    c.eventOptions.minEdgeWeight = m_evMinSpin->value();
    c.eventOptions.colorByGoldstein = m_goldsteinColorCheck->isChecked();
    return c;
}

void DialogGdeltImport::presetLocalFiles(Kind kind, const QStringList &files)
{
    m_kindCombo->setCurrentIndex(m_kindCombo->findData(int(kind)));
    m_localRadio->setChecked(true);
    m_localFiles = files;
    m_filesLabel->setText(files.size() == 1 ? QFileInfo(files.first()).fileName() : tr("%1 files").arg(files.size()));
    onKindChanged();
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
        this, kind() == Kind::Events ? tr("Choose GDELT event files") : tr("Choose GDELT GKG files"),
        QString(),
        kind() == Kind::Events ? tr("GDELT event files (*.CSV *.csv *.zip);;All files (*)")
                               : tr("GDELT GKG files (*.csv *.zip);;All files (*)"));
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
    m_fetcher->fetchLatestSlot(GdeltFeed::Feed::English,
                               kind() == Kind::Events ? GdeltFeed::Table::Events : GdeltFeed::Table::Gkg);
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

    const double mb = estimatedMegabytes(list.size(), Language(m_languageCombo->currentData().toInt()), kind());
    QString text = tr("%1 file(s) per feed, about %2 MB to download.")
                       .arg(list.size())
                       .arg(mb < 1.0 ? QStringLiteral("<1") : QString::number(qRound(mb)));
    if (mb > WarnMegabytes)
        text += tr(" <b>This is a large download.</b>");
    m_estimateLabel->setText(text);
}

void DialogGdeltImport::onAccept()
{
    if (m_downloadRadio->isChecked())
    {
        const double mb = estimatedMegabytes(m_countSpin->value(),
                                             Language(m_languageCombo->currentData().toInt()), kind());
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

    m_kindCombo->setCurrentIndex(qBound(0, s.value(QStringLiteral("kind"), 0).toInt(), m_kindCombo->count() - 1));
    m_actorsCombo->setCurrentIndex(qMax(0, m_actorsCombo->findData(s.value(QStringLiteral("evActors"), QStringLiteral("full")))));
    m_weightCombo->setCurrentIndex(qMax(0, m_weightCombo->findData(s.value(QStringLiteral("evWeight"), QStringLiteral("events")))));
    m_eventClassCombo->setCurrentIndex(qMax(0, m_eventClassCombo->findData(s.value(QStringLiteral("evClass"), QStringLiteral("all")))));
    m_rootOnlyCheck->setChecked(s.value(QStringLiteral("evRootOnly"), false).toBool());
    m_directionCombo->setCurrentIndex(s.value(QStringLiteral("evDirected"), true).toBool() ? 0 : 1);
    m_evMinSpin->setValue(s.value(QStringLiteral("evMin"), 1).toInt());
    m_goldsteinColorCheck->setChecked(s.value(QStringLiteral("evColor"), false).toBool());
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

    s.setValue(QStringLiteral("kind"), m_kindCombo->currentIndex());
    s.setValue(QStringLiteral("evActors"), m_actorsCombo->currentData());
    s.setValue(QStringLiteral("evWeight"), m_weightCombo->currentData());
    s.setValue(QStringLiteral("evClass"), m_eventClassCombo->currentData());
    s.setValue(QStringLiteral("evRootOnly"), m_rootOnlyCheck->isChecked());
    s.setValue(QStringLiteral("evDirected"), m_directionCombo->currentData());
    s.setValue(QStringLiteral("evMin"), m_evMinSpin->value());
    s.setValue(QStringLiteral("evColor"), m_goldsteinColorCheck->isChecked());
}
