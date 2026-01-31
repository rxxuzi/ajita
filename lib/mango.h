/*
 * mango.h - Terminal Image Viewer (Single Header Library)
 * 
 * Uses half-block characters (▀) for 2x vertical resolution:
 *   - Foreground color = top pixel
 *   - Background color = bottom pixel
 *
 * Usage:
 *   #define MANGO_IMPLEMENTATION
 *   #include "mango.h"
 *
 * Before including, make sure stb_image.h and stb_image_resize2.h
 * are available in your include path.
 *
 * Public Domain (Unlicense)
 */

#ifndef MANGO_H
#define MANGO_H

#include <stdbool.h>

/* ========== Configuration ========== */

#define MANGO_VERSION "2.0.0"
#define MANGO_DEFAULT_WIDTH 60
#define MANGO_MIN_WIDTH 10
#define MANGO_MAX_WIDTH 400

/* ========== Types ========== */

typedef struct {
    int max_width;       /* Max width in characters */
    int max_height;      /* Max height in rows (0 = auto) */
    bool use_256_color;  /* Use 256 color instead of true color */
    bool show_info;      /* Show image info after render */
    int padding;         /* Left padding spaces */
} mango_options_t;

typedef struct {
    int original_width;
    int original_height;
    int display_width;
    int display_height;  /* In terminal rows */
    bool success;
    char error[256];
} mango_result_t;

/* ========== API ========== */

/* Get default options */
static inline mango_options_t mango_default_options(void) {
    return (mango_options_t){
        .max_width = MANGO_DEFAULT_WIDTH,
        .max_height = 0,
        .use_256_color = false,
        .show_info = false,
        .padding = 2
    };
}

/* Render image file to terminal */
mango_result_t mango_render_file(const char *path, mango_options_t opts);

/* Render RGBA data to terminal */
mango_result_t mango_render_rgba(const unsigned char *data, int width, int height, mango_options_t opts);

/* Check if file format is supported */
bool mango_is_supported(const char *filename);

/* Get supported formats string */
const char *mango_supported_formats(void);

#endif /* MANGO_H */


/* ========== Implementation ========== */

#ifdef MANGO_IMPLEMENTATION

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

/* stb libraries - must be available */
#include "stb_image.h"
#include "stb_image_resize2.h"

/* ========== Constants ========== */

#define MANGO_ALPHA_THRESHOLD 128
#define MANGO_HALF_UPPER "▀"
#define MANGO_HALF_LOWER "▄"

/* ========== Internal Helpers ========== */

static inline int mango__min(int a, int b) { return a < b ? a : b; }
static inline int mango__max(int a, int b) { return a > b ? a : b; }

static inline void mango__set_fg_rgb(int r, int g, int b) {
    printf("\x1b[38;2;%d;%d;%dm", r, g, b);
}

static inline void mango__set_bg_rgb(int r, int g, int b) {
    printf("\x1b[48;2;%d;%d;%dm", r, g, b);
}

static inline void mango__set_fg_256(int c) {
    printf("\x1b[38;5;%dm", c);
}

static inline void mango__set_bg_256(int c) {
    printf("\x1b[48;5;%dm", c);
}

static inline void mango__reset(void) {
    printf("\x1b[0m");
}

static inline void mango__reset_bg(void) {
    printf("\x1b[49m");
}

/* RGB to xterm-256 approximation */
static int mango__rgb_to_256(int r, int g, int b) {
    /* Grayscale */
    if (abs(r - g) < 8 && abs(g - b) < 8) {
        int gray = (r + g + b) / 3;
        if (gray < 8) return 16;
        if (gray > 248) return 231;
        return 232 + (gray - 8) / 10;
    }
    /* Color cube */
    int ri = (r < 48) ? 0 : (r < 115) ? 1 : (r - 35) / 40;
    int gi = (g < 48) ? 0 : (g < 115) ? 1 : (g - 35) / 40;
    int bi = (b < 48) ? 0 : (b < 115) ? 1 : (b - 35) / 40;
    return 16 + 36 * ri + 6 * gi + bi;
}

/* Pixel access */
typedef struct { int r, g, b, a; } mango__pixel_t;

static inline mango__pixel_t mango__get_pixel(const unsigned char *data, int w, int x, int y) {
    const unsigned char *p = data + (y * w + x) * 4;
    return (mango__pixel_t){ p[0], p[1], p[2], p[3] };
}

static inline bool mango__is_transparent(mango__pixel_t p) {
    return p.a < MANGO_ALPHA_THRESHOLD;
}

/* ========== Public Functions ========== */

bool mango_is_supported(const char *filename) {
    const char *ext = strrchr(filename, '.');
    if (!ext) return false;
    
    char lower[8];
    int i;
    for (i = 0; i < 7 && ext[i + 1]; i++) {
        lower[i] = tolower((unsigned char)ext[i + 1]);
    }
    lower[i] = '\0';
    
    return (strcmp(lower, "png") == 0 ||
            strcmp(lower, "jpg") == 0 ||
            strcmp(lower, "jpeg") == 0 ||
            strcmp(lower, "bmp") == 0 ||
            strcmp(lower, "gif") == 0 ||
            strcmp(lower, "tga") == 0 ||
            strcmp(lower, "ppm") == 0);
}

const char *mango_supported_formats(void) {
    return "PNG, JPG, JPEG, BMP, GIF, TGA, PPM";
}

mango_result_t mango_render_rgba(const unsigned char *data, int width, int height, mango_options_t opts) {
    mango_result_t result = {
        .original_width = width,
        .original_height = height,
        .success = false
    };
    
    if (!data || width <= 0 || height <= 0) {
        snprintf(result.error, sizeof(result.error), "Invalid image data");
        return result;
    }
    
    /* Calculate display size */
    int max_w = mango__max(MANGO_MIN_WIDTH, mango__min(opts.max_width, MANGO_MAX_WIDTH));
    int disp_w = width;
    int disp_h = height;
    
    /* Scale to fit width */
    if (disp_w > max_w) {
        disp_h = (int)((float)disp_h * max_w / disp_w);
        disp_w = max_w;
    }
    
    /* Scale to fit height */
    if (opts.max_height > 0 && disp_h / 2 > opts.max_height) {
        disp_w = (int)((float)disp_w * opts.max_height * 2 / disp_h);
        disp_h = opts.max_height * 2;
    }
    
    /* Ensure even height */
    if (disp_h % 2 != 0) disp_h++;
    if (disp_w < 1) disp_w = 1;
    if (disp_h < 2) disp_h = 2;
    
    /* Resize if needed */
    unsigned char *resized = NULL;
    const unsigned char *img = data;
    
    if (disp_w != width || disp_h != height) {
        resized = (unsigned char *)malloc(disp_w * disp_h * 4);
        if (!resized) {
            snprintf(result.error, sizeof(result.error), "Memory allocation failed");
            return result;
        }
        if (!stbir_resize_uint8_srgb(data, width, height, 0, resized, disp_w, disp_h, 0, 4)) {
            free(resized);
            snprintf(result.error, sizeof(result.error), "Resize failed");
            return result;
        }
        img = resized;
    }
    
    /* Render with half-blocks */
    int last_fg_r = -1, last_fg_g = -1, last_fg_b = -1;
    int last_bg_r = -1, last_bg_g = -1, last_bg_b = -1;
    
    for (int y = 0; y < disp_h; y += 2) {
        /* Padding */
        for (int p = 0; p < opts.padding; p++) printf(" ");
        
        for (int x = 0; x < disp_w; x++) {
            mango__pixel_t top = mango__get_pixel(img, disp_w, x, y);
            mango__pixel_t bot = (y + 1 < disp_h) 
                ? mango__get_pixel(img, disp_w, x, y + 1)
                : (mango__pixel_t){0, 0, 0, 0};
            
            bool top_trans = mango__is_transparent(top);
            bool bot_trans = mango__is_transparent(bot);
            
            if (top_trans && bot_trans) {
                mango__reset();
                printf(" ");
                last_fg_r = last_fg_g = last_fg_b = -1;
                last_bg_r = last_bg_g = last_bg_b = -1;
            }
            else if (top_trans) {
                if (opts.use_256_color) {
                    mango__set_fg_256(mango__rgb_to_256(bot.r, bot.g, bot.b));
                } else if (bot.r != last_fg_r || bot.g != last_fg_g || bot.b != last_fg_b) {
                    mango__set_fg_rgb(bot.r, bot.g, bot.b);
                    last_fg_r = bot.r; last_fg_g = bot.g; last_fg_b = bot.b;
                }
                mango__reset_bg();
                printf(MANGO_HALF_LOWER);
            }
            else if (bot_trans) {
                if (opts.use_256_color) {
                    mango__set_fg_256(mango__rgb_to_256(top.r, top.g, top.b));
                } else if (top.r != last_fg_r || top.g != last_fg_g || top.b != last_fg_b) {
                    mango__set_fg_rgb(top.r, top.g, top.b);
                    last_fg_r = top.r; last_fg_g = top.g; last_fg_b = top.b;
                }
                mango__reset_bg();
                printf(MANGO_HALF_UPPER);
            }
            else {
                if (opts.use_256_color) {
                    mango__set_fg_256(mango__rgb_to_256(top.r, top.g, top.b));
                    mango__set_bg_256(mango__rgb_to_256(bot.r, bot.g, bot.b));
                } else {
                    if (top.r != last_fg_r || top.g != last_fg_g || top.b != last_fg_b) {
                        mango__set_fg_rgb(top.r, top.g, top.b);
                        last_fg_r = top.r; last_fg_g = top.g; last_fg_b = top.b;
                    }
                    if (bot.r != last_bg_r || bot.g != last_bg_g || bot.b != last_bg_b) {
                        mango__set_bg_rgb(bot.r, bot.g, bot.b);
                        last_bg_r = bot.r; last_bg_g = bot.g; last_bg_b = bot.b;
                    }
                }
                printf(MANGO_HALF_UPPER);
            }
        }
        
        mango__reset();
        printf("\n");
        last_fg_r = last_fg_g = last_fg_b = -1;
        last_bg_r = last_bg_g = last_bg_b = -1;
    }
    
    if (opts.show_info) {
        for (int p = 0; p < opts.padding; p++) printf(" ");
        printf("\x1b[90m%dx%d → %dx%d\x1b[0m\n", width, height, disp_w, disp_h / 2);
    }
    
    if (resized) free(resized);
    
    result.display_width = disp_w;
    result.display_height = disp_h / 2;
    result.success = true;
    return result;
}

mango_result_t mango_render_file(const char *path, mango_options_t opts) {
    mango_result_t result = {0};
    
    if (!path) {
        snprintf(result.error, sizeof(result.error), "No path provided");
        return result;
    }
    
    if (!mango_is_supported(path)) {
        snprintf(result.error, sizeof(result.error), "Unsupported format: %s", mango_supported_formats());
        return result;
    }
    
    int width, height, channels;
    unsigned char *data = stbi_load(path, &width, &height, &channels, 4);
    
    if (!data) {
        snprintf(result.error, sizeof(result.error), "Load failed: %s", stbi_failure_reason());
        return result;
    }
    
    result = mango_render_rgba(data, width, height, opts);
    result.original_width = width;
    result.original_height = height;
    
    stbi_image_free(data);
    return result;
}

#endif /* MANGO_IMPLEMENTATION */
