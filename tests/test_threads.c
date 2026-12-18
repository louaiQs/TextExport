#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "textexport.h"

#define THREAD_COUNT 4
#define THREAD_ITERATIONS 3
#define LINES_PER_THREAD 5

typedef struct ThreadArgs {
    int id;
    const char *outdir;
    int failures;
} ThreadArgs;

static char g_line_storage[THREAD_COUNT][LINES_PER_THREAD][48];
static const char *g_lines[THREAD_COUNT][LINES_PER_THREAD];

static int file_exists(const char *path)
{
    FILE *file = fopen(path, "rb");

    if (file == NULL) {
        return 0;
    }
    fclose(file);
    return 1;
}

static int path_ok(int written, size_t size)
{
    return written >= 0 && (size_t)written < size;
}

static void *thread_main(void *arg)
{
    ThreadArgs *args = (ThreadArgs *)arg;
    TeOptions opt;
    char path[768];
    char base[768];
    int iteration;
    int page;
    int written;

    for (iteration = 0; iteration < THREAD_ITERATIONS; iteration++) {
        TeError err = TE_ERR_ENCODE;
        int result;

        written = snprintf(path, sizeof path, "%s/thread_%d.pdf", args->outdir,
                           args->id);
        if (!path_ok(written, sizeof path)) {
            args->failures++;
            continue;
        }
        result = te_export_pdf_ex(path, g_lines[args->id], LINES_PER_THREAD,
                                  NULL, &err);
        if (result != 1 || err != TE_OK || !file_exists(path)) {
            fprintf(stderr, "thread %d pdf failed: result=%d err=%d\n",
                    args->id, result, (int)err);
            args->failures++;
        }

        te_options_init(&opt);
        opt.lines_per_page = 2;
        opt.dpi = 100;
        opt.image_width = 240;
        opt.image_height = 160;
        opt.jpeg_quality = 80;

        written = snprintf(base, sizeof base, "%s/thread_png_%d", args->outdir,
                           args->id);
        if (!path_ok(written, sizeof base)) {
            args->failures++;
            continue;
        }
        err = TE_ERR_ENCODE;
        result = te_export_png_ex(base, g_lines[args->id], LINES_PER_THREAD,
                                  &opt, &err);
        if (result != 3 || err != TE_OK) {
            fprintf(stderr, "thread %d png failed: result=%d err=%d\n",
                    args->id, result, (int)err);
            args->failures++;
        } else {
            for (page = 1; page <= 3; page++) {
                written = snprintf(path, sizeof path, "%s_p%d.png", base, page);
                if (!path_ok(written, sizeof path) || !file_exists(path)) {
                    fprintf(stderr, "thread %d png page %d missing\n",
                            args->id, page);
                    args->failures++;
                }
            }
        }

        written = snprintf(base, sizeof base, "%s/thread_jpeg_%d", args->outdir,
                           args->id);
        if (!path_ok(written, sizeof base)) {
            args->failures++;
            continue;
        }
        err = TE_ERR_ENCODE;
        result = te_export_jpeg_ex(base, g_lines[args->id], LINES_PER_THREAD,
                                   &opt, &err);
        if (result != 3 || err != TE_OK) {
            fprintf(stderr, "thread %d jpeg failed: result=%d err=%d\n",
                    args->id, result, (int)err);
            args->failures++;
        } else {
            for (page = 1; page <= 3; page++) {
                written = snprintf(path, sizeof path, "%s_p%d.jpeg", base, page);
                if (!path_ok(written, sizeof path) || !file_exists(path)) {
                    fprintf(stderr, "thread %d jpeg page %d missing\n",
                            args->id, page);
                    args->failures++;
                }
            }
        }
    }
    return NULL;
}

int main(int argc, char **argv)
{
    const char *outdir = (argc > 1) ? argv[1] : "test_output";
    pthread_t threads[THREAD_COUNT];
    ThreadArgs args[THREAD_COUNT];
    int started[THREAD_COUNT];
    int failures = 0;
    int t;
    int i;

    for (t = 0; t < THREAD_COUNT; t++) {
        for (i = 0; i < LINES_PER_THREAD; i++) {
            snprintf(g_line_storage[t][i], sizeof g_line_storage[t][i],
                     "Thread %d line %d", t, i + 1);
            g_lines[t][i] = g_line_storage[t][i];
        }
        args[t].id = t;
        args[t].outdir = outdir;
        args[t].failures = 0;
        started[t] = pthread_create(&threads[t], NULL, thread_main, &args[t]) == 0;
        if (!started[t]) {
            fprintf(stderr, "failed to start thread %d\n", t);
            failures++;
        }
    }
    for (t = 0; t < THREAD_COUNT; t++) {
        if (started[t]) {
            pthread_join(threads[t], NULL);
        }
        failures += args[t].failures;
    }
    if (failures != 0) {
        printf("Thread tests: %d failures\n", failures);
        return 1;
    }
    printf("Thread tests: %d threads x %d iterations passed\n", THREAD_COUNT,
           THREAD_ITERATIONS);
    return 0;
}
