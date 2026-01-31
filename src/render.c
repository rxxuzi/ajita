/*
 * render.c - Common rendering primitives for ajita
 */

#include "render.h"
#include <sys/ioctl.h>
#include <unistd.h>

/* ========== Default Theme (Dracula-inspired) ========== */

static const render_theme_t default_theme = {
    /* Headers - pink gradient */
    .h1 = {255, 121, 198},
    .h2 = {255, 121, 198},
    .h3 = {255, 150, 200},
    .h4 = {255, 170, 210},
    .h5 = {255, 190, 220},
    .h6 = {255, 200, 225},
    
    /* Text */
    .text     = {248, 248, 242},
    .bold     = {255, 255, 255},
    .italic   = {200, 200, 200},
    
    /* Links */
    .link     = {139, 233, 253},
    .link_url = {98, 114, 164},
    
    /* Code */
    .code_fg       = {80, 250, 123},
    .code_bg       = {60, 63, 80},
    .code_block_fg = {248, 248, 242},
    .code_block_bg = {40, 42, 54},
    .code_lang     = {98, 114, 164},
    
    /* Blocks */
    .blockquote  = {98, 114, 164},
    .list_bullet = {255, 184, 108},
    .hr          = {68, 71, 90},
    .table_border = {68, 71, 90},
    .image       = {255, 184, 108},
    
    /* GitHub Alerts */
    .alert_note      = {88, 166, 255},
    .alert_tip       = {63, 185, 80},
    .alert_important = {168, 143, 214},
    .alert_warning   = {191, 135, 0},
    .alert_caution   = {218, 54, 51}
};

const render_theme_t *render_get_theme(void) {
    return &default_theme;
}

/* ========== Basic Rendering ========== */

void render_colored(const char *text, nx_rgb_t color) {
    nx_styled_t s = nx_fg_rgb(nx_style(text), color);
    nx_print(s);
}

void render_styled(const char *text, size_t len, int style, nx_rgb_t color) {
    char buf[AJITA_MAX_LINE];
    if (len >= AJITA_MAX_LINE) len = AJITA_MAX_LINE - 1;
    memcpy(buf, text, len);
    buf[len] = '\0';
    
    nx_styled_t s = nx_style(buf);
    
    switch (style) {
        case NX_STYLE_BOLD:      s = nx_bold(s); break;
        case NX_STYLE_ITALIC:    s = nx_italic(s); break;
        case NX_STYLE_UNDERLINE: s = nx_underline(s); break;
        case NX_STYLE_DIM:       s = nx_dim(s); break;
        default: break;
    }
    
    s = nx_fg_rgb(s, color);
    nx_print(s);
}

/* ========== Document Elements ========== */

void render_heading(int level, const char *text) {
    const render_theme_t *t = render_get_theme();
    nx_rgb_t colors[] = {t->h1, t->h2, t->h3, t->h4, t->h5, t->h6};
    
    if (level < 1) level = 1;
    if (level > 6) level = 6;
    
    nx_rgb_t color = colors[level - 1];
    
    /* Print header */
    printf("\n");
    nx_styled_t s = nx_bold(nx_fg_rgb(nx_style(text), color));
    nx_print(s);
    printf("\n");
    
    /* Underline for h1 and h2 */
    if (level <= 2) {
        int len = (int)strlen(text);
        const char *ch = (level == 1) ? "═" : "─";
        for (int i = 0; i < len && i < 60; i++) {
            render_colored(ch, color);
        }
        printf("\n");
    }
    printf("\n");
}

void render_hr(void) {
    const render_theme_t *t = render_get_theme();
    int width = render_term_width() - 4;
    if (width > 80) width = 80;
    
    printf("  ");
    for (int i = 0; i < width; i++) {
        render_colored("─", t->hr);
    }
    printf("\n\n");
}

void render_blockquote(const char *text, int depth) {
    const render_theme_t *t = render_get_theme();
    
    for (int i = 0; i < depth; i++) {
        render_colored("│ ", t->blockquote);
    }
    render_colored(text, t->blockquote);
    printf("\n");
}

void render_list_item(const char *text, bool ordered, int number, int indent) {
    const render_theme_t *t = render_get_theme();
    
    /* Indentation */
    for (int i = 0; i < indent; i++) {
        printf("  ");
    }
    
    /* Bullet or number */
    if (ordered) {
        char buf[16];
        snprintf(buf, sizeof(buf), "%d. ", number);
        render_colored(buf, t->list_bullet);
    } else {
        render_colored("• ", t->list_bullet);
    }
    
    /* Text */
    render_colored(text, t->text);
    printf("\n");
}

void render_code_line(const char *line) {
    const render_theme_t *t = render_get_theme();
    int width = render_term_width() - 8;
    if (width > 96) width = 96;
    
    printf("  ");
    printf("\x1b[48;2;%d;%d;%dm", t->code_block_bg.r, t->code_block_bg.g, t->code_block_bg.b);
    printf("\x1b[38;2;%d;%d;%dm│\x1b[0m", 98, 114, 164);
    printf("\x1b[48;2;%d;%d;%dm", t->code_block_bg.r, t->code_block_bg.g, t->code_block_bg.b);
    printf("\x1b[38;2;%d;%d;%dm", t->code_block_fg.r, t->code_block_fg.g, t->code_block_fg.b);
    printf(" %s", line);
    
    /* Pad to width */
    int len = (int)strlen(line);
    for (int i = len; i < width; i++) {
        printf(" ");
    }
    printf(" \x1b[0m\n");
}

void render_inline_code(const char *code) {
    const render_theme_t *t = render_get_theme();
    nx_styled_t s = nx_fg_rgb(nx_bg_rgb(nx_style(code), t->code_bg), t->code_fg);
    printf(" ");
    nx_print(s);
    printf(" ");
}

void render_link(const char *text, const char *url) {
    const render_theme_t *t = render_get_theme();
    
    /* OSC 8 hyperlink (clickable in modern terminals) */
    printf("\x1b]8;;%s\x1b\\", url);
    render_styled(text, strlen(text), NX_STYLE_UNDERLINE, t->link);
    printf("\x1b]8;;\x1b\\");
    
    /* Show URL in parentheses */
    render_colored(" (", t->link_url);
    render_colored(url, t->link_url);
    render_colored(")", t->link_url);
}

/* ========== Terminal Utilities ========== */

int render_term_width(void) {
    struct winsize w;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &w) == 0) {
        return w.ws_col;
    }
    return 80;  /* Default */
}
