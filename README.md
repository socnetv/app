# SocNetV

[![version](https://img.shields.io/github/release/socnetv/app.svg?logo=c%2B%2B)](https://github.com/socnetv/app/releases)
[![Build Status GH CI](https://github.com/socnetv/app/actions/workflows/build-ci.yml/badge.svg)](https://github.com/socnetv/app/actions/workflows/build-ci.yml)
[![Build Status GH Release](https://github.com/socnetv/app/actions/workflows/build-release.yml/badge.svg)](https://github.com/socnetv/app/actions/workflows/build-release.yml)
[![langs](https://img.shields.io/github/languages/top/socnetv/app.svg)](https://github.com/socnetv/app.git)
[![downloads](https://img.shields.io/github/downloads/socnetv/app/total.svg?logo=github)](https://socnetv.org/downloads)
[![license](https://img.shields.io/github/license/socnetv/app.svg)](https://github.com/socnetv/app/blob/master/COPYING)
[![website](https://img.shields.io/website-up-down-green-red/https/socnetv.org.svg)](https://socnetv.org)

[![socnetv](/src/images/org.socnetv.SocNetV.png)](https://socnetv.org) SocNetV - Social Network Visualizer

---

## 1. Overview

Social Network Visualizer (SocNetV) is a cross-platform, user-friendly free software application for social network analysis and visualization.

With SocNetV you can:

- Draw social networks with a few clicks on a virtual canvas, load your
field data from a file in a supported format (GraphML, GraphViz, EdgeList, GML, Adjacency, Edgelist, Pajek, UCINET, etc.), automatically recreate famous data sets or crawl the internet to create a social network of connected webpages.

- Export graphs to any of the supported formats: **GraphML**, **Pajek**, **Adjacency Matrix**, **GraphViz DOT**, **UCINET DL**, **Edge List (weighted or simple)**.

- Edit actors and ties through point-and-click, analyse graph and social network properties, produce beautiful HTML reports and embed visualization layouts to the network.

[![socnetv](https://socnetv.org/data/uploads/screenshots/36/BreadBoardz_2Level_Managers_Dir_Bezier_FR.webp)](https://socnetv.org)

## 2. Features

- Standard graph-theoretic and network cohesion metrics: density, diameter, geodesics, connectedness (weak or strong component count, for directed networks), eccentricity, clustering coefficient, walks, reciprocity, and more.
- Vertex connectivity: the minimum number of nodes that must be removed to disconnect two chosen actors (Node Connectivity), or to disconnect the network at its weakest point (Graph Connectivity) — a measure of robustness to node removal.
- Matrix routines: Adjacency, Laplacian, Degree, Cocitation, and more.
- Advanced centrality and prestige indices: eigenvector, closeness, betweenness, information, power, Katz, Bonacich power centrality, PageRank prestige, and more.
- Signed network support: negative edge weights, negative-weight-safe shortest paths, and signed-specific centrality measures (Signed Degree Centrality, PN Centrality).
- Community detection algorithms: Louvain modularity communities (with node coloring), triad census, clique census, and more.
- Structural equivalence analysis using hierarchical clustering, actor similarities, and Pearson coefficients.
- Multiple layout algorithms: prominence-based (circular, nodal sizes by centrality), force-directed (Kamada-Kawai, Fruchterman-Reingold), and ego-centered radial layout. Node colors can also be assigned by connected component, making disconnected sub-networks immediately visible.
- Non-destructive graph exploration filters: focus on selection, ego network, centrality threshold, attribute-based filtering (with `=`, `≠`, `>`, `<`, `≥`, `≤`, `contains` operators), and edge weight threshold. All filters are reversible and stack non-destructively. Active filters shown in a persistent filter bar.
- Subgraph extraction: save the currently visible (filtered) nodes or the currently selected nodes — together with their inter-edges — as an independent GraphML file. All visual properties, custom attributes, and multi-relation structure are preserved.
- Custom node and edge attributes: add, edit and remove arbitrary key/value pairs. Fully persisted in GraphML.
- GML import and export: node positions, shapes and colors, edge colors, labels and weights, and every other plain node or edge key (read as a custom attribute) survive a round trip, and files from graph editors, with their `graphics` and `LabelGraphics` lists, load without losing the keys around them. See the [manual](https://socnetv.org/manual/formats/) for the supported GML elements.
- Data table dock (Ctrl+T): inspect and inline-edit all node and edge properties — including custom attributes — with live search and sortable columns.
- Graph format export: save the current graph (or just the active relation) to **GraphML**, **GML**, **Pajek**, **Adjacency Matrix**, **GraphViz DOT**, **UCINET DL**, **Weighted Edge List**, or **Simple Edge List** via the **Network → Export** menu.
- Zero-weight edge support: edges with weight `0` are drawn (configurable color, set in Settings) but excluded from all SNA computations. Optionally saved to GraphML for full data fidelity.
- Structured import/export: export node or edge data to CSV or JSON; re-import to update attributes in bulk (supports a full spreadsheet editing workflow). See the [manual](https://socnetv.org/manual/intro/) for details.
- Random network generators: Erdős–Rényi, Watts–Strogatz, scale-free, regular lattice, and more.
- One-click recreation of well-known social network datasets such as Padgett's Florentine families.
- Multirelational networks: load or build networks with multiple relations and switch between them.
- Built-in web crawler for automatic network construction from URLs.
- Comprehensive documentation available [online](https://socnetv.org/manual/intro/) and within the application.

- Binary packages and installers for Windows, Linux and macOS.

## 3. Availability & License

Official Website: <https://socnetv.org>

Email: <info@socnetv.org>

Author: Dimitris B. Kalamaras

Blog:   <https://dimitris.apeiro.gr>

SocNetV is a cross-platform application developed in C++ and Qt, an open source software development platform published under the GPL.

This means you can compile and run SocNetV on any Operating System supported by Qt.
See available packages and installation instructions below.

SocNetV is Free Software, distributed under the General Public Licence Version 3 (see the COPYING file for details).
The documentation is also Free, licensed under the Free Documentation License (FDL).

The application is not a "finished" product. Therefore, there is no warranty of efficiency, correctness or usability.

Nevertheless, we are looking forward to help you if you experience any problems with SocNetV! See bug reporting below.

## 4. Installation

SocNetV is multi-platform, which means that it can be installed and run in every Operating System supported by the Qt toolkit.

The project offers binaries and installers for the three major Operating Systems:
Windows, macOS and Linux.

If there is no binary package for your OS, please download and compile the source code,
as explained further below.

### a. Install a binary package or installer (Linux/macOS/Windows)

You can download an installer or a binary package for your Operating System from the
project's Downloads page: <https://socnetv.org/downloads>

Follow the instructions below to install it in your system.

> The macOS disk image, Windows installer, and Linux AppImage are built automatically via
> GitHub Actions against a single pinned Qt6 version (see `.github/workflows/build-release.yml`
> for the exact version currently in use). The Debian/Ubuntu PPA and the openSUSE/Fedora
> repositories below are built separately, against each distribution's own Qt6 packages.

#### Install in Windows

To install SocNetV in Windows, download the latest SocNetV Windows installer from
the [Downloads](https://socnetv.org/downloads) page, and double-click on the executable to start the installation.

Note: You might see a Windows pop up about unknown software origin/publisher. Please ignore it and proceed, as we do not sign our Windows packages with a commercial code signing certificate.

Click Next and Accept the License (GPL) to install the program.

The program will be installed in the usual Windows Program Files directory and a new
Start Menu shortcut will be created.

Afterwards you can run the application from your Start menu.

#### Install in macOS

To install SocNetV in macOS, download the latest SocNetV macOS package from
the [Downloads](https://socnetv.org/downloads) page. Then right-click on it and select Open.

If the package is an installer, the installation will start immediately and the application
will be installed automatically in your Applications.

Otherwise, if the package is just a macOS disk image (a file with a .dmg extension), then double-click on it to open it.
You will see a new window with the SocNetV executable icon inside. Right-click on it and select Open to run the application.

Note: On some macOS versions, the system may warn you that it cannot verify the software publisher the first time you open it.
If that happens, press Cancel (not Move to Bin!), then right-click the SocNetV app again and select Open to proceed normally.

After that, to permanently install SocNetV, simply drag the SocNetV icon into your Applications folder.

Alternatively, there is a SocNetV port in MacPorts (thanks to Szabolcs Horvát!). It can be installed with `port install socnetv`.

#### Install in Linux

To run the latest and greatest version of SocNetV in Linux, download the latest Linux AppImage from
the project's [Downloads](https://socnetv.org/downloads) page.

Then, make the .AppImage file executable and double-click on it to run SocNetV. That's it!

Note: Your system needs to have `libfuse2` installed for AppImages to work:

- On **Ubuntu 24.04+**: `sudo apt install libfuse2t64`
- On **Ubuntu 22.04 and earlier**: `sudo apt install libfuse2`

> SocNetV is also available in the [repositories of most Linux distributions](https://repology.org/project/socnetv/versions).
However, that is not always the most recent version. We urge you to use the AppImage of the latest version available from our website instead.

Alternatively, users of openSUSE, Fedora and Ubuntu/Debian can install SocNetV from our own repositories.

For Debian and Ubuntu, use the following commands to add our repository and install SocNetV:

```bash
sudo add-apt-repository ppa:dimitris-kalamaras/ppa
sudo apt-get update
sudo apt-get install socnetv
```

In Fedora and openSUSE, choose and add the correct repository for your distro version
from here: https://software.opensuse.org/download.html?project=home%3Aoxy86&package=socnetv

Once you add the repo, install SocNetV using the command (Fedora):

```bash
sudo yum install socnetv
```

or (openSUSE):

```bash
sudo zypper in socnetv
```

### b. Compile from Source Code

To compile and install SocNetV from source you need the Qt toolkit development libraries, version 6.2 or later (tested with Qt 6.9).

Qt is an open source C++ toolkit, for Windows, Linux and macOS.

Windows and macOS users should download and install Qt6 from <https://www.qt.io/developers>

Linux users need to install the following packages:

openSUSE: `libqt6-qtbase`, `libqt6-qtbase-devel`, `libQt6Charts6-devel`, `qt6-tools`

Fedora: `qt6-qtbase`, `qt6-qtbase-devel`, `qt6-qtcharts-devel`, `qt6-linguist`, `qt6-qt5compat`

Debian/Ubuntu: `qt6-base-dev`, `qt6-base-dev-tools`, `qt6-charts-dev`, `qt6-svg-dev`, `qt6-5compat-dev`, `libqt6opengl6-dev`

Once you have Qt installed, you are ready to compile SocNetV from source.

Download the archive with the source code of the latest version from
<https://github.com/socnetv/app/releases/latest>. You will get a compressed file like `app-3.3.tar.gz`.

#### Build with CMake (recommended)

CMake is the recommended build system for SocNetV 3.8. Replace `3.X` with the version you downloaded.

```bash
tar zxfv app-3.X.tar.gz
cd app-3.X
cmake -S . -B build -DCMAKE_PREFIX_PATH=/path/to/Qt/6.x/gcc_64/lib/cmake
cmake --build build
```

The executable `socnetv` will be placed inside the `build` folder. To install system-wide:

```bash
sudo cmake --install build
```

#### Build with qmake (legacy)

If you prefer qmake, ensure the `qmake` (or `qmake6`) command is in your PATH:

```bash
tar zxfv app-3.X.tar.gz
cd app-3.X
qmake
make
sudo make install  # or: su -c 'make install'
```

When you finish compiling and installing, run the application by typing:

```bash
socnetv
```

or go to Start Menu > Mathematics > SocNetV.

## 5. Command Line Options

SocNetV is primarily a GUI program. Nevertheless, some command line options are available:

```
Options:
  -h, --help           Displays this help.
  -v, --version        Displays version information.
  -p, --progress       Force showing progress dialogs/bars during computations.
  --nm, --notmaximized Do not show the app maximized.
  -f, --fullscreen     Show in full screen mode.
  -d, --debug <level>  Print debug messages to stdout/console. Available
                       verbosity <level>s: 'none', 'min' or 'full'. Default:
                       'min'.
  --encoding <name>    Load the startup file with this text encoding (e.g.
                       'UTF-8'), bypassing the encoding preview dialog.
  --interactive-script <path>
                       Run a plain-text script after startup, one command
                       per line, driving the real GUI/event loop — useful
                       for scripted demos, profiling, or regression testing
                       without manual clicking.

Arguments:
  file                 Network file to load on startup. You can load a network
                       from a file using `socnetv file.net` where
                       file.net/csv/dot/graphml must be of valid format. See
                       README.
```

For example, type:

```bash
./socnetv net.graphml
```

to start SocNetV and immediately load network file named 'net.graphml' (in current folder).

For the full `--interactive-script` command reference, see
[`docs/SOCNETV_INTERACTIVE_SCRIPT.md`](docs/SOCNETV_INTERACTIVE_SCRIPT.md) or the
[online manual](https://socnetv.org/manual/interactive-script/).

### Headless CLI (socnetv-cli)

Starting with version 3.3, SocNetV also ships a headless command-line tool, `socnetv-cli`, for batch network analysis without a graphical interface. It supports multiple analysis kernels (distances, reachability, walks, prominence centralities, connectivity, and more) and produces deterministic JSON output suitable for scripting and regression testing.

This is a separate binary from the `--interactive-script` option above: `socnetv-cli` runs analysis
kernels headlessly with no GUI at all, while `--interactive-script` drives the real, full `socnetv`
GUI application through a scripted sequence of actions.

```bash
socnetv-cli --help
```

This tool is intended for power users, automated pipelines, and developers running regression test suites.

## 6. Usage & documentation

To help you work with the application, there are tooltips and What's This help messages
inside the application, when running SocNetV.

To see the full documentation, press F1. It will open a browser window with the SocNetV Manual,
which is available online at the project's website: <https://socnetv.org/documentation/>

For a full list of changes, see our CHANGELOG.md

## 7. Bug reporting & contact

If you have a bug report or a feature request, please file it in our GitHub issue tracker:
https://github.com/socnetv/app/issues

To contact us directly, send an email to: <info@socnetv.org>