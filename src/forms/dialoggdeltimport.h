/**
 * @file dialoggdeltimport.h
 * @brief Declares DialogGdeltImport — the "Create from GDELT" dialog (WS20).
 * @author Dimitris B. Kalamaras
 * @copyright
 *   Copyright (C) 2005-2026 by Dimitris B. Kalamaras.
 *   This file is part of SocNetV (Social Network Visualizer).
 * @license
 *   GNU GPL v3 or later. See <http://www.gnu.org/licenses/>.
 * @see https://socnetv.org
 */

#pragma once

#include <QDialog>
#include <QStringList>
#include <QVector>

#include "../graph/io/gdelt/gdelt_feed.h"
#include "../graph/io/gdelt/gdelt_gkg.h"
#include "../graph/io/gdelt/gdelt_events.h"

class QCheckBox;
class QComboBox;
class QDateTimeEdit;
class QLabel;
class QPushButton;
class QRadioButton;
class QSpinBox;
class QStackedWidget;
class GdeltFetcher;

/**
 * @brief Collects what to build a GDELT co-mention network from: either 15-minute slot files to
 *        download from GDELT, or GKG files already on disk, plus the network-building options.
 *
 * The dialog only gathers choices; downloading and loading are done by the caller.
 */
class DialogGdeltImport : public QDialog
{
    Q_OBJECT
public:
    /// What kind of network to build.
    enum class Kind {
        CoMention, ///< entities tied by the articles that mention both (GKG files)
        Events     ///< actors tied by the events between them (Event database files)
    };

    /// Which feeds to download.
    enum class Language { English, Translated, Both };

    /// What the user chose. Valid after the dialog is accepted.
    struct Choices
    {
        Kind kind = Kind::CoMention;
        bool useLocalFiles = false;
        QStringList localFiles;              ///< GKG files (.csv or .zip), when useLocalFiles
        Language language = Language::English;
        qint64 startSlot = 0;                ///< first slot, minutes since the epoch (UTC)
        int slotCount = 0;
        GdeltGkg::Options options;           ///< Kind::CoMention; additionalFiles is not filled in here
        GdeltEvents::Options eventOptions;   ///< Kind::Events; additionalFiles is not filled in here
    };

    explicit DialogGdeltImport(QWidget *parent = nullptr);
    ~DialogGdeltImport() override;

    Choices choices() const;

    /**
     * @brief Sets up the dialog to build a network from GDELT files the user already has.
     *
     * Selects the network type for @p kind, switches the source to "Open files from disk" and lists
     * @p files. Used when the Open network dialog finds a GDELT file and hands it over. The other options
     * keep the values remembered from the last use, and the user can still choose more files.
     */
    void presetLocalFiles(Kind kind, const QStringList &files);

    /// Slots of the chosen window, one list per requested feed, in download order.
    QVector<qint64> slotList() const;

    /// Approximate download size in MB for @p slotCount slots of @p language.
    static double estimatedMegabytes(int slotCount, Language language, Kind kind = Kind::CoMention);

    /// Above this estimate the dialog shows a warning and asks for confirmation.
    static constexpr double WarnMegabytes = 100.0;

protected:
    void showEvent(QShowEvent *event) override;

private:
    void fitHeight();

private slots:
    void onKindChanged();
    void onSourceChanged();
    void onChooseFiles();
    void onLatest();
    void updateEstimate();
    void onAccept();

private:
    void loadSettings();
    void saveSettings() const;

    Kind kind() const;

    QLabel *m_introLabel;
    QComboBox *m_kindCombo;
    QLabel *m_kindNote;
    QStackedWidget *m_optionsStack;
    // Events options
    QComboBox *m_actorsCombo;
    QComboBox *m_weightCombo;
    QComboBox *m_eventClassCombo;
    QCheckBox *m_rootOnlyCheck;
    QComboBox *m_directionCombo;
    QSpinBox *m_evMinSpin;
    QCheckBox *m_goldsteinColorCheck;

    QRadioButton *m_downloadRadio;
    QRadioButton *m_localRadio;
    QComboBox *m_languageCombo;
    QDateTimeEdit *m_startEdit;
    QSpinBox *m_countSpin;
    QPushButton *m_latestButton;
    QLabel *m_windowLabel;
    QLabel *m_estimateLabel;
    QPushButton *m_chooseFilesButton;
    QLabel *m_filesLabel;
    QComboBox *m_entityCombo;
    QSpinBox *m_minWeightSpin;
    QSpinBox *m_maxEntitiesSpin;
    QCheckBox *m_toneColorCheck;
    QPushButton *m_okButton;

    QStringList m_localFiles;
    GdeltFetcher *m_fetcher = nullptr;
};
