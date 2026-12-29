/**
 * @file graph_clustering_hierarchical.cpp
 * @brief Implements hierarchical clustering methods for the Graph class.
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

#include "graph.h"
#include <QDebug>

/**
 * @brief Performs agglomerative hierarchical clustering (Johnson, 1967) on a given NxN
 * distance/dissimilarity matrix. Starting from N singleton clusters (one per matrix row,
 * isolates included unless the caller dropped them), each stage merges the two nearest
 * remaining clusters - found via Matrix::NeighboursNearestFarthest() - and records the merge
 * in m_clustersPerSequence/m_clusteringLevel, until a single cluster remains.
 *
 * The input matrix (STR_EQUIV) can be the adjacency matrix, the geodesic distance matrix, or a
 * dissimilarities matrix derived from either via a user-specified metric (e.g. Euclidean
 * distance) - see the metric parameter/createMatrixDissimilarities(). On return STR_EQUIV
 * holds the dissimilarities matrix that was clustered.
 *
 * The method parameter selects how the distance from a newly merged cluster to each
 * remaining cluster is computed. Valid values:
 * - Clustering::Single_Linkage: distance to the nearest member of the merged cluster
 * - Clustering::Complete_Linkage: distance to the farthest member of the merged cluster
 * - Clustering::Average_Linkage (WPGMA): unweighted mean of the two prior cluster
 *   distances - equal-sized clusters agree with UPGMA, unequal-sized ones diverge
 * - Clustering::Average_Linkage_UPGMA: mean of the two prior cluster distances weighted
 *   by each old cluster's member count (equivalent to averaging every raw pairwise
 *   distance between the two merging clusters)
 *
 * Unreachable pairs (#297): the geodesic distance matrix stores RAND_MAX for a pair of actors
 * with no path between them; the true distance is infinite, and no finite number can stand in
 * for it without deciding the result. When the input contains such pairs, the actors are
 * split into strongly connected groups (graphStronglyConnectedComponents(); the same as the
 * connected components in an undirected network), because only inside a strongly connected
 * group is every distance finite in both directions. Each group is clustered on its own, with
 * the dissimilarity metric applied to that group's rows and columns only, and no merge is
 * made between groups. The results then hold one tree per group, with merge sequence numbers
 * continuing from one group to the next (see graphClusteringGroups()), and STR_EQUIV holds
 * the per-group dissimilarities with RAND_MAX between groups. Input without unreachable
 * pairs is clustered as one group, exactly as before.
 *
 * Matrix rows map to vertices in vertex order, skipping disabled vertices and, if
 * dropIsolates is true, isolated vertices - the same mapping graphMatrixDistanceGeodesicCreate()
 * and createMatrixAdjacency() use. The matrix must have been built with the same
 * dropIsolates value, otherwise the function fails.
 *
 * @param STR_EQUIV The input matrix. Replaced by the clustered dissimilarities matrix.
 * @param varLocation Rows, Columns or Both: which vectors of the matrix are compared.
 * @param metric The dissimilarity metric (METRIC_* value); METRIC_NONE uses the matrix as is.
 * @param method The linkage criterion (see above).
 * @param diagonal Include the matrix diagonal in the dissimilarity computation.
 * @param diagram Also record the cluster names the SVG dendrogram needs.
 * @param considerWeights Use tie weights in the dissimilarity computation.
 * @param inverseWeights Unused.
 * @param dropIsolates True if isolated vertices are not rows of STR_EQUIV.
 * @return true on success, false on error or if the user canceled.
 */
bool Graph::graphClusteringHierarchical(Matrix &STR_EQUIV,
                                        const QString &varLocation,
                                        const int &metric,
                                        const int &method,
                                        const bool &diagonal,
                                        const bool &diagram,
                                        const bool &considerWeights,
                                        const bool &inverseWeights,
                                        const bool &dropIsolates)
{

    Q_UNUSED(inverseWeights);

    qCDebug(lcClustering) << "Graph::graphClusteringHierarchical() - "
             << "metric" << metric
             << "method" << graphClusteringMethodTypeToString(method)
             << "diagonal" << diagonal
             << "diagram" << diagram
             << "dropIsolates" << dropIsolates;

    m_clustersPerSequence.clear();
    m_clusteringLevel.clear();
    m_clustersByName.clear();
    m_clusterPairNamesPerSeq.clear();
    m_clusteringGroups.clear();

    const int N = STR_EQUIV.rows();

    // Vertex number of each matrix row.
    V_int vertexOfRow;
    {
        const QVector<int> rowOf = compactedMatrixIndex(dropIsolates);
        vertexOfRow.reserve(N);
        for (int pos = 0; pos < rowOf.size(); ++pos)
        {
            if (rowOf[pos] >= 0)
            {
                vertexOfRow << m_graph.at(pos)->number();
            }
        }
    }
    if (vertexOfRow.size() != N)
    {
        qCDebug(lcClustering) << "Graph::graphClusteringHierarchical() - matrix has" << N
                              << "rows but" << vertexOfRow.size() << "vertices are expected";
        progressStatus("ERROR computing dissimilarities matrix");
        return false;
    }

    //
    // Split the matrix rows into groups of actors that can be clustered together.
    // Without unreachable pairs that is a single group of all rows.
    //
    QList<V_int> groupRows;
    if (!STR_EQUIV.illDefined())
    {
        V_int all;
        all.reserve(N);
        for (int r = 0; r < N; ++r)
        {
            all << r;
        }
        if (N > 0)
        {
            groupRows << all;
        }
    }
    else
    {
        graphStronglyConnectedComponents();
        QMap<int, int> groupOfComponent; // strong component id -> index in groupRows
        for (int r = 0; r < N; ++r)
        {
            const int component = m_vertexStrongComponentId.value(vertexOfRow.at(r), 0);
            if (component == 0)
            {
                progressStatus("ERROR computing dissimilarities matrix");
                return false;
            }
            if (!groupOfComponent.contains(component))
            {
                groupOfComponent.insert(component, groupRows.size());
                groupRows << V_int();
            }
            groupRows[groupOfComponent.value(component)] << r;
        }
        qCDebug(lcClustering) << "Graph::graphClusteringHierarchical() - unreachable pairs in input;"
                              << "clustering" << groupRows.size() << "strongly connected groups separately";
    }
    const bool singleGroup = (groupRows.size() <= 1);

    // Clustered dissimilarities of all groups, RAND_MAX between groups.
    Matrix ALL_DSM;
    if (!singleGroup)
    {
        ALL_DSM.zeroMatrix(N, N);
        for (int i = 0; i < N; ++i)
        {
            for (int j = 0; j < N; ++j)
            {
                ALL_DSM.setItem(i, j, RAND_MAX);
            }
        }
    }

    int seq = 1; // clustering stage/level sequence number, continues across groups

    //
    // Clusters the dissimilarities matrix DSM of one group; vertexNumbers[i] is the vertex of
    // row i. DSM is destroyed. Appends the merges to the result members, starting at seq.
    //
    auto clusterGroup = [&](Matrix &DSM, const V_int &vertexNumbers) -> bool
    {
        qreal min = RAND_MAX;
        qreal max = 0;
        int imin, jmin, imax, jmax, mergedClusterIndex, deletedClusterIndex;
        qreal distanceNewCluster;

        // temporarily stores cluster members at each clustering level
        QList<int> clusteredItems;

        // maps original and clustered items per their DSM matrix index
        // so that we know that at Level X the matrix index 0 corresponds to the cluster i.e. { 1,2,4}
        QMap<int, V_int> m_clustersIndex;
        QMap<int, V_int>::iterator it;
        QMap<int, V_int>::iterator prev;

        QMap<QString, V_int>::const_iterator sit;

        // variables for diagram computation
        QList<QString> clusterPairNames;
        QString cluster1, cluster2;

        int clustersLeft = DSM.rows();

        //
        // Step 1: Assign each item to its own cluster.
        //
        for (int i = 0; i < clustersLeft; ++i)
        {
            clusteredItems.clear();
            clusteredItems << vertexNumbers.at(i);
            m_clustersIndex[i] = clusteredItems;
            if (diagram)
            {
                m_clustersByName.insert(QString::number(vertexNumbers.at(i)), clusteredItems);
            }
        }

        while (clustersLeft > 1)
        {

            if (progressCanceled())
            {
                return false;
            }

            //
            // Step 2. Find the most similar pair of clusters.
            //        Merge them into a single new cluster.
            //
            DSM.NeighboursNearestFarthest(min, max, imin, jmin, imax, jmax);
            mergedClusterIndex = (imin < jmin) ? imin : jmin;
            deletedClusterIndex = (mergedClusterIndex == imin) ? jmin : imin;

            // UPGMA needs each pre-merge cluster's member count, captured before
            // m_clustersIndex[mergedClusterIndex] is overwritten with the merged list below.
            const int sizeAtImin = m_clustersIndex[imin].size();
            const int sizeAtJmin = m_clustersIndex[jmin].size();

            m_clusteringLevel << min;

            clusteredItems.clear();
            clusteredItems = m_clustersIndex[mergedClusterIndex] + m_clustersIndex[deletedClusterIndex];

            qCDebug(lcClustering) << "Graph::graphClusteringHierarchical() -"
                     << "level" << min
                     << "seq" << seq
                     << "clusteredItems in level" << clusteredItems;

            m_clustersPerSequence.insert(seq, clusteredItems);

            if (diagram)
            {

                cluster1.clear();
                cluster2.clear();
                clusterPairNames.clear();

                for (sit = m_clustersByName.constBegin(); sit != m_clustersByName.constEnd(); ++sit)
                {
                    if (sit.value() == m_clustersIndex[mergedClusterIndex])
                    {
                        cluster1 = sit.key();
                    }
                    else if (sit.value() == m_clustersIndex[deletedClusterIndex])
                    {
                        cluster2 = sit.key();
                    }
                }
                if (cluster1.isNull() && m_clustersIndex[mergedClusterIndex].size() == 1)
                {
                    cluster1 = QString::number(m_clustersIndex[mergedClusterIndex].first());
                }
                if (cluster2.isNull() && m_clustersIndex[deletedClusterIndex].size() == 1)
                {
                    cluster2 = QString::number(m_clustersIndex[deletedClusterIndex].first());
                }

                clusterPairNames.append(cluster1);
                clusterPairNames.append(cluster2);

                m_clusterPairNamesPerSeq.insert(seq, clusterPairNames);

                m_clustersByName.insert("c" + QString::number(seq), clusteredItems);

            } // end if diagram

            // map new cluster to a matrix index
            m_clustersIndex[mergedClusterIndex] = clusteredItems;

            qCDebug(lcClustering) << "  Clustering seq:"
                     << seq << "\n"
                     << "  Level:" << min << "\n"
                     << "  Neareast neighbors: (" << imin + 1 << "," << jmin + 1 << ")"
                     << "Minimum/distance:" << min << "\n"
                     << "  Farthest neighbors: (" << imax + 1 << "," << jmax + 1 << ")"
                     << "Maximum/distance:" << max << "\n"
                     << "  Merge nearest neighbors into a single new cluster:"
                     << mergedClusterIndex + 1;

            // Remove key deletedClusterIndex and shift the next values to the left.
            it = m_clustersIndex.find(deletedClusterIndex);

            while (it != m_clustersIndex.end())
            {
                prev = it;
                ++it;
                if (it != m_clustersIndex.end())
                {
                    prev.value() = it.value();
                }
            }
            m_clustersIndex.erase(--it); // erase the last element in map

            //
            // Step 3. Compute distances (or similarities) between
            //        the single new cluster and the old clusters
            //
            int j = mergedClusterIndex;

            for (int i = 0; i < clustersLeft; i++)
            {
                if (i == deletedClusterIndex)
                {
                    continue;
                }

                switch (method)
                {
                case Clustering::Single_Linkage: //"single-linkage":
                    if (i == j)
                    {
                        distanceNewCluster = 0;
                    }
                    else
                    {
                        distanceNewCluster = (DSM.item(i, imin) < DSM.item(i, jmin)) ? DSM.item(i, imin) : DSM.item(i, jmin);
                    }
                    break;

                case Clustering::Complete_Linkage: // "complete-linkage":
                    if (i == j)
                    {
                        distanceNewCluster = 0;
                    }
                    else
                    {
                        distanceNewCluster = (DSM.item(i, imin) > DSM.item(i, jmin)) ? DSM.item(i, imin) : DSM.item(i, jmin);
                    }
                    break;

                case Clustering::Average_Linkage: // WPGMA: unweighted mean of the two prior distances
                    if (i == j)
                    {
                        distanceNewCluster = 0;
                    }
                    else
                    {
                        distanceNewCluster = (DSM.item(i, imin) + DSM.item(i, jmin)) / 2;
                    }
                    break;

                case Clustering::Average_Linkage_UPGMA: // UPGMA: mean weighted by old cluster sizes
                    if (i == j)
                    {
                        distanceNewCluster = 0;
                    }
                    else
                    {
                        distanceNewCluster = (sizeAtImin * DSM.item(i, imin) + sizeAtJmin * DSM.item(i, jmin))
                                             / (qreal)(sizeAtImin + sizeAtJmin);
                    }
                    break;

                default:
                    distanceNewCluster = (DSM.item(i, imin) < DSM.item(i, jmin)) ? DSM.item(i, imin) : DSM.item(i, jmin);
                    break;
                }

                DSM.setItem(i, j, distanceNewCluster);
                DSM.setItem(j, i, distanceNewCluster);
            }

            DSM.deleteRowColumn(deletedClusterIndex);

            clustersLeft--;
            seq++;

            //
            // Step 4. Repeat steps 2 and 3 until all remaining items/clusters
            //        are clustered into a single cluster
            //

        } // end while clustersLeft

        return true;
    };

    QString pMsg = tr("Computing Hierarchical Clustering. \nPlease wait...");
    progressStatus(pMsg);

    for (const V_int &rows : std::as_const(groupRows))
    {
        const int g = rows.size();

        V_int vertexNumbers;
        vertexNumbers.reserve(g);
        for (int r : rows)
        {
            vertexNumbers << vertexOfRow.at(r);
        }

        // The group's rows and columns of the input matrix.
        Matrix SUB;
        if (singleGroup)
        {
            SUB = STR_EQUIV;
        }
        else
        {
            SUB.zeroMatrix(g, g);
            for (int a = 0; a < g; ++a)
            {
                for (int b = 0; b < g; ++b)
                {
                    SUB.setItem(a, b, STR_EQUIV.item(rows.at(a), rows.at(b)));
                }
            }
        }

        // compute, if needed, the dissimilarities matrix
        Matrix DSM; // dissimilarities matrix. Note: will be destroyed in the end.
        switch (metric)
        {
        case METRIC_NONE:
            DSM = SUB;
            break;
        case METRIC_JACCARD_INDEX:
        case METRIC_MANHATTAN_DISTANCE:
        case METRIC_HAMMING_DISTANCE:
        case METRIC_EUCLIDEAN_DISTANCE:
        case METRIC_CHEBYSHEV_MAXIMUM:
            createMatrixDissimilarities(SUB, DSM, metric, varLocation, diagonal, considerWeights);
            break;
        default:
            progressStatus("ERROR computing dissimilarities matrix");
            return false;
        }

        if (progressCanceled())
        {
            return false;
        }

        if (DSM.illDefined())
        {
            progressStatus("ERROR computing dissimilarities matrix");
            return false;
        }

        // keep the dissimilarities that are clustered, for the caller
        if (singleGroup)
        {
            STR_EQUIV = DSM;
        }
        else
        {
            for (int a = 0; a < g; ++a)
            {
                for (int b = 0; b < g; ++b)
                {
                    ALL_DSM.setItem(rows.at(a), rows.at(b), DSM.item(a, b));
                }
            }
        }

        ClusteringGroup group;
        group.members = vertexNumbers;
        const int firstSeq = seq;

        if (!clusterGroup(DSM, vertexNumbers))
        {
            return false;
        }

        if (seq > firstSeq)
        {
            group.firstSeq = firstSeq;
            group.lastSeq = seq - 1;
        }
        m_clusteringGroups << group;
    }

    if (!singleGroup)
    {
        STR_EQUIV = ALL_DSM;
    }

    qCDebug(lcClustering) << "Graph::graphClusteringHierarchical() - finished,"
                          << m_clusteringGroups.size() << "group(s)";

    return true;
}
