#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdarg.h>
#include <limits.h>
#include "textexport.h"

#ifndef SIZE_MAX
#define SIZE_MAX ((size_t)-1)
#endif

#ifdef TE_TEST_HOOKS
void *te_test_malloc(size_t size);
void *te_test_calloc(size_t count, size_t size);
void *te_test_realloc(void *pointer, size_t size);
void te_test_free(void *pointer);
#define TE_MALLOC(size) te_test_malloc(size)
#define TE_CALLOC(count, size) te_test_calloc((count), (size))
#define TE_REALLOC(pointer, size) te_test_realloc((pointer), (size))
#define TE_FREE(pointer) te_test_free(pointer)
#else
#define TE_MALLOC(size) malloc(size)
#define TE_CALLOC(count, size) calloc((count), (size))
#define TE_REALLOC(pointer, size) realloc((pointer), (size))
#define TE_FREE(pointer) free(pointer)
#endif

#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_STATIC
#define STBI_WRITE_NO_STDIO
#define STBIW_MALLOC(size) TE_MALLOC(size)
#define STBIW_REALLOC(pointer, size) TE_REALLOC((pointer), (size))
#define STBIW_FREE(pointer) TE_FREE(pointer)
#define STBIW_ASSERT(condition) ((void)0)

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wsign-conversion"
#pragma GCC diagnostic ignored "-Wfloat-equal"
#pragma GCC diagnostic ignored "-Wtype-limits"
#pragma GCC diagnostic ignored "-Wshadow"
#pragma GCC diagnostic ignored "-Wstrict-prototypes"
#endif
#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable: 4100 4127 4244 4245 4267 4305 4456 4457 4701 4703 4996)
#endif
#include "third_party/stb_image_write.h"
#if defined(_MSC_VER)
#pragma warning(pop)
#endif
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

#define TE_DEFAULT_PAGE_WIDTH   595
#define TE_DEFAULT_PAGE_HEIGHT  842
#define TE_DEFAULT_MARGIN_LEFT  9
#define TE_DEFAULT_MARGIN_RIGHT 9
#define TE_DEFAULT_MARGIN_TOP   32
#define TE_DEFAULT_MARGIN_BOTTOM 32
#define TE_DEFAULT_FONT_SIZE    9
#define TE_DEFAULT_LINE_HEIGHT  12
#define TE_DEFAULT_LINES_PER_PAGE 60
#define TE_DEFAULT_DPI          200
#define TE_DEFAULT_JPEG_QUALITY 85

#define TE_MAX_PAGE_DIM         20000
#define TE_MAX_IMAGE_DIM        20000
#define TE_MAX_IMAGE_PIXELS     64000000LL
#define TE_MAX_DPI              2400
#define TE_MAX_FONT_SIZE        1000
#define TE_MAX_LINE_HEIGHT      1000
#define TE_MAX_LINES_PER_PAGE   10000
#define TE_MAX_PDF_OBJECTS      1000000LL
#define TE_MAX_PDF_OFFSET       9999999999LL
#define TE_JPEG_SINK_BUFFER     8192

void te_options_init(TeOptions *options)
{
    if (options == NULL) {
        return;
    }
    options->page_width = TE_DEFAULT_PAGE_WIDTH;
    options->page_height = TE_DEFAULT_PAGE_HEIGHT;
    options->margin_left = TE_DEFAULT_MARGIN_LEFT;
    options->margin_right = TE_DEFAULT_MARGIN_RIGHT;
    options->margin_top = TE_DEFAULT_MARGIN_TOP;
    options->margin_bottom = TE_DEFAULT_MARGIN_BOTTOM;
    options->font_size = TE_DEFAULT_FONT_SIZE;
    options->line_height = TE_DEFAULT_LINE_HEIGHT;
    options->lines_per_page = TE_DEFAULT_LINES_PER_PAGE;
    options->max_cols = TE_MAX_COLS;
    options->alignment = TE_ALIGN_LEFT;
    options->text_color = 0x000000u;
    options->background_color = 0xFFFFFFu;
    options->dpi = TE_DEFAULT_DPI;
    options->image_width = 0;
    options->image_height = 0;
    options->jpeg_quality = TE_DEFAULT_JPEG_QUALITY;
    options->page_numbers = 0;
}

const char *te_strerror(TeError error)
{
    switch (error) {
    case TE_OK:
        return "success";
    case TE_ERR_INVALID_ARGUMENT:
        return "invalid argument";
    case TE_ERR_INVALID_CONFIG:
        return "invalid configuration";
    case TE_ERR_OUT_OF_MEMORY:
        return "out of memory";
    case TE_ERR_IO:
        return "input/output error";
    case TE_ERR_ENCODE:
        return "encoding error";
    default:
        return "unknown error";
    }
}

static TeError te_validate_options(const TeOptions *opt)
{
    if (opt->page_width < 1 || opt->page_width > TE_MAX_PAGE_DIM) {
        return TE_ERR_INVALID_CONFIG;
    }
    if (opt->page_height < 1 || opt->page_height > TE_MAX_PAGE_DIM) {
        return TE_ERR_INVALID_CONFIG;
    }
    if (opt->margin_left < 0 || opt->margin_right < 0
        || opt->margin_top < 0 || opt->margin_bottom < 0) {
        return TE_ERR_INVALID_CONFIG;
    }
    if ((long long)opt->margin_left + opt->margin_right >= opt->page_width) {
        return TE_ERR_INVALID_CONFIG;
    }
    if ((long long)opt->margin_top + opt->margin_bottom >= opt->page_height) {
        return TE_ERR_INVALID_CONFIG;
    }
    if (opt->font_size < 1 || opt->font_size > TE_MAX_FONT_SIZE) {
        return TE_ERR_INVALID_CONFIG;
    }
    if (opt->line_height < 1 || opt->line_height > TE_MAX_LINE_HEIGHT) {
        return TE_ERR_INVALID_CONFIG;
    }
    if (opt->lines_per_page < 1 || opt->lines_per_page > TE_MAX_LINES_PER_PAGE) {
        return TE_ERR_INVALID_CONFIG;
    }
    if (opt->max_cols < 1 || opt->max_cols > TE_MAX_COLS) {
        return TE_ERR_INVALID_CONFIG;
    }
    if (opt->alignment != TE_ALIGN_LEFT && opt->alignment != TE_ALIGN_CENTER
        && opt->alignment != TE_ALIGN_RIGHT) {
        return TE_ERR_INVALID_CONFIG;
    }
    if (opt->text_color > 0xFFFFFFu || opt->background_color > 0xFFFFFFu) {
        return TE_ERR_INVALID_CONFIG;
    }
    if (opt->dpi < 1 || opt->dpi > TE_MAX_DPI) {
        return TE_ERR_INVALID_CONFIG;
    }
    if (opt->image_width < 0 || opt->image_width > TE_MAX_IMAGE_DIM) {
        return TE_ERR_INVALID_CONFIG;
    }
    if (opt->image_height < 0 || opt->image_height > TE_MAX_IMAGE_DIM) {
        return TE_ERR_INVALID_CONFIG;
    }
    if (opt->image_width > 0 && opt->image_height > 0
        && (long long)opt->image_width * opt->image_height > TE_MAX_IMAGE_PIXELS) {
        return TE_ERR_INVALID_CONFIG;
    }
    if (opt->jpeg_quality < 1 || opt->jpeg_quality > 100) {
        return TE_ERR_INVALID_CONFIG;
    }
    if (opt->page_numbers != 0 && opt->page_numbers != 1) {
        return TE_ERR_INVALID_CONFIG;
    }
    return TE_OK;
}

static TeError te_resolve_options(const TeOptions *input, TeOptions *resolved)
{
    te_options_init(resolved);
    if (input != NULL) {
        *resolved = *input;
    }
    return te_validate_options(resolved);
}

static char te_printable(char c)
{
    unsigned char value = (unsigned char)c;

    return (value >= 32 && value <= 126) ? (char)value : '?';
}

static int te_line_length(const char *line, int max_cols)
{
    int length = 0;

    while (length < max_cols && line[length] != '\0') {
        length++;
    }
    return length;
}

static int te_lines_valid(const char *const *lines, int count)
{
    int i;

    for (i = 0; i < count; i++) {
        if (lines[i] == NULL) {
            return 0;
        }
    }
    return 1;
}

static int te_page_count(int count, int lines_per_page)
{
    if (count <= 0) {
        return 1;
    }
    return (count - 1) / lines_per_page + 1;
}

static int te_pt_to_px(int points, int dpi)
{
    long long value = ((long long)points * dpi + 36) / 72;

    return (int)value;
}

static int te_raster_scale(int dpi)
{
    int scale = (dpi + 50) / 100;

    return scale < 1 ? 1 : scale;
}

static unsigned char te_color_red(unsigned int color)
{
    return (unsigned char)((color >> 16) & 0xFFu);
}

static unsigned char te_color_green(unsigned int color)
{
    return (unsigned char)((color >> 8) & 0xFFu);
}

static unsigned char te_color_blue(unsigned int color)
{
    return (unsigned char)(color & 0xFFu);
}

typedef struct TeBuffer {
    char *data;
    size_t length;
    size_t capacity;
    int failed;
} TeBuffer;

static int te_buf_reserve(TeBuffer *buffer, size_t extra)
{
    size_t needed;
    size_t capacity;
    char *grown;

    if (buffer->failed) {
        return 0;
    }
    if (extra > SIZE_MAX - buffer->length - 1) {
        buffer->failed = 1;
        return 0;
    }
    needed = buffer->length + extra + 1;
    if (needed <= buffer->capacity) {
        return 1;
    }
    capacity = (buffer->capacity > 0) ? buffer->capacity : 256;
    while (capacity < needed) {
        if (capacity > SIZE_MAX / 2) {
            capacity = needed;
            break;
        }
        capacity *= 2;
    }
    grown = (char *)TE_REALLOC(buffer->data, capacity);
    if (grown == NULL) {
        buffer->failed = 1;
        return 0;
    }
    buffer->data = grown;
    buffer->capacity = capacity;
    return 1;
}

static void te_buf_bytes(TeBuffer *buffer, const void *data, size_t length)
{
    if (length == 0) {
        return;
    }
    if (!te_buf_reserve(buffer, length)) {
        return;
    }
    memcpy(buffer->data + buffer->length, data, length);
    buffer->length += length;
}

static void te_buf_char(TeBuffer *buffer, char value)
{
    if (!te_buf_reserve(buffer, 1)) {
        return;
    }
    buffer->data[buffer->length++] = value;
}

static void te_buf_printf(TeBuffer *buffer, const char *format, ...)
{
    char local[256];
    va_list args;
    va_list copy;
    int needed;

    if (buffer->failed) {
        return;
    }
    va_start(args, format);
    va_copy(copy, args);
    needed = vsnprintf(local, sizeof local, format, args);
    va_end(args);
    if (needed < 0) {
        va_end(copy);
        buffer->failed = 1;
        return;
    }
    if ((size_t)needed < sizeof local) {
        va_end(copy);
        te_buf_bytes(buffer, local, (size_t)needed);
        return;
    }
    if (!te_buf_reserve(buffer, (size_t)needed + 1)) {
        va_end(copy);
        return;
    }
    vsnprintf(buffer->data + buffer->length, buffer->capacity - buffer->length,
              format, copy);
    va_end(copy);
    buffer->length += (size_t)needed;
}

static void te_buf_free(TeBuffer *buffer)
{
    if (buffer->data != NULL) {
        TE_FREE(buffer->data);
    }
    buffer->data = NULL;
    buffer->length = 0;
    buffer->capacity = 0;
    buffer->failed = 0;
}

typedef struct TeWriter {
    FILE *file;
    int failed;
    long long position;
} TeWriter;

static void te_writer_bytes(TeWriter *writer, const void *data, size_t length)
{
    if (writer->failed || length == 0) {
        return;
    }
    if (fwrite(data, 1, length, writer->file) != length) {
        writer->failed = 1;
        return;
    }
    writer->position += (long long)length;
}

static void te_writer_printf(TeWriter *writer, const char *format, ...)
{
    char local[256];
    va_list args;
    int needed;

    if (writer->failed) {
        return;
    }
    va_start(args, format);
    needed = vsnprintf(local, sizeof local, format, args);
    va_end(args);
    if (needed < 0 || (size_t)needed >= sizeof local) {
        writer->failed = 1;
        return;
    }
    te_writer_bytes(writer, local, (size_t)needed);
}

static void te_pdf_rgb(TeBuffer *buffer, unsigned int color)
{
    te_buf_printf(buffer, "%.4f %.4f %.4f rg\n",
                  te_color_red(color) / 255.0,
                  te_color_green(color) / 255.0,
                  te_color_blue(color) / 255.0);
}

static TeError te_pdf_page_content(TeBuffer *buffer, const TeOptions *opt,
                                   const char *const *lines, int first, int last,
                                   int page_number, int page_total)
{
    double content_width = (double)opt->page_width - opt->margin_left
                           - opt->margin_right;
    int i;

    te_buf_printf(buffer, "q\n");
    te_pdf_rgb(buffer, opt->background_color);
    te_buf_printf(buffer, "0 0 %d %d re\nf\nQ\n", opt->page_width, opt->page_height);
    te_pdf_rgb(buffer, opt->text_color);
    te_buf_printf(buffer, "BT\n/F1 %d Tf\n", opt->font_size);
    for (i = first; i < last; i++) {
        const char *line = lines[i];
        int length = te_line_length(line, opt->max_cols);
        double text_width = (double)length * 0.6 * (double)opt->font_size;
        double x = opt->margin_left;
        int y = opt->page_height - opt->margin_top - opt->font_size
                - (i - first) * opt->line_height;
        int j;

        if (opt->alignment == TE_ALIGN_CENTER) {
            x += (content_width - text_width) / 2.0;
        } else if (opt->alignment == TE_ALIGN_RIGHT) {
            x += content_width - text_width;
        }
        if (x < opt->margin_left) {
            x = opt->margin_left;
        }
        te_buf_printf(buffer, "1 0 0 1 %.2f %d Tm\n(", x, y);
        for (j = 0; j < length; j++) {
            char c = te_printable(line[j]);
            if (c == '(' || c == ')' || c == '\\') {
                te_buf_char(buffer, '\\');
            }
            te_buf_char(buffer, c);
        }
        te_buf_printf(buffer, ") Tj\n");
    }
    if (opt->page_numbers) {
        char label[64];
        int length = snprintf(label, sizeof label, "Page %d of %d",
                              page_number, page_total);

        if (length > 0 && (size_t)length < sizeof label) {
            double text_width = (double)length * 0.6 * (double)opt->font_size;
            double x = (double)opt->margin_left
                       + (content_width - text_width) / 2.0;
            int y = opt->margin_bottom / 2;

            if (x < opt->margin_left) {
                x = opt->margin_left;
            }
            te_buf_printf(buffer, "1 0 0 1 %.2f %d Tm\n(%s) Tj\n", x, y, label);
        }
    }
    te_buf_printf(buffer, "ET\n");
    return buffer->failed ? TE_ERR_OUT_OF_MEMORY : TE_OK;
}

int te_export_pdf_ex(const char *path, const char *const *lines, int count,
                     const TeOptions *options, TeError *error)
{
    TeOptions opt;
    TeError err = TE_OK;
    int pages = 0;
    long long object_count;
    long long *offset = NULL;
    long long k;
    int p;
    TeWriter writer;
    FILE *file = NULL;
    static const char header[] = "%PDF-1.4\n";
    static const unsigned char binary_marker[6] = {'%', 0xE2, 0xE3, 0xCF, 0xD3, '\n'};

    if (path == NULL || path[0] == '\0' || lines == NULL || count < 0) {
        err = TE_ERR_INVALID_ARGUMENT;
        goto done;
    }
    if (!te_lines_valid(lines, count)) {
        err = TE_ERR_INVALID_ARGUMENT;
        goto done;
    }
    err = te_resolve_options(options, &opt);
    if (err != TE_OK) {
        goto done;
    }
    pages = te_page_count(count, opt.lines_per_page);
    object_count = 3 + 2LL * (long long)pages;
    if (object_count > TE_MAX_PDF_OBJECTS) {
        err = TE_ERR_ENCODE;
        goto done;
    }
    if ((unsigned long long)(object_count + 1)
        > (unsigned long long)SIZE_MAX / sizeof(long long)) {
        err = TE_ERR_OUT_OF_MEMORY;
        goto done;
    }
    offset = (long long *)TE_CALLOC((size_t)object_count + 1, sizeof(long long));
    if (offset == NULL) {
        err = TE_ERR_OUT_OF_MEMORY;
        goto done;
    }
    file = fopen(path, "wb");
    if (file == NULL) {
        err = TE_ERR_IO;
        goto done;
    }

    writer.file = file;
    writer.failed = 0;
    writer.position = 0;

    te_writer_bytes(&writer, header, sizeof header - 1);
    te_writer_bytes(&writer, binary_marker, sizeof binary_marker);

    offset[1] = writer.position;
    te_writer_printf(&writer,
                     "1 0 obj\n<< /Type /Catalog /Pages 2 0 R >>\nendobj\n");
    offset[2] = writer.position;
    te_writer_printf(&writer, "2 0 obj\n<< /Type /Pages /Count %d /Kids [", pages);
    for (p = 0; p < pages; p++) {
        te_writer_printf(&writer, " %d 0 R", 4 + 2 * p);
    }
    te_writer_printf(&writer, " ] >>\nendobj\n");
    offset[3] = writer.position;
    te_writer_printf(&writer, "3 0 obj\n<< /Type /Font /Subtype /Type1 "
                              "/BaseFont /Courier >>\nendobj\n");

    for (p = 0; p < pages && err == TE_OK; p++) {
        int first = p * opt.lines_per_page;
        int last = first;
        int page_id = 4 + 2 * p;
        int content_id = 5 + 2 * p;
        TeBuffer content;
        TeError content_error;

        if (count > first) {
            int remaining = count - first;
            last = first + (remaining < opt.lines_per_page
                            ? remaining : opt.lines_per_page);
        }
        memset(&content, 0, sizeof content);
        content_error = te_pdf_page_content(&content, &opt, lines, first, last,
                                            p + 1, pages);
        if (content_error != TE_OK) {
            te_buf_free(&content);
            err = content_error;
            break;
        }
        offset[page_id] = writer.position;
        te_writer_printf(&writer, "%d 0 obj\n<< /Type /Page /Parent 2 0 R "
                                  "/MediaBox [0 0 %d %d] "
                                  "/Resources << /Font << /F1 3 0 R >> >> "
                                  "/Contents %d 0 R >>\nendobj\n",
                         page_id, opt.page_width, opt.page_height, content_id);
        offset[content_id] = writer.position;
        te_writer_printf(&writer, "%d 0 obj\n<< /Length %lu >>\nstream\n",
                         content_id, (unsigned long)content.length);
        te_writer_bytes(&writer, content.data, content.length);
        te_writer_printf(&writer, "\nendstream\nendobj\n");
        te_buf_free(&content);
        if (writer.failed) {
            err = TE_ERR_IO;
            break;
        }
    }

    if (err == TE_OK) {
        if (writer.position > TE_MAX_PDF_OFFSET) {
            err = TE_ERR_IO;
        } else {
            long long xref_position = writer.position;

            te_writer_printf(&writer, "xref\n0 %lld\n", object_count + 1);
            te_writer_printf(&writer, "0000000000 65535 f \n");
            for (k = 1; k <= object_count && !writer.failed; k++) {
                if (offset[k] < 0 || offset[k] > TE_MAX_PDF_OFFSET) {
                    writer.failed = 1;
                    break;
                }
                te_writer_printf(&writer, "%010lld 00000 n \n", offset[k]);
            }
            te_writer_printf(&writer, "trailer\n<< /Size %lld /Root 1 0 R >>\n"
                                      "startxref\n%lld\n%%%%EOF\n",
                             object_count + 1, xref_position);
        }
        if (writer.failed) {
            err = TE_ERR_IO;
        }
    }
    if (err == TE_OK && ferror(file)) {
        err = TE_ERR_IO;
    }
    if (fclose(file) != 0 && err == TE_OK) {
        err = TE_ERR_IO;
    }
    file = NULL;
    if (err != TE_OK) {
        remove(path);
    }

done:
    if (file != NULL) {
        fclose(file);
    }
    if (offset != NULL) {
        TE_FREE(offset);
    }
    if (error != NULL) {
        *error = err;
    }
    return (err == TE_OK) ? pages : 0;
}

static const unsigned char FONT_8X16[95][16] = {
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x10,0x10,0x10,0x10,0x10,0x10,0x00,0x10,0x10,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x28,0x28,0x28,0x28,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x12,0x12,0x16,0x7F,0x24,0x24,0xFE,0x28,0x48,0x48,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x08,0x3E,0x49,0x48,0x38,0x0E,0x09,0x49,0x3E,0x08,0x08,0x00,0x00},
    {0x00,0x00,0x00,0x60,0x90,0x90,0x62,0x1C,0x66,0x09,0x09,0x06,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x1C,0x20,0x20,0x30,0x49,0x4D,0x45,0x62,0x3D,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x10,0x10,0x10,0x10,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    {0x00,0x0C,0x08,0x08,0x10,0x10,0x10,0x10,0x10,0x10,0x08,0x08,0x04,0x00,0x00,0x00},
    {0x00,0x30,0x10,0x10,0x08,0x08,0x08,0x08,0x08,0x08,0x10,0x10,0x20,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x08,0x49,0x3E,0x1C,0x6B,0x08,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x10,0x10,0x10,0xFE,0x10,0x10,0x10,0x00,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x10,0x20,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x38,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x02,0x04,0x04,0x08,0x08,0x18,0x10,0x10,0x20,0x20,0x40,0x00,0x00},
    {0x00,0x00,0x00,0x1C,0x22,0x41,0x41,0x49,0x41,0x41,0x22,0x1C,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x38,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x3E,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x3E,0x43,0x01,0x01,0x02,0x0C,0x18,0x20,0x7F,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x3E,0x41,0x01,0x03,0x1C,0x03,0x01,0x43,0x3E,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x06,0x0A,0x1A,0x12,0x22,0x42,0x7F,0x02,0x02,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x7E,0x40,0x40,0x7C,0x03,0x01,0x01,0x43,0x3C,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x1E,0x21,0x40,0x5E,0x63,0x41,0x41,0x23,0x1E,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x7F,0x02,0x02,0x04,0x04,0x08,0x18,0x10,0x20,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x3E,0x41,0x41,0x41,0x3E,0x63,0x41,0x61,0x3E,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x3C,0x62,0x41,0x41,0x63,0x3D,0x01,0x42,0x3C,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x00,0x00,0x00,0x18,0x18,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x18,0x18,0x00,0x00,0x00,0x18,0x18,0x10,0x20,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x01,0x0E,0x70,0x70,0x0E,0x01,0x00,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x00,0x7F,0x00,0x00,0x7F,0x00,0x00,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x40,0x38,0x07,0x07,0x38,0x40,0x00,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x38,0x44,0x04,0x08,0x10,0x10,0x00,0x10,0x10,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x1E,0x33,0x21,0x47,0x49,0x49,0x49,0x47,0x20,0x30,0x1E,0x00,0x00},
    {0x00,0x00,0x00,0x08,0x14,0x14,0x14,0x22,0x22,0x3E,0x63,0x41,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x7E,0x41,0x41,0x41,0x7E,0x41,0x41,0x41,0x7E,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x1E,0x21,0x40,0x40,0x40,0x40,0x40,0x21,0x1E,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x7C,0x42,0x41,0x41,0x41,0x41,0x41,0x42,0x7C,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x7F,0x40,0x40,0x40,0x7F,0x40,0x40,0x40,0x7F,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x7F,0x40,0x40,0x40,0x7F,0x40,0x40,0x40,0x40,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x1E,0x21,0x40,0x40,0x43,0x41,0x41,0x21,0x1E,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x41,0x41,0x41,0x41,0x7F,0x41,0x41,0x41,0x41,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x7C,0x10,0x10,0x10,0x10,0x10,0x10,0x10,0x7C,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x1C,0x04,0x04,0x04,0x04,0x04,0x04,0x44,0x38,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x42,0x44,0x48,0x50,0x70,0x48,0x44,0x44,0x42,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x40,0x40,0x40,0x40,0x40,0x40,0x40,0x40,0x7F,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x63,0x63,0x55,0x55,0x55,0x49,0x41,0x41,0x41,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x61,0x61,0x51,0x51,0x49,0x45,0x45,0x43,0x43,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x1C,0x22,0x41,0x41,0x41,0x41,0x41,0x22,0x1C,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x7E,0x43,0x41,0x41,0x43,0x7E,0x40,0x40,0x40,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x1C,0x22,0x41,0x41,0x41,0x41,0x41,0x23,0x1E,0x06,0x02,0x00,0x00},
    {0x00,0x00,0x00,0x7E,0x43,0x41,0x41,0x7E,0x42,0x41,0x41,0x40,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x3E,0x61,0x40,0x60,0x3E,0x03,0x01,0x43,0x3E,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0xFE,0x10,0x10,0x10,0x10,0x10,0x10,0x10,0x10,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x41,0x41,0x41,0x41,0x41,0x41,0x41,0x41,0x3E,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x41,0x63,0x22,0x22,0x22,0x14,0x14,0x14,0x08,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x81,0x81,0x81,0x5A,0x5A,0x5A,0x66,0x66,0x66,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x63,0x22,0x14,0x1C,0x08,0x14,0x36,0x22,0x41,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x82,0x44,0x28,0x28,0x10,0x10,0x10,0x10,0x10,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x7F,0x03,0x06,0x04,0x08,0x10,0x30,0x60,0x7F,0x00,0x00,0x00,0x00},
    {0x00,0x1C,0x10,0x10,0x10,0x10,0x10,0x10,0x10,0x10,0x10,0x10,0x1C,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x40,0x20,0x20,0x10,0x10,0x18,0x08,0x08,0x04,0x04,0x02,0x00,0x00},
    {0x00,0x38,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x38,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x10,0x28,0x44,0xC6,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xFF,0x00},
    {0x00,0x00,0x10,0x08,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x1C,0x22,0x02,0x3E,0x42,0x46,0x3A,0x00,0x00,0x00,0x00},
    {0x00,0x40,0x40,0x40,0x40,0x7C,0x66,0x42,0x42,0x42,0x66,0x7C,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x1C,0x22,0x40,0x40,0x40,0x22,0x1C,0x00,0x00,0x00,0x00},
    {0x00,0x02,0x02,0x02,0x02,0x3E,0x66,0x42,0x42,0x42,0x66,0x3E,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x3C,0x66,0x42,0x7E,0x40,0x62,0x3C,0x00,0x00,0x00,0x00},
    {0x00,0x0C,0x10,0x10,0x10,0x7C,0x10,0x10,0x10,0x10,0x10,0x10,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x3E,0x66,0x42,0x42,0x42,0x66,0x3A,0x02,0x22,0x1C,0x00},
    {0x00,0x40,0x40,0x40,0x40,0x5C,0x62,0x42,0x42,0x42,0x42,0x42,0x00,0x00,0x00,0x00},
    {0x00,0x10,0x00,0x00,0x00,0x70,0x10,0x10,0x10,0x10,0x10,0x7C,0x00,0x00,0x00,0x00},
    {0x00,0x08,0x00,0x00,0x00,0x38,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x08,0x70,0x00},
    {0x00,0x40,0x40,0x40,0x40,0x44,0x48,0x50,0x70,0x48,0x44,0x42,0x00,0x00,0x00,0x00},
    {0x00,0x70,0x10,0x10,0x10,0x10,0x10,0x10,0x10,0x10,0x10,0x0E,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x7F,0x49,0x49,0x49,0x49,0x49,0x49,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x5C,0x62,0x42,0x42,0x42,0x42,0x42,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x3C,0x66,0x42,0x42,0x42,0x66,0x3C,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x7C,0x66,0x42,0x42,0x42,0x66,0x7C,0x40,0x40,0x40,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x3E,0x66,0x42,0x42,0x42,0x66,0x3A,0x02,0x02,0x02,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x3C,0x32,0x20,0x20,0x20,0x20,0x20,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x3C,0x42,0x40,0x3C,0x02,0x42,0x3C,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x10,0x10,0x7E,0x10,0x10,0x10,0x10,0x10,0x0E,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x42,0x42,0x42,0x42,0x42,0x46,0x3A,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x42,0x66,0x24,0x24,0x3C,0x18,0x18,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x81,0x81,0x5A,0x5A,0x5A,0x24,0x24,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x66,0x24,0x18,0x18,0x18,0x24,0x66,0x00,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x42,0x22,0x24,0x24,0x14,0x18,0x08,0x08,0x10,0x30,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x7E,0x02,0x04,0x18,0x20,0x40,0x7E,0x00,0x00,0x00,0x00},
    {0x00,0x1C,0x10,0x10,0x10,0x10,0x60,0x10,0x10,0x10,0x10,0x10,0x0C,0x00,0x00,0x00},
    {0x00,0x10,0x10,0x10,0x10,0x10,0x10,0x10,0x10,0x10,0x10,0x10,0x10,0x10,0x00,0x00},
    {0x00,0x70,0x10,0x10,0x10,0x10,0x0C,0x10,0x10,0x10,0x10,0x10,0x60,0x00,0x00,0x00},
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x39,0x46,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
};

typedef struct TeSurface {
    void (*plot)(void *context, int x, int y);
    void *context;
} TeSurface;

typedef struct TeRasterLayout {
    int width;
    int height;
    int scale;
    int cell_width;
    int cell_height;
    int margin_left;
    int margin_right;
    int margin_top;
    int margin_bottom;
} TeRasterLayout;

static TeError te_raster_layout(const TeOptions *opt, TeRasterLayout *layout)
{
    int scale = te_raster_scale(opt->dpi);
    int glyph_width = 8 * scale;
    int glyph_height = 16 * scale;
    int cell_height = te_pt_to_px(opt->line_height, opt->dpi);
    int margin_left = te_pt_to_px(opt->margin_left, opt->dpi);
    int margin_right = te_pt_to_px(opt->margin_right, opt->dpi);
    int margin_top = te_pt_to_px(opt->margin_top, opt->dpi);
    int margin_bottom = te_pt_to_px(opt->margin_bottom, opt->dpi);
    long long auto_width = te_pt_to_px(opt->page_width, opt->dpi);
    long long auto_height = te_pt_to_px(opt->page_height, opt->dpi);
    long long needed_width;
    long long needed_height;
    long long width;
    long long height;

    if (cell_height < glyph_height) {
        cell_height = glyph_height;
    }
    needed_width = (long long)margin_left + margin_right
                   + (long long)opt->max_cols * glyph_width;
    if (needed_width > auto_width) {
        auto_width = needed_width;
    }
    needed_height = (long long)margin_top + margin_bottom
                    + (long long)opt->lines_per_page * cell_height;
    if (needed_height > auto_height) {
        auto_height = needed_height;
    }
    width = (opt->image_width > 0) ? (long long)opt->image_width : auto_width;
    height = (opt->image_height > 0) ? (long long)opt->image_height : auto_height;
    if (width < 1 || width > TE_MAX_IMAGE_DIM
        || height < 1 || height > TE_MAX_IMAGE_DIM) {
        return TE_ERR_INVALID_CONFIG;
    }
    if (width * height > TE_MAX_IMAGE_PIXELS) {
        return TE_ERR_INVALID_CONFIG;
    }
    layout->width = (int)width;
    layout->height = (int)height;
    layout->scale = scale;
    layout->cell_width = glyph_width;
    layout->cell_height = cell_height;
    layout->margin_left = margin_left;
    layout->margin_right = margin_right;
    layout->margin_top = margin_top;
    layout->margin_bottom = margin_bottom;
    return TE_OK;
}

static int te_raster_x(const TeRasterLayout *layout, const TeOptions *opt,
                       int text_width)
{
    int content_width = layout->width - layout->margin_left - layout->margin_right;
    int x = layout->margin_left;

    if (opt->alignment == TE_ALIGN_CENTER) {
        x += (content_width - text_width) / 2;
    } else if (opt->alignment == TE_ALIGN_RIGHT) {
        x += content_width - text_width;
    }
    if (x < layout->margin_left) {
        x = layout->margin_left;
    }
    return x;
}

static void te_draw_char(const TeSurface *surface, int x0, int y0, char ch,
                         int scale)
{
    const unsigned char *glyph = FONT_8X16[(int)(unsigned char)te_printable(ch) - 32];
    int row;
    int col;
    int sy;
    int sx;

    for (row = 0; row < 16; row++) {
        unsigned char bits = glyph[row];

        if (bits == 0) {
            continue;
        }
        for (col = 0; col < 8; col++) {
            if (bits & (0x80 >> col)) {
                int px = x0 + col * scale;
                int py = y0 + row * scale;

                for (sy = 0; sy < scale; sy++) {
                    for (sx = 0; sx < scale; sx++) {
                        surface->plot(surface->context, px + sx, py + sy);
                    }
                }
            }
        }
    }
}

static void te_draw_text(const TeSurface *surface, const TeRasterLayout *layout,
                         const char *text, int length, int x, int y)
{
    int i;

    for (i = 0; i < length; i++) {
        if (text[i] != ' ') {
            te_draw_char(surface, x + i * layout->cell_width, y, text[i],
                         layout->scale);
        }
    }
}

static void te_draw_page(const TeSurface *surface, const TeRasterLayout *layout,
                         const TeOptions *opt, const char *const *lines,
                         int first, int last, int page_number, int page_total)
{
    int i;

    for (i = first; i < last; i++) {
        int length = te_line_length(lines[i], opt->max_cols);
        int text_width = length * layout->cell_width;
        int x = te_raster_x(layout, opt, text_width);
        int y = layout->margin_top + (i - first) * layout->cell_height;

        te_draw_text(surface, layout, lines[i], length, x, y);
    }
    if (opt->page_numbers) {
        char label[64];
        int length = snprintf(label, sizeof label, "Page %d of %d",
                              page_number, page_total);

        if (length > 0 && (size_t)length < sizeof label) {
            int text_width = length * layout->cell_width;
            int content_width = layout->width - layout->margin_left
                                - layout->margin_right;
            int x = layout->margin_left + (content_width - text_width) / 2;
            int glyph_height = 16 * layout->scale;
            int y = layout->height - layout->margin_bottom
                    + (layout->margin_bottom - glyph_height) / 2;

            if (x < layout->margin_left) {
                x = layout->margin_left;
            }
            if (y < 0) {
                y = 0;
            }
            if (y + glyph_height > layout->height) {
                y = layout->height - glyph_height;
                if (y < 0) {
                    y = 0;
                }
            }
            te_draw_text(surface, layout, label, length, x, y);
        }
    }
}

typedef struct TePngCanvas {
    unsigned char *raw;
    int stride;
    int width;
    int height;
} TePngCanvas;

static void te_png_plot(void *context, int x, int y)
{
    TePngCanvas *canvas = (TePngCanvas *)context;

    if (x < 0 || x >= canvas->width || y < 0 || y >= canvas->height) {
        return;
    }
    canvas->raw[(size_t)y * (size_t)canvas->stride + 1 + (size_t)(x >> 3)]
        |= (unsigned char)(0x80u >> (x & 7));
}

static uint32_t te_crc32_update(uint32_t crc, const unsigned char *data,
                                size_t length)
{
    size_t i;

    for (i = 0; i < length; i++) {
        int bit;

        crc ^= data[i];
        for (bit = 0; bit < 8; bit++) {
            crc = (crc & 1u) ? (0xEDB88320u ^ (crc >> 1)) : (crc >> 1);
        }
    }
    return crc;
}

static uint32_t te_adler32(const unsigned char *data, size_t length)
{
    uint32_t a = 1;
    uint32_t b = 0;
    size_t offset = 0;

    while (offset < length) {
        size_t block = length - offset;
        size_t j;

        if (block > 5552) {
            block = 5552;
        }
        for (j = 0; j < block; j++) {
            a += data[offset + j];
            b += a;
        }
        a %= 65521u;
        b %= 65521u;
        offset += block;
    }
    return (b << 16) | a;
}

typedef struct TeFile {
    FILE *file;
    int failed;
} TeFile;

static void te_file_bytes(TeFile *out, const void *data, size_t length)
{
    if (out->failed || length == 0) {
        return;
    }
    if (fwrite(data, 1, length, out->file) != length) {
        out->failed = 1;
    }
}

static void te_file_put32(TeFile *out, uint32_t value)
{
    unsigned char bytes[4];

    bytes[0] = (unsigned char)((value >> 24) & 0xFFu);
    bytes[1] = (unsigned char)((value >> 16) & 0xFFu);
    bytes[2] = (unsigned char)((value >> 8) & 0xFFu);
    bytes[3] = (unsigned char)(value & 0xFFu);
    te_file_bytes(out, bytes, sizeof bytes);
}

static void te_png_chunk(TeFile *out, const char type[4],
                         const unsigned char *data, size_t length)
{
    uint32_t crc;

    if (out->failed) {
        return;
    }
    te_file_put32(out, (uint32_t)length);
    te_file_bytes(out, type, 4);
    if (length > 0 && data != NULL) {
        te_file_bytes(out, data, length);
    }
    crc = te_crc32_update(0xFFFFFFFFu, (const unsigned char *)type, 4);
    if (length > 0 && data != NULL) {
        crc = te_crc32_update(crc, data, length);
    }
    te_file_put32(out, crc ^ 0xFFFFFFFFu);
}

static TeError te_png_write_page(const char *path, const TeRasterLayout *layout,
                                 const TeOptions *opt, const char *const *lines,
                                 int first, int last, int page_number,
                                 int page_total)
{
    size_t row_bytes = ((size_t)layout->width + 7) / 8;
    size_t stride = row_bytes + 1;
    size_t raw_size = stride * (size_t)layout->height;
    size_t blocks = (raw_size + 65534) / 65535;
    size_t idat_size = 2 + raw_size + 5 * blocks + 4;
    unsigned char *raw = NULL;
    unsigned char *idat = NULL;
    TePngCanvas canvas;
    TeSurface surface;
    TeFile out;
    FILE *file = NULL;
    size_t source = 0;
    size_t pos = 0;
    size_t remaining;
    uint32_t checksum;
    unsigned char header[13];
    unsigned char palette[6];
    unsigned char phys[9];
    static const unsigned char signature[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    TeError err = TE_OK;

    raw = (unsigned char *)TE_MALLOC(raw_size);
    idat = (unsigned char *)TE_MALLOC(idat_size);
    if (raw == NULL || idat == NULL) {
        err = TE_ERR_OUT_OF_MEMORY;
        goto done;
    }
    memset(raw, 0, raw_size);

    canvas.raw = raw;
    canvas.stride = (int)stride;
    canvas.width = layout->width;
    canvas.height = layout->height;
    surface.plot = te_png_plot;
    surface.context = &canvas;
    te_draw_page(&surface, layout, opt, lines, first, last, page_number,
                 page_total);

    idat[pos++] = 0x78;
    idat[pos++] = 0x01;
    remaining = raw_size;
    while (remaining > 0) {
        size_t chunk = (remaining > 65535) ? 65535 : remaining;

        idat[pos++] = (unsigned char)((remaining == chunk) ? 1 : 0);
        idat[pos++] = (unsigned char)(chunk & 0xFF);
        idat[pos++] = (unsigned char)((chunk >> 8) & 0xFF);
        idat[pos++] = (unsigned char)(~chunk & 0xFF);
        idat[pos++] = (unsigned char)((~chunk >> 8) & 0xFF);
        memcpy(idat + pos, raw + source, chunk);
        pos += chunk;
        source += chunk;
        remaining -= chunk;
    }
    checksum = te_adler32(raw, raw_size);
    idat[pos++] = (unsigned char)((checksum >> 24) & 0xFFu);
    idat[pos++] = (unsigned char)((checksum >> 16) & 0xFFu);
    idat[pos++] = (unsigned char)((checksum >> 8) & 0xFFu);
    idat[pos++] = (unsigned char)(checksum & 0xFFu);
    if (pos != idat_size) {
        err = TE_ERR_ENCODE;
        goto done;
    }

    header[0] = (unsigned char)((layout->width >> 24) & 0xFF);
    header[1] = (unsigned char)((layout->width >> 16) & 0xFF);
    header[2] = (unsigned char)((layout->width >> 8) & 0xFF);
    header[3] = (unsigned char)(layout->width & 0xFF);
    header[4] = (unsigned char)((layout->height >> 24) & 0xFF);
    header[5] = (unsigned char)((layout->height >> 16) & 0xFF);
    header[6] = (unsigned char)((layout->height >> 8) & 0xFF);
    header[7] = (unsigned char)(layout->height & 0xFF);
    header[8] = 1;
    header[9] = 3;
    header[10] = 0;
    header[11] = 0;
    header[12] = 0;

    palette[0] = te_color_red(opt->background_color);
    palette[1] = te_color_green(opt->background_color);
    palette[2] = te_color_blue(opt->background_color);
    palette[3] = te_color_red(opt->text_color);
    palette[4] = te_color_green(opt->text_color);
    palette[5] = te_color_blue(opt->text_color);

    {
        long long ppm = ((long long)opt->dpi * 10000LL + 127LL) / 254LL;
        int i;

        for (i = 0; i < 4; i++) {
            phys[i] = (unsigned char)((ppm >> (24 - 8 * i)) & 0xFF);
            phys[4 + i] = (unsigned char)((ppm >> (24 - 8 * i)) & 0xFF);
        }
        phys[8] = 1;
    }

    file = fopen(path, "wb");
    if (file == NULL) {
        err = TE_ERR_IO;
        goto done;
    }
    out.file = file;
    out.failed = 0;
    te_file_bytes(&out, signature, sizeof signature);
    te_png_chunk(&out, "IHDR", header, sizeof header);
    te_png_chunk(&out, "PLTE", palette, sizeof palette);
    te_png_chunk(&out, "pHYs", phys, sizeof phys);
    te_png_chunk(&out, "IDAT", idat, idat_size);
    te_png_chunk(&out, "IEND", NULL, 0);
    if (ferror(file)) {
        out.failed = 1;
    }
    if (fclose(file) != 0) {
        out.failed = 1;
    }
    file = NULL;
    if (out.failed) {
        err = TE_ERR_IO;
        remove(path);
    }

done:
    if (file != NULL) {
        fclose(file);
    }
    if (raw != NULL) {
        TE_FREE(raw);
    }
    if (idat != NULL) {
        TE_FREE(idat);
    }
    return err;
}

typedef struct TeJpegSink {
    FILE *file;
    unsigned char buffer[TE_JPEG_SINK_BUFFER];
    size_t used;
    int failed;
} TeJpegSink;

static void te_jpeg_sink_flush(TeJpegSink *sink)
{
    if (!sink->failed && sink->used > 0) {
        if (fwrite(sink->buffer, 1, sink->used, sink->file) != sink->used) {
            sink->failed = 1;
        }
    }
    sink->used = 0;
}

static void te_jpeg_sink_write(void *context, void *data, int size)
{
    TeJpegSink *sink = (TeJpegSink *)context;
    const unsigned char *bytes = (const unsigned char *)data;
    size_t remaining;

    if (sink->failed || size <= 0) {
        return;
    }
    remaining = (size_t)size;
    while (remaining > 0) {
        size_t space = TE_JPEG_SINK_BUFFER - sink->used;
        size_t piece = (remaining < space) ? remaining : space;

        memcpy(sink->buffer + sink->used, bytes, piece);
        sink->used += piece;
        bytes += piece;
        remaining -= piece;
        if (sink->used == TE_JPEG_SINK_BUFFER) {
            te_jpeg_sink_flush(sink);
        }
    }
}

typedef struct TeJpegCanvas {
    unsigned char *pixels;
    int width;
    int height;
    unsigned char red;
    unsigned char green;
    unsigned char blue;
} TeJpegCanvas;

static void te_jpeg_plot(void *context, int x, int y)
{
    TeJpegCanvas *canvas = (TeJpegCanvas *)context;
    unsigned char *pixel;

    if (x < 0 || x >= canvas->width || y < 0 || y >= canvas->height) {
        return;
    }
    pixel = canvas->pixels + ((size_t)y * (size_t)canvas->width + (size_t)x) * 3;
    pixel[0] = canvas->red;
    pixel[1] = canvas->green;
    pixel[2] = canvas->blue;
}

static TeError te_jpeg_write_page(const char *path, const TeRasterLayout *layout,
                                  const TeOptions *opt, const char *const *lines,
                                  int first, int last, int page_number,
                                  int page_total)
{
    size_t pixel_count = (size_t)layout->width * (size_t)layout->height;
    size_t pixel_bytes = pixel_count * 3;
    unsigned char *pixels;
    TeJpegCanvas canvas;
    TeSurface surface;
    TeJpegSink sink;
    FILE *file;
    size_t i;
    int written;

    pixels = (unsigned char *)TE_MALLOC(pixel_bytes);
    if (pixels == NULL) {
        return TE_ERR_OUT_OF_MEMORY;
    }
    for (i = 0; i < pixel_count; i++) {
        pixels[i * 3] = te_color_red(opt->background_color);
        pixels[i * 3 + 1] = te_color_green(opt->background_color);
        pixels[i * 3 + 2] = te_color_blue(opt->background_color);
    }
    canvas.pixels = pixels;
    canvas.width = layout->width;
    canvas.height = layout->height;
    canvas.red = te_color_red(opt->text_color);
    canvas.green = te_color_green(opt->text_color);
    canvas.blue = te_color_blue(opt->text_color);
    surface.plot = te_jpeg_plot;
    surface.context = &canvas;
    te_draw_page(&surface, layout, opt, lines, first, last, page_number,
                 page_total);

    file = fopen(path, "wb");
    if (file == NULL) {
        TE_FREE(pixels);
        return TE_ERR_IO;
    }
    sink.file = file;
    sink.used = 0;
    sink.failed = 0;
    written = stbi_write_jpg_to_func(te_jpeg_sink_write, &sink, layout->width,
                                     layout->height, 3, pixels,
                                     opt->jpeg_quality);
    te_jpeg_sink_flush(&sink);
    if (ferror(file)) {
        sink.failed = 1;
    }
    if (fclose(file) != 0) {
        sink.failed = 1;
    }
    TE_FREE(pixels);
    if (sink.failed) {
        remove(path);
        return TE_ERR_IO;
    }
    if (!written) {
        remove(path);
        return TE_ERR_ENCODE;
    }
    return TE_OK;
}

static char *te_make_path(const char *base, const char *extension,
                          int page_index, int pages, TeError *error)
{
    size_t base_length = strlen(base);
    size_t extension_length = strlen(extension);
    size_t size;
    char *path;
    int written;

    if (base_length > SIZE_MAX - extension_length - 40) {
        *error = TE_ERR_OUT_OF_MEMORY;
        return NULL;
    }
    size = base_length + extension_length + 40;
    path = (char *)TE_MALLOC(size);
    if (path == NULL) {
        *error = TE_ERR_OUT_OF_MEMORY;
        return NULL;
    }
    if (pages == 1) {
        written = snprintf(path, size, "%s.%s", base, extension);
    } else {
        written = snprintf(path, size, "%s_p%d.%s", base, page_index + 1,
                           extension);
    }
    if (written < 0 || (size_t)written >= size) {
        TE_FREE(path);
        *error = TE_ERR_ENCODE;
        return NULL;
    }
    return path;
}

static void te_remove_written_pages(const char *base, const char *extension,
                                    int page_limit, int pages)
{
    int q;

    for (q = 0; q < page_limit; q++) {
        TeError ignored = TE_OK;
        char *path = te_make_path(base, extension, q, pages, &ignored);

        if (path != NULL) {
            remove(path);
            TE_FREE(path);
        }
    }
}

typedef TeError (*TeImagePageWriter)(const char *path,
                                     const TeRasterLayout *layout,
                                     const TeOptions *opt,
                                     const char *const *lines,
                                     int first, int last, int page_number,
                                     int page_total);

static int te_export_images(const char *base, const char *const *lines, int count,
                            const TeOptions *options, TeError *error,
                            TeImagePageWriter write_page,
                            const char *extension)
{
    TeOptions opt;
    TeRasterLayout layout;
    TeError err = TE_OK;
    int pages;
    int p;
    int result = 0;

    if (base == NULL || base[0] == '\0' || lines == NULL || count < 0) {
        err = TE_ERR_INVALID_ARGUMENT;
        goto done;
    }
    if (!te_lines_valid(lines, count)) {
        err = TE_ERR_INVALID_ARGUMENT;
        goto done;
    }
    err = te_resolve_options(options, &opt);
    if (err != TE_OK) {
        goto done;
    }
    err = te_raster_layout(&opt, &layout);
    if (err != TE_OK) {
        goto done;
    }
    pages = te_page_count(count, opt.lines_per_page);
    for (p = 0; p < pages; p++) {
        int first = p * opt.lines_per_page;
        int last = first;
        char *path;
        TeError path_error = TE_OK;

        if (count > first) {
            int remaining = count - first;
            last = first + (remaining < opt.lines_per_page
                            ? remaining : opt.lines_per_page);
        }
        path = te_make_path(base, extension, p, pages, &path_error);
        if (path == NULL) {
            err = path_error;
            te_remove_written_pages(base, extension, p, pages);
            break;
        }
        err = write_page(path, &layout, &opt, lines, first, last, p + 1, pages);
        TE_FREE(path);
        if (err != TE_OK) {
            te_remove_written_pages(base, extension, p, pages);
            break;
        }
    }
    if (err == TE_OK) {
        result = pages;
    }

done:
    if (error != NULL) {
        *error = err;
    }
    return result;
}

int te_export_png_ex(const char *base, const char *const *lines, int count,
                     const TeOptions *options, TeError *error)
{
    return te_export_images(base, lines, count, options, error,
                            te_png_write_page, "png");
}

int te_export_jpeg_ex(const char *base, const char *const *lines, int count,
                      const TeOptions *options, TeError *error)
{
    return te_export_images(base, lines, count, options, error,
                            te_jpeg_write_page, "jpeg");
}

int te_export_pdf(const char *path, const char *const *lines, int count)
{
    return (te_export_pdf_ex(path, lines, count, NULL, NULL) > 0) ? 1 : 0;
}

int te_export_png(const char *base, const char *const *lines, int count)
{
    return te_export_png_ex(base, lines, count, NULL, NULL);
}

int te_export_jpeg(const char *base, const char *const *lines, int count)
{
    return te_export_jpeg_ex(base, lines, count, NULL, NULL);
}
