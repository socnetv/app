#!/bin/sh
set -eu

# Loads every file listed in src/tools/baselines/format_detect/manifest.tsv through the GUI binary
# (no window: QT_QPA_PLATFORM=offscreen) and through socnetv-cli, and compares nodes and ties.
# Two GUI runs per file: with --format <id> and with --format auto. The first must match the CLI;
# the second must match the first, which checks the options taken from detection.
#
# Usage: SOCNETV_CLI=/path/to/socnetv-cli SOCNETV_GUI=/path/to/SocNetV $0
#
# Not part of run_golden_compares.sh: it starts the GUI binary 170 times and needs a Qt build with
# the offscreen platform plugin.

ROOT_DIR=$(cd "$(dirname "$0")/.." && pwd)
MANIFEST="$ROOT_DIR/src/tools/baselines/format_detect/manifest.tsv"
DATA="$ROOT_DIR/src/data"

CLI=${SOCNETV_CLI:-}
GUI=${SOCNETV_GUI:-}
if [ -z "$CLI" ] || [ ! -x "$CLI" ] || [ -z "$GUI" ] || [ ! -x "$GUI" ]; then
  echo "[ERROR] set SOCNETV_CLI and SOCNETV_GUI to the executables." >&2
  exit 2
fi

WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
echo "quit" > "$WORK/quit.script"

number_of() {
  case "$1" in
    graphml) echo 1 ;; pajek) echo 2 ;; adjacency) echo 3 ;; graphviz) echo 4 ;; ucinet) echo 5 ;;
    gml) echo 6 ;; edgelist_weighted) echo 7 ;; edgelist_simple) echo 8 ;; twomode) echo 9 ;;
    gdelt_gkg) echo 10 ;; gdelt_events) echo 11 ;; *) echo 0 ;;
  esac
}

value_of() { # KEY=VALUE lines on stdin, print the value of KEY
  sed -n "s/^$1=//p" | head -1
}

gui_line() { # prints "nodes ties" or "FAIL <message>" for the SOCNETV_LOAD line of a GUI run
  QT_QPA_PLATFORM=offscreen "$GUI" --interactive-script "$WORK/quit.script" "$@" 2>&1 >/dev/null |
    sed -n 's/^SOCNETV_LOAD //p' | head -1 |
    awk '{ ok=0; n=""; t="";
           for (i=1;i<=NF;i++) { if ($i=="ok=1") ok=1; if ($i ~ /^nodes=/) n=substr($i,7); if ($i ~ /^ties=/) t=substr($i,6) }
           if (ok) print n, t; else print "FAIL", $0 }'
}

total=0
bad=0
while IFS=$(printf '\t') read -r file label others; do
  case "$file" in '#'*|'') continue ;; esac
  total=$((total + 1))
  path="$DATA/$file"
  num=$(number_of "$label")

  det=$("$CLI" --detect-format -i "$path" 2>/dev/null || true)
  delim=$(printf '%s\n' "$det" | value_of DETECT_DELIMITER)
  certain=$(printf '%s\n' "$det" | value_of DETECT_DELIMITER_CERTAIN)
  labels=$(printf '%s\n' "$det" | value_of DETECT_LABELS)

  cli_opts=""
  gui_opts=""
  case "$label" in
    adjacency|edgelist_weighted|edgelist_simple)
      if [ "$certain" = 1 ] && [ -n "$delim" ] && [ "$delim" != " " ]; then
        cli_opts="$cli_opts -d $delim"; gui_opts="$gui_opts --delimiter $delim"
      fi ;;
  esac
  if [ "$label" = adjacency ]; then
    cli_opts="$cli_opts -l ${labels:-0}"; gui_opts="$gui_opts --labels ${labels:-0}"
  fi
  if [ "$label" = twomode ]; then
    cli_opts="$cli_opts -m 1"; gui_opts="$gui_opts --two-mode 1"
  fi

  # shellcheck disable=SC2086
  cli_out=$("$CLI" -i "$path" -f "$num" $cli_opts 2>/dev/null || true)
  cli_n=$(printf '%s\n' "$cli_out" | value_of N)
  cli_t=$(printf '%s\n' "$cli_out" | value_of TIES_GRAPH)

  # shellcheck disable=SC2086
  gui_explicit=$(gui_line --format "$label" $gui_opts "$path")
  gui_auto=$(gui_line --format auto "$path")

  if [ "$gui_explicit" != "$cli_n $cli_t" ]; then
    echo "[MISMATCH] $file ($label): cli '$cli_n $cli_t', gui --format '$gui_explicit'"
    bad=$((bad + 1))
  elif [ "$gui_auto" != "$gui_explicit" ]; then
    echo "[MISMATCH] $file ($label): gui --format '$gui_explicit', gui --format auto '$gui_auto'"
    bad=$((bad + 1))
  fi
done < "$MANIFEST"

echo "GUI_PARITY_FILES=$total"
echo "GUI_PARITY_MISMATCHES=$bad"
[ "$bad" -eq 0 ] && echo "[OK] GUI and CLI loads agree on every file." || exit 1
