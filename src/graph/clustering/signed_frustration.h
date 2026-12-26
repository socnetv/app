/**
 * @file signed_frustration.h
 * @brief The frustration index of a signed network: how far it is from structural balance.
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

#ifndef SIGNED_FRUSTRATION_H
#define SIGNED_FRUSTRATION_H

#include "graph/clustering/signed_semigraph.h"

#include <QVector>
#include <functional>

/**
 * The largest component (after its leaves are peeled off) that is solved exactly. The exact
 * search tries 2^(n-1) splits, so each extra actor doubles the work; bigger components get the
 * heuristic, whose result is an upper bound.
 */
constexpr int kFrustrationExactLimit = 28;

/**
 * @brief Result of computeFrustration().
 *
 * The **frustration index** of a signed network is the smallest number of ties that disagree with
 * some split of the actors into two sides: a positive tie that crosses the split, or a negative
 * tie that stays inside a side. It is also the fewest ties whose removal (or sign change) makes
 * the network balanced, and it is 0 exactly when the network is balanced, i.e. clusterizable into
 * two factions. It is computed on the SignedSemigraph, so on a directed network each pair of
 * actors counts once, and pairs with no sign (see SignedSemigraph) are left out and reported
 * separately: no split can satisfy them.
 *
 * The **weighted** index sums the size |w| of the disagreeing ties instead of counting them. It
 * can have a different best split from the plain one.
 */
struct FrustrationResult
{
    /** One connected component with at least one signed tie. */
    struct Component
    {
        int size = 0;                 ///< Actors in the component.
        int ties = 0;                 ///< Signed pairs in the component.
        int frustrated = 0;           ///< Frustration index of the component.
        qreal frustratedWeight = 0;   ///< Weighted frustration index of the component.
        bool exact = true;            ///< true if the two indexes are optimal, false if upper bounds.
        int coreSize = 0;             ///< Actors left after peeling off the ones with one tie; 0 if balanced.
    };

    bool computed = false;            ///< false if there was nothing to compute (see Graph::graphFrustration()).
    bool canceled = false;            ///< true if the user canceled the run.
    bool exact = true;                ///< true if every component was solved exactly.
    int actors = 0;
    int signedPairs = 0;              ///< Pairs of actors with a sign.
    qreal totalWeight = 0;            ///< Sum of |w| over the signed pairs.
    int frustratedTies = 0;           ///< The frustration index (exact, or an upper bound if !exact).
    qreal frustratedWeight = 0;       ///< The weighted frustration index.
    int conflictedPairs = 0;          ///< Pairs with no sign (not counted above).
    int negativeLoops = 0;            ///< Actors with a negative tie to themselves (not counted above).
    QVector<int> split;               ///< Per actor (semigraph index): the side, 0 or 1, of a best split.
    QVector<Component> components;    ///< In order of their first actor.

    /** @return 1 - index / ties, 1 for a network with no signed pair. */
    qreal degreeOfBalance() const
    {
        return signedPairs > 0 ? 1.0 - qreal(frustratedTies) / signedPairs : 1.0;
    }
    /** @return 1 - weighted index / total weight, 1 for a network with no weight. */
    qreal degreeOfBalanceWeighted() const
    {
        return totalWeight > 0 ? 1.0 - frustratedWeight / totalWeight : 1.0;
    }
};

/**
 * @brief Computes the frustration index of a signed semigraph, plain and weighted.
 * @param sg          The signed view of the network.
 * @param canceled    Polled during the search; return true to stop (result.canceled is then set).
 * @param exactLimit  Components whose core has at most this many actors are solved exactly.
 */
FrustrationResult computeFrustration(const SignedSemigraph &sg,
                                     const std::function<bool()> &canceled = nullptr,
                                     int exactLimit = kFrustrationExactLimit);

#endif // SIGNED_FRUSTRATION_H
