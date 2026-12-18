# TextExport

TextExport is a small C99 library that turns an array of plain text lines into
real output files: a PDF document, 1-bit PNG images, or JPEG images. It has no
external runtime dependencies (the JPEG encoder is bundled) and is intended for
simple invoices, receipts, reports and labels where pulling in a large PDF or
image library would be overkill.

```c
#include "textexport.h"

int main(void)
{
    const char *const lines[] = {"Invoice 100", "Total: 42.00"};
    return te_export_pdf("invoice.pdf", lines, 2) ? 0 : 1;
}
```

## Features

- PDF 1.4 output with a standard Courier font, multiple pages, optional page
  numbers and page/background/text colours.
- PNG output (1-bit indexed colour, two colours) and JPEG output (baseline
  JPEG, RGB) with configurable pixel dimensions, DPI, colours, alignment and
  JPEG quality.
- Multi-page output for images: `report.png` for one page, `report_p1.png`,
  `report_p2.png`, ... for several pages.
- Left, centre and right alignment; configurable page size, margins, line
  height, font size (PDF), lines per page and maximum columns.
- Consistent error reporting with `TeError` codes and `te_strerror()`.
- Input validation, overflow checks, allocation-failure cleanup and removal of
  partially written files.
- No mutable global state: concurrent exports to different files are safe.
- A legacy API (`te_export_pdf`, `te_export_png`, `te_export_jpeg`) with
  defaults for existing callers; the original invoice program (`bill.c`,
  `bill.h`, `main.c`) still compiles against it.

## Requirements and dependencies

- A C99 compiler and standard C library (`stdio`, `stdlib`, `string`, `stdint`,
  `stdarg`, `limits`). No `math.h` functions are called.
- `third_party/stb_image_write.h` is vendored, unmodified, and compiled into
  `textexport.c` only for JPEG encoding. It is dual-licensed public domain / MIT
  (see the end of that header). It is configured as static, without stdio, with
  allocation routed through TextExport.
- Optional, only for the test output validator: Python 3 with `Pillow` and
  `PyMuPDF` (`import pymupdf`). The C tests and thread test need no Python.
- The thread test uses POSIX threads (`pthread`); on Windows this is available
  with MinGW-w64 / MSYS2.
- The build was developed and tested on Windows with GCC 16.1.0 (MSYS2 UCRT64)
  and `mingw32-make`. The sources use only standard C and no OS-specific APIs;
  Linux and macOS are expected to work with `make` and `gcc`/`clang` but were
  not executed in the development environment. `CMakeLists.txt` is provided but
  CMake was not installed in the development environment, so it was not run.

## Project structure

```text
textexport.h                 public API
textexport.c                 library implementation (PDF, PNG, JPEG)
third_party/stb_image_write.h  bundled JPEG encoder (v1.19, public domain / MIT)
examples/export_demo.c       standalone program using all three formats
tests/test_textexport.c      API, validation, I/O and allocation-failure tests
tests/test_threads.c         concurrent export test (pthreads)
tests/validate_outputs.py    independent validator using Pillow and PyMuPDF
Makefile                     simple GNU Make / mingw32-make build
CMakeLists.txt               CMake build and install rules
.gitignore                   ignores build output
```

## Building

### Direct compilation

Keep `textexport.c`, `textexport.h` and `third_party/stb_image_write.h` in the
same relative layout as in this repository, then compile them together with
your program:

```bash
gcc -std=c99 -O2 -I. myapp.c textexport.c -o myapp -lm
```

The Makefile and the examples pass `-lm`; it is harmless on GCC/Clang/MinGW and
not needed with MSVC.

### Make

```make
make            # builds build/libtextexport.a and build/export_demo
make example    # builds the example program only
make test       # builds and runs the C tests, thread test and Python validator
make clean      # removes build/
```

On Windows run `mingw32-make` with the same targets from an MSYS2 or Git Bash
shell. The Makefile rules use `/bin/sh` on Windows.

### CMake

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

Options: `-DTEXTEXPORT_BUILD_EXAMPLES=OFF` and `-DTEXTEXPORT_BUILD_TESTS=OFF`
disable the example and tests. `cmake --install build --prefix /your/prefix`
installs the header, the static library and exports a `textexport` CMake
target. The thread test is only added when `find_package(Threads)` succeeds,
and the Python validator test is only added when a Python 3 interpreter is
found as well.

## Installing and integrating

- Copy `textexport.h`, `textexport.c` and `third_party/stb_image_write.h` into
  your project, preserving the `third_party/` folder, and add `textexport.c` to
  your build.
- Or run `make lib` and link `build/libtextexport.a`, adding `textexport.h` to
  your include path.
- Or install with CMake as shown above and link the installed library.

Include the header as `#include "textexport.h"`. The header has `extern "C"`
guards for C++ callers; the implementation is compiled as C99.

## Quick start

### PDF

```c
#include "textexport.h"

int main(void)
{
    const char *const lines[] = {"Invoice 100", "Total: 42.00"};
    return te_export_pdf("invoice.pdf", lines, 2) ? 0 : 1;
}
```

`te_export_pdf` returns `1` on success and `0` on failure. The output is a
single file at the given path with as many pages as needed.

### PNG with options

```c
#include <stdio.h>
#include "textexport.h"

int main(void)
{
    const char *const lines[] = {"Centered title", "Second line", "Third line"};
    TeOptions options;
    TeError error = TE_OK;
    int pages;

    te_options_init(&options);
    options.alignment = TE_ALIGN_CENTER;
    options.page_numbers = 1;
    options.dpi = 150;
    options.image_width = 1240;
    options.image_height = 1754;

    pages = te_export_png_ex("report", lines, 3, &options, &error);
    if (pages == 0) {
        fprintf(stderr, "PNG export failed: %s\n", te_strerror(error));
        return 1;
    }
    printf("wrote %d page(s)\n", pages);
    return 0;
}
```

The base name has no extension. This example writes `report.png`; if the text
needed more than one page it would write `report_p1.png`, `report_p2.png`, ...

### JPEG

```c
#include <stdio.h>
#include "textexport.h"

int main(void)
{
    const char *const lines[] = {"Card title", "Line two"};
    TeOptions options;
    TeError error = TE_OK;
    int pages;

    te_options_init(&options);
    options.image_width = 800;
    options.image_height = 450;
    options.background_color = 0xF5F5F5u;
    options.text_color = 0x202020u;
    options.jpeg_quality = 90;

    pages = te_export_jpeg_ex("card", lines, 2, &options, &error);
    if (pages == 0) {
        fprintf(stderr, "JPEG export failed: %s\n", te_strerror(error));
        return 1;
    }
    printf("wrote %d JPEG page(s)\n", pages);
    return 0;
}
```

This writes `card.jpeg` (or `card_p1.jpeg`, ... for multiple pages). The
simple form `te_export_jpeg("card", lines, 2)` uses default options and returns
the page count or `0`.

## Output files

| Format | Function argument | Files written |
| --- | --- | --- |
| PDF | full path, e.g. `invoice.pdf` | exactly that path; all pages in one file |
| PNG | base name without extension, e.g. `report` | `report.png` for 1 page; `report_p1.png` ... `report_pN.png` for N pages |
| JPEG | base name without extension, e.g. `card` | `card.jpeg` for 1 page; `card_p1.jpeg` ... `card_pN.jpeg` for N pages |

Existing files at those paths are overwritten. If an export fails, files
created by that call are removed (including pages already written earlier in
the same multi-page call). Changing options only where needed:

- The PDF uses the default `Courier` base font, 9 pt, first baseline at
  `page_height - margin_top - font_size`, with `line_height` between baselines.
- PNG and JPEG use a built-in 8x16 bitmap font scaled by DPI. At the default
  200 DPI the scale is 2 (16x32 pixel glyphs), rows are 33 pixels apart, and
  the auto page size is 1653x2339 pixels.
- PNG stores 1-bit indexed colour with a two-entry palette (background and
  text colour) and a `pHYs` chunk with the DPI.
- JPEG is RGB, baseline JPEG at the requested pixel dimensions and quality; it
  does not store DPI metadata. DPI still controls raster scaling, margins and
  the auto image size.

## Configuration options

Fill a `TeOptions` with `te_options_init()` and change the fields you need.
Passing `NULL` instead of `&options` uses all defaults. Every field is
validated for every format, even fields a format does not use (for example
`jpeg_quality` is still checked during PDF export), so an invalid `TeOptions`
is always reported as `TE_ERR_INVALID_CONFIG`.

| Field | Default | Allowed values | Meaning |
| --- | --- | --- | --- |
| `page_width` | `595` | 1..20000 | Page width in points (PDF MediaBox; base for auto raster width). |
| `page_height` | `842` | 1..20000 | Page height in points (PDF MediaBox; base for auto raster height). |
| `margin_left` | `9` | >= 0 | Left margin in points (converted to pixels for raster). |
| `margin_right` | `9` | >= 0 | Right margin; `margin_left + margin_right` must be less than `page_width`. |
| `margin_top` | `32` | >= 0 | Top margin in points. |
| `margin_bottom` | `32` | >= 0 | Bottom margin; `margin_top + margin_bottom` must be less than `page_height`. Also the band for raster page numbers. |
| `font_size` | `9` | 1..1000 | PDF font size in points; affects PDF line position and alignment estimate. Raster glyphs are fixed-size bitmap glyphs. |
| `line_height` | `12` | 1..1000 | PDF baseline spacing in points; raster row spacing is this value converted to pixels (at least the glyph height). |
| `lines_per_page` | `60` | 1..10000 | Number of text lines on each page. |
| `max_cols` | `100` (`TE_MAX_COLS`) | 1..100 | Maximum characters drawn per line; longer lines are truncated. |
| `alignment` | `TE_ALIGN_LEFT` | `TE_ALIGN_LEFT`, `TE_ALIGN_CENTER`, `TE_ALIGN_RIGHT` | Horizontal alignment of text lines within the content area. |
| `text_color` | `0x000000` | 0..0xFFFFFF | RGB colour of text (`0xRRGGBB`). |
| `background_color` | `0xFFFFFF` | 0..0xFFFFFF | RGB background colour. |
| `dpi` | `200` | 1..2400 | Raster resolution: glyph scale = `max(1, (dpi + 50) / 100)`; points convert to pixels as `round(points * dpi / 72)`; stored in PNG `pHYs`. |
| `image_width` | `0` (auto) | 0, or 1..20000 | Raster width in pixels. `0` computes the width from page width, margins and `max_cols`. |
| `image_height` | `0` (auto) | 0, or 1..20000 | Raster height in pixels. `0` computes the height from page height, margins, `lines_per_page` and row height. |
| `jpeg_quality` | `85` | 1..100 | JPEG quality: 1 is smallest, 100 is highest quality. |
| `page_numbers` | `0` | 0 or 1 | When `1`, draws `Page X of Y` centred in the bottom margin on every page. |

Additional resolution limits: the final raster width times height must not
exceed 64,000,000 pixels, and PDF documents are limited to 1,000,000 objects
(about 500,000 pages). Exceeding them returns `TE_ERR_INVALID_CONFIG` (raster
size) or `TE_ERR_ENCODE` (PDF object limit).

## Error handling

The `_ex` functions return the number of pages written on success and `0` on
failure, and write a `TeError` to `*error` when `error` is not `NULL`:

```c
#include <stdio.h>
#include "textexport.h"

int main(void)
{
    const char *const lines[] = {"one line"};
    TeOptions options;
    TeError error = TE_OK;

    te_options_init(&options);
    options.page_width = 0;
    if (te_export_pdf_ex("bad.pdf", lines, 1, &options, &error) == 0) {
        printf("failed: %s\n", te_strerror(error));
        return 1;
    }
    return 0;
}
```

`te_strerror()` returns a static, human-readable string for any value and never
returns `NULL`. `te_options_init(NULL)` is a no-op.

| Error | Meaning |
| --- | --- |
| `TE_OK` | Success. |
| `TE_ERR_INVALID_ARGUMENT` | Target path is `NULL` or empty, `lines` is `NULL`, `count` is negative, or an entry `lines[i]` is `NULL` for `0 <= i < count`. |
| `TE_ERR_INVALID_CONFIG` | An option is out of range or inconsistent (see the table above), or the final raster pixel count or dimensions exceed the limits. |
| `TE_ERR_OUT_OF_MEMORY` | An allocation failed. |
| `TE_ERR_IO` | A file could not be opened, written or closed (for example, a missing directory or a target that is a directory). |
| `TE_ERR_ENCODE` | An output limit was exceeded (for example the PDF object limit) or an encoder rejected the data. |

`count == 0` is valid when `lines` is not `NULL` (its entries are not read) and
produces one empty page.

Return values of the legacy functions:

- `te_export_pdf(path, lines, count)` returns `1` on success, `0` on failure.
- `te_export_png(base, lines, count)` and `te_export_jpeg(base, lines, count)`
  return the number of pages written, or `0` on failure.

All functions accept an optional trailing `TeError *error` only in the `_ex`
variants; passing `NULL` there is allowed.

## Text handling and rendering notes

- Each array element is one line. Printable ASCII bytes 32..126 are drawn as
  is; every other byte (including control characters, newline, tab and any
  UTF-8 byte above 126) is replaced by `?`.
- Lines are truncated to `max_cols` characters; there is no word wrapping. An
  empty string is a valid blank line.
- PDF text is written with the standard Courier Type1 font; viewers supply
  that base font. Centring and right alignment estimate Courier width as
  `0.6 * font_size` per character. Parentheses and backslashes in text are
  escaped correctly in the PDF content stream.
- PNG and JPEG draw text with the built-in 8x16 bitmap font, scaled by
  `dpi`, independently of `font_size`. Alignment uses the exact cell width of
  `8 * scale` pixels.
- Page numbers are always centred horizontally in both PDF and raster output.
  In PNG/JPEG the footer is placed inside the bottom margin band and is clamped
  so it stays within the image.
- PDF content streams are uncompressed. PNG rows are stored with uncompressed
  deflate blocks, so PNG file size is predictable and does not depend on image
  content.

## Testing

```bash
make test
```

This builds and runs:

1. `tests/test_textexport.c` (compiled with `-DTE_TEST_HOOKS` so allocations go
   through a tracking allocator). It checks option defaults and messages,
   invalid arguments and configurations for all formats, empty and repeated
   exports, page boundaries (60, 61, 120, 121 lines), a 605-line 11-page export,
   long-line truncation, custom page/colour/alignment/quality/DPI settings,
   I/O failures, and an allocation-failure sweep for PDF, PNG and JPEG that
   verifies the error code, no memory leaks, no corruption, and cleanup of
   partial and earlier pages of a multi-page export.
2. `tests/test_threads.c` exports PDF, PNG and JPEG concurrently from four
   threads over three iterations each.
3. `tests/validate_outputs.py` independently validates the generated files:
   PDF structure by parsing `xref`, object offsets, page tree, content stream
   lengths and trailer directly, plus page count/text/MediaBox with PyMuPDF;
   PNG/JPEG with Pillow for decoding, dimensions, palette, DPI, colours, ink
   bounding boxes (alignment, margins, page numbers, truncation), JPEG
   quantization tables and size growth with quality, and absence of files that
   failed exports should have removed.

Run only the Python validator with
`python tests/validate_outputs.py build/test_output`.

## Limitations and platform notes

- ASCII-only text: bytes outside 32..126 become `?`; there is no Unicode,
  ligature, bold/italic or proportional font support.
- The raster font is a fixed 8x16 bitmap font; `font_size` only affects PDF.
  PDF alignment is an estimate based on Courier metrics; raster alignment is
  exact for the bitmap cell width.
- If explicit `image_width`/`image_height` are smaller than the layout needs,
  text is clipped at the image borders. Leave them at `0` or choose dimensions
  large enough for `margin_top + lines_per_page * row_height` and
  `margin_left + max_cols * cell_width + margin_right`. PDF text outside the
  page is not wrapped either.
- A whole raster page is built in memory: up to `width * height * 3` bytes for
  JPEG and roughly `width * height / 4` bytes for the PNG raw and compressed
  buffers at the 64-megapixel limit. PDF content is buffered one page at a time.
- JPEG files do not carry DPI metadata. PNG stores DPI in `pHYs` using integer
  pixels-per-metre conversion.
- Output paths are passed directly to `fopen`; on Windows, non-ASCII paths depend
  on the C runtime and active code page and are not guaranteed to work.
- Thread safety: the library has no mutable globals, so concurrent calls that
  write to different output paths are safe. Do not export to the same target
  path from two threads at once; synchronise externally if needed.
- The allocation-failure tests use a test-only allocator hooked in when
  `textexport.c` is compiled with `TE_TEST_HOOKS`; normal builds do not use it.
- AddressSanitizer/UBSan builds could not be linked in the development
  environment because the sanitizer runtime is unavailable there; `-fanalyzer`
  and strict warning builds (`-Wconversion -Wsign-conversion -Wshadow
  -Wpedantic -Werror`) were run instead.

## License and third-party code

TextExport itself is released under the MIT License; see `LICENSE`.

`third_party/stb_image_write.h` is stb_image_write v1.19 by Sean Barrett and
contributors, dual-licensed under the public domain or the MIT License. The
full license text is at the end of the header. It is included unmodified and
only used for JPEG encoding.
