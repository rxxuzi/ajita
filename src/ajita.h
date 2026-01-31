/*
 * ajita.h - Common definitions for ajita
 * 
 * Terminal document viewer with support for Markdown, HTML, and images.
 * License: Public Domain (Unlicense)
 */

#ifndef AJITA_H
#define AJITA_H

#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <string.h>

/* ========== Version ========== */

#define AJITA_VERSION "2.0.0"
#define AJITA_NAME    "ajita"

/* ========== Constants ========== */

#define AJITA_MAX_LINE    8192
#define AJITA_MAX_PATH    4096

/* ========== Result Codes ========== */

typedef enum {
    AJITA_OK = 0,
    AJITA_ERR_FILE,       /* File not found or can't open */
    AJITA_ERR_FORMAT,     /* Unsupported or invalid format */
    AJITA_ERR_MEMORY,     /* Memory allocation failed */
    AJITA_ERR_RENDER      /* Rendering error */
} ajita_result_t;

/* ========== Format Types ========== */

typedef enum {
    FORMAT_UNKNOWN = 0,
    FORMAT_MARKDOWN,
    FORMAT_HTML,
    FORMAT_IMAGE,
    FORMAT_TEXT        /* Plain text fallback */
} ajita_format_t;

/* ========== Options ========== */

typedef struct {
    int image_width;      /* Max image width (default: 60) */
    bool force_color;     /* Force color output */
    bool no_color;        /* Disable color */
    bool show_raw;        /* Show raw without rendering */
    ajita_format_t force_format;  /* Force specific format (0 = auto) */
} ajita_options_t;

/* Default options */
static inline ajita_options_t ajita_default_options(void) {
    return (ajita_options_t){
        .image_width = 60,
        .force_color = false,
        .no_color = false,
        .show_raw = false,
        .force_format = FORMAT_UNKNOWN
    };
}

/* ========== Error Handling ========== */

static inline const char *ajita_strerror(ajita_result_t err) {
    switch (err) {
        case AJITA_OK:         return "Success";
        case AJITA_ERR_FILE:   return "File error";
        case AJITA_ERR_FORMAT: return "Format error";
        case AJITA_ERR_MEMORY: return "Memory error";
        case AJITA_ERR_RENDER: return "Render error";
        default:               return "Unknown error";
    }
}

#endif /* AJITA_H */
