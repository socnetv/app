/**
 * @file main.cpp
 * @brief Entry point for the SocNetV application, initializing the application and starting the main event loop.
 * @details This file contains the `main()` function, which sets up the application environment, reads and checks the command-line options, creates the main window, and runs the event loop.
 *          The options that open a network (`--format`, `--delimiter`, `--labels`, `--two-mode`, `--gdelt-*`) are checked by SocNetV::IO::openRequestFromArguments() before any window opens: a bad value prints the valid ones and exits with status 2. The exit status is 1 if a load requested with `--format` failed.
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


#include <QApplication>		//core Qt functionality
#include <QFile>
#include <QTranslator>		//for text translations
#include <QLocale>
#include <QSurfaceFormat>
#include <QCommandLineParser>
#include "mainwindow.h"		//main application window
#include "graph/io/open_options.h"
#include "graph/io/format_registry.h"
#include <QTextStream>

using namespace std;

int main(int argc, char *argv[])
{

    //
    // Set the global default surface format to enable multisampling
    // used by default in QOpenGLContext, QWindow, QOpenGLWidget and similar classes.
    //
    QSurfaceFormat fmt;
    fmt.setSamples(4);
    QSurfaceFormat::setDefaultFormat(fmt);

    //
    // Create the application instance
    //
    QApplication app(argc, argv);

    // Check that the default stylesheet is available in the resources
    Q_ASSERT(QFile(":/qss/default.qss").exists());

    //
    // Setup app translations
    //
    // Todo update/remove translations
    QTranslator tor( 0 );
    QLocale locale;

    // set the location where .qm files are in load() below as the last parameter instead of "."
    // for development, use "/" to use the english original as
    // .qm files are stored in the base project directory.

    if (!tor.load(QString("socnetv.") + locale.name(), ".")) {
        qWarning() << "Translation file not found for locale" << locale.name() << "- continuing with defaults.";
    } else {
        app.installTranslator(&tor);
    }

    //
    // Set application basic info
    //
    app.setOrganizationName("socnetv");
    app.setOrganizationDomain("socnetv.org");
    app.setApplicationDisplayName("Social Network Visualizer v" + VERSION);   // Used in widgets

    app.setApplicationName("Social Network Visualizer");    // used by windowing system
    app.setDesktopFileName("org.socnetv.SocNetV");          // associates the window with its .desktop file (Wayland app id)
    app.setApplicationVersion(VERSION);

    //
    // Setup the command line parser
    //
    QCommandLineParser parser;

    QString cmdDescr = "\nSocial Network Visualizer, version " + (VERSION) + "\n\n"
            "Copyright: Dimitris B. Kalamaras \n" +
            "License: GPL3" + "\n" +
            "Website: https://socnetv.org\n";

    parser.setApplicationDescription(cmdDescr);

    parser.addHelpOption();
    parser.addVersionOption();

    parser.addPositionalArgument( "file",
                                  QCoreApplication::translate("main", "Network file to load on startup, e.g. `socnetv file.net`. Without --format the Open dialog asks for the options; with --format the file opens without a dialog. With --format gdelt_gkg or gdelt_events every file given is read into one network.")
                                  );

    // A boolean option for progress dialogs
    QCommandLineOption showProgressOption(QStringList() << "p" << "progress", QCoreApplication::translate("main", "Force showing progress dialogs/bars during computations."));
    parser.addOption(showProgressOption);

    // A boolean option to override maximized display
    QCommandLineOption showUnMaximizedOption(QStringList() << "nm" << "notmaximized", QCoreApplication::translate("main", "Do not maximize the app window."));
    parser.addOption(showUnMaximizedOption);

    // A boolean option for full screen display
    QCommandLineOption showFullScreenOption(QStringList() << "f" << "fullscreen", QCoreApplication::translate("main", "Show in full screen mode."));
    parser.addOption(showFullScreenOption);

    // An option to enable debug messges with a verbosity value
    QCommandLineOption showDebugOption(QStringList() << "d" << "debug",
                                       QCoreApplication::translate("main", "Print debug messages to stdout/console. Available verbosity <level>s: 'none', 'min' or 'full'. Default: 'min'."),
                                       QCoreApplication::translate("main", "level"));
    parser.addOption(showDebugOption);

    // An option to load the startup file with a specific text codec, bypassing the
    // "Preview file & Choose Encoding" dialog. See #261.
    QCommandLineOption encodingOption(QStringList() << "encoding",
                                      QCoreApplication::translate("main", "Load the startup <file> with this text encoding (e.g. 'UTF-8'), bypassing the encoding preview dialog. An unknown name is an error."),
                                      QCoreApplication::translate("main", "encoding"));
    parser.addOption(encodingOption);

    // Options that open the startup file without any dialog. --format switches the dialog off.
    const QString fmtHelp = SocNetV::IO::validFormatArguments();
    QCommandLineOption formatOption(QStringList() << "format",
                                    QCoreApplication::translate("main", "Open <file> without the Open dialog, as this format: %1.").arg(fmtHelp),
                                    QCoreApplication::translate("main", "format"));
    parser.addOption(formatOption);
    QCommandLineOption delimiterOption(QStringList() << "delimiter",
                                       QCoreApplication::translate("main", "With --format: the column delimiter of an adjacency matrix or edge list: %1.").arg(SocNetV::IO::validDelimiterNames()),
                                       QCoreApplication::translate("main", "delimiter"));
    parser.addOption(delimiterOption);
    QCommandLineOption labelsOption(QStringList() << "labels",
                                    QCoreApplication::translate("main", "With --format adjacency: 1 if the first line is a # comment with the node labels, else 0. Default: detected."),
                                    QCoreApplication::translate("main", "0|1"));
    parser.addOption(labelsOption);
    QCommandLineOption twoModeOption(QStringList() << "two-mode",
                                     QCoreApplication::translate("main", "With --format twomode: import as %1. Default: bipartite.").arg(SocNetV::IO::validTwoModeNames()),
                                     QCoreApplication::translate("main", "mode"));
    parser.addOption(twoModeOption);
    QCommandLineOption gdeltEntityOption(QStringList() << "gdelt-entity", QCoreApplication::translate("main", "With --format gdelt_gkg: node type: persons, organizations, themes or locations."), QCoreApplication::translate("main", "type"));
    QCommandLineOption gdeltMinWeightOption(QStringList() << "gdelt-min-weight", QCoreApplication::translate("main", "With --format gdelt_gkg or gdelt_events: keep only ties seen this many times or more."), QCoreApplication::translate("main", "int"));
    QCommandLineOption gdeltMaxEntitiesOption(QStringList() << "gdelt-max-entities", QCoreApplication::translate("main", "With --format gdelt_gkg: skip articles listing more distinct entities than this. 0 = no limit."), QCoreApplication::translate("main", "int"));
    QCommandLineOption gdeltColorByToneOption(QStringList() << "gdelt-color-by-tone", QCoreApplication::translate("main", "With --format gdelt_gkg: color ties by mean tone."));
    QCommandLineOption gdeltActorsOption(QStringList() << "gdelt-actors", QCoreApplication::translate("main", "With --format gdelt_events: a node is the full CAMEO actor code (full) or its country (country)."), QCoreApplication::translate("main", "level"));
    QCommandLineOption gdeltWeightOption(QStringList() << "gdelt-weight", QCoreApplication::translate("main", "With --format gdelt_events: tie weight is the number of events (events) or the mean Goldstein scale (goldstein)."), QCoreApplication::translate("main", "mode"));
    QCommandLineOption gdeltEventClassOption(QStringList() << "gdelt-event-class", QCoreApplication::translate("main", "With --format gdelt_events: all, cooperation or conflict events."), QCoreApplication::translate("main", "class"));
    QCommandLineOption gdeltRootOnlyOption(QStringList() << "gdelt-root-only", QCoreApplication::translate("main", "With --format gdelt_events: root events only."));
    QCommandLineOption gdeltUndirectedOption(QStringList() << "gdelt-undirected", QCoreApplication::translate("main", "With --format gdelt_events: merge both directions into one undirected tie."));
    QCommandLineOption gdeltColorByGoldsteinOption(QStringList() << "gdelt-color-by-goldstein", QCoreApplication::translate("main", "With --format gdelt_events: color ties by mean Goldstein scale."));
    for (const QCommandLineOption *o : {&gdeltEntityOption, &gdeltMinWeightOption, &gdeltMaxEntitiesOption, &gdeltColorByToneOption, &gdeltActorsOption,
                                        &gdeltWeightOption, &gdeltEventClassOption, &gdeltRootOnlyOption, &gdeltUndirectedOption, &gdeltColorByGoldsteinOption})
        parser.addOption(*o);

    // An option to run a plain-text interactive script after startup. See #261.
    QCommandLineOption interactiveScriptOption(QStringList() << "interactive-script",
                                               QCoreApplication::translate("main", "Run the interactive script at <path> after startup. One command per line: 'delay X' (wait X seconds) or 'new' (File > New)."),
                                               QCoreApplication::translate("main", "path"));
    parser.addOption(interactiveScriptOption);

    // Process the actual command line arguments given by the user
    parser.process(app);

    // Read positional arguments
    const QStringList args = parser.positionalArguments();
    QString fileName;
    if ( !args.isEmpty() ) {
        fileName= args.at(0);
    }

    bool showProgress = parser.isSet(showProgressOption);
    bool showMaximized = ! parser.isSet(showUnMaximizedOption);
    bool showFullScreen= parser.isSet(showFullScreenOption);
    bool showDebug = parser.isSet(showDebugOption);
    int debugLevel = -1; // By default, we assume no debug option was passed
    if (showDebug) {
        if (parser.value(showDebugOption) == "full") {
            debugLevel = 2;
        }
        else if (parser.value(showDebugOption) == "min") {
            debugLevel = 1;
        }
        else {
            // Any other value/string, disables the debugging
            debugLevel = 0;
        }
    }

    QString encodingOverride = parser.value(encodingOption);
    QString interactiveScriptPath = parser.value(interactiveScriptOption);

    // Check the options that open a network; a bad value ends the program before any window opens.
    const auto given = [&parser](const QCommandLineOption &o) { return parser.isSet(o) ? parser.value(o) : QString(); };
    SocNetV::IO::OpenArguments openArguments;
    openArguments.format = given(formatOption);
    openArguments.encoding = given(encodingOption);
    openArguments.delimiter = given(delimiterOption);
    openArguments.labels = given(labelsOption);
    openArguments.twoMode = given(twoModeOption);
    openArguments.gdeltEntity = given(gdeltEntityOption);
    openArguments.gdeltMinWeight = given(gdeltMinWeightOption);
    openArguments.gdeltMaxEntities = given(gdeltMaxEntitiesOption);
    openArguments.gdeltActors = given(gdeltActorsOption);
    openArguments.gdeltWeight = given(gdeltWeightOption);
    openArguments.gdeltEventClass = given(gdeltEventClassOption);
    openArguments.gdeltColorByTone = parser.isSet(gdeltColorByToneOption);
    openArguments.gdeltRootOnly = parser.isSet(gdeltRootOnlyOption);
    openArguments.gdeltUndirected = parser.isSet(gdeltUndirectedOption);
    openArguments.gdeltColorByGoldstein = parser.isSet(gdeltColorByGoldsteinOption);

    SocNetV::IO::OpenRequest openRequest;
    QString openError;
    if (!SocNetV::IO::openRequestFromArguments(args, openArguments, &openRequest, &openError))
    {
        QTextStream(stderr) << "socnetv: " << openError << Qt::endl;
        return 2;
    }

    //
    // Create our MainWindow and exec the app to enter the main event loop.
    //
    MainWindow *socnetv = new MainWindow(fileName, showProgress, showMaximized, showFullScreen, debugLevel,
                                         encodingOverride, interactiveScriptPath, openRequest);

    // Show the application
    socnetv->show();

    const int status = app.exec();
    // A command-line load that failed makes the exit status 1, so a script can test it.
    return status != 0 ? status : (app.property("socnetvLoadFailed").toBool() ? 1 : 0);
}


