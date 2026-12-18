#include <stdio.h>
#include <string.h>
#include "textexport.h"

static int join_path(char *dst, size_t size, const char *dir, const char *name)
{
    int written = snprintf(dst, size, "%s/%s", dir, name);

    return written >= 0 && (size_t)written < size;
}

int main(int argc, char **argv)
{
    static const char *const lines[] = {
        "TextExport demo",
        "PDF, PNG and JPEG from plain text lines.",
        "ASCII 32 to 126 are kept, other bytes become '?'.",
        "Lines longer than max_cols are truncated.",
        "Page numbers can be added to every page."
    };
    const int line_count = (int)(sizeof lines / sizeof lines[0]);
    const char *outdir = (argc > 1) ? argv[1] : ".";
    TeOptions options;
    TeError error = TE_OK;
    char path[1024];
    char base[1024];
    int pages;
    int page;
    int failed = 0;

    if (!join_path(path, sizeof path, outdir, "demo.pdf")) {
        return 1;
    }
    if (te_export_pdf(path, lines, line_count) != 1) {
        printf("PDF export failed\n");
        failed = 1;
    } else {
        printf("wrote %s\n", path);
    }

    te_options_init(&options);
    options.alignment = TE_ALIGN_CENTER;
    options.text_color = 0x1F3A93u;
    options.background_color = 0xFFFFFFu;
    options.lines_per_page = 4;
    options.page_numbers = 1;

    if (!join_path(base, sizeof base, outdir, "demo_report")) {
        return 1;
    }
    error = TE_ERR_ENCODE;
    pages = te_export_png_ex(base, lines, line_count, &options, &error);
    if (pages == 0) {
        printf("PNG export failed: %s\n", te_strerror(error));
        failed = 1;
    } else if (pages == 1) {
        printf("wrote %s.png\n", base);
    } else {
        for (page = 0; page < pages; page++) {
            printf("wrote %s_p%d.png\n", base, page + 1);
        }
    }

    te_options_init(&options);
    options.image_width = 800;
    options.image_height = 450;
    options.dpi = 150;
    options.jpeg_quality = 90;
    options.text_color = 0x202020u;
    options.background_color = 0xF5F5F5u;

    if (!join_path(base, sizeof base, outdir, "demo_card")) {
        return 1;
    }
    error = TE_ERR_ENCODE;
    pages = te_export_jpeg_ex(base, lines, line_count, &options, &error);
    if (pages == 0) {
        printf("JPEG export failed: %s\n", te_strerror(error));
        failed = 1;
    } else {
        printf("wrote %s.jpeg\n", base);
    }

    return failed;
}
