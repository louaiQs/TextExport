#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>

#ifdef _WIN32
#include <direct.h>
#define TEST_MKDIR(path) _mkdir(path)
#define TEST_RMDIR(path) _rmdir(path)
#else
#include <unistd.h>
#define TEST_MKDIR(path) mkdir((path), 0777)
#define TEST_RMDIR(path) rmdir(path)
#endif

#ifndef S_IFMT
#define S_IFMT 0170000
#endif
#ifndef S_IFDIR
#define S_IFDIR 0040000
#endif

#include "textexport.h"

#define TEST_ALLOC_MAGIC 0x54455854A110C123ULL

typedef union TestAllocHeader {
    struct {
        unsigned long long magic;
        size_t size;
    } info;
    long double align_long_double;
    void *align_pointer;
} TestAllocHeader;

static long g_live_blocks = 0;
static unsigned long long g_live_bytes = 0;
static int g_corruption = 0;
static int g_fail_enabled = 0;
static long g_fail_index = -1;
static long g_alloc_attempts = 0;

static int test_should_fail(void)
{
    long index = g_alloc_attempts++;

    return g_fail_enabled && index == g_fail_index;
}

void *te_test_malloc(size_t size)
{
    TestAllocHeader *header;
    size_t actual = (size == 0) ? 1 : size;

    if (test_should_fail()) {
        return NULL;
    }
    header = (TestAllocHeader *)malloc(sizeof(TestAllocHeader) + actual);
    if (header == NULL) {
        return NULL;
    }
    header->info.magic = TEST_ALLOC_MAGIC;
    header->info.size = actual;
    g_live_blocks++;
    g_live_bytes += (unsigned long long)actual;
    return (void *)(header + 1);
}

void *te_test_calloc(size_t count, size_t size)
{
    size_t total;
    void *pointer;

    if (size != 0 && count > ((size_t)-1) / size) {
        return NULL;
    }
    total = count * size;
    pointer = te_test_malloc(total);
    if (pointer != NULL) {
        memset(pointer, 0, total);
    }
    return pointer;
}

void *te_test_realloc(void *pointer, size_t size)
{
    TestAllocHeader *old_header;
    TestAllocHeader *new_header;
    size_t old_size;
    size_t actual = (size == 0) ? 1 : size;
    size_t copy_size;

    if (pointer == NULL) {
        return te_test_malloc(size);
    }
    old_header = ((TestAllocHeader *)pointer) - 1;
    if (old_header->info.magic != TEST_ALLOC_MAGIC) {
        g_corruption = 1;
        return NULL;
    }
    if (test_should_fail()) {
        return NULL;
    }
    old_size = old_header->info.size;
    new_header = (TestAllocHeader *)malloc(sizeof(TestAllocHeader) + actual);
    if (new_header == NULL) {
        return NULL;
    }
    copy_size = (old_size < actual) ? old_size : actual;
    memcpy(new_header, old_header, sizeof(TestAllocHeader) + copy_size);
    new_header->info.size = actual;
    free(old_header);
    g_live_bytes = g_live_bytes - (unsigned long long)old_size
                   + (unsigned long long)actual;
    return (void *)(new_header + 1);
}

void te_test_free(void *pointer)
{
    TestAllocHeader *header;

    if (pointer == NULL) {
        return;
    }
    header = ((TestAllocHeader *)pointer) - 1;
    if (header->info.magic != TEST_ALLOC_MAGIC) {
        g_corruption = 1;
        return;
    }
    header->info.magic = 0;
    g_live_blocks--;
    g_live_bytes -= (unsigned long long)header->info.size;
    free(header);
}

static int g_checks = 0;
static int g_failures = 0;

static void check_result(int ok, const char *expression, int line)
{
    g_checks++;
    if (!ok) {
        g_failures++;
        printf("FAIL line %d: %s\n", line, expression);
        fflush(stdout);
    }
}

#define CHECK(condition) check_result((condition) ? 1 : 0, #condition, __LINE__)

static void check_no_leaks(const char *context)
{
    g_checks++;
    if (g_live_blocks != 0 || g_live_bytes != 0 || g_corruption != 0) {
        g_failures++;
        printf("FAIL [%s]: live_blocks=%ld live_bytes=%llu corruption=%d\n",
               context, g_live_blocks, g_live_bytes, g_corruption);
        fflush(stdout);
        g_corruption = 0;
    }
}

static char g_out[768];

static int file_exists(const char *path)
{
    FILE *file = fopen(path, "rb");

    if (file == NULL) {
        return 0;
    }
    fclose(file);
    return 1;
}

static long file_size(const char *path)
{
    FILE *file = fopen(path, "rb");
    long size;

    if (file == NULL) {
        return -1;
    }
    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return -1;
    }
    size = ftell(file);
    fclose(file);
    return size;
}

static int dir_exists(const char *path)
{
    struct stat info;

    return stat(path, &info) == 0 && (info.st_mode & S_IFMT) == S_IFDIR;
}

static int make_dir(const char *path)
{
    return TEST_MKDIR(path);
}

static int remove_dir_quiet(const char *path)
{
    if (!dir_exists(path)) {
        return 0;
    }
    return TEST_RMDIR(path);
}

static const char *const BASIC_LINES[] = {
    "Hello, World!",
    "Invoice #100 (test) \\ end",
    "Special: ~!@#$%^&*()_+[]{}|;:',.<>/?`\"",
    "Non printable: \001\002\177\200\377"
};
#define BASIC_COUNT 4

static int call_pdf(const char *target, const char *const *lines, int count,
                    const TeOptions *options, TeError *error)
{
    return te_export_pdf_ex(target, lines, count, options, error);
}

static int call_png(const char *target, const char *const *lines, int count,
                    const TeOptions *options, TeError *error)
{
    return te_export_png_ex(target, lines, count, options, error);
}

static int call_jpeg(const char *target, const char *const *lines, int count,
                     const TeOptions *options, TeError *error)
{
    return te_export_jpeg_ex(target, lines, count, options, error);
}

typedef int (*ExportFn)(const char *target, const char *const *lines, int count,
                        const TeOptions *options, TeError *error);

typedef struct FormatInfo {
    const char *name;
    const char *extension;
    ExportFn fn;
} FormatInfo;

static const FormatInfo FORMATS[3] = {
    {"pdf", "pdf", call_pdf},
    {"png", "png", call_png},
    {"jpeg", "jpeg", call_jpeg}
};

static void export_base_path(int format_index, const char *stem, char *dst,
                             size_t size)
{
    if (format_index == 0) {
        snprintf(dst, size, "%s/%s.pdf", g_out, stem);
    } else {
        snprintf(dst, size, "%s/%s", g_out, stem);
    }
}

static void export_output_file(int format_index, const char *stem, int pages,
                               int page_index, char *dst, size_t size)
{
    const char *extension = FORMATS[format_index].extension;

    if (format_index == 0 || pages == 1) {
        snprintf(dst, size, "%s/%s.%s", g_out, stem, extension);
    } else {
        snprintf(dst, size, "%s/%s_p%d.%s", g_out, stem, page_index + 1,
                 extension);
    }
}

#define MAX_GENERATED_LINES 700
static char g_line_storage[MAX_GENERATED_LINES][40];
static const char *g_line_ptrs[MAX_GENERATED_LINES];

static const char *const *make_lines(int count, const char *prefix)
{
    int i;

    for (i = 0; i < count && i < MAX_GENERATED_LINES; i++) {
        snprintf(g_line_storage[i], sizeof g_line_storage[i], "%s%d", prefix,
                 i + 1);
        g_line_ptrs[i] = g_line_storage[i];
    }
    return g_line_ptrs;
}

static void test_options_and_errors(void)
{
    TeOptions opt;
    int i;
    int j;

    te_options_init(&opt);
    CHECK(opt.page_width == 595);
    CHECK(opt.page_height == 842);
    CHECK(opt.margin_left == 9);
    CHECK(opt.margin_right == 9);
    CHECK(opt.margin_top == 32);
    CHECK(opt.margin_bottom == 32);
    CHECK(opt.font_size == 9);
    CHECK(opt.line_height == 12);
    CHECK(opt.lines_per_page == 60);
    CHECK(opt.max_cols == TE_MAX_COLS);
    CHECK(opt.alignment == TE_ALIGN_LEFT);
    CHECK(opt.text_color == 0x000000u);
    CHECK(opt.background_color == 0xFFFFFFu);
    CHECK(opt.dpi == 200);
    CHECK(opt.image_width == 0);
    CHECK(opt.image_height == 0);
    CHECK(opt.jpeg_quality == 85);
    CHECK(opt.page_numbers == 0);

    te_options_init(NULL);

    CHECK(strcmp(te_strerror(TE_OK), "success") == 0);
    CHECK(strcmp(te_strerror(TE_ERR_INVALID_ARGUMENT), "invalid argument") == 0);
    CHECK(strcmp(te_strerror(TE_ERR_INVALID_CONFIG), "invalid configuration") == 0);
    CHECK(strcmp(te_strerror(TE_ERR_OUT_OF_MEMORY), "out of memory") == 0);
    CHECK(strcmp(te_strerror(TE_ERR_IO), "input/output error") == 0);
    CHECK(strcmp(te_strerror(TE_ERR_ENCODE), "encoding error") == 0);
    CHECK(strcmp(te_strerror((TeError)99), "unknown error") == 0);
    CHECK(strcmp(te_strerror((TeError)-1), "unknown error") == 0);

    for (i = 0; i <= 5; i++) {
        const char *message = te_strerror((TeError)i);

        CHECK(message != NULL && message[0] != '\0');
        for (j = 0; j < i; j++) {
            CHECK(strcmp(message, te_strerror((TeError)j)) != 0);
        }
    }
}

static void test_invalid_arguments(void)
{
    static const char *const bad_lines[2] = {"ok", NULL};
    int fmt;

    for (fmt = 0; fmt < 3; fmt++) {
        char base[1024];
        char file[1024];
        TeError err;

        export_base_path(fmt, "inv_arg", base, sizeof base);
        export_output_file(fmt, "inv_arg", 1, 0, file, sizeof file);
        remove(file);

        err = TE_OK;
        CHECK(FORMATS[fmt].fn(NULL, BASIC_LINES, BASIC_COUNT, NULL, &err) == 0);
        CHECK(err == TE_ERR_INVALID_ARGUMENT);

        err = TE_OK;
        CHECK(FORMATS[fmt].fn("", BASIC_LINES, BASIC_COUNT, NULL, &err) == 0);
        CHECK(err == TE_ERR_INVALID_ARGUMENT);

        err = TE_OK;
        CHECK(FORMATS[fmt].fn(base, NULL, 1, NULL, &err) == 0);
        CHECK(err == TE_ERR_INVALID_ARGUMENT);

        err = TE_OK;
        CHECK(FORMATS[fmt].fn(base, BASIC_LINES, -1, NULL, &err) == 0);
        CHECK(err == TE_ERR_INVALID_ARGUMENT);

        err = TE_OK;
        CHECK(FORMATS[fmt].fn(base, bad_lines, 2, NULL, &err) == 0);
        CHECK(err == TE_ERR_INVALID_ARGUMENT);
        CHECK(!file_exists(file));

        err = TE_ERR_INVALID_CONFIG;
        CHECK(FORMATS[fmt].fn(base, bad_lines, 1, NULL, &err) == 1);
        CHECK(err == TE_OK);
        CHECK(file_exists(file));
        remove(file);

        CHECK(FORMATS[fmt].fn(base, BASIC_LINES, BASIC_COUNT, NULL, NULL) == 1);
        CHECK(file_exists(file));
        remove(file);
    }

    CHECK(te_export_pdf(NULL, BASIC_LINES, BASIC_COUNT) == 0);
    CHECK(te_export_png(NULL, BASIC_LINES, BASIC_COUNT) == 0);
    CHECK(te_export_jpeg(NULL, BASIC_LINES, BASIC_COUNT) == 0);
    CHECK(te_export_pdf("", BASIC_LINES, BASIC_COUNT) == 0);
    CHECK(te_export_png("", BASIC_LINES, BASIC_COUNT) == 0);
    CHECK(te_export_jpeg("", BASIC_LINES, BASIC_COUNT) == 0);
    CHECK(te_export_pdf("out.pdf", NULL, 1) == 0);
    CHECK(te_export_pdf("out.pdf", BASIC_LINES, -1) == 0);
    remove("out.pdf");
}

static void expect_invalid_config(int format_index, const char *stem,
                                  const TeOptions *bad)
{
    char base[1024];
    char file[1024];
    TeError err = TE_OK;
    int result;

    export_base_path(format_index, stem, base, sizeof base);
    export_output_file(format_index, stem, 1, 0, file, sizeof file);
    remove(file);
    result = FORMATS[format_index].fn(base, BASIC_LINES, BASIC_COUNT, bad, &err);
    CHECK(result == 0);
    CHECK(err == TE_ERR_INVALID_CONFIG);
    CHECK(!file_exists(file));
    remove(file);
}

static void test_invalid_configs(void)
{
    TeOptions bad;
    int f;

#define EXPECT_BAD_ALL(code) \
    do { \
        te_options_init(&bad); \
        code; \
        for (f = 0; f < 3; f++) { \
            expect_invalid_config(f, "badcfg", &bad); \
        } \
    } while (0)

    EXPECT_BAD_ALL(bad.page_width = 0);
    EXPECT_BAD_ALL(bad.page_width = -1);
    EXPECT_BAD_ALL(bad.page_width = 20001);
    EXPECT_BAD_ALL(bad.page_height = 0);
    EXPECT_BAD_ALL(bad.page_height = -1);
    EXPECT_BAD_ALL(bad.page_height = 20001);
    EXPECT_BAD_ALL(bad.margin_left = -1);
    EXPECT_BAD_ALL(bad.margin_right = -1);
    EXPECT_BAD_ALL(bad.margin_top = -1);
    EXPECT_BAD_ALL(bad.margin_bottom = -1);
    EXPECT_BAD_ALL(bad.margin_left = 300; bad.margin_right = 295);
    EXPECT_BAD_ALL(bad.margin_top = 400; bad.margin_bottom = 442);
    EXPECT_BAD_ALL(bad.font_size = 0);
    EXPECT_BAD_ALL(bad.font_size = 1001);
    EXPECT_BAD_ALL(bad.line_height = 0);
    EXPECT_BAD_ALL(bad.line_height = 1001);
    EXPECT_BAD_ALL(bad.lines_per_page = 0);
    EXPECT_BAD_ALL(bad.lines_per_page = 10001);
    EXPECT_BAD_ALL(bad.max_cols = 0);
    EXPECT_BAD_ALL(bad.max_cols = TE_MAX_COLS + 1);
    EXPECT_BAD_ALL(bad.alignment = (TeAlign)3);
    EXPECT_BAD_ALL(bad.alignment = (TeAlign)-1);
    EXPECT_BAD_ALL(bad.text_color = 0x1000000u);
    EXPECT_BAD_ALL(bad.background_color = 0x1000000u);
    EXPECT_BAD_ALL(bad.dpi = 0);
    EXPECT_BAD_ALL(bad.dpi = 2401);
    EXPECT_BAD_ALL(bad.image_width = -1);
    EXPECT_BAD_ALL(bad.image_width = 20001);
    EXPECT_BAD_ALL(bad.image_height = -1);
    EXPECT_BAD_ALL(bad.image_height = 20001);
    EXPECT_BAD_ALL(bad.image_width = 8001; bad.image_height = 8000);
    EXPECT_BAD_ALL(bad.jpeg_quality = 0);
    EXPECT_BAD_ALL(bad.jpeg_quality = 101);
    EXPECT_BAD_ALL(bad.page_numbers = 2);
    EXPECT_BAD_ALL(bad.page_numbers = -1);

    memset(&bad, 0, sizeof bad);
    for (f = 0; f < 3; f++) {
        expect_invalid_config(f, "badcfg", &bad);
    }

    te_options_init(&bad);
    bad.dpi = 2400;
    expect_invalid_config(1, "badcfg", &bad);
    expect_invalid_config(2, "badcfg", &bad);

#undef EXPECT_BAD_ALL

    remove_dir_quiet("badcfg");
}

static void test_basic_and_repeated(void)
{
    char base[1024];
    char file[1024];
    int fmt;
    int repeat;

    for (repeat = 0; repeat < 3; repeat++) {
        for (fmt = 0; fmt < 3; fmt++) {
            TeError err = TE_ERR_ENCODE;
            int result;

            export_base_path(fmt, "basic", base, sizeof base);
            export_output_file(fmt, "basic", 1, 0, file, sizeof file);
            remove(file);
            result = FORMATS[fmt].fn(base, BASIC_LINES, BASIC_COUNT, NULL, &err);
            CHECK(result == 1);
            CHECK(err == TE_OK);
            CHECK(file_exists(file));
            CHECK(file_size(file) > 0);
        }
        check_no_leaks("basic repeated");
    }

    export_base_path(0, "basic_legacy", base, sizeof base);
    remove(base);
    CHECK(te_export_pdf(base, BASIC_LINES, BASIC_COUNT) == 1);
    CHECK(file_exists(base));

    export_base_path(1, "basic_legacy", base, sizeof base);
    export_output_file(1, "basic_legacy", 1, 0, file, sizeof file);
    remove(file);
    CHECK(te_export_png(base, BASIC_LINES, BASIC_COUNT) == 1);
    CHECK(file_exists(file));

    export_base_path(2, "basic_legacy", base, sizeof base);
    export_output_file(2, "basic_legacy", 1, 0, file, sizeof file);
    remove(file);
    CHECK(te_export_jpeg(base, BASIC_LINES, BASIC_COUNT) == 1);
    CHECK(file_exists(file));
}

static void test_empty_inputs(void)
{
    const char *empty[1] = {""};
    const char *null_lines[1] = {NULL};
    int fmt;

    for (fmt = 0; fmt < 3; fmt++) {
        char base[1024];
        char file[1024];
        TeError err;
        int result;

        export_base_path(fmt, "empty0", base, sizeof base);
        export_output_file(fmt, "empty0", 1, 0, file, sizeof file);
        remove(file);
        err = TE_ERR_ENCODE;
        result = FORMATS[fmt].fn(base, empty, 0, NULL, &err);
        CHECK(result == 1);
        CHECK(err == TE_OK);
        CHECK(file_exists(file));
        CHECK(file_size(file) > 0);

        export_base_path(fmt, "empty1", base, sizeof base);
        export_output_file(fmt, "empty1", 1, 0, file, sizeof file);
        remove(file);
        err = TE_ERR_ENCODE;
        result = FORMATS[fmt].fn(base, empty, 1, NULL, &err);
        CHECK(result == 1);
        CHECK(err == TE_OK);
        CHECK(file_exists(file));

        export_base_path(fmt, "empty_null", base, sizeof base);
        export_output_file(fmt, "empty_null", 1, 0, file, sizeof file);
        remove(file);
        err = TE_ERR_ENCODE;
        result = FORMATS[fmt].fn(base, null_lines, 0, NULL, &err);
        CHECK(result == 1);
        CHECK(err == TE_OK);
        CHECK(file_exists(file));
    }
    check_no_leaks("empty inputs");
}

static void test_page_boundaries(void)
{
    const char *const *lines = make_lines(121, "Line ");
    char base[1024];
    char file[1024];
    char other[1024];

    export_base_path(0, "bound60", base, sizeof base);
    CHECK(te_export_pdf(base, lines, 60) == 1);
    CHECK(file_exists(base));
    export_base_path(0, "bound61", base, sizeof base);
    CHECK(te_export_pdf(base, lines, 61) == 1);
    CHECK(file_exists(base));
    export_base_path(0, "bound120", base, sizeof base);
    CHECK(te_export_pdf(base, lines, 120) == 1);
    CHECK(file_exists(base));
    export_base_path(0, "bound121", base, sizeof base);
    CHECK(te_export_pdf(base, lines, 121) == 1);
    CHECK(file_exists(base));

    export_base_path(1, "bound60_png", base, sizeof base);
    export_output_file(1, "bound60_png", 1, 0, file, sizeof file);
    remove(file);
    CHECK(te_export_png(base, lines, 60) == 1);
    CHECK(file_exists(file));
    export_output_file(1, "bound60_png", 2, 0, other, sizeof other);
    CHECK(!file_exists(other));

    export_base_path(1, "bound61_png", base, sizeof base);
    export_output_file(1, "bound61_png", 2, 0, file, sizeof file);
    export_output_file(1, "bound61_png", 2, 1, other, sizeof other);
    remove(file);
    remove(other);
    CHECK(te_export_png(base, lines, 61) == 2);
    CHECK(file_exists(file));
    CHECK(file_exists(other));
    export_output_file(1, "bound61_png", 1, 0, other, sizeof other);
    CHECK(!file_exists(other));

    export_base_path(1, "bound121_png", base, sizeof base);
    CHECK(te_export_png(base, lines, 121) == 3);
    {
        int page;
        for (page = 0; page < 3; page++) {
            export_output_file(1, "bound121_png", 3, page, file, sizeof file);
            CHECK(file_exists(file));
        }
    }
    export_output_file(1, "bound121_png", 1, 0, file, sizeof file);
    CHECK(!file_exists(file));

    export_base_path(2, "bound61_jpeg", base, sizeof base);
    export_output_file(2, "bound61_jpeg", 2, 0, file, sizeof file);
    export_output_file(2, "bound61_jpeg", 2, 1, other, sizeof other);
    remove(file);
    remove(other);
    CHECK(te_export_jpeg(base, lines, 61) == 2);
    CHECK(file_exists(file));
    CHECK(file_exists(other));
    export_output_file(2, "bound61_jpeg", 1, 0, other, sizeof other);
    CHECK(!file_exists(other));

    export_base_path(2, "bound121_jpeg", base, sizeof base);
    CHECK(te_export_jpeg(base, lines, 121) == 3);
    {
        int page;
        for (page = 0; page < 3; page++) {
            export_output_file(2, "bound121_jpeg", 3, page, file, sizeof file);
            CHECK(file_exists(file));
        }
    }
    export_output_file(2, "bound121_jpeg", 1, 0, file, sizeof file);
    CHECK(!file_exists(file));
    check_no_leaks("page boundaries");
}

static void test_large_input(void)
{
    const char *const *lines = make_lines(605, "Line ");
    char base[1024];
    char file[1024];
    TeOptions opt;
    TeError err;
    int fmt;
    int page;

    export_base_path(0, "large", base, sizeof base);
    remove(base);
    CHECK(te_export_pdf(base, lines, 605) == 1);
    CHECK(file_exists(base));

    te_options_init(&opt);
    opt.image_width = 600;
    opt.image_height = 800;

    for (fmt = 1; fmt < 3; fmt++) {
        const char *stem = (fmt == 1) ? "large_png" : "large_jpeg";

        export_base_path(fmt, stem, base, sizeof base);
        export_output_file(fmt, stem, 1, 0, file, sizeof file);
        remove(file);
        err = TE_ERR_ENCODE;
        CHECK(FORMATS[fmt].fn(base, lines, 605, &opt, &err) == 11);
        CHECK(err == TE_OK);
        for (page = 0; page < 11; page++) {
            export_output_file(fmt, stem, 11, page, file, sizeof file);
            CHECK(file_exists(file));
            CHECK(file_size(file) > 0);
        }
        export_output_file(fmt, stem, 12, 11, file, sizeof file);
        CHECK(!file_exists(file));
        export_output_file(fmt, stem, 1, 0, file, sizeof file);
        CHECK(!file_exists(file));
    }
    check_no_leaks("large input");
}

static void test_long_text(void)
{
    char long_line[160];
    const char *long_lines[1];
    const char *short_lines[1] = {"0123456789ABCDEF"};
    TeOptions opt;
    char base[1024];
    char file[1024];
    int i;

    memcpy(long_line, "BEGIN", 5);
    for (i = 5; i < 143; i++) {
        long_line[i] = 'x';
    }
    memcpy(long_line + 143, "ENDTAIL", 7);
    long_line[150] = '\0';
    long_lines[0] = long_line;

    for (i = 0; i < 3; i++) {
        export_base_path(i, "long", base, sizeof base);
        export_output_file(i, "long", 1, 0, file, sizeof file);
        remove(file);
        CHECK(FORMATS[i].fn(base, long_lines, 1, NULL, NULL) == 1);
        CHECK(file_exists(file));
    }

    te_options_init(&opt);
    opt.max_cols = 10;
    for (i = 0; i < 3; i++) {
        TeError err = TE_ERR_ENCODE;

        export_base_path(i, "trunc", base, sizeof base);
        export_output_file(i, "trunc", 1, 0, file, sizeof file);
        remove(file);
        CHECK(FORMATS[i].fn(base, short_lines, 1, &opt, &err) == 1);
        CHECK(err == TE_OK);
        CHECK(file_exists(file));
    }
    check_no_leaks("long text");
}

static void test_custom_options(void)
{
    static const char *const custom_lines[7] = {
        "Alpha", "Bravo", "Charlie", "Delta", "Echo", "Foxtrot", "Golf"
    };
    TeOptions opt;
    char base[1024];
    char p1[1024];
    char p2[1024];
    char file[1024];
    int fmt;

    te_options_init(&opt);
    opt.page_width = 400;
    opt.page_height = 300;
    opt.margin_left = 20;
    opt.margin_right = 20;
    opt.margin_top = 20;
    opt.margin_bottom = 20;
    opt.font_size = 12;
    opt.line_height = 16;
    opt.lines_per_page = 5;
    opt.max_cols = 40;
    opt.alignment = TE_ALIGN_CENTER;
    opt.text_color = 0xFF0000u;
    opt.background_color = 0x0000FFu;
    opt.dpi = 100;
    opt.image_width = 800;
    opt.image_height = 600;
    opt.jpeg_quality = 95;
    opt.page_numbers = 1;

    for (fmt = 0; fmt < 3; fmt++) {
        TeError err = TE_ERR_ENCODE;

        export_base_path(fmt, "custom", base, sizeof base);
        export_output_file(fmt, "custom", 2, 0, p1, sizeof p1);
        export_output_file(fmt, "custom", 2, 1, p2, sizeof p2);
        remove(p1);
        remove(p2);
        CHECK(FORMATS[fmt].fn(base, custom_lines, 7, &opt, &err) == 2);
        CHECK(err == TE_OK);
        CHECK(file_exists(p1));
        CHECK(file_exists(p2));
        if (fmt > 0) {
            export_output_file(fmt, "custom", 1, 0, file, sizeof file);
            CHECK(!file_exists(file));
        }
    }
    check_no_leaks("custom options");
}

static void test_alignment(void)
{
    static const char *const align_lines[1] = {"ALIGN"};
    static const char *const stems[3] = {"align_left", "align_center", "align_right"};
    TeOptions opt;
    int a;

    te_options_init(&opt);
    opt.page_width = 400;
    opt.page_height = 300;
    opt.margin_left = 10;
    opt.margin_right = 10;
    opt.margin_top = 10;
    opt.margin_bottom = 10;
    opt.font_size = 10;
    opt.line_height = 14;
    opt.lines_per_page = 5;
    opt.max_cols = 20;
    opt.dpi = 100;
    opt.image_width = 400;
    opt.image_height = 200;
    opt.page_numbers = 0;

    for (a = 0; a < 3; a++) {
        char base[1024];
        char file[1024];
        TeError err;
        int fmt;

        opt.alignment = (TeAlign)a;
        for (fmt = 0; fmt < 2; fmt++) {
            export_base_path(fmt, stems[a], base, sizeof base);
            export_output_file(fmt, stems[a], 1, 0, file, sizeof file);
            remove(file);
            err = TE_ERR_ENCODE;
            CHECK(FORMATS[fmt].fn(base, align_lines, 1, &opt, &err) == 1);
            CHECK(err == TE_OK);
            CHECK(file_exists(file));
        }
    }
    {
        static const char *const pn_stems[3] = {
            "align_pn_left", "align_pn_center", "align_pn_right"
        };

        opt.page_numbers = 1;
        for (a = 0; a < 3; a++) {
            char base[1024];
            char file[1024];
            TeError err;
            int fmt;

            opt.alignment = (TeAlign)a;
            for (fmt = 0; fmt < 2; fmt++) {
                export_base_path(fmt, pn_stems[a], base, sizeof base);
                export_output_file(fmt, pn_stems[a], 1, 0, file, sizeof file);
                remove(file);
                err = TE_ERR_ENCODE;
                CHECK(FORMATS[fmt].fn(base, align_lines, 1, &opt, &err) == 1);
                CHECK(err == TE_OK);
                CHECK(file_exists(file));
            }
        }
    }
    check_no_leaks("alignment");
}

static void test_jpeg_quality_and_dpi(void)
{
    static const char *const stems[3] = {"quality_1", "quality_50", "quality_100"};
    static const int qualities[3] = {1, 50, 100};
    const char *const *lines = make_lines(15, "Quality line ");
    TeOptions opt;
    char base[1024];
    char file[1024];
    char f1[1024];
    char f50[1024];
    char f100[1024];
    TeError err;
    int i;

    for (i = 0; i < 3; i++) {
        te_options_init(&opt);
        opt.image_width = 800;
        opt.image_height = 600;
        opt.jpeg_quality = qualities[i];
        export_base_path(2, stems[i], base, sizeof base);
        export_output_file(2, stems[i], 1, 0, file, sizeof file);
        remove(file);
        err = TE_ERR_ENCODE;
        CHECK(FORMATS[2].fn(base, lines, 15, &opt, &err) == 1);
        CHECK(err == TE_OK);
        CHECK(file_exists(file));
    }

    export_output_file(2, "quality_1", 1, 0, f1, sizeof f1);
    export_output_file(2, "quality_50", 1, 0, f50, sizeof f50);
    export_output_file(2, "quality_100", 1, 0, f100, sizeof f100);
    CHECK(file_size(f1) > 0);
    CHECK(file_size(f50) > file_size(f1));
    CHECK(file_size(f100) > file_size(f50));

    te_options_init(&opt);
    opt.dpi = 150;
    opt.image_width = 640;
    opt.image_height = 480;
    export_base_path(1, "dpi150", base, sizeof base);
    export_output_file(1, "dpi150", 1, 0, file, sizeof file);
    remove(file);
    err = TE_ERR_ENCODE;
    CHECK(FORMATS[1].fn(base, lines, 5, &opt, &err) == 1);
    CHECK(err == TE_OK);
    CHECK(file_exists(file));

    te_options_init(&opt);
    opt.image_width = 500;
    export_base_path(1, "width_only", base, sizeof base);
    export_output_file(1, "width_only", 1, 0, file, sizeof file);
    remove(file);
    err = TE_ERR_ENCODE;
    CHECK(FORMATS[1].fn(base, lines, 5, &opt, &err) == 1);
    CHECK(err == TE_OK);
    CHECK(file_exists(file));
    check_no_leaks("jpeg quality and dpi");
}

static void test_io_errors(void)
{
    static const char *const five[5] = {"one", "two", "three", "four", "five"};
    TeOptions opt;
    char path[1024];
    char base[1024];
    char p1[1024];
    char p2[1024];
    char p3[1024];
    int fmt;
    TeError err;
    int result;

    for (fmt = 0; fmt < 3; fmt++) {
        snprintf(base, sizeof base, "%s/no_such_subdir_%d/file", g_out, fmt);
        err = TE_OK;
        result = FORMATS[fmt].fn(base, BASIC_LINES, BASIC_COUNT, NULL, &err);
        CHECK(result == 0);
        CHECK(err == TE_ERR_IO);
    }

    for (fmt = 0; fmt < 3; fmt++) {
        export_base_path(fmt, "targetdir", base, sizeof base);
        export_output_file(fmt, "targetdir", 1, 0, path, sizeof path);
        remove_dir_quiet(path);
        remove(path);
        CHECK(make_dir(path) == 0);
        err = TE_OK;
        result = FORMATS[fmt].fn(base, BASIC_LINES, BASIC_COUNT, NULL, &err);
        CHECK(result == 0);
        CHECK(err == TE_ERR_IO);
        CHECK(dir_exists(path));
        CHECK(remove_dir_quiet(path) == 0);
    }

    te_options_init(&opt);
    opt.lines_per_page = 2;
    opt.dpi = 100;
    opt.image_width = 200;
    opt.image_height = 120;

    for (fmt = 1; fmt <= 2; fmt++) {
        const char *stem = (fmt == 1) ? "blocked_png" : "blocked_jpeg";

        export_base_path(fmt, stem, base, sizeof base);
        export_output_file(fmt, stem, 3, 0, p1, sizeof p1);
        export_output_file(fmt, stem, 3, 1, p2, sizeof p2);
        export_output_file(fmt, stem, 3, 2, p3, sizeof p3);
        remove(p1);
        remove(p2);
        remove(p3);
        remove_dir_quiet(p2);
        CHECK(make_dir(p2) == 0);
        err = TE_OK;
        result = FORMATS[fmt].fn(base, five, 5, &opt, &err);
        CHECK(result == 0);
        CHECK(err == TE_ERR_IO);
        CHECK(!file_exists(p1));
        CHECK(dir_exists(p2));
        CHECK(!file_exists(p3));
        CHECK(remove_dir_quiet(p2) == 0);
    }
    check_no_leaks("io errors");
}

static void alloc_sweep_case(int format_index, const char *stem,
                             const char *const *lines, int count,
                             const TeOptions *opt, int expected_pages)
{
    long fail_index;
    int succeeded = 0;
    int page;
    int file_count = (format_index == 0) ? 1 : expected_pages;
    char base[1024];
    char file[1024];

    export_base_path(format_index, stem, base, sizeof base);
    for (fail_index = 0; fail_index < 100000 && !succeeded; fail_index++) {
        TeError err = TE_ERR_ENCODE;
        int result;

        for (page = 0; page < file_count; page++) {
            export_output_file(format_index, stem, expected_pages, page, file,
                               sizeof file);
            remove(file);
        }
        g_fail_enabled = 1;
        g_fail_index = fail_index;
        g_alloc_attempts = 0;
        result = FORMATS[format_index].fn(base, lines, count, opt, &err);
        g_fail_enabled = 0;

        if (result != 0) {
            CHECK(result == expected_pages);
            CHECK(err == TE_OK);
            CHECK(g_corruption == 0);
            CHECK(g_live_blocks == 0);
            CHECK(g_live_bytes == 0);
            for (page = 0; page < file_count; page++) {
                export_output_file(format_index, stem, expected_pages, page,
                                   file, sizeof file);
                CHECK(file_exists(file));
                CHECK(file_size(file) > 0);
                remove(file);
            }
            succeeded = 1;
        } else {
            CHECK(err == TE_ERR_OUT_OF_MEMORY);
            CHECK(g_corruption == 0);
            CHECK(g_live_blocks == 0);
            CHECK(g_live_bytes == 0);
            for (page = 0; page < file_count; page++) {
                export_output_file(format_index, stem, expected_pages, page,
                                   file, sizeof file);
                CHECK(!file_exists(file));
            }
        }
    }
    CHECK(succeeded);
}

static void test_allocation_failures(void)
{
    static const char *const small[5] = {"one", "two", "three", "four", "five"};
    TeOptions opt;

    te_options_init(&opt);
    opt.lines_per_page = 2;
    alloc_sweep_case(0, "alloc_pdf", small, 5, &opt, 3);

    te_options_init(&opt);
    opt.dpi = 100;
    opt.image_width = 200;
    opt.image_height = 120;
    alloc_sweep_case(1, "alloc_png1", small, 3, &opt, 1);
    alloc_sweep_case(2, "alloc_jpeg1", small, 3, &opt, 1);
    opt.lines_per_page = 2;
    alloc_sweep_case(1, "alloc_png3", small, 5, &opt, 3);
    alloc_sweep_case(2, "alloc_jpeg3", small, 5, &opt, 3);
    check_no_leaks("allocation failures");
}

int main(int argc, char **argv)
{
    const char *outdir = (argc > 1) ? argv[1] : "test_output";

    snprintf(g_out, sizeof g_out, "%s", outdir);
    if (!dir_exists(g_out) && make_dir(g_out) != 0 && !dir_exists(g_out)) {
        fprintf(stderr, "Cannot create output directory: %s\n", g_out);
        return 2;
    }

    test_options_and_errors();
    test_invalid_arguments();
    test_invalid_configs();
    test_basic_and_repeated();
    test_empty_inputs();
    test_page_boundaries();
    test_large_input();
    test_long_text();
    test_custom_options();
    test_alignment();
    test_jpeg_quality_and_dpi();
    test_io_errors();
    test_allocation_failures();

    check_no_leaks("final");

    printf("C tests: %d checks, %d failures\n", g_checks, g_failures);
    return (g_failures == 0) ? 0 : 1;
}
