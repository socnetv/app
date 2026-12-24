/**
 * @file parser.cpp
 * @brief Implements the Parser class for reading and interpreting various network data formats, including adjacency matrices and sociomatrices.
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

#include "parser.h"

#include <QFile>
#include <QFileInfo>
#include <QTextStream>
#include <QString>
#include <QtDebug> //used for qDebug messages
#include <QPointF>
#include <QElapsedTimer>
#include <QXmlStreamReader>

#include "graph.h" //needed for setParent

using namespace std;

Q_LOGGING_CATEGORY(lcParser, "socnetv.parser")

Parser::Parser()
{
    qCDebug(lcParser) << "Parser constructor, on thread:" << this->thread();
}

Parser::~Parser()
{
    qCDebug(lcParser) << "**** Parser destructor on thread:" << this->thread()
             << " clearing hashes... ";
    nodeHash.clear();
    keyFor.clear();
    keyName.clear();
    keyType.clear();
    keyDefaultValue.clear();
    edgesMissingNodesHash.clear();
    edgeMissingNodesList.clear();
    edgeMissingNodesListData.clear();
    firstModeMultiMap.clear();
    secondModeMultiMap.clear();
    if (xml != 0)
    {
        qCDebug(lcParser) << "**** clearing xml reader object ";
        xml->clear();
        delete xml;
        xml = 0;
    }
}

void Parser::setParseSink(SocNetV::IO::IGraphParseSink *sink)
{
    m_parseSink = sink;
}
void Parser::setOwnedParseSink(std::unique_ptr<SocNetV::IO::IGraphParseSink> sink)
{
    m_ownedParseSink = std::move(sink);
    m_parseSink = m_ownedParseSink.get();
}
/**
 * @brief The dispatch table: one entry per format with a parser, mapping its FileType to the
 *        parseAs*() function that reads it.
 */
const QList<QPair<int, Parser::ParseFunction>> &Parser::parserTable()
{
    static const QList<QPair<int, ParseFunction>> table = {
        {FileType::GRAPHML, &Parser::parseAsGraphML},
        {FileType::PAJEK, &Parser::parseAsPajek},
        {FileType::ADJACENCY, &Parser::parseAsAdjacency},
        {FileType::GRAPHVIZ, &Parser::parseAsDot},
        {FileType::UCINET, &Parser::parseAsDL},
        {FileType::GML, &Parser::parseAsGML},
        {FileType::EDGELIST_WEIGHTED, &Parser::parseAsEdgeListWeighted},
        {FileType::EDGELIST_SIMPLE, &Parser::parseAsEdgeListSimple},
        {FileType::TWOMODE, &Parser::parseAsTwoModeSociomatrix},
        {FileType::GDELT_GKG, &Parser::parseAsGdeltGkg},
        {FileType::GDELT_EVENTS, &Parser::parseAsGdeltEvents}};
    return table;
}

/**
 * @brief The parse function of a FileType, or nullptr if the format has none.
 */
Parser::ParseFunction Parser::parseFunctionFor(int fileType)
{
    for (const auto &entry : parserTable())
    {
        if (entry.first == fileType)
            return entry.second;
    }
    return nullptr;
}

/**
 * @brief The FileType of every format this parser can read, in dispatch-table order.
 *
 * What load() dispatches on. The format registry lists the same formats as canImport; the
 * --check-formats check compares the two.
 */
QList<int> Parser::supportedFileTypes()
{
    QList<int> types;
    for (const auto &entry : parserTable())
        types << entry.first;
    return types;
}

/**
 * @brief Loads the data of the given network file and parses it with the parser of the given format.
 *
 * The parser comes from the dispatch table (parserTable()), which has one entry per format. A format
 * without an entry, including FileType::NOT_SAVED and FileType::UNRECOGNIZED, is not read as another
 * format: the load ends with the error "No parser for file format N" through the sink's fileLoaded().
 *
 * @param fileName
 * @param codecName
 * @param defNodeSize
 * @param defNodeColor
 * @param defNodeShape
 * @param defNodeNumberColor
 * @param defNodeNumberSize
 * @param defNodeLabelColor
 * @param defNodeLabelSize
 * @param defEdgeColor
 * @param width
 * @param height
 * @param format
 * @param sm_mode
 * @param delim
 */
void Parser::load(const QString &fileName,
                  const QString &codecName,
                  const int &defNodeSize,
                  const QString &defNodeColor,
                  const QString &defNodeShape,
                  const QString &defNodeNumberColor,
                  const int &defNodeNumberSize,
                  const QString &defNodeLabelColor,
                  const int &defNodeLabelSize,
                  const QString &defEdgeColor,
                  const int &canvasWidth,
                  const int &canvasHeight,
                  const int &format,
                  const QString &delim,
                  const int &sm_mode,
                  const bool &sm_has_labels)
{

    ParseConfig cfg{
        /* fileName */ fileName,
        /* codecName */ codecName,
        /* fileFormat */ format,
        /* delim */ delim,
        /* sm_mode */ sm_mode,
        /* sm_has_labels */ sm_has_labels,
        /* initNodeSize */ defNodeSize,
        /* initNodeColor */ defNodeColor,
        /* initNodeShape */ defNodeShape,
        /* initNodeNumberColor */ defNodeNumberColor,
        /* initNodeNumberSize */ defNodeNumberSize,
        /* initNodeLabelColor */ defNodeLabelColor,
        /* initNodeLabelSize */ defNodeLabelSize,
        /* initEdgeColor */ defEdgeColor,
        /* gwWidth */ canvasWidth,
        /* gwHeight */ canvasHeight};

    qCDebug(lcParser) << "Parser::load() current thread:" << QThread::currentThread()
             << " affinity thread:" << this->thread()
             << "loading file:" << cfg.fileName
             << "codecName" << cfg.codecName;

    initNodeSize = cfg.initNodeSize;
    initNodeColor = cfg.initNodeColor;
    initNodeShape = cfg.initNodeShape;
    initNodeNumberColor = cfg.initNodeNumberColor;
    initNodeNumberSize = cfg.initNodeNumberSize;
    initNodeLabelColor = cfg.initNodeLabelColor;
    initNodeLabelSize = cfg.initNodeLabelSize;

    initEdgeColor = cfg.initEdgeColor;

    m_textCodecName = cfg.codecName;
    networkName = (cfg.fileName.split("/")).last();
    gwWidth = cfg.gwWidth;
    gwHeight = cfg.gwHeight;
    fileFormat = cfg.fileFormat;
    two_sm_mode = cfg.sm_mode;

    edgeDirType = EdgeType::Directed;
    arrows = true;
    bezier = false;
    randX = 0;
    randY = 0;
    fileLoaded = false;

    if (!cfg.delim.isNull() && !cfg.delim.isEmpty())
    {
        delimiter = cfg.delim;
    }
    else
    {
        delimiter = " ";
    }

    xml = 0;

    qCDebug(lcParser) << "Initial networkName:" << networkName
             << "requested fileFormat: " << fileFormat
             << "delim:" << cfg.delim << "delimiter" << delimiter;

    errorMessage = QString();

    // Start a timer.
    QElapsedTimer computationTimer;
    computationTimer.start();

    // Try to open the file
    qCDebug(lcParser) << "Opening file...";
    QFile file(cfg.fileName);
    if (!file.open(QIODevice::ReadOnly))
    {
        qint64 elapsedTime = computationTimer.elapsed();
        qCDebug(lcParser) << "Cannot open file" << cfg.fileName;
        errorMessage = tr("Cannot open file: %1").arg(cfg.fileName);
        if (m_parseSink)
        {
            m_parseSink->fileLoaded(FileType::UNRECOGNIZED,
                                    QString(),
                                    QString(),
                                    0,
                                    0,
                                    false,
                                    elapsedTime,
                                    errorMessage);
        }

        return;
    }

    // Get the canonical path of the file to load (only the path)
    fileDirPath = QFileInfo(cfg.fileName).canonicalPath();

    // Read the file into a byte array
    qCDebug(lcParser) << "Reading the whole file into a byte array...";
    QByteArray rawData = file.readAll();

    // Close the file
    file.close();

    const ParseFunction parse = parseFunctionFor(fileFormat);
    if (parse)
    {
        fileLoaded = (this->*parse)(rawData, cfg);
    }
    else
    {
        errorMessage = tr("No parser for file format %1.").arg(fileFormat);
        qCDebug(lcParser) << errorMessage;
    }

    // Store computation time
    qint64 elapsedTime = computationTimer.elapsed();

    if (fileLoaded)
    {
        qCDebug(lcParser) << "[PARSER] emit signal fileLoaded:"
                 << "fileFormat" << fileFormat
                 << "edgeDirType" << edgeDirType
                 << "totalLinks(parser)" << totalLinks
                 << "totalNodes" << totalNodes;
        if (m_parseSink)
        {
            m_parseSink->fileLoaded(fileFormat,
                                    cfg.fileName,
                                    networkName,
                                    totalNodes,
                                    totalLinks,
                                    edgeDirType,
                                    elapsedTime);
        }
    }
    else if (errorMessage != QString())
    {
        if (m_parseSink)
        {
            m_parseSink->fileLoaded(FileType::UNRECOGNIZED,
                                    QString(),
                                    QString(),
                                    0,
                                    0,
                                    false,
                                    elapsedTime,
                                    errorMessage);
        }

        return;
    }

    qCDebug(lcParser) << "**** Parser finished. Emitting finished() signal. ";

    emit finished("Parser::load() - reach end");
}

