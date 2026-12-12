# miniz (bundled)

Zip archive reader used to open the `.zip` data files published by the GDELT Project (https://www.gdeltproject.org/).

| | |
|---|---|
| Upstream | https://github.com/richgel999/miniz |
| Version | release 3.1.2 (`MZ_VERSION` 11.3.2), published 2026-07-01 |
| Tag commit | `77d0dce8627735138c51770d1799a1ef48f2117d` |
| Source | release asset `miniz-3.1.2.zip` (SHA-256 `f0446d863f9c19926ad9483c523fdc42e42b8d4a6a431d27e09d49c79a140d9a`) |
| License | MIT (`LICENSE` in this directory) |
| Local changes | none; `miniz.c` and `miniz.h` are byte-identical to the release |

Files in this directory: `miniz.c`, `miniz.h`, `LICENSE`.

## Build configuration

SocNetV only reads zip archives from memory. The bundled copy is built with
`MINIZ_NO_STDIO`, `MINIZ_NO_TIME` and `MINIZ_NO_DEFLATE_APIS` (see the top-level
`CMakeLists.txt` and `socnetv.pro`), which removes file I/O, clock access and all compression and
archive-writing code (`MINIZ_NO_DEFLATE_APIS` implies `MINIZ_NO_ARCHIVE_WRITING_APIS`). These
macros change struct layouts in `miniz.h`, so they must be defined for every translation unit that
includes it, not only for `miniz.c`.

## Using the system library instead

`cmake -DUSE_SYSTEM_MINIZ=ON ...` links the system miniz and ignores this directory. Intended for
distribution packages. The code only uses the zip reader API (`mz_zip_reader_*`), which every
miniz build provides.

## Updating

1. Download the new release asset, verify it against the release's tag, and read its ChangeLog.
2. Replace `miniz.c`, `miniz.h` and `LICENSE` with the release's files, unmodified.
3. Update the version, tag commit and checksum above.
4. Run the zip tests and `./scripts/run_golden_compares.sh`.
