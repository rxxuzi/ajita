/*
 * render.h - Common rendering primitives for ajita
 * 
 * Provides shared rendering functions used by all format handlers.
 */

#ifndef AJITA_RENDER_H
#define AJITA_RENDER_H

#include "ajita.h"
#include "next_ui.h"

/* ========== Theme Colors ========== */

typedef struct {
    nx_rgb_t h1, h2, h3, h4, h5, h6;    /* Headers */
    nx_rgb_t text;                       /* Normal text */
    nx_rgb_t bold;                       /* Bold text */
    nx_rgb_t italic;                     /* Italic text */
    nx_rgb_t link;                       /* Link text */
    nx_rgb_t link_url;                   /* Link URL */
    nx_rgb_t code_fg, code_bg;           /* Inline code */
    nx_rgb_t code_block_fg, code_block_bg;  /* Code block */
    nx_rgb_t code_lang;                  /* Language tag */
    nx_rgb_t blockquote;                 /* Blockquote */
    nx_rgb_t list_bullet;                /* List markers */
    nx_rgb_t hr;                         /* Horizontal rule */
    nx_rgb_t table_border;               /* Table borders */
    nx_rgb_t image;                      /* Image placeholder */
    nx_rgb_t alert_note;                 /* GitHub alerts */
    nx_rgb_t alert_tip;
    nx_rgb_t alert_important;
    nx_rgb_t alert_warning;
    nx_rgb_t alert_caution;
} render_theme_t;

/* Get current theme */
const render_theme_t *render_get_theme(void);

/* ========== Basic Rendering ========== */

/* Print text with foreground color */
void render_colored(const char *text, nx_rgb_t color);

/* Print text with style and color */
void render_styled(const char *text, size_t len, int style, nx_rgb_t color);

/* ========== Document Elements ========== */

/* Render a heading (level 1-6) */
void render_heading(int level, const char *text);

/* Render a horizontal rule */
void render_hr(void);

/* Render a blockquote line */
void render_blockquote(const char *text, int depth);

/* Render a list item */
void render_list_item(const char *text, bool ordered, int number, int indent);

/* Render a code block line */
void render_code_line(const char *line);

/* Render an inline code span */
void render_inline_code(const char *code);

/* Render a link */
void render_link(const char *text, const char *url);

/* ========== Terminal Utilities ========== */

/* Get terminal width */
int render_term_width(void);

#endif /* AJITA_RENDER_H */
