/**
 * @file dialogcommunitydetection.cpp
 * @brief Implements the dialog that asks for the settings of the community detection.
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

#include "dialogcommunitydetection.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

/**
 * @brief Builds the dialog.
 * @param parent The parent window.
 * @param valued True if the network has ties of different weights; the weights checkbox is
 * enabled only then, and is checked.
 * @param coloring True if the dialog is for coloring the nodes by community, false if it is for
 * the community report; only the title and the explanation differ.
 */
DialogCommunityDetection::DialogCommunityDetection(QWidget *parent, const bool &valued, const bool &coloring)
    : QDialog(parent)
{
    setWindowTitle(coloring ? tr("Node Color by Community") : tr("Community Detection (Louvain)"));

    QVBoxLayout *layout = new QVBoxLayout(this);

    QLabel *explanation = new QLabel(
        coloring
            ? tr("Finds the communities of the network, groups of actors with more ties inside the group than "
                 "expected by chance (Louvain method, modularity), and gives the actors of a community the "
                 "same color.")
            : tr("Finds the communities of the network, groups of actors with more ties inside the group than "
                 "expected by chance (Louvain method, modularity), and reports them with the modularity of "
                 "the partition."));
    explanation->setWordWrap(true);
    layout->addWidget(explanation);

    QFormLayout *form = new QFormLayout;

    m_resolution = new QDoubleSpinBox;
    m_resolution->setRange(0.1, 10.0);
    m_resolution->setSingleStep(0.1);
    m_resolution->setDecimals(2);
    m_resolution->setValue(1.0);
    m_resolution->setToolTip(
        tr("<p><b>Resolution</b></p>"
           "<p>Tunes the size of the communities. 1 is the usual modularity. Above 1 gives more, "
           "smaller communities; below 1 fewer, larger ones.</p>"
           "<p>Modularity Q is the share of the ties that fall inside communities minus the share "
           "expected if the same actors, with the same degrees, were tied at random. "
           "Q is below 1; about 0.3 to 0.7 means a clear community structure.</p>"));
    form->addRow(tr("Resolution:"), m_resolution);

    m_weights = new QCheckBox(tr("Use the tie weights"));
    m_weights->setChecked(valued);
    m_weights->setEnabled(valued);
    m_weights->setToolTip(valued ? tr("<p>Stronger ties pull their actors into the same community. "
                                      "Without it every tie counts 1.</p>")
                                 : tr("<p>All the ties of this network have the same weight.</p>"));
    form->addRow(QString(), m_weights);

    m_attribute = new QCheckBox(tr("Store each actor's community as the attribute \"community\""));
    m_attribute->setChecked(false);
    m_attribute->setToolTip(
        tr("<p>Adds the attribute \"community\" (the community number) to every actor, replacing an "
           "attribute of that name. It is saved with the network in GraphML and GML files and can be "
           "used by the filters.</p>"));
    form->addRow(QString(), m_attribute);

    layout->addLayout(form);

    QDialogButtonBox *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setDefault(true);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
}

/**
 * @brief Emits the choices, then closes the dialog.
 */
void DialogCommunityDetection::accept()
{
    emit userChoices(m_weights->isChecked(), m_resolution->value(), m_attribute->isChecked());
    QDialog::accept();
}
