/**
 * @file dialogcommunitydetection.h
 * @brief Defines the DialogCommunityDetection class: the settings of the community detection.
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

#ifndef DIALOGCOMMUNITYDETECTION_H
#define DIALOGCOMMUNITYDETECTION_H

#include <QDialog>

class QCheckBox;
class QDoubleSpinBox;

class DialogCommunityDetection : public QDialog
{
    Q_OBJECT
public:
    DialogCommunityDetection(QWidget *parent, const bool &valued, const bool &coloring);

    void accept() override;

signals:
    void userChoices(const bool &considerWeights,
                     const qreal &resolution,
                     const bool &storeAttribute);

private:
    QDoubleSpinBox *m_resolution;
    QCheckBox *m_weights;
    QCheckBox *m_attribute;
};

#endif
