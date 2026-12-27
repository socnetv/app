# IO Layer Stabilization Roadmap (WS8)

## Goal

Consolidate per-format IO dispatch — parsing, export, file-dialog filters, and single-relation
warnings — behind a single `FormatHandler` registry, replacing four hand-maintained switch
statements that currently must be kept in sync by hand (see Background: the GML/TWOMODE export
gap is exactly the kind of drift that produces silently). One handler per format, registered once:

```cpp
struct FormatHandler {
    FileType type;
    QString displayName;                    // "Pajek", "GraphViz DOT", ...
    QString fileDialogFilter;                // "Pajek (*.net *.paj *.pajek)"
    bool supportsExport;
    bool singleRelationOnly;                 // drives the mainwindow.cpp:12162 warning
    std::function<bool(const QByteArray&, const ParseConfig&, IGraphParseSink*)> parse;
    std::function<bool(Graph*, const QString&)> exportTo;  // nullptr if !supportsExport
};
```

A single `QList<FormatHandler>` (or `QHash<FileType, FormatHandler>`) becomes the one source of
truth: `Parser::load()`'s switch becomes a lookup + uniform call; `Graph::saveToFile()`'s switch
becomes the same; the two `mainwindow.cpp` switches become lookups into the same table's
`displayName`/`fileDialogFilter`/`singleRelationOnly` fields.

WS8 also covers the user-facing end of the same problem: the file-open flow (#314) is a chain of
separate prompts that each re-derive the format. A single "Open network" dialog, fed by the registry's
format metadata, replaces them (see "Unified Open network dialog" below).

**Non-goals (matching WS4's own constraints):** no parsing behavior changes, no numeric/semantic
output changes — dispatch consolidation does not touch what any format parser does internally.
The Open network dialog changes only how the user picks the format and options, and passes the same
values to the parsers as today. Golden regression parity required throughout, same as every other
workstream.

## Status

✅ Complete (2026-12-26): every milestone done and GUI-tested; the last CI run is green on all platforms. Done: W8.1 (uniform parse signature), W8.2 (the format registry),
W8.5 (every `MainWindow`, `Graph` and CLI lookup reads the registry), W8.7 (format detection: the
helper, the `format_detect` kernel and the independent classifier). W8.8 (the dialog) is under way: commits 1–4 done
(`decodeText`; the parsers use it; `OpenChoices` and `loadNetworkFile`; command-line loading without a dialog,
checked by `scripts/run_gui_load_parity.sh` over the 85 files), `open_preview`, `DialogOpenNetwork` and every entry
point (File > Open, the Import entries, recent files, the startup file, `--encoding`) done and GUI-tested
(2026-12-24). W8.9 (the GDELT hand-off) and W8.10 (cleanup) done and GUI-tested (2026-12-24). W8.3 and W8.4
(parser and exporter dispatch tables) and W8.6 (GML export; two-mode stays import-only) done, see the end of this file.

History: amended 2026-12-21 (GDELT formats added to the format list, the file-open flow added as
W8.7–W8.10, #314). Originally three aspirational bullet points in `ARCHITECTURAL_REFACTORING_ROADMAP.md`
with no dedicated file, fleshed out here after confirming via direct code reading that the scope is
real and distinct from WS4.

## Background

### Relationship to WS4

WS4 (`roadmap_ws4_io_parser_refactor.md`, complete) achieved:
- A shared mutation contract (`IGraphParseSink`) — parsing mutations flow through one interface.
- A shared `ParseConfig` struct instead of long parameter lists.
- Translation-unit separation — each format's parsing logic lives in its own `parser_*.cpp`.

WS4 never touched **dispatch** — how the app decides *which* format-specific function to call, and
where each format's metadata (display name, file extensions, capabilities) lives. That's WS8.

### Current Reality — four places hand-maintain the same per-format knowledge

This is the state when the roadmap was drafted. As of 2026-12-23: items 3 and 4 and the file-open flow
(item 5) read the registry (W8.5), except the prompts that W8.8 replaces; item 1's functions share one
signature (W8.1) but the `switch` remains (W8.3); item 2 remains (W8.4). The other places found by W8.5
(`Graph`'s exportable list, Save Subgraph, Recreate data set, the CLI's `-f` help) read the registry
now too.

Confirmed by direct reading, not assumption:

1. **`Parser::load()`** (`src/parser.cpp:207`) — a 10-case `switch(fileFormat)` calling
   `parseAsGraphML(rawData)`, `parseAsPajek(rawData)`, `parseAsAdjacency(rawData, cfg, delimiter)`,
   `parseAsEdgeListWeighted(rawData, delimiter)`, etc. **The per-format functions don't even share
   a uniform signature** — some take just `rawData`, others take `rawData, delimiter`, others
   `rawData, cfg, delimiter`. Adding a new format means adding a new case here by hand.
2. **`Graph::saveToFile()`** (`src/graph/io/graph_io.cpp:225`) — a parallel 7-case
   `switch(fileType)` calling `saveToPajekFormat(...)`, `saveToAdjacencyFormat(...)`, etc. Only 7 of
   the 9 importable formats have an export case (no `GML` or `TWOMODE` export) — this asymmetry is
   currently only discoverable by reading both switches side by side.
3. **`MainWindow`'s file-dialog filter switch** (`src/mainwindow.cpp:6395`) — a third switch mapping
   each `FileType` to its display name and file-extension filter string (e.g.
   `"Pajek (*.net *.paj *.pajek);;All (*)"`), hand-kept in sync with the two above.
4. **`MainWindow`'s single-relation-warning switch** (`src/mainwindow.cpp:12162`) — a fourth,
   partial switch mapping a subset of formats (`ADJACENCY`, `GRAPHVIZ`, `EDGELIST_WEIGHTED`,
   `EDGELIST_SIMPLE`) to a human-readable name, used only to warn the user that a multi-relation
   graph will lose relations on export to a single-relation-only format.

5. **The file-open flow in `src/mainwindow/network/mainwindow_network_file.cpp`** repeats the
   per-format knowledge in four more places, each hand-kept in sync:
   - the filter-string → `FileType` matching in `slotNetworkFileDialogFilterSelected()`;
   - the extension → `FileType` chain in `slotNetworkFileChoose()` (used for startup and recent files),
     whose "known extension" test omits `.xml`, `.adj`, `.txt`, `.list` and `.lst`, so those files get
     the "ambiguous extension" prompt although later branches handle them;
   - the "ambiguous extension" format list, compared against untranslated strings (so it only works in
     English), where the "Pajek" entry tests for `"GraphML"` a second time and can never be chosen;
   - the `FileType` → format-name switch in `slotNetworkFileLoaded()` (a new `FileType` without a case
     ends in an "Unrecognized format" error).

   `slotNetworkImportEdgeList()` adds a weighted/simple prompt before the file dialog.

   The format-dependent prompts after the file dialog (preview and encoding, "Node labels?", column
   delimiter, two-mode import mode) live in `slotNetworkFilePreview()` and `slotNetworkFileLoad()`.

Two formats were added after this roadmap was drafted: `GDELT_GKG` and `GDELT_EVENTS` (WS20). They are
import-only, are parsed through `parseAsGdeltGkg()` / `parseAsGdeltEvents()`, and are opened through
the GDELT dialog, not the file-dialog switch. The registry therefore has 11 import formats, not 9.
Line numbers quoted above predate the `MainWindow` split; use the function names.

Every one of these locations must be updated by hand whenever a format is added, renamed, or
gains/loses a capability (e.g. export support, multi-relation support). Nothing enforces they stay
in sync — the GML/TWOMODE export gap above is exactly the kind of drift this produces silently.

## What WS8 Delivered

- **W8.1 (2026-12-22):** inventory of every import and export dispatch (see "W8.1 inventory") and a
  uniform import signature: all eleven `parseAs*()` functions take `(rawData, cfg)`. The column
  delimiter is the `Parser::delimiter` member, set from `cfg.delim`; the GDELT options stay in `Parser`
  and are set through their setters. No behaviour change: golden comparisons and IO round trips
  unchanged.
- **W8.2 (2026-12-22):** `src/graph/io/format_registry.{h,cpp}`, QtCore only: one `FormatInfo` per
  `FileType` (11 imports, 7 exports) with the three display names the dialogs use today, the import
  extensions shown in the Import dialog, the extensions only recognised on a file name, the Export
  dialog extensions, the default export extension, and the flags `canImport`, `canExport`,
  `singleRelationOnly`, `preservesCustomAttributes`, `viaFileDialog`. `fileFormatsForFileName()` maps a
  file name to the formats that list its longest matching extension (`.txt` gives Adjacency and both
  edge lists; `x.gkg.csv` only GKG). W8.5 moved the dialogs onto it. `socnetv-cli --check-formats` checks the
  registry against the `FileType` enum, `Graph::isFileFormatExportSupported()` and 31 file names, and
  runs in `run_golden_compares.sh`; it was confirmed to fail on a deliberately wrong entry and a wrong
  expected value.

  The values are copied from the current dialogs, differences included, so that W8.5 could migrate each
  site without changing what the user sees. Differences W8.5 had to decide (the decisions are listed
  under W8.5 below): the Pajek Export dialog lists `paj net pajek` but Save Subgraph defaults to `.net`;
  the Adjacency Export dialog also lists `*.net`; the all-formats Import dialog lists `*.xml` under GML
  but the GML Import dialog does not; the startup and recent-files chain sends `.txt` to Adjacency
  while all three formats list `.txt`; `.wlist` is recognised on a file name but not shown in any
  filter; Save Subgraph offers only one extension per format.
- **W8.5 (done, 2026-12-22):** the `MainWindow` and `Graph` lookups move to the registry, one
  site per commit, each checked by `socnetv-cli --check-formats` (which compares the registry output
  with the strings the code used before) and the golden scripts, then tested by hand.
  Done: step 0, the registry gains `defaultFormatForFileName()`, `unambiguousFormatForFileName()`,
  `importFilter()`, `exportFilter()`, `allImportFilters()`, `importDialogFormats()`,
  `defaultExportSuffix()` and `fileFormatForFilter()`; site 1, `Graph`'s exportable-format list, with a
  real save check in place of a circular one; site 2, the status-bar format name; site 3, the Import
  dialog filters and the filter matching; site 4, opening a file by name and the ambiguity prompt;
  site 5, Recreate data set; site 6, the Export and Save As dialog filters and default extensions;
  site 7, Save Subgraph (filters, filter mapping, default extension, attribute and single-relation
  warnings; it now lists the Export menu's extensions and defaults Pajek to `.paj`, decision D2); site 8,
  the `socnetv-cli -f` help, generated from the registry (`fileTypeNumbersHelp()`).
  Also fixed: every export slot (not only Pajek and Adjacency) now makes the exported file the current
  file name, so the status bar and window title report it.
  Decisions applied: D1 (GML no longer lists `*.xml` in the all-formats dialog) and D3 (the Adjacency
  export dialog no longer offers `*.net`).
  Deviation from the plan: `.txt`, `.lst`, `.list` and `.edgelist` still show the ambiguity prompt,
  because it is how a user opens a simple or weighted edge list with those extensions; only `.xml` and
  `.adj`, which the old code asked about although it handled them, now open directly.

- **W8.7 (done, 2026-12-23):** `src/graph/io/format_detect.{h,cpp}` (QtCore only) and
  `socnetv-cli --detect-format -i FILE`. One commit each: the manifest of the 85 data files
  (`src/tools/baselines/format_detect/`, labels checked by loading every file with every `-f`, by
  `scripts/format_detect_loads_as.py`); the byte tier (byte order marks, UTF-16 without one, invalid
  UTF-8, archives, documents, images, executables, binary data); the signature rules (GraphML, Pajek,
  UCINET DL, GML, GraphViz, both GDELT formats; recognised but unsupported GEXF, GDF, VNA, JSON and other
  XML; GDELT zips by the name of their first entry); the delimiter, matrix and list rules with the
  extension as tie-break. All 85 files are detected correctly at top-1. The twelfth kernel,
  `format_detect` (schema v12), runs the manifest, 52 byte cases, 80 text cases, 1,145 run-time variants
  and a sweep of 17,010 prefixes and 800 random buffers, against a committed baseline in
  `run_golden_compares.sh`; it was also run under AddressSanitizer and UndefinedBehaviorSanitizer
  (clean). A Python classifier that shares no code with SocNetV agrees with the labels, the kernel and
  the CLI on every variant. The docs list twelve kernel families.

## What Remains Open

### Milestones

W8.1, W8.2 and W8.5 are done; their descriptions stay below for the record, and W8.7 is in progress
(see "What WS8 Delivered").

- **W8.1 — Inventory and uniform signature (done 2026-12-22).** Catalog the exact current signature of every
  `parseAs*` function; design the single uniform signature (likely
  `bool parse(const QByteArray&, const ParseConfig&, IGraphParseSink*)`, since `ParseConfig`
  already carries `delim` — meaning the delimiter-only-vs-full-config inconsistency in point 1
  above can be resolved as part of this step, not left as-is). Adjust each `parseAs*` function to
  match. No dispatch changes yet — completion criteria: build passes, golden regression unchanged.

- **W8.2 — Introduce `FormatHandler` struct and registry (done 2026-12-22, as metadata only: `FormatInfo`;
  the parse and export function pointers are W8.3 and W8.4).** Add the struct above (see Goal) and a
  `QList<FormatHandler>` populated with all 11 import formats (including the two GDELT formats) + 7
  export formats, built from the actual current per-format metadata (extensions, display names,
  capability flags) gathered in W8.1. The struct also gains the list of file extensions, so the
  filter strings and the extension → format lookup both derive from it. Registry exists but nothing
  consumes it yet. Completion criteria: build passes.

  *Order note:* the metadata fields (names, extensions, filters, flags) can land and be consumed
  (W8.5, W8.7–W8.9) before the `parse`/`exportTo` function pointers are wired in (W8.3, W8.4).
  The Open network dialog needs only the metadata.

- **W8.3 — Migrate `Parser::load()` to registry-backed dispatch (done 2026-12-24).** Replace the `switch` with a
  lookup + uniform call through the registry. Completion criteria: `run_golden_compares.sh` and
  `run_golden_io_roundtrip.sh` pass unchanged.

- **W8.4 — Migrate `Graph::saveToFile()` to registry-backed dispatch (done 2026-12-24).** Same treatment for export.
  Completion criteria: golden IO roundtrip baselines unchanged.

- **W8.5 — Migrate the `MainWindow` switches to registry lookups (done 2026-12-22).** File-dialog filter string,
  the single-relation-only warning, the format-name switch in `slotNetworkFileLoaded()` and the
  filter-string / extension lookups in `mainwindow_network_file.cpp` all read from the registry
  instead of their own hand-maintained copies. Completion criteria: manual smoke test — open each supported format via
  the file dialog, confirm filter strings unchanged; trigger the multi-relation export warning on
  one of the four affected formats, confirm the message is unchanged.

- **W8.6 — Close the GML/TWOMODE export gap, or document it as intentional (done 2026-12-24: GML implemented, two-mode documented).** Once the registry
  makes the asymmetry visible in one place (`supportsExport: false` for those two), decide
  explicitly whether to implement the missing exporters or document why they're intentionally
  import-only, rather than leaving it as an undocumented gap only discoverable by reading two
  switches side by side.

### Unified Open network dialog (#314)

Replaces the current chain: file dialog (the filter picks the format) → preview and encoding dialog →
"Node labels?" message box → delimiter text box, plus the edge-list weighted/simple prompt and the
"ambiguous extension" prompt. After the native file picker, one dialog for **all formats**:

- format (detected, overridable) and encoding;
- format-specific options in a stacked panel, as in the GDELT dialog: adjacency (first line has
  labels; delimiter: auto, space, tab, comma, semicolon, pipe, custom), edge lists (weighted or
  simple; delimiter), two-mode (bipartite, person network or event network);
- a live preview with the chosen encoding and delimiter, and a one-line check under it (for example
  "row 4 has 23 columns, row 1 has 24: not a square matrix");
- the options are remembered per format.

The parsers already receive every one of these values through `ParseConfig`, and `socnetv-cli` does
not go through the dialog, so it is unchanged. Startup files, recent files and the Import submenu all go
through the same dialog (the Import entries pre-select the format). The interactive-script mode has no
generic open command, only `gdelt-open`. `--encoding` currently skips the preview but not the later
prompts; with the dialog it should skip the encoding choice only (to be settled in W8.8).

- **W8.7 — Format and option detection helper (QtCore, no widgets).** Given the raw bytes and the file
  name, returns the likely format (extension first, content to settle ambiguity), the delimiter, whether
  the first line holds labels, and the column counts the preview needs. Lives in `src/graph/io/`.
  Completion criteria: a `socnetv-cli` check that runs it over every file in `src/data/` (85: 79 networks and 6 GDELT files) and
  matches the known format of each, with negative controls (a GraphML file renamed `.csv`, a
  tab-separated GDELT export, a ragged matrix), and the independent-verification step of WS6.8.
  Depends on W8.2 (extensions come from the registry).

- **W8.8 — The dialog.** Replaces `DialogPreviewFile`, the "Node labels?" box, the delimiter
  `QInputDialog`, the edge-list prompt and the ambiguous-extension prompt; removes the three defects
  listed in Background item 5 along with them. Subsumes the dialog-text part of #302 (trailing
  delimiters; the title typo); the row-mismatch error hint stays in `parser_adjacency.cpp`.
  Also adds one text-decoding helper, `decodeText(rawData, codecName)`, in the IO layer. The 10 parser
  call sites that repeat `QTextCodec::codecForName(...)->toUnicode(rawData)` call it instead, and it
  falls back to UTF-8 on an unknown name (today `codecForName` returns null and the next line
  dereferences it). The dialog's encoding list comes from the same place.
  Completion criteria: manual test list per format (open each of the 85 data files through the dialog,
  recent files, startup file argument, Import submenu, cancel at every step), since the dialog is
  GUI-only; a `socnetv-cli` check of `decodeText` (valid and unknown names, a non-UTF-8 file).

- **W8.9 — GDELT files.** Decided: detection recognises GDELT event and GKG files (unzipped by content,
  zipped by the name of the inner file) and the dialog offers "Open with the GDELT options", handing the
  file to the GDELT dialog in its from-disk mode. The alternatives (a message only; GDELT as ordinary
  entries in the format list) were rejected.

- **W8.10 — Cleanup.** Delete what the dialog made dead (`DialogPreviewFile`, the extension chains,
  the string-matching slots), update the manual's file-formats and import pages and the changelog.

Dependency order: W8.1 → W8.2 → W8.5 → W8.7 → W8.8 → W8.9 → W8.10. W8.3, W8.4 and W8.6 are independent
of the dialog and can come before or after.

**Open items.** Text decoding uses `QTextCodec` (Qt 5 compatibility module, `Core5Compat`). It stays
for now: measured with Qt 6.10.1 on macOS, `QStringConverter` offers 8 encodings (UTF-8/16/32 and
ISO-8859-1) against 59 for `QTextCodec`, because the official macOS Qt build has no ICU. A switch would
drop 51, among them windows-1253 and ISO-8859-7 (Greek), the other windows-125x and KOI8 code pages and
the CJK encodings. Linux builds with ICU would offer more; Windows was not measured. With `decodeText`
as the single call site, a later move to `QStringConverter` with `QTextCodec` as the fallback changes
one function.

### Execution plan (agreed 2026-12-22)

**Order:** W8.1 → W8.2 → W8.5 → W8.7 → W8.8 → W8.9 → W8.10, then W8.3, W8.4, W8.6. The dialog comes
before the parse/export dispatch migration because it needs only registry metadata. Each milestone is
several short commits, the old prompts stay until their replacement works, and only the last commit of
a milestone carries `[ci]`. Every new source file goes into both `CMakeLists.txt` and `socnetv.pro`.

**Found while planning:**

- **W8.5 covers about nine places, not two.** Besides the dialog-filter and single-relation switches:
  `Graph::m_graphFileFormatExportSupported` (`graph.cpp`, read in `graph_metadata.cpp`); the save-format
  mapping and warning in `mainwindow_edit_shared.cpp`; the extension → format chain in
  `slotNetworkDataSetRecreate()` (`mainwindow_network_random.cpp`); the format switch in
  `kernel_io_roundtrip_v5.cpp`; and the numeric `-f` values in the CLI and its docs. One site per commit.
- **GDELT options are not in `ParseConfig`.** They reach the parser through `setGdeltOptions()` and
  `setGdeltEventOptions()`. W8.1 decides whether the uniform signature moves them into the config.
- **Tab and empty fields could not be parsed (fixed, #315, #302).** The adjacency and edge-list parsers
  called `simplified()` on every line before `split(delimiter)`, which turned tabs into spaces and
  collapsed empty fields. `SocNetV::IO::splitRow()` (`text_decode.cpp`) now splits the row: the delimiter
  " " keeps the old behaviour ("space or tab"), a delimiter with a tab splits the row as it is and keeps
  empty fields, any other delimiter simplifies first as before. The dialog and `--delimiter` have a
  Tab entry; an empty matrix cell or edge-list field is refused with its position; a wrong field
  count on a row that starts or ends with the delimiter says so (#302).
  The Open dialog disables Open when the preview shows a certain refusal (`OpenPreview::certainFailure`: a
  reserved word, an empty field, rows of another length in a matrix or weighted list, a matrix that is not
  square on a whole-file sample) and says so; the failed-load box reads a copy of the parser's message
  (`slotNetworkFileLoaded` copies its string arguments before `initApp()` frees them).
- **Some files cannot be told apart by content**: a 3x3 adjacency matrix and a 3-line weighted edge
  list are identical. Detection returns ranked candidates and uses the extension as the tie-break.
- `src/data/` holds 79 network files and 6 GDELT files (85) in the manifest, not the "55" quoted in the developer
  guidance file; corrected in W8.10. `GML_Special_Labels.gml` is a later test input outside the manifest.

### W8.1 inventory (2026-12-22)

**Import: `Parser::load()` (16 arguments) → `switch (fileFormat)` in `parser.cpp`.**

| FileType | Call in `load()` | Reads from `Parser` members | Notes |
|---|---|---|---|
| GRAPHML | `parseAsGraphML(raw)` | `m_textCodecName` | also the `default:` branch: `UNRECOGNIZED` and `NOT_SAVED` are parsed as GraphML |
| PAJEK | `parseAsPajek(raw)` | `m_textCodecName` | |
| ADJACENCY | `parseAsAdjacency(raw, cfg, delimiter)` | `cfg.sm_has_labels` | `delimiter` is the member, copied from `cfg.delim` (default `" "`) |
| GRAPHVIZ | `parseAsDot(raw)` | `m_textCodecName` | |
| UCINET | `parseAsDL(raw)` | `m_textCodecName` | |
| GML | `parseAsGML(raw)` | `m_textCodecName` | |
| EDGELIST_WEIGHTED | `parseAsEdgeListWeighted(raw, delimiter)` | `m_textCodecName` | |
| EDGELIST_SIMPLE | `parseAsEdgeListSimple(raw, delimiter)` | `m_textCodecName` | |
| TWOMODE | `parseAsTwoModeSociomatrix(raw)` | `two_sm_mode` (from `cfg.sm_mode`; written back to 1 if unknown) | |
| GDELT_GKG | `parseAsGdeltGkg(raw)` | `m_gdeltOptions` (set by `setGdeltOptions()`), `m_cancelFlag` | |
| GDELT_EVENTS | `parseAsGdeltEvents(raw)` | `m_gdeltEventOptions` (set by `setGdeltEventOptions()`), `m_cancelFlag` | |

- The `delimiter` argument is redundant: the parsers pass the member they already hold. All values the
  parsers need are in `ParseConfig` (`delim`, `sm_mode`, `sm_has_labels`) except the two GDELT option
  structs, which are typed per format.
- The `parseAs*` functions are `Parser` member functions that share about 50 member variables, and they
  write through the member `m_parseSink`. They cannot become free functions.
- `Parser::load()` is reached from `Graph::loadFile()` and `loadGraphHeadless()`; both pass the same
  arguments.

**Export: `Graph::saveToFile(fileName, fileType, saveEdgeWeights, saveZeroWeightEdges)` → `switch`.**

| FileType | Call | Extra arguments |
|---|---|---|
| PAJEK | `saveToPajekFormat(fileName, getName(), canvasWidth, canvasHeight)` | name and canvas size |
| ADJACENCY | `saveToAdjacencyFormat(fileName, saveEdgeWeights)` | weights flag |
| GRAPHVIZ | `saveToDotFormat(fileName)` | none |
| GRAPHML | `saveToGraphMLFormat(fileName, saveZeroWeightEdges)` | zero-weight flag |
| UCINET | `saveToUCINETDLFormat(fileName)` | none |
| EDGELIST_WEIGHTED | `saveToEdgeListWeightedFormat(fileName)` | none |
| EDGELIST_SIMPLE | `saveToEdgeListSimpleFormat(fileName)` | none |

GML, TWOMODE and both GDELT types have no case: `default:` sets the file format to `UNRECOGNIZED` and
emits `signalGraphSavedStatus(UNRECOGNIZED)`. `m_graphFileFormatExportSupported` (`graph.cpp`) lists the
same seven types separately.

**Consequences for the design:**

- The registry sketch in the Goal (`std::function<bool(const QByteArray&, const ParseConfig&,
  IGraphParseSink*)>`) does not fit: the sink is a `Parser` member and the parse functions are `Parser`
  members. The dispatch table is a map from `FileType` to a pointer-to-member `bool
  (Parser::*)(const QByteArray&, const ParseConfig&)` and lives in `parser.cpp`.
- The registry in `src/graph/io/` (metadata: names, extensions, filters, flags) therefore must not
  depend on `Parser`. W8.2 builds the metadata registry; W8.3 builds the dispatch table next to the
  parsers and checks it against the registry.
- Uniform parse signature: `bool parseAsX(const QByteArray &raw, const ParseConfig &cfg)`; the GDELT
  option structs stay in `Parser` (set through their setters), because they are not meaningful for any
  other format.
- Uniform export: `bool saveToX(const QString &fileName, const ExportOptions &opts)`, with `ExportOptions`
  holding the network name, canvas size and the two flags; each function reads what it needs.
- The `default:` branch of `load()` should stop parsing unknown formats as GraphML; that is a behaviour
  change and is decided in W8.3.

### Format signatures (W8.7)

Derived from what each parser accepts, checked against the files in `src/data/`. The sample is the first
64 KB, after any byte-order mark, skipping blank lines and comment lines (`#`, `%`, `//`, `/*`, as
`Parser::isComment()` does).

| Format | Signature | Notes |
|---|---|---|
| GraphML | a `<graphml` element, after an optional `<?xml ...?>`, comments and DOCTYPE | The declared `encoding=` is reported |
| GML | first token `graph` followed by `[`, after optional `Creator`/`Version` entries | Distinguished from DOT by `[` against `{` |
| Pajek | first line starts with `*vertices` or `*network`, case-insensitive | The parser's own rule |
| UCINET DL | first line starts with `DL`, case-insensitive | `FORMAT` other than FULLMATRIX or EDGELIST1 is reported as unsupported; two-mode DL (`NR`/`NC`) is still UCINET |
| GraphViz | first token `strict`? `graph` or `digraph`, an optional name, then `{`; also the one-line form | The parser itself only looks for the word `graph` |
| GDELT events | 61 or more tab-separated columns, no header, first field digits | `.export.CSV` name raises the score |
| GDELT GKG | 27 or more tab-separated columns, no header, first field `YYYYMMDDHHMMSS-n` | `.gkg.csv` name raises the score |
| Adjacency | rows of equal length, all numeric, square; optional first-line `#` labels | |
| Two-mode | same as adjacency but rectangular | |
| Edge list, simple | 2 columns, or a node followed by neighbours (rows of different lengths) | Confirmed in W8.7: `Mexican_Power_Network_1940s.lst` has rows of 2 to 14 elements |
| Edge list, weighted | 3 columns, numeric third | |

Container and byte-level signatures, handled before the table above:

| Signature | Result |
|---|---|
| `EF BB BF` | UTF-8 with BOM; the BOM is skipped |
| `FF FE`, `FE FF` | UTF-16 LE, BE; `FF FE 00 00`, `00 00 FE FF` UTF-32 LE, BE |
| NUL bytes at every other position, no BOM | UTF-16 without BOM |
| invalid UTF-8 | suggest ISO-8859-1 and say so |
| `PK 03 04` (zip) | recognised by the name of its inner file (`*.export.CSV`, `*.gkg.csv`); other zips are reported as unsupported |
| `1F 8B` (gzip), other binary (NUL bytes, no text) | reported as compressed or binary, not a network file |
| LF, CRLF and lone CR line endings | all accepted (two GKG fixtures already contain CR) |

Recognised but not supported: the dialog names them instead of failing with a parse error. Byte
signatures were cross-checked with the system `file` database; it identifies every one below, but not
UTF-16 without a BOM, so that heuristic (NUL bytes at every other position) is ours and is tested
directly.

| Signature | Name shown |
|---|---|
| `<gexf` root element | GEXF |
| `nodedef>` first line | GDF |
| `*Node data` or `*Tie data` first line | VNA (NetDraw) |
| first non-space byte `{` or `[` and valid JSON | JSON |
| `PK 03 04`, `PK 05 06` | zip (xlsx, docx and other containers by inner file name) |
| `1F 8B`; `BZh`; `FD 37 7A 58 5A 00`; `37 7A BC AF 27 1C`; `28 B5 2F FD` | gzip; bzip2; xz; 7-zip; zstd |
| `25 50 44 46` | PDF |
| `89 50 4E 47 0D 0A 1A 0A`; `FF D8 FF`; `47 49 46 38` | PNG; JPEG; GIF |
| `53 51 4C 69 74 65 20 66 6F 72 6D 61 74 20 33 00` | SQLite database |
| `D0 CF 11 E0 A1 B1 1A E1` | OLE2 document (xls, doc) |
| `7F 45 4C 46`; `4D 5A` | executable |

### Detection check (W8.7)

A new `socnetv-cli` kernel `format_detect` (schema v12, the twelfth family):

- A manifest in `src/tools/baselines/format_detect/` lists the true format of each of the 85 files,
  labelled by hand and checked by loading each file with that `-f` value. A wrong `-f` must fail.
- Ambiguous files must list the right format among the candidates; every other file must be right at
  top-1.
- Variants are produced at run time from the committed files, so no new fixtures: with a UTF-8 BOM, as
  UTF-16 LE/BE (with and without BOM), with CRLF and with CR line endings, truncated at 64 KB, with the
  extension swapped, a GraphML file named `.csv`, a ragged matrix, an empty file, a binary file, a zip,
  and a gzip header.
- An independent script (Python, sharing no code with SocNetV) classifies the same files and must agree.
- Update the "eleven kernel families" line in the docs to twelve (done).

### Open network dialog layout (W8.8)

The wireframe, the pages for the other formats, the banners and the map of the whole loading process
are in "W8.8 plan: the Open network dialog and `decodeText`" below (they changed when the command-line
options were added). What stays true of the layout:

- The options panel is a stacked page per format. Adjacency: labels and delimiter. Edge list: weighted
  or simple, and delimiter. Two-mode: bipartite, person network or event network. GraphML, GML, Pajek,
  GraphViz and UCINET: no options, only the encoding.
- The preview is a table for delimited formats and plain text for the others; it updates when the
  format, encoding or options change. Changing the format re-guesses the options for that format.
- A message line under the options reports problems found by the detection helper. Messages warn and
  never block **Open**; the parser still reports its own errors.
- A GDELT file shows, in the same place, "This looks like a GDELT event file. [Open with the GDELT
  options...]" (W8.9).
- Choices are remembered per format. A recent file or a startup file opens the same dialog.

### W8.5 plan: migrating the lookups (drafted 2026-12-22)

None of the file-dialog filter strings is translated (all entries in `socnetv_es.ts` and
`socnetv_de.ts` are `unfinished`), so building them from the registry loses nothing. Only the word
"All" is wrapped in `tr()` at the call site.

**Step 0 — registry additions** (so the sites below need no local rules):
- `FormatInfo::defaultForExtensions`: the extensions for which a format is the default, as the
  startup and recent-files chain decides today: `graphml xml`, `net paj pajek`, `dl dat`,
  `sm csv adj txt` (Adjacency), `dot`, `gml`, `list lst` (Simple), `wlist wlst` (Weighted), `2sm aff`.
  `defaultFormatForFileName()` returns that format, or `UNRECOGNIZED` (`.edgelist` and unknown
  extensions stay unresolved, as now).
- `importFilter(type)` and `exportFilter(type)` return the filter entry without "All", for example
  `Pajek (*.paj *.net *.pajek)`, and `fileFormatForFilter(text)` maps a selected filter back.
- `--check-formats` compares every builder output with the literal strings the dialogs use today
  (copied into the check), so "strings unchanged" is automatic, and checks the default-format table
  on the dataset names the Recreate menu uses.

**Sites**, one commit each, in this order:

| # | Site | Change | Visible change |
|---|---|---|---|
| 1 | `Graph::m_graphFileFormatExportSupported` (`graph.cpp`) | filled from the registry's `canExport`. The `canExport` check in `--check-formats` becomes circular, so it is replaced by a real one: save a small graph in every format to a temporary folder, and expect success exactly for the exportable ones | none |
| 2 | status name switch in `slotNetworkFileLoaded()` | `statusName` from the registry; the "Unrecognized format" error stays for a type with no entry | none |
| 3 | Import dialogs: per-format filter switch and the all-formats list in `slotNetworkFileChoose()`; filter → type matching in `slotNetworkFileDialogFilterSelected()` | `importFilter()` and `fileFormatForFilter()`. The matching stops using `contains("DL")`-style tests | extensions in the all-formats list follow registry order (cosmetic); decision D1 |
| 4 | extension chain and "ambiguous extension" prompt in `slotNetworkFileChoose()` | `defaultFormatForFileName()`; the prompt list is built from the registry and the choice is read by index, not by comparing text | `.xml`, `.adj`, `.txt`, `.list`, `.lst` now load directly instead of showing the prompt (they were wrongly "ambiguous"); the prompt's Pajek entry works; two prompt labels change to the registry names |
| 5 | `slotNetworkDataSetRecreate()` | `defaultFormatForFileName()`. Dataset names use `.2sm .csv .dl .lst .paj .pajek`, all of which resolve | none; the match becomes case-insensitive |
| 6 | Export and Save As dialogs: Pajek, Adjacency, GraphViz, UCINET, edge lists, GraphML; the appended default extension and the "I will use .x" messages | `exportFilter()`, `defaultExportExtension` | none, except decision D3 |
| 7 | Save Subgraph (`mainwindow_edit_shared.cpp`): filters, filter → type mapping, default extension, "custom attributes lost" test, single-relation test and name | all from the registry (`preservesCustomAttributes`, `singleRelationOnly`, `exportFilterName`) | decision D2 |
| 8 | `socnetv-cli -f` help text | lists the numbers and names from the registry | CLI help only |

Left alone on purpose: `suffixForFileType()` in `kernel_io_roundtrip_v5.cpp` (a test helper that
names temporary files; it stays independent of what it tests) and the edge-list export message in
`slotNetworkExportList()` (its own text, not a lookup).

**Decisions for each quirk:**

- **D1.** The all-formats Import dialog lists `*.xml` under GML, but the chain and the GraphML entry
  send `.xml` to GraphML. Proposal: GML lists only `*.gml`, so that `.xml` appears once, under GraphML.
- **D2.** Save Subgraph offers one extension per format and defaults Pajek to `.net`. Proposal: it uses
  the same lists and default extensions as the Export menu (Pajek defaults to `.paj`, Adjacency to
  `.csv`).
- **D3.** The Adjacency Export dialog lists `*.net`, but `.net` is Pajek; an adjacency file saved as
  `.net` would be opened as Pajek on the next startup or recent-files load. Proposal: drop `net` from
  the Adjacency export list.
- **D4.** The weighted and simple edge-list Export dialogs list `*.csv` and `*.txt`; a list saved as
  `.csv` reopens as Adjacency through the startup and recent-files chain. Proposal: keep (the
  content-based detection of W8.7 and the Open dialog of W8.8 settle it).
- **D5.** `.wlist` is recognised on a file name but is in no dialog filter. Proposal: keep it that way.

**Checks per commit:** build, `run_golden_compares.sh` (includes `--check-formats`),
`run_golden_io_roundtrip.sh`. The dialog strings are checked by `--check-formats`; what remains for
you is looking at the dialogs themselves, with a numbered list per commit (sites 3, 4, 6 and 7; sites
1, 2, 5 and 8 need only a load, a save and the Recreate menu). Only the last commit carries `[ci]`.

### W8.7 plan: the detection helper and the `format_detect` kernel (drafted 2026-12-22)

Decisions E1–E5 below were agreed on 2026-12-22. Commits 1–4 are done (2026-12-23); the notes headed
"As built" record where the code differs from the plan.

W8.7 adds no dialog and changes no parser. Its outputs are a QtCore helper, a manifest of known
answers, a twelfth kernel and an independent classifier. Nothing in it is reachable from the GUI, so
there are no manual GUI tests; the check is the kernel and the cross-check script.

**Facts the design rests on (read from the parsers, 2026-12-22):**

- The two edge-list parsers reject a file whose first non-comment line contains `vertices`, `network`,
  `graph`, `digraph`, `DL n`, `list`, `graphml` or `xml` (any case). Detection applies the same rule
  before it offers either edge list.
- Weighted edge list: every row has exactly 3 elements. Simple edge list: a row is a node followed by
  any number of neighbours (`Mexican_Power_Network_1940s.lst` has rows of 2 to 14 elements). A 3-column
  simple list and a weighted list differ only in whether the third column is a weight, so the third
  column being numeric makes Weighted a candidate and never excludes Simple.
- `src/data/` holds 79 network files and 6 GDELT files (85). The four subfolders hold GDELT feed index
  files, one-entry zips and malformed zips; they are not network files and serve as negative samples.
- A GKG 2.1 record can be longer than the 64 KB sample, so the 27th column may be cut off. GKG is
  therefore decided by the first field (`YYYYMMDDHHMMSS-n`) and 10 or more tabs in the sample, and the
  result says when the line was cut.
- A zip's first local file header (offset 30, name length at 26) holds the inner file name within the
  first bytes, so the name can be read from the 64 KB sample without decompressing anything. The helper
  does not call `GdeltZip`.

**The helper: `src/graph/io/format_detect.{h,cpp}`** (QtCore only; the sample is a `QByteArray`, so the
function is testable without a file; a thin `detectFormatFile(path)` reads the first 64 KB):

```cpp
struct FormatCandidate { int fileType; int score; QString why; };   // score 0-100
struct DetectionResult {
    enum Kind { Network, Unsupported, NotText, Empty } kind;
    QList<FormatCandidate> candidates;   // best first; the extension breaks ties
    QString unsupportedName;             // "GEXF", "zip (gkg.csv)", "PNG", ... for Unsupported/NotText
    QString encoding;                    // "UTF-8", "UTF-16LE", ..., or "ISO-8859-1" suggested for invalid UTF-8
    bool hasBom; QString lineEnding;     // "LF", "CRLF", "CR", "mixed"
    QChar delimiter; bool delimiterCertain;
    bool firstLineIsLabels; int columns, rows;   // of the sampled rows
    bool sampleCut;                      // the file is longer than the sample
    bool weak;                           // plain text that matches no signature: pick a format yourself
    QStringList notes;                   // for the dialog's warning line
};
DetectionResult detectFormat(const QByteArray &sample, const QString &fileName, bool sampleCut = false);
```

Order of the rules (each stops the cascade when it is certain):
1. **Bytes:** empty; BOMs (UTF-8, UTF-16, UTF-32; the UTF-32 LE BOM is tested before UTF-16 LE, as they
   share two bytes); UTF-16 without a BOM (NUL at every other position); container and binary signatures
   from the table above (zip, gzip, bzip2, xz, 7z, zstd, PDF, PNG, JPEG, GIF, SQLite, OLE2, ELF, MZ);
   any other sample with NUL bytes or many control characters is `NotText`. Valid UTF-8 against invalid
   (then Latin-1 is suggested) decides `encoding`.
2. **Decode** to text for the rules below (UTF-16/32 through `QStringConverter`, which has them) and
   split lines on LF, CRLF and lone CR.
3. **Signatures** on the first 200 non-blank, non-comment lines: GraphML and GEXF (root element, after
   `<?xml`, comments and DOCTYPE), Pajek, DL, GML, GraphViz (including the one-line form), VNA, GDF,
   JSON, GDELT events (61 or more tabs-separated columns; the `.export.CSV` name raises the score),
   GDELT GKG (above).
4. **Delimited text:** guess the delimiter (tab, comma, semicolon, whitespace) as the one that gives the
   most rows the same column count; then classify the rows: all numeric and square → Adjacency,
   all numeric and rectangular → Two-Mode, 3 columns with a numeric third → Weighted list, 2 columns
   or variable length → Simple list. A non-numeric first row of the right width → `firstLineIsLabels`.
5. **Ranking:** a certain signature scores 100; the matrix and list rules score 40-80 by how many rows
   agree; the extension from the registry (`fileFormatsForFileName`, `defaultFormatForFileName`) adds
   ties-breaking weight only, so a GraphML file named `.csv` stays GraphML. No rule fits → `weak`, with
   the Simple list at a score of at most 20.

The per-format signature rules are the table in "Format signatures (W8.7)" above and are not repeated.

**The kernel `format_detect` (schema v12, `kernel_format_detect_v12.{h,cpp}`).** Like `--check-formats`,
it runs before the load, since the files it examines may not load. Input: a manifest (`-i manifest.tsv`),
a TSV of `file`, `expected format` (a registry id, or `unsupported:<name>` / `nottext` / `empty`), and
`ambiguous` (comma-separated registry ids the parsers also accept). Output per file: the ranked
candidates and the flags, written to JSON and compared with a committed baseline like the other
kernels. A file passes when its expected format is top-1, or, for an `ambiguous` file, among the
candidates.

**Manifest and its labels.** `src/tools/baselines/format_detect/manifest.tsv` covers the 85 files. Each
label is checked objectively: a script loads each file with every `-f` from 1 to 11 and records which
loads succeed; the label must be in that set, and every other format in the set becomes the file's
`ambiguous` entry. So "ambiguous" means what the parsers say, not what I think. The loads-as table is
printed in the commit message of the manifest, so that a wrong label shows up in review.

**Variants (made at run time from the committed files, no new fixtures):** with a UTF-8 BOM; as UTF-16
LE and BE with and without a BOM; with CRLF and lone CR line endings; cut at 64 KB; with each other
extension swapped in; a GraphML file named `.csv`; a ragged matrix; a tab-separated GDELT export named
`.txt`; an empty file; a binary file; a zip with an `.export.CSV` inner name and one with another name;
a gzip header. A variant passes when the expected format is unchanged, except where the variant is
expected to change it (a ragged matrix is no longer an Adjacency).

**Robustness sweep:** every committed file is detected at every prefix length (step 1 below 256 bytes,
then step 97), and random bytes of 1 byte to 4 KB from a fixed seed. Nothing may crash or loop, and the
result for the same bytes must not change between runs. The CLI is also built once with
`-fsanitize=address,undefined` and the kernel run under it.

**Independent check.** `scripts/` gets a Python classifier that shares no code with SocNetV and applies
the signatures from the table (run with `python3 -I`). It must agree with the manifest on all 85 files
and with the kernel's top-1 on every variant.

**Negative controls**, each shown to fail before the code is restored: a signature removed (for
example Pajek's `*vertices`), the extension weighted above content, the UTF-16 rule off, the GKG
first-field check off.

**Commits, in order** (the roadmap progress line is updated with each):
1. The manifest, the script that labels it and the loads-as table. **Done** (`8dccbce5`).
2. `format_detect.{h,cpp}`: byte tier, with `socnetv-cli --detect-format` (the kernel's byte-level cases
   run from a scratch script until commit 5). **Done** (`2702e7e5`).
3. Text signature tier (XML, Pajek, DL, GML, GraphViz, VNA, GDF, JSON, GDELT). **Done** (`8aae089a`).
4. Delimited-text tier and ranking. **Done** (`b2f6301b`).
5. The kernel, the baseline and the variants; CMake entry (the `.pro` does not build the CLI). **Done**
   (`9b7fc383`): 85 manifest files, 52 byte cases, 80 text cases, 1,145 variants, a sweep of 17,010
   prefixes and 800 random buffers (deterministic: each is detected twice), and a baseline JSON compared
   in `run_golden_compares.sh`. Also run once under AddressSanitizer and UndefinedBehaviorSanitizer
   (a separate build): clean. Negative controls that make it fail: the Pajek rule off, the extension
   weighted 60 instead of 15, the UTF-16 rule off.
6. The Python classifier and the cross-check in `run_golden_compares.sh`. **Done** (`9c251b93`).
7. Docs: "eleven" kernel families becomes twelve, the CLI regression tool document, this roadmap.
   Carries `[ci]`. **Done.**

**As built (differences from the plan above):**
- Mach-O executables (all four byte orders and sizes, and fat binaries) are recognised as well; `MZ` counts
  as a Windows executable only with a NUL byte in the first 64 bytes, since a text file may begin with
  "MZ".
- A zip with a GDELT entry name is a `Network` result with `container` "zip" and a 100-score GDELT
  candidate; any other zip is `Unsupported`, "zip (entry name)" (E2).
- GKG is decided by the first field and 26 or more tabs, or 10 or more tabs with the first field when
  the line is cut by the end of the sample (score 85). A GDELT name that disagrees with the content is
  reported in `notes`, as is any extension that disagrees with a certain content.
- Delimited text: the delimiter is the first of tab, semicolon, comma, space that gives 90% of the rows the
  same count of 2 or more fields. A 2x2 or 3x3 numeric matrix scores Adjacency 70, the other squares 80,
  so that the extension can tip the tiny, genuinely ambiguous files towards a list. The extension adds 15
  (the registry's default for it) or 8 (it claims the format), capped at 95, so it never overrides a
  signature and never outweighs a clear shape. Node labels are the adjacency parser's: a first line that
  is a `#` comment with as many names as columns. A header row of names above a numeric table is
  reported in `notes` and left `weak`, because no parser reads it. A square numeric table whose rows
  mostly (60% or more) have the modal column count but not all gets an Adjacency candidate of 72, above the
  "node followed by neighbours" reading (70), with a note: a matrix with a damaged row is what the user
  needs the Open dialog to name (found 2026-12-24 testing a matrix with one short row, which was read as a
  2-node simple list). The independent classifier checks it on a copy of every adjacency file with its
  second data row shortened.
- The two edge-list parsers reject a first line containing a reserved word (`graph`, `list`, `xml`,
  `DL n`, ...); the adjacency parser rejects lines that start with one (`DL`, `*Vertices`, `<?xml`, ...).
  Detection applies each rule to the formats whose parser has it.

**Decisions to confirm:**
- **E1.** The kernel runs before the load and reads a manifest, not a network file (as `--check-formats`
  does). The alternative, running on each file the CLI loads, cannot examine files that fail to load.
- **E2.** The zip name comes from the local file header, with no decompression. A zip whose first entry
  is not named `*.export.CSV` or `*.gkg.csv` is `Unsupported`, "zip (name)".
- **E3.** GKG 2.1 only. GKG 1.0 (11 columns, first field `YYYYMMDD`) is not read by the parser and is
  reported as unrecognised, not as GKG.
- **E4.** Plain text that matches nothing is `weak` with a low-scoring Simple list, so the dialog can say
  "cannot tell" and still open the file when the user picks a format; detection never blocks Open.
- **E5.** The 64 KB sample size, and 200 sampled rows, are constants of the helper, not options.

### W8.8 plan: the Open network dialog and `decodeText` (drafted 2026-12-23)

**Facts the design rests on (read from the code, 2026-12-23):**

- The prompts after the file dialog live in two places: `slotNetworkFilePreview()` reads the *whole*
  file, decodes all of it into a `QTextEdit` and shows `DialogPreviewFile`; its OK emits
  `loadNetworkFileWithCodec`, which is `slotNetworkFileLoad()`. That slot then asks, in this order:
  the two-mode import mode (a three-button box), the adjacency "Node labels?" box, and the delimiter
  `QInputDialog` (adjacency and both edge lists; empty or Cancel means a space). So the prompts run
  inside the load slot, and every caller of that slot can reach them.
- `slotNetworkFileLoad()` has three callers: the preview dialog, Recreate data set
  (`slotNetworkDataSetRecreate()`, which passes UTF-8 and a format from the extension) and nothing else.
  `m_encodingOverride` (`--encoding`) skips only the preview; the later prompts still appear.
- `Parser` already takes every value the dialog gathers through `ParseConfig`: `codecName`, `delim`,
  `sm_mode` (two-mode import mode) and `sm_has_labels`. The two-mode parser ignores `delim`: it splits
  on a comma if the row has one and on a space otherwise. The adjacency parser reads the node labels
  from a first line that is a `#` comment, and validates only the first 11 lines.
- The adjacency and edge-list parsers call `simplified()` on each line before splitting, so a tab is a
  space and empty fields vanish (#315, fixed). The preview splits with the same `splitRow()` as the parsers.
- `QTextCodec` is called in the ten parser sites (`pajek` 57, `graphml` 83, `edgelist` 63 and 384,
  `dot` 100, `gml` 60, `dl` 59, `adjacency` 67, 115 and 392) and in the dialog and the list builder
  (`initNetworkAvailableTextCodecs()`). Each parser site is `codecForName(...)->toUnicode(rawData)`, with
  no null check.
- The old dialog and the codec list are built once in `MainWindow`'s constructor.

**Pieces** (the first two are QtCore only and checked by `socnetv-cli`; only the widget needs the GUI):

1. **`src/graph/io/text_decode.{h,cpp}`:** `QString decodeText(const QByteArray&, const QString &codecName)`
   (an unknown name falls back to UTF-8; a null codec cannot happen) and `QStringList availableTextEncodings()`
   (the list `initNetworkAvailableTextCodecs()` builds today, same order). Uses `QTextCodec`, as decided.
2. **`src/graph/io/open_preview.{h,cpp}`:** from the decoded sample, a format and the options, builds what
   the dialog shows: the rows split as the parser will split them (`simplified()` first), the column count
   of each row, and the warnings: "row 4 has 23 columns, row 1 has 24: not a square matrix", "first line
   is not a `#` comment but labels were requested", "no row has 3 columns", a header row, empty fields,
   and the detection notes. It also maps a delimiter choice (auto, space or tab, comma, semicolon,
   pipe, custom) to the `delim` string. No widgets, so a kernel can test it on the 85 files and on
   hand-made ragged and mislabelled cases.
3. **`src/graph/io/open_options.{h,cpp}`:** the vocabulary shared by the dialog and the command line:
   `formatFromArgument("auto" | registry id | number)`, `delimiterFromName("space" | "comma" | "semicolon" |
   "pipe" | literal text)`, `twoModeFromName("bipartite" | "person" | "event" | 1-3)`, each with its list of
   valid values for the error text. QtCore only, checked by `--check-formats`.
4. **`DialogOpenNetwork` (`src/forms/dialogopennetwork.{h,cpp}`):** the widget of the layout above. It
   calls `detectFormatFile()`, offers the 9 formats of `importDialogFormats()`, preselects the detected
   one, fills the encoding combo from `availableTextEncodings()` and preselects the detected encoding
   (UTF-16 for a UTF-16 file, ISO-8859-1 with a note for invalid UTF-8), shows a stacked options page
   per format, the raw text or the table, and the warning line. It returns an `OpenChoices`
   (`fileName`, `fileType`, `codecName`, `delim`, `smMode`, `smHasLabels`).
5. **`MainWindow::openNetworkFile(OpenRequest)`:** the one entry. The request carries the file, an optional
   format hint and, for the command line, every option. It either runs the dialog or, in direct mode (see
   "Loading from the command line"), fills what is missing from detection; both end in
   `slotNetworkFileLoad(OpenChoices)`, which no longer asks anything. The old prompts move into a function
   that only the not-yet-migrated entries call, and are deleted in W8.10.

**Behaviour decisions to confirm (G1–G7):**

- **G1.** The dialog is shown for File > Open, every Import entry, recent files and the startup file, as
  the preview dialog is today, even for GraphML. With `--encoding`, a format without options (GraphML,
  GML, Pajek, GraphViz, UCINET) loads at once, as today; any other format still shows the dialog, with the
  encoding preset and locked (today the later prompts appear). One dialog replaces two to four prompts.
- **G2.** Weighted and simple edge lists are two entries of the format combo (as they are two formats).
  Import > Edge list opens the dialog with the detected one preselected, so the "Weighted or simple?"
  box and `slotNetworkImportEdgeList()`'s prompt go away.
- **G3.** The delimiter list has "Space or tab", "Tab" (one tab per column, empty fields kept; #315), comma,
  semicolon, pipe and custom.
- **G4.** Remembered per format (in `QSettings`, like the GDELT dialog): the delimiter, the labels
  checkbox and the two-mode mode. The encoding is not remembered; it belongs to the file. Detection
  beats a remembered value when it is certain (`delimiterCertain`, a label comment line).
- **G5.** The preview reads the first 64 KB only and shows at most 200 lines, or 50 rows by 30 columns for
  a table, with "..." and the file size. Lines are cut at 300 characters. (The old dialog read and
  displayed the whole file.)
- **G6.** Recreate data set keeps loading directly: UTF-8, default options, no dialog.
- **G8.** A command-line check of the GUI load path: a script runs the GUI binary with
  `QT_QPA_PLATFORM=offscreen` (no window, nothing on the user's screen), loads each of the 85 files with
  `--format` from the manifest and compares nodes and ties with `socnetv-cli`'s load of the same file.
  Needs the user's approval to run the GUI binary this way.
- **G9.** In direct mode one result line goes to stderr, `SOCNETV_LOAD ok=1 format=adjacency nodes=4
  ties=5 file=...` or `ok=0 message=...`. The error box still appears on failure unless
  `--interactive-script` is given (a modal box would stall the script).
- **G7.** A file the detection calls unsupported or not text (a GEXF file, a PNG) shows a banner and the
  **Open** button stays enabled; a GDELT file shows the banner "This looks like a GDELT ... file" with the
  hand-off button of W8.9, which stays hidden until then.

**Commits, in order** (the old prompts stay until the last migration; each GUI commit comes with a
numbered test list for you, as W8.5 did):

1. `text_decode` and its check in `--check-formats` (known names, an unknown name, a non-UTF-8 file, UTF-16
   with and without a BOM, the encoding list). No call site changes.
2. The ten parser sites call `decodeText`. Golden compares and IO round trips unchanged; an unknown
   codec no longer dereferences null.
3. `OpenChoices` and `slotNetworkFileLoad(path, OpenChoices)`; the old prompts become the function that
   fills the choices for the entries not yet migrated. Recreate passes defaults. No visible change
   (GUI test: open an adjacency file, an edge list and a two-mode file the old way).
4. `open_options` and its check in `--check-formats`; then the command-line options, `OpenRequest` and
   direct mode (`--format` and the options of "Loading from the command line"), GDELT included. Test: the
   offscreen script of G8 over the 85 files if approved, plus a few commands for you to run by hand.
5. `open_preview` and its check in `--check-formats` (the preview of every adjacency, edge-list and
   two-mode file in `src/data/`, the row-mismatch message of the bug report, the delimiter mapping).
6. `DialogOpenNetwork` with all option pages, wired to File > Open only. GUI test list: each of the
   9 formats; a Latin-1 file and a UTF-16 file (made for you in the scratchpad); a ragged matrix; labels
   on and off; each delimiter; the three two-mode modes; Cancel; the remembered options after a restart.
7. The Import submenu entries open the dialog with their format preselected; the edge-list prompt goes.
   GUI test: each Import entry and Cancel.
8. Recent files, the startup file without `--format`, and `--encoding` use the dialog (G1). GUI test: a
   recent file, `socnetv FILE`, `socnetv --encoding ISO-8859-1 FILE` with a GraphML and with an adjacency
   file, an ambiguous `.txt` file.
9. Roadmap, the manual's Open and command-line pages (website repo, uncommitted until a release); `[ci]`.

The old `DialogPreviewFile`, the extension chain and the string-matching slots are deleted in W8.10, after
W8.9, as planned.

**Loading from the command line.** Every format loads without the dialog, from any script or shell,
so that a network can be opened programmatically. The GUI binary gets these options (its `-f` is already
`--fullscreen`, so `--format` has no short form; the names follow `socnetv-cli`'s):

| Option | Meaning |
|---|---|
| `--format <f>` | `auto` (detect), a registry id (`graphml pajek adjacency graphviz ucinet gml edgelist_weighted edgelist_simple twomode gdelt_gkg gdelt_events`) or its number, as `socnetv-cli -f` takes. Giving it switches the dialog off. |
| `--encoding <name>` | as today; an unknown name is an error |
| `--delimiter <d>` | adjacency and edge lists: `space` (space or tab), `comma`, `semicolon`, `pipe`, or the text itself |
| `--labels <0\|1>` | adjacency: the first line is a `#` comment of node labels (`socnetv-cli -l`) |
| `--two-mode <m>` | two-mode: `bipartite` (default), `person` or `event`, or 1 to 3 (`socnetv-cli -m`) |
| `--gdelt-entity`, `--gdelt-min-weight`, `--gdelt-max-entities`, `--gdelt-color-by-tone` | GKG options, as in `socnetv-cli` |
| `--gdelt-actors`, `--gdelt-weight`, `--gdelt-event-class`, `--gdelt-root-only`, `--gdelt-undirected`, `--gdelt-color-by-goldstein` | event options, as in `socnetv-cli` |

Rules:
1. With `--format`, the dialog never appears. An option left out comes from detection (labels from a `#`
   first line, the delimiter if detection is certain, else space or tab), never from the options the
   dialog remembers, so the same command loads the same network on every machine.
2. `--format auto` stops, with an error, when detection finds no format (`weak`), an unsupported format or
   a file that is not text; it does not guess.
3. Without `--format`, the file opens as in G1. `--encoding` alone keeps its meaning (G1).
4. A value that is not valid, or `--format` without a file, prints the valid values and exits with status 2
   before the window opens. An option that does not apply to the format (`--labels` with GraphML) is
   ignored with a line in the log.
5. For the GDELT formats every file argument is read into the one network (the first is the main file,
   as in `gdelt-open`); for the others extra arguments are ignored with a log line.
6. G9 (the result line) and G8 (the offscreen check) apply. The options combine with
   `--interactive-script`, which starts after the load is requested.

The headless `socnetv-cli` is unchanged: it already loads every format without a dialog. The
command-line options give the GUI process, with its canvas, the same reach.

**The dialog.** The wireframe below shows the Adjacency page, with a warning. The pages for other
formats replace only the "options" frame; the banners replace the warning line.

```
+-- Open network -------------------------------------------------------------+
| File      Signed_Dir_N4_NoCycle.adj                                  2.1 KB  |
|           /Users/me/socnetv/app/src/data                                     |
|                                                                              |
| Format    [ Adjacency matrix            v]    Detected from the content      |
| Encoding  [ UTF-8                       v]    No byte-order mark             |
|                                                                              |
| +-- Adjacency matrix ------------------------------------------------------+ |
| |  [x] The first line is a # comment that holds the node labels            | |
| |  Column delimiter  [ Space or tab  v]     Custom  [          ]           | |
| +--------------------------------------------------------------------------+ |
|                                                                              |
| (!) Row 4 has 23 columns, row 1 has 24: not a square matrix.                |
|                                                                              |
| Preview   4 rows, 4 columns (whole file)                    ( Table | Text ) |
| +-------+-------+-------+-------+                                            |
| |  a    |  b    |  c    |  d    |   <- labels from the first line            |
| +-------+-------+-------+-------+                                            |
| |   0   |   3   |   0   |  10   |                                            |
| |   0   |   0   |  -2   |   0   |                                            |
| |   0   |   0   |   0   |   4   |                                            |
| |   0   |   0   |   0   |   0   |                                            |
| +-------+-------+-------+-------+                                            |
|                                                                              |
|                                                   [ Cancel ]   [ Open ]      |
+------------------------------------------------------------------------------+
```

The options frame for the other formats:

```
 Edge list, weighted or simple        Two-mode sociomatrix
 +-- Weighted edge list ---------+    +-- Two-mode sociomatrix -----------------------+
 | Column delimiter [Space/tab v]|    | 26 rows (persons) x 15 columns (events)       |
 | Custom [        ]             |    | Import as:  (o) Bipartite graph (recommended) |
 | Row 3 has 4 columns, not 3.   |    |             ( ) Person network                |
 +-------------------------------+    |             ( ) Event network                 |
  (the Format combo above switches    |  (the delimiter is a comma or a space,        |
   Weighted <-> Simple)               |   chosen by the parser: no choice)            |
                                      +-----------------------------------------------+
 GraphML, GML, Pajek, GraphViz, UCINET
 +-- GraphViz DOT ---------------------------------------------------------+
 | No options. The file declares its own structure; only the encoding applies.|
 +----------------------------------------------------------------------------+
```

The banners, in the place of the warning line:

```
 (i) This looks like a GDELT events file.                [ Open with the GDELT options... ]   (W8.9)
 (!) This looks like a GEXF file, which SocNetV cannot read.        Open stays enabled.
 (!) This is a PNG image, not a network file.                       Open stays enabled.
 (?) The format could not be told from the content. Choose it above.
 (i) Not valid UTF-8: ISO-8859-1 chosen. Check the preview.
```

**The loading process after W8.8** (what happens from a click or a command line to a network on the canvas):

```
 ENTRY POINTS
 File > Open | Import > <format> | Recent files | socnetv FILE | socnetv --format F ... FILE
        |            |                  |               |                    |
        v            v                  |               |                    v
   native file picker                   |               |          main.cpp checks every option
   (Import: the filter pre-selects      |               |          bad value: list the valid ones,
    the format)                         |               |          exit 2, no window
        |                               |               |                    |
        +---------------+---------------+---------------+--------------------+
                        v
              MainWindow::openNetworkFile(OpenRequest)       Recreate data set --------+
                        |                                    (UTF-8, defaults, no dialog)
          direct mode?  (--format given, or --encoding on a format without options)    |
              |no                                    |yes                              |
              v                                      v                                 |
   detectFormatFile(): format, encoding,      fill what is missing from detection:     |
   delimiter, labels, notes (first 64 KB)     no remembered values, no dialog;         |
              |                               `auto` + weak detection = error          |
              v                                      |                                 |
   DialogOpenNetwork                                 |                                 |
   preview, options, warnings                        |                                 |
   Cancel -> "Opening aborted"                       |                                 |
              | Open                                 |                                 |
              +------------------+-------------------+                                 |
                                 v                                                     |
                  OpenChoices { file, format, encoding, delimiter, two-mode mode,      |
                                labels, GDELT options }                                |
                                 |                                                     |
              +------ GDELT format? ------+                                            |
              | no                        | yes                                        |
              v                           v                                            |
   slotNetworkFileLoad(OpenChoices) <-----+-------------------------------------------+
   initApp(), wait cursor              gdeltImportStart(local files)
              |                        (the "Create from GDELT > from disk" path)
              v                                   |
   Graph::loadFile(file, encoding, format,        |
                   delimiter, mode, labels)       |
              v  (parser thread)                  |
   Parser::load -> decodeText -> parseAs<Format> -> IGraphParseSink -> Graph <------------+
              v
   Graph::signalGraphLoaded
              v
   slotNetworkFileLoaded: window title, status bar, counters, Save icon;
   failure: error box (not under --interactive-script) and one SOCNETV_LOAD ok=0 line;
   success: one SOCNETV_LOAD ok=1 line when loaded in direct mode

 NOT IN THE FLOW:  socnetv-cli -> loadGraphHeadless -> Parser (no window, no dialog; unchanged)
                   interactive script: `gdelt-open ...` (unchanged); the command-line options give
                   it the other formats through the GUI binary
```

**Risks and what covers them.** The dialog is modal and runs from startup code (`MainWindow`'s
constructor calls `slotNetworkFileChoose()`), as the old one did; step 7's startup test covers it. A
very long line (a GDELT GKG record is over 100 KB) must not hang the preview: the sample cap and the
300-character cut cover it, and step 4's check includes a long-line case. Changing the format re-guesses
the options, which could discard what the user typed; the custom delimiter is kept when the new format
also uses one.

### #8 Enhance GML format support — done

Parsing-*depth* work on GML, apart from the dispatch consolidation of W8.1–W8.6. A probe with GML in the
layouts of graph editors and network data sets found: `graphics` was never recognised (the `graph` prefix test
came first), so positions, shapes and colors were dropped; a nested list closed its node or edge early, so keys
after it were lost (a `weight` came out as 1); other node and edge keys were dropped; and the exporter wrote
only `id` and `label`.

- **Reader.** `SocNetV::IO::readGmlTree()` (`src/graph/io/gml_tree.{h,cpp}`, QtCore only) parses GML into a tree
  of key/value pairs; `Parser::parseAsGML()` maps the first `graph` list. Node: `id`, `label`, `graphics`
  (`x`/`y` or `center [ x y ]`, `type`, `fill`), other plain keys as custom attributes. Edge: `source`, `target`,
  `weight`/`value`, `label`, `graphics [ fill ]`, other plain keys as custom attributes. Unknown lists are
  skipped. Positions are scaled to 90% of the canvas, one scale for both axes. The width and height are not read
  (the units of a file say nothing about the size of a node on this canvas).
- **Writer.** `graphics [ x y type fill ]` per node (the fill only if it is not the default), `graphics [ fill ]`
  per edge, custom attributes as `name "value"`; names the reader takes for structure get an underscore.
  `FormatInfo::preservesCustomAttributes` is now true for GML.
- **First-line check.** The reserved words of other formats are looked for outside quoted text, so
  `Creator "... network ..."` does not refuse the file.
- **Checks.** `--check-formats` loads yEd-style, Newman-style and refused texts and a round trip; fixtures
  `GML_Graphics_Attributes.gml` and `GML_Newman_Style.gml` have `io_roundtrip` baselines and are in the
  format_detect manifest. All earlier GML goldens pass unchanged. A 4.3 MB file (20000 nodes, 59964 ties) loads
  in 1.3 s in an unoptimized build.
- **Checked on published data.** 16 network data sets in GML, from 34 to 40,421 nodes and up to 175,692 ties (one
  of them directed with repeated pairs, one with self-loops), all load; node and tie counts equal the counts of
  the distinct `source`/`target` pairs in each file, counted outside SocNetV. Repeated directed pairs of one
  file (14 of 2,359 entries) become one tie. Labels with spaces and apostrophes and the `value` keys survive an
  export. The largest (13 MB) loads in 2.9 s in an unoptimized build.
- **Famous data sets in GML.** Eight published networks (77 to 4,941 nodes) are in `data.qrc` and the Famous data
  sets dialog, each with its description and citation in `Graph::writeDataSetToFile()`. Their node and tie counts
  are asserted by `--check-formats` (counted outside SocNetV); the five smaller ones also have `io_roundtrip`
  baselines. The round-trip baselines of the three larger ones (0.8 to 3.4 MB of JSON) are not kept.
- **Not supported.** More than one `graph` list, nested graphs and groups, edge bends and line styles,
  non-numeric node ids.

## Work Rules

- No parsing/export behavior changes — this is dispatch consolidation only, matching WS4's own
  non-goals.
- Migrate one switch at a time (W8.5 is done; W8.3 and W8.4 remain), golden-regression-verified after
  each, not as one large combined change.
- The Open network dialog (W8.7–W8.10) lands in small commits: the detection helper first, with its
  CLI check, then the dialog, then the cleanup. No old prompt is removed before its replacement works.
- `run_golden_compares.sh` and `run_golden_io_roundtrip.sh` must pass after every milestone.

### W8.8 progress (2026-12-23)

- Commit 1–2: `text_decode.{h,cpp}` (`decodeText`, `availableTextEncodings`); the ten parser sites call it. An
  unknown encoding name falls back to UTF-8 instead of dereferencing null. Checked in `--check-formats`.
- Commit 3: `OpenChoices` (`open_options.h`) and `MainWindow::loadNetworkFile(path, choices)`; the old prompts
  live in `askOpenChoices()` for the entries that have no dialog yet. Recreate data set loads with defaults.
- Commit 4: `open_options.{h,cpp}` (`formatFromArgument`, `delimiterFromName`, `twoModeFromName`,
  `openRequestFromArguments`; 49 vocabulary cases and the option rules in `--check-formats`), the GUI
  options `--format`, `--delimiter`, `--labels`, `--two-mode`, `--gdelt-*`, `MainWindow::openNetworkDirect()`
  and the `SOCNETV_LOAD` line (G9). Differences from the plan above:
  - `--delimiter`, `--labels`, `--two-mode` and `--gdelt-*` without `--format` are an error (exit 2), not ignored;
    `--encoding` alone is unchanged, except that an unknown name is now an error.
  - A failed direct load makes the exit status 1.
  - With `--interactive-script` the script starts when the load has finished (not when it is requested),
    and no modal error box is shown.
  - G8: `scripts/run_gui_load_parity.sh` loads the 85 manifest files with the GUI binary offscreen, with
    `--format <id>` and with `--format auto`, and with `socnetv-cli`; nodes and ties agree on all 85
    (a control with the comparison inverted fails every file). It is not in `run_golden_compares.sh`
    (170 GUI launches; needs the offscreen plugin).

**Where it stands (2026-12-24).** Commits 1–6 are done and tested.
- Commit 5: `open_preview.{h,cpp}` with 28 hand-made cases and a sweep of every tabular file of the data set
  (no warnings on valid files) in `--check-formats`; each rule has a negative control.
- Commit 6: `DialogOpenNetwork` (`src/forms/dialogopennetwork.{h,cpp}`), wired to File > Open through
  `MainWindow::slotNetworkOpen()`. GUI-tested steps 1–10: GraphML, adjacency, Latin-1, UTF-16, delimiters,
  two-mode, a PNG, a format switch, cancel, remembered options. Findings from that test:
  - a matrix with one damaged row was classed as a simple edge list, so no warning appeared: detection now
    gives such a square table an Adjacency candidate (see the delimited-text rules above);
  - Open is disabled for binary and empty files and stays enabled for a recognised unsupported format.
- Not started: commit 7 (the Import entries open the dialog with their format preselected; the edge-list
  weighted/simple prompt goes), 8 (recent files, the startup file without `--format`, and `--encoding`),
  9 (roadmap, manual pages in the website repo, CI). The old `DialogPreviewFile` and the message boxes of
  `askOpenChoices()` stay until W8.10.

**W8.8 done (2026-12-24).** Commits 7–9 as planned: the Import entries open the dialog with their format
preselected (the weighted/simple question became the dialog's Format combo); recent files, the startup file and
`--encoding` go through `MainWindow::openNetworkFile()`; `--encoding` loads GraphML, GML, Pajek, GraphViz and
UCINET at once and locks the encoding in the dialog for the rest. Rules added after testing: Open is disabled for
binary and empty files, and when the chosen format contradicts a signature format in the content (GraphML, GML,
Pajek, GraphViz, UCINET, GDELT; a GDELT file has no choice in the dialog until W8.9). Detection, the kernel baseline
and the independent classifier gained the damaged-matrix rule. `slotNetworkFileChoose()`,
`slotNetworkFilePreview()`, `DialogPreviewFile` and `askOpenChoices()` have no caller left except
`slotNetworkFileLoad()`'s own chain; they go in W8.10. Manual pages (intro and formats) updated in the website
repo, uncommitted until a release. Next: W8.9 (GDELT hand-off), W8.10 (cleanup).

**W8.9 done (2026-12-24, awaiting the GUI test).** `DialogGdeltImport::presetLocalFiles(kind, files)` and, in
`DialogOpenNetwork`, the button "Open with the GDELT options..." (visible only for a detected GDELT file;
`gdeltRequested()`, `gdeltFileType()`). `MainWindow::openNetworkFile()` closes the current network first, with
its save prompt, as `slotNetworkGdeltDialog()` does, shows the GDELT dialog preset to the file and passes its
choices to `gdeltImportStart()`. **Open** stays disabled for a GDELT file; the button is the way. Manual (gui,
formats, generate) and changelog updated; the manual stays uncommitted until a release.

**Found while testing W8.9 (2026-12-24).** `File > Open`, the Import entries and recent files never asked about an
unsaved network: `loadNetworkFile()` calls `initApp()`, which resets it, and the old open path
(`slotNetworkFileChoose()` and the preview dialog) had no save check either (checked in `c4c2a39f`). Fixed:
`openNetworkFile()` calls `slotNetworkClose()` once the user has confirmed (Open in the dialog, or OK in the GDELT
dialog); the GDELT hand-off no longer asks before its dialog. Also `File > Open` lists the two GDELT file filters.

**W8.10 done (2026-12-24).** Removed: `DialogPreviewFile` (`src/forms/dialogpreviewfile.{h,cpp}`, its build
entries, `m_dialogPreviewFile`), `slotNetworkFileChoose()` with its extension chain and the three file-dialog
slots, `slotNetworkFilePreview()`, `slotNetworkFileLoad()`, `askOpenChoices()`, the text codec list
(`initNetworkAvailableTextCodecs()`, `codecs`), `m_encodingOverride` and the `QTextCodec` includes of the
mainwindow. The `--encoding` constructor argument stays: `openNetworkFile()` reads it. The write-only members
`initTextCodecName` and `userSelectedCodecName` were removed afterwards. Earlier passages of this file that
name the removed functions describe the state at the time they were written.

**W8.3, W8.4, W8.6 done (2026-12-24).**
- *Tables.* `Parser::parserTable()` (in `parser.cpp`) and `Graph::exporterTable()` (in `graph_io.cpp`) map a
  `FileType` to a pointer-to-member; `load()` and `saveToFile()` look the function up. They stay next to the
  code they call and do not live in the registry, which must not depend on `Parser` or `Graph`.
  `Parser::supportedFileTypes()` and `Graph::exportableFileTypes()` list them; `--check-formats` compares the
  lists with the registry's `canImport` and `canExport` formats, and loads as the types 0, -1 and 99 must fail.
  Negative controls: removing the GML parser entry, and the UCINET exporter entry, fails the check.
  `isFileFormatExportSupported()` answers from the table; the separate list `Graph` kept is gone.
- *Decisions.* D1: `Parser::load()` no longer parses an unknown format as GraphML; it ends with "No parser for
  file format N". `socnetv-cli -f` now defaults to 1 so a run without it still reads GraphML (no baseline has
  filetype 0, and the golden scripts always pass `-f`). D2: an unsupported save still sets the graph's file
  format to UNRECOGNIZED, as before. D3: GML export implemented (#316); two-mode stays import-only.
- *Exporters.* All seven take `(fileName, ExportOptions)`, with the two flags `saveEdgeWeights` and
  `saveZeroWeightEdges`. The network name and the canvas size stay inside the exporters (Pajek writes the raw
  name, GraphML the HTML-escaped one, so one shared name would have changed the output).
- *Verification of the refactor.* `socnetv-cli --export-to FILE --export-format N` (new) wrote all 85 manifest
  files in the 7 export formats, 595 files, before and after each commit. With `QT_HASH_SEED=0` the edge-list,
  adjacency and UCINET files are byte-identical between two runs of the same binary; GraphML, Pajek and DOT
  differ in the random coordinates of the nodes whose source has none, so those are compared with the
  coordinates masked. Zero differences after W8.4a, W8.4b and after the GML commit. Negative control: forcing
  `saveEdgeWeights` off changed 42 files.
- *GML export.* `Graph::saveToGMLFormat()`: `directed`, `node [ id label ]`, `edge [ source target value ]`,
  active relation only, no positions, colors or custom attributes (registry: single-relation, no
  attributes); edge labels were added after testing, see below. Menu entry *Network > Export to other... > GML...*, `slotNetworkExportGML()`. The three
  `io_roundtrip` baselines for type 6 now have `performed: true` (regenerated on purpose; the round trip is
  equivalent, with negative weights in one of them). Independent check: the 85 GML files read by a separate GML
  reader (outside the repo) give the same weighted adjacency matrix as SocNetV's adjacency
  export of the same network, 85 of 85; negative controls (a changed weight, a flipped `directed`) fail.
- *Two-mode.* Import-only on purpose, explained in the registry source, the manual's formats page and here: the
  import builds a bipartite network or a person or event projection, the projections cannot be turned back, and
  the graph has no bipartite model (#282).
- *Found while testing, fixed the same day.* `parseAsGML()` read a node label as the last word of its line,
  kept the quotes of edge labels and decoded no entities, so labels with spaces, `&` or `"` did not survive a
  round trip through SocNetV's own reader (#8 area). It now reads the whole string and decodes `&quot;`, `&amp;`,
  `&lt;`, `&gt;` and `&#N;`. The exporter also writes edge labels (not the default "source->target") and turns
  line breaks into spaces. New data file `src/data/GML_Special_Labels.gml` (spaces, entities, a non-ASCII
  letter, an edge label) and its `io_roundtrip` baseline, in both golden scripts; with the old reader the
  round trip fails on `node_labels[4]`. A separate GML reader gives the same labels for the exported file, and
  the 85-file weighted adjacency comparison still passes.
