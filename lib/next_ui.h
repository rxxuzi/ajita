/*
 * next_ui.h - Modern CLI/TUI Styling Library for C
 * 
 * A Rust-colored-like library for creating beautiful terminal output with:
 * - Chainable styling API (bold, italic, underline, etc.)
 * - Easy color application (RGB, Hex, Named colors)
 * - Box drawing and borders
 * - Progress bars, spinners, and loading indicators
 * - Tables and lists
 * - Prompt helpers (yes/no, select, input)
 * - UTF-8 support
 * 
 * Example:
 *     nx_println(nx_style("Hello World!").bold().fg_red());
 *     nx_box("Welcome", NX_BOX_ROUNDED);
 *     nx_progress(0.75, 40, NX_PROGRESS_BLOCK);
 *     nx_spinner_start("Loading...");
 * 
 * Naming: nx_ for public API, __nx_ for internal functions
 * Target: Linux (ANSI escape sequences)
 * License: CC0 Public Domain
 */

#ifndef NEXT_UI_H
#define NEXT_UI_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdbool.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <time.h>
#include <pthread.h>
#include <wchar.h>
#include <locale.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ========== Version ========== */
#define NX_VERSION_MAJOR 1
#define NX_VERSION_MINOR 0
#define NX_VERSION_PATCH 0
#define NX_VERSION_STRING "1.0.0"

/* ========== Constants ========== */
#define NX_MAX_STYLED_LEN 4096
#define NX_MAX_STYLE_STACK 16
#define NX_SPINNER_FRAMES 10

/* ========== ANSI Escape Codes ========== */
#define NX_ESC "\x1b["
#define NX_RESET NX_ESC "0m"

/* ========== Type Definitions ========== */

/* RGB Color */
typedef struct {
    uint8_t r, g, b;
} nx_rgb_t;

/* Named Colors */
typedef enum {
    NX_COLOR_DEFAULT = 0,
    NX_COLOR_BLACK,
    NX_COLOR_RED,
    NX_COLOR_GREEN,
    NX_COLOR_YELLOW,
    NX_COLOR_BLUE,
    NX_COLOR_MAGENTA,
    NX_COLOR_CYAN,
    NX_COLOR_WHITE,
    NX_COLOR_BRIGHT_BLACK,
    NX_COLOR_BRIGHT_RED,
    NX_COLOR_BRIGHT_GREEN,
    NX_COLOR_BRIGHT_YELLOW,
    NX_COLOR_BRIGHT_BLUE,
    NX_COLOR_BRIGHT_MAGENTA,
    NX_COLOR_BRIGHT_CYAN,
    NX_COLOR_BRIGHT_WHITE
} nx_color_t;

/* Text Styles (bitflags) */
typedef enum {
    NX_STYLE_NONE       = 0,
    NX_STYLE_BOLD       = 1 << 0,
    NX_STYLE_DIM        = 1 << 1,
    NX_STYLE_ITALIC     = 1 << 2,
    NX_STYLE_UNDERLINE  = 1 << 3,
    NX_STYLE_BLINK      = 1 << 4,
    NX_STYLE_REVERSE    = 1 << 5,
    NX_STYLE_HIDDEN     = 1 << 6,
    NX_STYLE_STRIKE     = 1 << 7,
    NX_STYLE_DOUBLE_UNDERLINE = 1 << 8
} nx_style_flags_t;

/* Box Styles */
typedef enum {
    NX_BOX_SIMPLE,      /* +--+ */
    NX_BOX_SINGLE,      /* ┌──┐ */
    NX_BOX_DOUBLE,      /* ╔══╗ */
    NX_BOX_ROUNDED,     /* ╭──╮ */
    NX_BOX_HEAVY,       /* ┏━━┓ */
    NX_BOX_ASCII        /* ASCII only */
} nx_box_style_t;

/* Progress Bar Styles */
typedef enum {
    NX_PROGRESS_BLOCK,      /* ████░░░░ */
    NX_PROGRESS_ARROW,      /* ===>    */
    NX_PROGRESS_DOT,        /* ●●●○○○ */
    NX_PROGRESS_BAR,        /* |███   | */
    NX_PROGRESS_BRAILLE     /* ⣿⣿⣿⡀ */
} nx_progress_style_t;

/* Spinner Styles */
typedef enum {
    NX_SPINNER_DOTS,        /* ⠋⠙⠹⠸⠼⠴⠦⠧⠇⠏ */
    NX_SPINNER_LINE,        /* -\|/ */
    NX_SPINNER_CIRCLE,      /* ◐◓◑◒ */
    NX_SPINNER_ARROW,       /* ←↖↑↗→↘↓↙ */
    NX_SPINNER_BOUNCE,      /* ⠁⠂⠄⠂ */
    NX_SPINNER_GROW         /* .oO@* */
} nx_spinner_style_t;

/* Styled String Builder */
typedef struct nx_styled {
    char text[NX_MAX_STYLED_LEN];
    nx_style_flags_t styles;
    bool has_fg;
    bool has_bg;
    bool fg_is_rgb;
    bool bg_is_rgb;
    union {
        nx_color_t named;
        nx_rgb_t rgb;
    } fg;
    union {
        nx_color_t named;
        nx_rgb_t rgb;
    } bg;
} nx_styled_t;

/* Box Drawing Characters */
typedef struct {
    const char *tl, *tr, *bl, *br;  /* corners */
    const char *h, *v;               /* horizontal, vertical */
    const char *ml, *mr, *mt, *mb;   /* middle connectors */
    const char *mc;                  /* cross */
} nx_box_chars_t;

/* Spinner State */
typedef struct {
    bool running;
    pthread_t thread;
    pthread_mutex_t mutex;
    char message[256];
    nx_spinner_style_t style;
    int frame;
} nx_spinner_t;

/* Terminal Size */
typedef struct {
    int width;
    int height;
} nx_term_size_t;

/* ========== Internal State ========== */

static struct {
    bool initialized;
    bool colors_enabled;
    bool unicode_enabled;
    nx_spinner_t spinner;
} __nx_state = {
    .initialized = false,
    .colors_enabled = true,
    .unicode_enabled = true
};

/* ========== Box Characters ========== */

static const nx_box_chars_t __nx_box_chars[] = {
    [NX_BOX_SIMPLE]  = {"+", "+", "+", "+", "-", "|", "+", "+", "+", "+", "+"},
    [NX_BOX_SINGLE]  = {"┌", "┐", "└", "┘", "─", "│", "├", "┤", "┬", "┴", "┼"},
    [NX_BOX_DOUBLE]  = {"╔", "╗", "╚", "╝", "═", "║", "╠", "╣", "╦", "╩", "╬"},
    [NX_BOX_ROUNDED] = {"╭", "╮", "╰", "╯", "─", "│", "├", "┤", "┬", "┴", "┼"},
    [NX_BOX_HEAVY]   = {"┏", "┓", "┗", "┛", "━", "┃", "┣", "┫", "┳", "┻", "╋"},
    [NX_BOX_ASCII]   = {"+", "+", "+", "+", "-", "|", "+", "+", "+", "+", "+"}
};

/* ========== Spinner Frames ========== */

static const char *__nx_spinner_frames[][NX_SPINNER_FRAMES] = {
    [NX_SPINNER_DOTS]   = {"⠋", "⠙", "⠹", "⠸", "⠼", "⠴", "⠦", "⠧", "⠇", "⠏"},
    [NX_SPINNER_LINE]   = {"-", "\\", "|", "/", "-", "\\", "|", "/", "-", "\\"},
    [NX_SPINNER_CIRCLE] = {"◐", "◓", "◑", "◒", "◐", "◓", "◑", "◒", "◐", "◓"},
    [NX_SPINNER_ARROW]  = {"←", "↖", "↑", "↗", "→", "↘", "↓", "↙", "←", "↖"},
    [NX_SPINNER_BOUNCE] = {"⠁", "⠂", "⠄", "⠂", "⠁", "⠂", "⠄", "⠂", "⠁", "⠂"},
    [NX_SPINNER_GROW]   = {".", "o", "O", "@", "*", "@", "O", "o", ".", " "}
};

/* ========== Internal Utility Functions ========== */

static inline int __nx_clamp(int v, int min, int max) {
    return v < min ? min : (v > max ? max : v);
}

static inline float __nx_clampf(float v, float min, float max) {
    return v < min ? min : (v > max ? max : v);
}

/* Get color ANSI code */
static int __nx_color_code(nx_color_t color, bool is_bg) {
    int base = is_bg ? 40 : 30;
    switch (color) {
        case NX_COLOR_BLACK:   return base + 0;
        case NX_COLOR_RED:     return base + 1;
        case NX_COLOR_GREEN:   return base + 2;
        case NX_COLOR_YELLOW:  return base + 3;
        case NX_COLOR_BLUE:    return base + 4;
        case NX_COLOR_MAGENTA: return base + 5;
        case NX_COLOR_CYAN:    return base + 6;
        case NX_COLOR_WHITE:   return base + 7;
        case NX_COLOR_BRIGHT_BLACK:   return base + 60;
        case NX_COLOR_BRIGHT_RED:     return base + 61;
        case NX_COLOR_BRIGHT_GREEN:   return base + 62;
        case NX_COLOR_BRIGHT_YELLOW:  return base + 63;
        case NX_COLOR_BRIGHT_BLUE:    return base + 64;
        case NX_COLOR_BRIGHT_MAGENTA: return base + 65;
        case NX_COLOR_BRIGHT_CYAN:    return base + 66;
        case NX_COLOR_BRIGHT_WHITE:   return base + 67;
        default: return is_bg ? 49 : 39;
    }
}

/* Convert hex string to RGB */
static nx_rgb_t __nx_hex_to_rgb(const char *hex) {
    nx_rgb_t color = {0, 0, 0};
    if (hex[0] == '#') hex++;
    unsigned int val;
    if (sscanf(hex, "%x", &val) == 1) {
        color.r = (val >> 16) & 0xFF;
        color.g = (val >> 8) & 0xFF;
        color.b = val & 0xFF;
    }
    return color;
}

/* Get string display width (handles UTF-8) */
static size_t __nx_display_width(const char *str) {
    if (!str) return 0;
    size_t width = 0;
    while (*str) {
        if ((*str & 0xC0) != 0x80) {  /* Not a continuation byte */
            width++;
        }
        str++;
    }
    return width;
}

/* ========== Initialization ========== */

__attribute__((constructor))
static void __nx_auto_init(void) {
    if (!__nx_state.initialized) {
        setlocale(LC_ALL, "");
        
        /* Check color support */
        const char *term = getenv("TERM");
        const char *no_color = getenv("NO_COLOR");
        
        if (no_color && strlen(no_color) > 0) {
            __nx_state.colors_enabled = false;
        } else if (term && strstr(term, "dumb")) {
            __nx_state.colors_enabled = false;
        }
        
        /* Check if stdout is a TTY */
        if (!isatty(STDOUT_FILENO)) {
            __nx_state.colors_enabled = false;
        }
        
        pthread_mutex_init(&__nx_state.spinner.mutex, NULL);
        __nx_state.initialized = true;
    }
}

__attribute__((destructor))
static void __nx_cleanup(void) {
    if (__nx_state.spinner.running) {
        __nx_state.spinner.running = false;
        pthread_join(__nx_state.spinner.thread, NULL);
    }
    pthread_mutex_destroy(&__nx_state.spinner.mutex);
}

/* ========== Configuration ========== */

static inline void nx_enable_colors(bool enable) {
    __nx_state.colors_enabled = enable;
}

static inline void nx_enable_unicode(bool enable) {
    __nx_state.unicode_enabled = enable;
}

static inline bool nx_colors_enabled(void) {
    return __nx_state.colors_enabled;
}

/* ========== Terminal Utilities ========== */

static inline nx_term_size_t nx_term_size(void) {
    struct winsize w;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &w) == 0) {
        return (nx_term_size_t){w.ws_col, w.ws_row};
    }
    return (nx_term_size_t){80, 24};  /* Default fallback */
}

static inline void nx_clear(void) {
    printf("\x1b[2J\x1b[H");
    fflush(stdout);
}

static inline void nx_clear_line(void) {
    printf("\x1b[2K\r");
    fflush(stdout);
}

static inline void nx_cursor_hide(void) {
    printf("\x1b[?25l");
    fflush(stdout);
}

static inline void nx_cursor_show(void) {
    printf("\x1b[?25h");
    fflush(stdout);
}

static inline void nx_cursor_move(int x, int y) {
    printf("\x1b[%d;%dH", y + 1, x + 1);
    fflush(stdout);
}

static inline void nx_cursor_up(int n) {
    printf("\x1b[%dA", n);
    fflush(stdout);
}

static inline void nx_cursor_down(int n) {
    printf("\x1b[%dB", n);
    fflush(stdout);
}

/* ========== Color Constructors ========== */

#define NX_RGB(r, g, b) ((nx_rgb_t){(r), (g), (b)})

static inline nx_rgb_t nx_hex(const char *hex) {
    return __nx_hex_to_rgb(hex);
}

/* Predefined Colors */
#define NX_BLACK   NX_RGB(0, 0, 0)
#define NX_RED     NX_RGB(255, 0, 0)
#define NX_GREEN   NX_RGB(0, 255, 0)
#define NX_YELLOW  NX_RGB(255, 255, 0)
#define NX_BLUE    NX_RGB(0, 0, 255)
#define NX_MAGENTA NX_RGB(255, 0, 255)
#define NX_CYAN    NX_RGB(0, 255, 255)
#define NX_WHITE   NX_RGB(255, 255, 255)

/* ========== Styled String API (Rust-like chainable) ========== */

static inline nx_styled_t nx_style(const char *text) {
    nx_styled_t s = {0};
    if (text) {
        strncpy(s.text, text, NX_MAX_STYLED_LEN - 1);
    }
    return s;
}

/* Style Methods (return modified copy for chaining) */
#define __NX_STYLE_METHOD(name, flag) \
    static inline nx_styled_t nx_##name(nx_styled_t s) { \
        s.styles |= flag; \
        return s; \
    }

__NX_STYLE_METHOD(bold, NX_STYLE_BOLD)
__NX_STYLE_METHOD(dim, NX_STYLE_DIM)
__NX_STYLE_METHOD(italic, NX_STYLE_ITALIC)
__NX_STYLE_METHOD(underline, NX_STYLE_UNDERLINE)
__NX_STYLE_METHOD(blink, NX_STYLE_BLINK)
__NX_STYLE_METHOD(reverse, NX_STYLE_REVERSE)
__NX_STYLE_METHOD(hidden, NX_STYLE_HIDDEN)
__NX_STYLE_METHOD(strike, NX_STYLE_STRIKE)

#undef __NX_STYLE_METHOD

/* Foreground Color Methods */
static inline nx_styled_t nx_fg(nx_styled_t s, nx_color_t color) {
    s.has_fg = true;
    s.fg_is_rgb = false;
    s.fg.named = color;
    return s;
}

static inline nx_styled_t nx_fg_rgb(nx_styled_t s, nx_rgb_t color) {
    s.has_fg = true;
    s.fg_is_rgb = true;
    s.fg.rgb = color;
    return s;
}

static inline nx_styled_t nx_fg_hex(nx_styled_t s, const char *hex) {
    return nx_fg_rgb(s, nx_hex(hex));
}

/* Convenient foreground color shortcuts */
#define __NX_FG_METHOD(name, color) \
    static inline nx_styled_t nx_fg_##name(nx_styled_t s) { \
        return nx_fg(s, NX_COLOR_##color); \
    }

__NX_FG_METHOD(black, BLACK)
__NX_FG_METHOD(red, RED)
__NX_FG_METHOD(green, GREEN)
__NX_FG_METHOD(yellow, YELLOW)
__NX_FG_METHOD(blue, BLUE)
__NX_FG_METHOD(magenta, MAGENTA)
__NX_FG_METHOD(cyan, CYAN)
__NX_FG_METHOD(white, WHITE)

#undef __NX_FG_METHOD

/* Background Color Methods */
static inline nx_styled_t nx_bg(nx_styled_t s, nx_color_t color) {
    s.has_bg = true;
    s.bg_is_rgb = false;
    s.bg.named = color;
    return s;
}

static inline nx_styled_t nx_bg_rgb(nx_styled_t s, nx_rgb_t color) {
    s.has_bg = true;
    s.bg_is_rgb = true;
    s.bg.rgb = color;
    return s;
}

static inline nx_styled_t nx_bg_hex(nx_styled_t s, const char *hex) {
    return nx_bg_rgb(s, nx_hex(hex));
}

/* Convenient background color shortcuts */
#define __NX_BG_METHOD(name, color) \
    static inline nx_styled_t nx_bg_##name(nx_styled_t s) { \
        return nx_bg(s, NX_COLOR_##color); \
    }

__NX_BG_METHOD(black, BLACK)
__NX_BG_METHOD(red, RED)
__NX_BG_METHOD(green, GREEN)
__NX_BG_METHOD(yellow, YELLOW)
__NX_BG_METHOD(blue, BLUE)
__NX_BG_METHOD(magenta, MAGENTA)
__NX_BG_METHOD(cyan, CYAN)
__NX_BG_METHOD(white, WHITE)

#undef __NX_BG_METHOD

/* ========== Styled String Rendering ========== */

static void __nx_write_styles(FILE *f, nx_styled_t *s) {
    if (!__nx_state.colors_enabled) return;
    
    /* Reset first */
    fprintf(f, NX_ESC "0");
    
    /* Apply text styles */
    if (s->styles & NX_STYLE_BOLD)      fprintf(f, ";1");
    if (s->styles & NX_STYLE_DIM)       fprintf(f, ";2");
    if (s->styles & NX_STYLE_ITALIC)    fprintf(f, ";3");
    if (s->styles & NX_STYLE_UNDERLINE) fprintf(f, ";4");
    if (s->styles & NX_STYLE_BLINK)     fprintf(f, ";5");
    if (s->styles & NX_STYLE_REVERSE)   fprintf(f, ";7");
    if (s->styles & NX_STYLE_HIDDEN)    fprintf(f, ";8");
    if (s->styles & NX_STYLE_STRIKE)    fprintf(f, ";9");
    
    /* Apply foreground */
    if (s->has_fg) {
        if (s->fg_is_rgb) {
            fprintf(f, ";38;2;%d;%d;%d", s->fg.rgb.r, s->fg.rgb.g, s->fg.rgb.b);
        } else {
            fprintf(f, ";%d", __nx_color_code(s->fg.named, false));
        }
    }
    
    /* Apply background */
    if (s->has_bg) {
        if (s->bg_is_rgb) {
            fprintf(f, ";48;2;%d;%d;%d", s->bg.rgb.r, s->bg.rgb.g, s->bg.rgb.b);
        } else {
            fprintf(f, ";%d", __nx_color_code(s->bg.named, true));
        }
    }
    
    fprintf(f, "m");
}

/* Print styled string */
static inline void nx_print(nx_styled_t s) {
    __nx_write_styles(stdout, &s);
    printf("%s", s.text);
    if (__nx_state.colors_enabled) {
        printf(NX_RESET);
    }
}

static inline void nx_println(nx_styled_t s) {
    nx_print(s);
    printf("\n");
}

/* fprintf variant */
static inline void nx_fprint(FILE *f, nx_styled_t s) {
    __nx_write_styles(f, &s);
    fprintf(f, "%s", s.text);
    if (__nx_state.colors_enabled) {
        fprintf(f, NX_RESET);
    }
}

/* Get styled string as allocated buffer (caller must free) */
static char *nx_styled_to_str(nx_styled_t s) {
    char *buf = malloc(NX_MAX_STYLED_LEN);
    if (!buf) return NULL;
    
    char *p = buf;
    
    if (__nx_state.colors_enabled) {
        p += sprintf(p, NX_ESC "0");
        if (s.styles & NX_STYLE_BOLD)      p += sprintf(p, ";1");
        if (s.styles & NX_STYLE_DIM)       p += sprintf(p, ";2");
        if (s.styles & NX_STYLE_ITALIC)    p += sprintf(p, ";3");
        if (s.styles & NX_STYLE_UNDERLINE) p += sprintf(p, ";4");
        if (s.styles & NX_STYLE_BLINK)     p += sprintf(p, ";5");
        if (s.styles & NX_STYLE_REVERSE)   p += sprintf(p, ";7");
        if (s.styles & NX_STYLE_HIDDEN)    p += sprintf(p, ";8");
        if (s.styles & NX_STYLE_STRIKE)    p += sprintf(p, ";9");
        
        if (s.has_fg) {
            if (s.fg_is_rgb) {
                p += sprintf(p, ";38;2;%d;%d;%d", s.fg.rgb.r, s.fg.rgb.g, s.fg.rgb.b);
            } else {
                p += sprintf(p, ";%d", __nx_color_code(s.fg.named, false));
            }
        }
        if (s.has_bg) {
            if (s.bg_is_rgb) {
                p += sprintf(p, ";48;2;%d;%d;%d", s.bg.rgb.r, s.bg.rgb.g, s.bg.rgb.b);
            } else {
                p += sprintf(p, ";%d", __nx_color_code(s.bg.named, true));
            }
        }
        p += sprintf(p, "m");
    }
    
    p += sprintf(p, "%s", s.text);
    
    if (__nx_state.colors_enabled) {
        sprintf(p, NX_RESET);
    }
    
    return buf;
}

/* ========== Quick Styling Macros ========== */

/* One-liner styled print */
#define nx_red(text)     nx_println(nx_fg_red(nx_style(text)))
#define nx_green(text)   nx_println(nx_fg_green(nx_style(text)))
#define nx_yellow(text)  nx_println(nx_fg_yellow(nx_style(text)))
#define nx_blue(text)    nx_println(nx_fg_blue(nx_style(text)))
#define nx_magenta(text) nx_println(nx_fg_magenta(nx_style(text)))
#define nx_cyan(text)    nx_println(nx_fg_cyan(nx_style(text)))

/* Status messages */
#define nx_success(text) nx_println(nx_bold(nx_fg_green(nx_style("✓ " text))))
#define nx_error(text)   nx_println(nx_bold(nx_fg_red(nx_style("✗ " text))))
#define nx_warn(text)    nx_println(nx_bold(nx_fg_yellow(nx_style("⚠ " text))))
#define nx_info(text)    nx_println(nx_bold(nx_fg_blue(nx_style("ℹ " text))))

/* ========== Box Drawing ========== */

static void nx_box(const char *content, nx_box_style_t style) {
    const nx_box_chars_t *bc = &__nx_box_chars[
        __nx_state.unicode_enabled ? style : NX_BOX_ASCII
    ];
    
    size_t content_width = __nx_display_width(content);
    int padding = 2;
    int total_width = content_width + padding * 2;
    
    /* Top border */
    printf("%s", bc->tl);
    for (int i = 0; i < total_width; i++) printf("%s", bc->h);
    printf("%s\n", bc->tr);
    
    /* Content */
    printf("%s", bc->v);
    for (int i = 0; i < padding; i++) printf(" ");
    printf("%s", content);
    for (int i = 0; i < padding; i++) printf(" ");
    printf("%s\n", bc->v);
    
    /* Bottom border */
    printf("%s", bc->bl);
    for (int i = 0; i < total_width; i++) printf("%s", bc->h);
    printf("%s\n", bc->br);
}

static void nx_box_styled(nx_styled_t content, nx_box_style_t style, nx_rgb_t border_color) {
    const nx_box_chars_t *bc = &__nx_box_chars[
        __nx_state.unicode_enabled ? style : NX_BOX_ASCII
    ];
    
    size_t content_width = __nx_display_width(content.text);
    int padding = 2;
    int total_width = content_width + padding * 2;
    
    nx_styled_t border = nx_fg_rgb(nx_style(""), border_color);
    
    /* Top border */
    __nx_write_styles(stdout, &border);
    printf("%s", bc->tl);
    for (int i = 0; i < total_width; i++) printf("%s", bc->h);
    printf("%s" NX_RESET "\n", bc->tr);
    
    /* Content */
    __nx_write_styles(stdout, &border);
    printf("%s" NX_RESET, bc->v);
    for (int i = 0; i < padding; i++) printf(" ");
    nx_print(content);
    for (int i = 0; i < padding; i++) printf(" ");
    __nx_write_styles(stdout, &border);
    printf("%s" NX_RESET "\n", bc->v);
    
    /* Bottom border */
    __nx_write_styles(stdout, &border);
    printf("%s", bc->bl);
    for (int i = 0; i < total_width; i++) printf("%s", bc->h);
    printf("%s" NX_RESET "\n", bc->br);
}

/* Multi-line box */
static void nx_box_lines(const char **lines, size_t count, nx_box_style_t style) {
    const nx_box_chars_t *bc = &__nx_box_chars[
        __nx_state.unicode_enabled ? style : NX_BOX_ASCII
    ];
    
    /* Find max width */
    size_t max_width = 0;
    for (size_t i = 0; i < count; i++) {
        size_t w = __nx_display_width(lines[i]);
        if (w > max_width) max_width = w;
    }
    
    int padding = 2;
    int total_width = max_width + padding * 2;
    
    /* Top border */
    printf("%s", bc->tl);
    for (int i = 0; i < total_width; i++) printf("%s", bc->h);
    printf("%s\n", bc->tr);
    
    /* Content lines */
    for (size_t i = 0; i < count; i++) {
        size_t line_width = __nx_display_width(lines[i]);
        printf("%s", bc->v);
        for (int j = 0; j < padding; j++) printf(" ");
        printf("%s", lines[i]);
        for (size_t j = line_width; j < max_width + padding; j++) printf(" ");
        printf("%s\n", bc->v);
    }
    
    /* Bottom border */
    printf("%s", bc->bl);
    for (int i = 0; i < total_width; i++) printf("%s", bc->h);
    printf("%s\n", bc->br);
}

/* ========== Progress Bar ========== */

static void nx_progress(float value, int width, nx_progress_style_t style) {
    value = __nx_clampf(value, 0.0f, 1.0f);
    int filled = (int)(value * width);
    
    switch (style) {
        case NX_PROGRESS_BLOCK: {
            const char *full = __nx_state.unicode_enabled ? "█" : "#";
            const char *empty = __nx_state.unicode_enabled ? "░" : "-";
            
            printf("\r[");
            for (int i = 0; i < width; i++) {
                if (i < filled) {
                    nx_print(nx_fg_green(nx_style(full)));
                } else {
                    printf("%s", empty);
                }
            }
            printf("] %3d%%", (int)(value * 100));
            break;
        }
        case NX_PROGRESS_ARROW: {
            printf("\r[");
            for (int i = 0; i < width; i++) {
                if (i < filled - 1) printf("=");
                else if (i == filled - 1) printf(">");
                else printf(" ");
            }
            printf("] %3d%%", (int)(value * 100));
            break;
        }
        case NX_PROGRESS_DOT: {
            const char *full = __nx_state.unicode_enabled ? "●" : "o";
            const char *empty = __nx_state.unicode_enabled ? "○" : ".";
            
            for (int i = 0; i < width; i++) {
                printf("%s", i < filled ? full : empty);
            }
            printf(" %3d%%", (int)(value * 100));
            break;
        }
        case NX_PROGRESS_BAR: {
            const char *full = __nx_state.unicode_enabled ? "━" : "=";
            const char *empty = " ";
            
            printf("\r│");
            for (int i = 0; i < width; i++) {
                printf("%s", i < filled ? full : empty);
            }
            printf("│ %3d%%", (int)(value * 100));
            break;
        }
        case NX_PROGRESS_BRAILLE: {
            const char *chars[] = {"⠀", "⡀", "⡄", "⡆", "⡇", "⣇", "⣧", "⣷", "⣿"};
            int chars_count = 9;
            
            for (int i = 0; i < width; i++) {
                float local_progress = (value * width) - i;
                int idx = (int)(__nx_clampf(local_progress, 0.0f, 1.0f) * (chars_count - 1));
                printf("%s", chars[idx]);
            }
            printf(" %3d%%", (int)(value * 100));
            break;
        }
    }
    
    fflush(stdout);
}

/* Progress bar with color gradient */
static void nx_progress_colored(float value, int width) {
    value = __nx_clampf(value, 0.0f, 1.0f);
    int filled = (int)(value * width);
    
    printf("\r[");
    for (int i = 0; i < width; i++) {
        if (i < filled) {
            /* Gradient from red to yellow to green */
            float t = (float)i / width;
            nx_rgb_t color;
            if (t < 0.5f) {
                color = NX_RGB(255, (int)(255 * t * 2), 0);
            } else {
                color = NX_RGB((int)(255 * (1 - t) * 2), 255, 0);
            }
            nx_print(nx_fg_rgb(nx_style("█"), color));
        } else {
            printf("░");
        }
    }
    printf("] %3d%%", (int)(value * 100));
    fflush(stdout);
}

/* ========== Spinner ========== */

static void *__nx_spinner_thread(void *arg) {
    (void)arg;
    
    while (__nx_state.spinner.running) {
        pthread_mutex_lock(&__nx_state.spinner.mutex);
        
        const char *frame = __nx_spinner_frames[__nx_state.spinner.style]
                           [__nx_state.spinner.frame % NX_SPINNER_FRAMES];
        
        printf("\r%s %s", frame, __nx_state.spinner.message);
        fflush(stdout);
        
        __nx_state.spinner.frame++;
        pthread_mutex_unlock(&__nx_state.spinner.mutex);
        
        usleep(80000);  /* 80ms */
    }
    
    return NULL;
}

static void nx_spinner_start_style(const char *message, nx_spinner_style_t style) {
    if (__nx_state.spinner.running) return;
    
    nx_cursor_hide();
    
    pthread_mutex_lock(&__nx_state.spinner.mutex);
    strncpy(__nx_state.spinner.message, message, 255);
    __nx_state.spinner.style = style;
    __nx_state.spinner.frame = 0;
    __nx_state.spinner.running = true;
    pthread_mutex_unlock(&__nx_state.spinner.mutex);
    
    pthread_create(&__nx_state.spinner.thread, NULL, __nx_spinner_thread, NULL);
}

static void nx_spinner_start(const char *message) {
    nx_spinner_start_style(message, NX_SPINNER_DOTS);
}

static void nx_spinner_update(const char *message) {
    pthread_mutex_lock(&__nx_state.spinner.mutex);
    strncpy(__nx_state.spinner.message, message, 255);
    pthread_mutex_unlock(&__nx_state.spinner.mutex);
}

static void nx_spinner_stop(void) {
    if (!__nx_state.spinner.running) return;
    
    __nx_state.spinner.running = false;
    pthread_join(__nx_state.spinner.thread, NULL);
    
    nx_clear_line();
    nx_cursor_show();
}

static void nx_spinner_success(const char *message) {
    nx_spinner_stop();
    nx_print(nx_bold(nx_fg_green(nx_style("✓ "))));
    nx_println(nx_bold(nx_fg_green(nx_style(message))));
}

static void nx_spinner_error(const char *message) {
    nx_spinner_stop();
    nx_print(nx_bold(nx_fg_red(nx_style("✗ "))));
    nx_println(nx_bold(nx_fg_red(nx_style(message))));
}

/* ========== Table Rendering ========== */

typedef struct {
    const char **headers;
    size_t col_count;
    const char ***rows;
    size_t row_count;
    size_t *col_widths;
    nx_box_style_t style;
} nx_table_t;

static nx_table_t nx_table_create(const char **headers, size_t col_count) {
    nx_table_t table = {0};
    table.headers = headers;
    table.col_count = col_count;
    table.col_widths = calloc(col_count, sizeof(size_t));
    table.style = NX_BOX_SINGLE;
    
    /* Calculate initial column widths from headers */
    for (size_t i = 0; i < col_count; i++) {
        table.col_widths[i] = __nx_display_width(headers[i]);
    }
    
    return table;
}

static void nx_table_add_row(nx_table_t *table, const char **row) {
    table->rows = realloc(table->rows, (table->row_count + 1) * sizeof(char**));
    table->rows[table->row_count] = row;
    
    /* Update column widths */
    for (size_t i = 0; i < table->col_count; i++) {
        size_t w = __nx_display_width(row[i]);
        if (w > table->col_widths[i]) {
            table->col_widths[i] = w;
        }
    }
    
    table->row_count++;
}

static void nx_table_print(nx_table_t *table) {
    const nx_box_chars_t *bc = &__nx_box_chars[
        __nx_state.unicode_enabled ? table->style : NX_BOX_ASCII
    ];
    
    /* Calculate total width */
    size_t total_width = 1;  /* Left border */
    for (size_t i = 0; i < table->col_count; i++) {
        total_width += table->col_widths[i] + 3;  /* padding + separator */
    }
    
    /* Top border */
    printf("%s", bc->tl);
    for (size_t i = 0; i < table->col_count; i++) {
        for (size_t j = 0; j < table->col_widths[i] + 2; j++) {
            printf("%s", bc->h);
        }
        printf("%s", i < table->col_count - 1 ? bc->mt : bc->tr);
    }
    printf("\n");
    
    /* Headers */
    printf("%s", bc->v);
    for (size_t i = 0; i < table->col_count; i++) {
        printf(" ");
        nx_print(nx_bold(nx_style(table->headers[i])));
        size_t pad = table->col_widths[i] - __nx_display_width(table->headers[i]);
        for (size_t j = 0; j < pad + 1; j++) printf(" ");
        printf("%s", bc->v);
    }
    printf("\n");
    
    /* Header separator */
    printf("%s", bc->ml);
    for (size_t i = 0; i < table->col_count; i++) {
        for (size_t j = 0; j < table->col_widths[i] + 2; j++) {
            printf("%s", bc->h);
        }
        printf("%s", i < table->col_count - 1 ? bc->mc : bc->mr);
    }
    printf("\n");
    
    /* Rows */
    for (size_t r = 0; r < table->row_count; r++) {
        printf("%s", bc->v);
        for (size_t c = 0; c < table->col_count; c++) {
            printf(" %s", table->rows[r][c]);
            size_t pad = table->col_widths[c] - __nx_display_width(table->rows[r][c]);
            for (size_t j = 0; j < pad + 1; j++) printf(" ");
            printf("%s", bc->v);
        }
        printf("\n");
    }
    
    /* Bottom border */
    printf("%s", bc->bl);
    for (size_t i = 0; i < table->col_count; i++) {
        for (size_t j = 0; j < table->col_widths[i] + 2; j++) {
            printf("%s", bc->h);
        }
        printf("%s", i < table->col_count - 1 ? bc->mb : bc->br);
    }
    printf("\n");
}

static void nx_table_destroy(nx_table_t *table) {
    free(table->col_widths);
    free(table->rows);
}

/* ========== Prompt Helpers ========== */

static bool nx_confirm(const char *question) {
    nx_print(nx_bold(nx_fg_cyan(nx_style(question))));
    printf(" [y/N]: ");
    fflush(stdout);
    
    char buf[16];
    if (fgets(buf, sizeof(buf), stdin)) {
        return buf[0] == 'y' || buf[0] == 'Y';
    }
    return false;
}

static char *nx_input(const char *prompt) {
    nx_print(nx_bold(nx_fg_cyan(nx_style(prompt))));
    printf(": ");
    fflush(stdout);
    
    char *line = NULL;
    size_t len = 0;
    
    if (getline(&line, &len, stdin) > 0) {
        /* Remove trailing newline */
        size_t l = strlen(line);
        if (l > 0 && line[l - 1] == '\n') {
            line[l - 1] = '\0';
        }
        return line;
    }
    
    free(line);
    return NULL;
}

static int nx_select(const char *prompt, const char **options, size_t count) {
    nx_println(nx_bold(nx_fg_cyan(nx_style(prompt))));
    
    for (size_t i = 0; i < count; i++) {
        printf("  ");
        nx_print(nx_fg_yellow(nx_style("[")));
        printf("%zu", i + 1);
        nx_print(nx_fg_yellow(nx_style("]")));
        printf(" %s\n", options[i]);
    }
    
    printf("Choice: ");
    fflush(stdout);
    
    int choice = 0;
    if (scanf("%d", &choice) == 1) {
        if (choice >= 1 && choice <= (int)count) {
            return choice - 1;
        }
    }
    
    return -1;
}

/* ========== Gradient Text ========== */

static void nx_gradient(const char *text, nx_rgb_t from, nx_rgb_t to) {
    size_t len = strlen(text);
    if (len == 0) return;
    
    for (size_t i = 0; i < len; i++) {
        float t = (float)i / (len - 1);
        nx_rgb_t color = {
            (uint8_t)(from.r + (to.r - from.r) * t),
            (uint8_t)(from.g + (to.g - from.g) * t),
            (uint8_t)(from.b + (to.b - from.b) * t)
        };
        
        char c[2] = {text[i], '\0'};
        nx_print(nx_fg_rgb(nx_style(c), color));
    }
}

static void nx_rainbow(const char *text) {
    nx_rgb_t colors[] = {
        NX_RGB(255, 0, 0),     /* Red */
        NX_RGB(255, 127, 0),   /* Orange */
        NX_RGB(255, 255, 0),   /* Yellow */
        NX_RGB(0, 255, 0),     /* Green */
        NX_RGB(0, 0, 255),     /* Blue */
        NX_RGB(75, 0, 130),    /* Indigo */
        NX_RGB(148, 0, 211)    /* Violet */
    };
    size_t color_count = sizeof(colors) / sizeof(colors[0]);
    
    size_t len = strlen(text);
    for (size_t i = 0; i < len; i++) {
        float t = (float)i / len * (color_count - 1);
        int idx = (int)t;
        float f = t - idx;
        
        if (idx >= (int)color_count - 1) {
            idx = color_count - 2;
            f = 1.0f;
        }
        
        nx_rgb_t color = {
            (uint8_t)(colors[idx].r + (colors[idx + 1].r - colors[idx].r) * f),
            (uint8_t)(colors[idx].g + (colors[idx + 1].g - colors[idx].g) * f),
            (uint8_t)(colors[idx].b + (colors[idx + 1].b - colors[idx].b) * f)
        };
        
        char c[2] = {text[i], '\0'};
        nx_print(nx_fg_rgb(nx_style(c), color));
    }
}

/* ========== Decorative Lines ========== */

static void nx_hr(void) {
    nx_term_size_t size = nx_term_size();
    const char *line = __nx_state.unicode_enabled ? "─" : "-";
    for (int i = 0; i < size.width; i++) {
        printf("%s", line);
    }
    printf("\n");
}

static void nx_hr_styled(nx_rgb_t color) {
    nx_term_size_t size = nx_term_size();
    const char *line = __nx_state.unicode_enabled ? "─" : "-";
    
    nx_styled_t s = nx_fg_rgb(nx_style(line), color);
    for (int i = 0; i < size.width; i++) {
        nx_print(s);
    }
    printf("\n");
}

static void nx_title(const char *text) {
    nx_term_size_t size = nx_term_size();
    size_t text_len = __nx_display_width(text);
    int padding = (size.width - text_len - 4) / 2;
    
    const char *line = __nx_state.unicode_enabled ? "─" : "-";
    
    for (int i = 0; i < padding; i++) printf("%s", line);
    printf("┤ ");
    nx_print(nx_bold(nx_style(text)));
    printf(" ├");
    for (int i = 0; i < padding; i++) printf("%s", line);
    printf("\n");
}

/* ========== Badge/Tag ========== */

static void nx_badge(const char *text, nx_rgb_t bg_color) {
    nx_print(nx_bg_rgb(nx_fg_rgb(nx_bold(nx_style(text)), NX_WHITE), bg_color));
}

static void nx_tag(const char *label, const char *value) {
    nx_print(nx_bg(nx_fg_white(nx_bold(nx_style(label))), NX_COLOR_BLUE));
    printf(" ");
    nx_print(nx_fg_white(nx_style(value)));
}

/* ========== List Rendering ========== */

static void nx_list_bullet(const char **items, size_t count) {
    const char *bullet = __nx_state.unicode_enabled ? "•" : "*";
    for (size_t i = 0; i < count; i++) {
        printf("  ");
        nx_print(nx_fg_cyan(nx_style(bullet)));
        printf(" %s\n", items[i]);
    }
}

static void nx_list_numbered(const char **items, size_t count) {
    for (size_t i = 0; i < count; i++) {
        nx_print(nx_fg_yellow(nx_dim(nx_style(""))));
        printf("%2zu. ", i + 1);
        printf(NX_RESET "%s\n", items[i]);
    }
}

static void nx_list_checkbox(const char **items, const bool *checked, size_t count) {
    const char *box_checked = __nx_state.unicode_enabled ? "[✓]" : "[x]";
    const char *box_empty = "[ ]";
    
    for (size_t i = 0; i < count; i++) {
        printf("  ");
        if (checked[i]) {
            nx_print(nx_fg_green(nx_style(box_checked)));
        } else {
            printf("%s", box_empty);
        }
        printf(" %s\n", items[i]);
    }
}

#ifdef __cplusplus
}
#endif

#endif /* NEXT_UI_H */
