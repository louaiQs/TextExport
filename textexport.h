#ifndef TEXTEXPORT_H
#define TEXTEXPORT_H

#ifdef __cplusplus
extern "C" {
#endif

#define TE_MAX_COLS 100

typedef enum TeError {
    TE_OK = 0,
    TE_ERR_INVALID_ARGUMENT = 1,
    TE_ERR_INVALID_CONFIG = 2,
    TE_ERR_OUT_OF_MEMORY = 3,
    TE_ERR_IO = 4,
    TE_ERR_ENCODE = 5
} TeError;

typedef enum TeAlign {
    TE_ALIGN_LEFT = 0,
    TE_ALIGN_CENTER = 1,
    TE_ALIGN_RIGHT = 2
} TeAlign;

typedef struct TeOptions {
    int page_width;
    int page_height;
    int margin_left;
    int margin_right;
    int margin_top;
    int margin_bottom;
    int font_size;
    int line_height;
    int lines_per_page;
    int max_cols;
    TeAlign alignment;
    unsigned int text_color;
    unsigned int background_color;
    int dpi;
    int image_width;
    int image_height;
    int jpeg_quality;
    int page_numbers;
} TeOptions;

void te_options_init(TeOptions *options);

const char *te_strerror(TeError error);

int te_export_pdf(const char *path, const char *const *lines, int count);

int te_export_png(const char *base, const char *const *lines, int count);

int te_export_jpeg(const char *base, const char *const *lines, int count);

int te_export_pdf_ex(const char *path, const char *const *lines, int count,
                     const TeOptions *options, TeError *error);

int te_export_png_ex(const char *base, const char *const *lines, int count,
                     const TeOptions *options, TeError *error);

int te_export_jpeg_ex(const char *base, const char *const *lines, int count,
                      const TeOptions *options, TeError *error);

#ifdef __cplusplus
}
#endif

#endif
