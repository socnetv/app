/**
 * @file graphvertex.h
 * @brief Declares the GraphVertex class for representing and managing vertices in the network graph structure.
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

#ifndef GRAPHVERTEX_H
#define GRAPHVERTEX_H

#include <QString>
#include <QStringList>
#include <QHash>
#include <QMultiHash>
#include <QList>
#include <QPointF>
#include <QPair>

#include <map>

#include "global.h"

SOCNETV_USE_NAMESPACE

using namespace std;

class Graph;


typedef QList<int> L_int;

typedef QHash<int,QString> H_IntToStr;
typedef QHash <QString, int> H_StrToInt;

// pair_f_b: (weight, enabled) for one edge.
// pair_i_fb: (relation, pair_f_b) - which relation this edge entry belongs to, plus its weight/
// enabled state. A single multirelational network can have several entries for the same
// neighbor, one per relation, which is exactly why H_edges is a *Multi*Hash, not a plain Hash.
// H_edges: keyed by the OTHER vertex's number (int), one entry per (relation, edge) pair to
// that vertex - m_outEdges (source's view, weight/color/label-bearing) and m_inEdges (target's
// view, weight only) both use this shape. To read straight off an iterator without a second
// lookup: eit.key() = neighbor vertex number, eit.value().first = relation,
// eit.value().second.first = weight, eit.value().second.second = enabled. See
// GraphVertex::hasEdgeTo() for the canonical single-relation lookup, or
// graph_distance_facade.cpp's BFS for the single-pass iteration pattern.
typedef QPair <qreal, bool> pair_f_b;
typedef QPair <int, pair_f_b > pair_i_fb;
typedef QMultiHash < int, pair_i_fb > H_edges;


/**
 * @class GraphVertex
 * @brief Plain QtCore value class (not a QObject, WS3 M2) representing a vertex and its
 * adjacency. Notifies the UI layer of edge-visibility changes via a plain call to its
 * owning Graph (Graph::notifyEdgeVisibilityChanged / notifyEdgesVisibilityBatch) rather
 * than emitting its own signal.
 */
class GraphVertex {

public:

    GraphVertex(Graph* parentGraph,
                const int &name,
                const int &relation,
                const int &size,
                const QString &color,
                const QString &numColor,
                const int &numSize,
                const QString &label,
                const QString &labelColor,
                const int &labelSize,
                const QPointF &p,
                const QString &shape,
                const QString &iconPath,
                const int &edgesEstimate = 2000,
                const QHash<QString,QString> &nodeAttr = QHash<QString,QString>()
    );

    ~GraphVertex();

    int number() const;
    void setNumber(const int &number);

    void setEnabled(const bool &status);
    bool isEnabled () const;

    void setSize(const int &size );
    int size() const;

    void setShape(const QString &shape, const QString &iconPath = QString());
    QString shape() const;
    QString shapeIconPath();

    void setColor(const QString &color);
    QString color() const;
    QString colorToPajek();

    void setNumberColor (const QString &color);
    QString numberColor() const;

    void setNumberSize (const int &size);
    int numberSize() const;

    void setNumberDistance (const int &distance);
    int numberDistance() const;

    void setLabel (const QString &label);
    QString label() const;

    void setLabelColor (const QString &labelColor);
    QString labelColor() const;

    void setLabelSize(const int &size);
    int labelSize() const;

    void setLabelDistance (const int &distance);
    int labelDistance() const;

    void setCustomAttributes(QHash<QString,QString> customAttributes);
    QHash<QString,QString> customAttributes() const;

    void setX(const qreal &x);
    qreal x() const;

    void setY(const qreal &y);
    qreal y() const;

    void setPos (QPointF &p);
    QPointF pos () const;

    void set_dispX (qreal x);
    void set_dispY (qreal y);
    QPointF & disp();

    QList<EdgeVisibilityChange> setRelation(int newRel);

    void addOutEdge (const int &v2, const qreal &weight, const QString &color=QString(), const QString &label=QString());
    qreal hasEdgeTo(const int &v, const bool &allRelations=false);
    void removeOutEdge (const int target, const bool &allRelations=false);
    void setOutEdgeWeight (const int &target, const qreal &weight);
    void setOutEdgeEnabled (const int &target, bool);
    void setOutLinkColor(const int &v2, const QString &color);
    QString outLinkColor(const int &v2);
    void setOutEdgeLabel(const int &v2, const QString &label);
    QString outEdgeLabel(const int &v2) const;
    void setOutEdgeCustomAttributes(const int &v2, const QHash<QString,QString> &attrs);
    QHash<QString,QString> outEdgeCustomAttributes(const int &v2) const;

    void addInEdge(const int &v1, const qreal &weight);
    qreal hasEdgeFrom (const int &v, const bool &allRelations=false);
    void removeInEdge(const int source, const bool &allRelations=false);
    void forgetNeighbor(const int &v);
    void setInEdgeWeight (const int &source, const qreal &weight);
    void setInEdgeEnabled (const int &source, bool);

    int outEdgesCount();
    int outEdgesCountConst() const ;

    int inEdgesCount();
    int inEdgesCountConst() const ;

    bool isOutLinked() const;
    bool isInLinked() const;

    void setIsolated(bool isolated);
    bool isIsolated() const;

    const H_edges& outEdges() const { return m_outEdges; }
    QHash<int, qreal> outEdgesEnabledHash(const bool &allRelations=false);
    QHash<int,qreal>* outEdgesAllRelationsUniqueHash();

    const H_edges& inEdges() const { return m_inEdges; }
    QHash<int,qreal>* inEdgesEnabledHash();
    QHash<int,qreal> reciprocalEdgesHash();
    QList<int> reciprocalNeighborhoodList();

    int degreeOut();
    int outDegreeConst();
    int degreeIn();
    int inDegreeConst();
    int localDegree();

    QList<EdgeVisibilityChange> setEnabledEdgesByRelation(const int relation, const bool status);
    QList<EdgeVisibilityChange> setEnabledUnilateralEdges(const bool &status=false);

    void setEccentricity(const qreal &c);
    qreal eccentricity();

    //used in reciprocity report
    void setOutEdgesReciprocated(int outEdgesSym=-1) { m_outEdgesSym = (outEdgesSym!=-1) ?  outEdgesSym :  m_outEdgesSym+1;  }
    int outEdgesReciprocated() { return m_outEdgesSym; }

    void setOutEdgesNonSym(int outEdgesNonSym=-1) { m_outEdgesNonSym = (outEdgesNonSym!=-1) ?  outEdgesNonSym :  m_outEdgesNonSym+1;  }
    int outEdgesNonSym() { return m_outEdgesNonSym;  }

    void setInEdgesNonSym(int inEdgesNonSym=-1) { m_inEdgesNonSym = (inEdgesNonSym!=-1) ?  inEdgesNonSym :  m_inEdgesNonSym+1;  }
    int inEdgesNonSym() { return m_inEdgesNonSym; }

    void setDC (const qreal &c){ m_DC=c;} 	/* Sets vertex Degree Centrality*/
    void setSDC (const qreal &c ) { m_SDC=c;}	/* Sets standard vertex Degree Centrality*/
    qreal DC() { return m_DC;}          /* Returns vertex Degree Centrality*/
    qreal SDC() { return m_SDC;}		/* Returns standard vertex Degree Centrality*/

    /* Signed degree centrality (WS18 P3) - out-degree only, no standardized/graph-wide stats. */
    void setSignedDegreePos (const qreal &c) { m_signedDegreePos=c; }
    void setSignedDegreeNeg (const qreal &c) { m_signedDegreeNeg=c; }
    void setSignedDegreeRatio (const qreal &c) { m_signedDegreeRatio=c; }
    void setSignedDegreeNet (const qreal &c) { m_signedDegreeNet=c; }
    qreal signedDegreePos() { return m_signedDegreePos; }
    qreal signedDegreeNeg() { return m_signedDegreeNeg; }
    qreal signedDegreeRatio() { return m_signedDegreeRatio; }
    qreal signedDegreeNet() { return m_signedDegreeNet; }

    /* Structural balance clusterizability faction (WS18 #304) - 0 or 1, only meaningful when
       Graph::graphClusterizability() returned true. */
    void setFaction (const int &f) { m_faction=f; }
    int faction() { return m_faction; }

    /* Side (0 or 1) of a best two-faction split of a signed network (WS18 frustration index) -
       the split that disagrees with the fewest ties. Only meaningful after
       Graph::graphFrustration() returned true; unlike faction(), defined for networks that are
       not clusterizable too. */
    void setBestSplit (const int &s) { m_bestSplit=s; }
    int bestSplit() { return m_bestSplit; }

    void setDistanceSum (const qreal &c) { m_distanceSum = c; }
    qreal distanceSum () { return m_distanceSum; }
    void setCC (const qreal &c){ m_CC=c;}		/* sets vertex Closeness Centrality*/
    void setSCC (const qreal &c ) { m_SCC=c;}	/* sets standard vertex Closeness Centrality*/
    qreal CC() { return m_CC;}		/* Returns vertex Closeness Centrality*/
    qreal SCC() { return m_SCC; }		/* Returns standard vertex Closeness Centrality*/

    void setIRCC (const qreal &c){ m_IRCC=c;}		/* sets vertex IRCC */
    void setSIRCC (const qreal &c ) { m_SIRCC=c;}	/* sets standard vertex IRCC */
    qreal IRCC() { return m_IRCC;}		/* Returns vertex IRCC */
    qreal SIRCC() { return m_SIRCC; }		/* Returns standard vertex IRCC*/

    void setBC(const qreal &c){ m_BC=c;}		/* sets s vertex Betweenness Centrality*/
    void setSBC (const qreal &c ) { m_SBC=c;}	/* sets standard vertex Betweenness Centrality*/
    qreal BC() { return m_BC;}		/* Returns vertex Betweenness Centrality*/
    qreal SBC() { return m_SBC; }		/* Returns standard vertex Betweenness Centrality*/

    void setSC (const qreal &c){ m_SC=c;}  	/* sets vertex Stress Centrality*/
    void setSSC (const qreal &c ) { m_SSC=c;}	/* sets standard vertex Stress Centrality*/
    qreal SC() { return m_SC;}		/* Returns vertex Stress Centrality*/
    qreal SSC() { return m_SSC; }		/* Returns standard vertex Stress Centrality*/

    void setEC(const qreal &dist) { m_EC=dist;}	/* Sets max Geodesic Distance to all other vertices*/
    void setSEC(const qreal &c) {m_SEC=c;}
    qreal EC() { return m_EC;}		/* Returns max Geodesic Distance to all other vertices*/
    qreal SEC() { return m_SEC;}

    void setPC (const qreal &c){ m_PC=c;}		/* sets vertex Power Centrality*/
    void setSPC (const qreal &c ) { m_SPC=c;}	/* sets standard vertex Power Centrality*/
    qreal PC() { return m_PC;}		/* Returns vertex Power Centrality*/
    qreal SPC() { return m_SPC; }		/* Returns standard vertex Power Centrality*/

    void setIC (const qreal &c){ m_IC=c;}		/* sets vertex Information Centrality*/
    void setSIC (const qreal &c ) { m_SIC=c;}	/* sets standard vertex Information Centrality*/
    qreal IC() { return m_IC;}		/* Returns vertex Information  Centrality*/
    qreal SIC() { return m_SIC; }		/* Returns standard vertex Information Centrality*/

    void setDP (const qreal &c){ m_DP=c;} 	/* Sets vertex Degree Prestige */
    void setSDP (const qreal &c ) { m_SDP=c;}	/* Sets standard vertex Degree Prestige */
    qreal DP() { return m_DP;}		/* Returns vertex Degree Prestige */
    qreal SDP() { return m_SDP;}		/* Returns standard vertex Degree Prestige */

    void setPRP (const qreal &c){ m_PRC=c;}		/* sets vertex PageRank*/
    void setSPRP (const qreal &c ) { m_SPRC=c;}	/* sets standard vertex PageRank*/
    qreal PRP() { return m_PRC;}		/* Returns vertex PageRank */
    qreal SPRP() { return m_SPRC; }		/* Returns standard vertex PageRank*/

    void setPP (const qreal &c){ m_PP=c;}		/* sets vertex Proximity Prestige */
    void setSPP (const qreal &c ) { m_SPP=c;}	/* sets standard vertex Proximity Prestige */
    qreal PP() { return m_PP;}		/* Returns vertex Proximity Prestige */
    qreal SPP() { return m_SPP; }		/* Returns standard vertex Proximity Prestige */

    qreal CLC() { return m_CLC;	}
    void setCLC(const qreal &clucof)  { m_CLC=clucof; m_hasCLC=true; }
    bool hasCLC() {  return m_hasCLC; }

    void setEVC (const qreal &c){ m_EVC=c;} 	/* Sets vertex Degree Centrality*/
    void setSEVC (const qreal &c ) { m_SEVC=c;}	/* Sets standard vertex Degree Centrality*/
    qreal EVC() { return m_EVC;}		/* Returns vertex Degree Centrality*/
    qreal SEVC() { return m_SEVC;}		/* Returns standard vertex Degree Centrality*/

    void setKC (const qreal &c){ m_KC=c;}		/* Sets vertex Katz Centrality */
    void setSKC (const qreal &c ) { m_SKC=c;}	/* Sets standard vertex Katz Centrality */
    qreal KC() { return m_KC;}		/* Returns vertex Katz Centrality */
    qreal SKC() { return m_SKC;}		/* Returns standard vertex Katz Centrality */

    void setBPC (const qreal &c){ m_BPC=c;}		/* Sets vertex Bonacich Power Centrality */
    void setSBPC (const qreal &c ) { m_SBPC=c;}	/* Sets standard vertex Bonacich Power Centrality */
    qreal BPC() { return m_BPC;}		/* Returns vertex Bonacich Power Centrality */
    qreal SBPC() { return m_SBPC;}		/* Returns standard vertex Bonacich Power Centrality */

    /* PN Centrality (WS18 P3, Everett & Borgatti 2014) - single raw score, no standardized
     * variant (the reference formula doesn't define one). */
    void setPN (const qreal &c) { m_PN = c; }
    qreal PN() { return m_PN; }


    int cliques (const int &ofSize);

    void cliqueAdd (const QList<int> &clique);

    void clearCliques() {  m_cliques.clear();    }

    //Hashes of all outbound and inbound edges of this vertex.
    H_edges m_outEdges, m_inEdges;

protected:

private:
    Graph *m_graph;
    int m_number,  m_outEdgesCounter, m_inEdgesCounter, m_outDegree, m_inDegree, m_localDegree;
    int m_outEdgesNonSym, m_inEdgesNonSym, m_outEdgesSym;
    int m_size, m_labelSize, m_numberSize, m_numberDistance, m_labelDistance;
    int m_curRelation;
    bool m_enabled, m_hasCLC, m_isolated;
    double m_x, m_y;
    qreal m_Eccentricity, m_CLC;
    qreal m_EC, m_SEC;
    qreal m_DC, m_SDC, m_DP, m_SDP, m_CC, m_SCC, m_BC, m_SBC, m_IRCC, m_SIRCC, m_SC, m_SSC;
    qreal m_signedDegreePos, m_signedDegreeNeg, m_signedDegreeRatio, m_signedDegreeNet;
    int m_faction = 0;
    int m_bestSplit = 0;
    qreal m_PC, m_SPC, m_SIC, m_IC, m_SPRC, m_PRC;
    qreal m_PP, m_SPP, m_EVC, m_SEVC;
    qreal m_KC, m_SKC, m_BPC, m_SBPC;
    qreal m_PN;
    qreal m_distanceSum;

    QString m_color, m_numberColor, m_label, m_labelColor, m_shape, m_iconPath;
    QPointF m_disp;

    QHash<QString,QString> m_customAttributes;
    QMultiHash <int, L_int> m_cliques;
    H_IntToStr m_outLinkColors, m_outEdgeLabels;
    QHash<int, QHash<QString,QString>> m_outEdgeCustomAttributes;

    //FIXME vertex coords



};

#endif
