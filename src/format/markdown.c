/*
 * markdown.c - Markdown rendering for ajita
 * 
 * Supports GitHub Flavored Markdown (GFM):
 *   - Headers (#, ##, ###, etc.)
 *   - Bold, Italic, Strikethrough
 *   - Code blocks with language
 *   - Inline code
 *   - Tables with alignment
 *   - Lists (ordered, unordered, task)
 *   - Blockquotes with nesting
 *   - Links and Images
 *   - GitHub Alerts
 *   - Horizontal rules
 *   - Footnotes
 */

#include "markdown.h"
#include "../render.h"
#include "image.h"
#include "next_ui.h"
#include "mango.h"
#include <ctype.h>
#include <strings.h>

/* ========== Constants ========== */

#define MD_MAX_COLS 64
#define MD_MAX_ROWS 256

/* ========== Theme Colors ========== */

typedef struct {
    nx_rgb_t h1, h2, h3, h4, h5, h6;
    nx_rgb_t bold, italic;
    nx_rgb_t code_fg, code_bg;            /* For inline code */
    nx_rgb_t code_block_bg, code_block_fg; /* For fenced code blocks */
    nx_rgb_t code_lang;
    nx_rgb_t link, link_url;
    nx_rgb_t image;
    nx_rgb_t quote, quote_bar;
    nx_rgb_t list_bullet;
    nx_rgb_t hr;
    nx_rgb_t strike;
    nx_rgb_t task_done, task_pending;
    nx_rgb_t table_border, table_header;
    nx_rgb_t footnote;
    /* Alert colors */
    nx_rgb_t alert_note;
    nx_rgb_t alert_tip;
    nx_rgb_t alert_important;
    nx_rgb_t alert_warning;
    nx_rgb_t alert_caution;
} mdoc_theme_t;

/* Default theme (Dracula-inspired) */
static mdoc_theme_t theme = {
    .h1 = {189, 147, 249},    /* Purple */
    .h2 = {255, 121, 198},    /* Pink */
    .h3 = {139, 233, 253},    /* Cyan */
    .h4 = {80, 250, 123},     /* Green */
    .h5 = {255, 184, 108},    /* Orange */
    .h6 = {241, 250, 140},    /* Yellow */
    .bold = {255, 255, 255},
    .italic = {200, 200, 200},
    .code_fg = {80, 250, 123},        /* Green for inline code */
    .code_bg = {68, 71, 90},          /* Dark bg for inline code */
    .code_block_bg = {45, 45, 45},    /* Gray bg for code blocks */
    .code_block_fg = {220, 220, 220}, /* Light gray text for code blocks */
    .code_lang = {140, 140, 140},     /* Muted gray for language label */
    .link = {139, 233, 253},
    .link_url = {98, 114, 164},
    .image = {255, 184, 108},
    .quote = {189, 147, 249},
    .quote_bar = {98, 114, 164},
    .list_bullet = {255, 184, 108},
    .hr = {98, 114, 164},
    .strike = {108, 108, 108},
    .task_done = {80, 250, 123},
    .task_pending = {98, 114, 164},
    .table_border = {98, 114, 164},
    .table_header = {189, 147, 249},
    .footnote = {139, 233, 253},
    /* Alert colors (GitHub-style) */
    .alert_note = {31, 136, 229},      /* Blue */
    .alert_tip = {35, 154, 59},        /* Green */
    .alert_important = {137, 87, 229}, /* Purple */
    .alert_warning = {191, 135, 0},    /* Yellow/Orange */
    .alert_caution = {218, 54, 51}     /* Red */
};

/* ========== State ========== */

/* Alert types */
typedef enum {
    ALERT_NONE = 0,
    ALERT_NOTE,
    ALERT_TIP,
    ALERT_IMPORTANT,
    ALERT_WARNING,
    ALERT_CAUTION
} alert_type_t;

typedef struct {
    bool in_code_block;
    char code_lang[64];
    bool in_table;
    int table_col_count;
    int table_col_widths[MD_MAX_COLS];
    int table_alignments[MD_MAX_COLS];  /* -1=left, 0=center, 1=right */
    char *table_rows[MD_MAX_ROWS][MD_MAX_COLS];
    int table_row_count;
    bool table_has_separator;
    /* Alert state */
    alert_type_t in_alert;
    bool alert_first_line;
    /* Blank line state */
    bool last_was_blank;
} mdoc_state_t;

static mdoc_state_t state = {0};

/* ========== Utility Functions ========== */

static inline bool __is_blank(const char *line) {
    while (*line) {
        if (!isspace((unsigned char)*line)) return false;
        line++;
    }
    return true;
}

static inline int __count_leading(const char *line, char ch) {
    int count = 0;
    while (*line == ch) { count++; line++; }
    return count;
}

static inline const char *__skip_spaces(const char *line) {
    while (*line && isspace((unsigned char)*line)) line++;
    return line;
}

static inline int __count_indent(const char *line) {
    int indent = 0;
    while (*line == ' ' || *line == '\t') {
        indent += (*line == '\t') ? 4 : 1;
        line++;
    }
    return indent;
}

static inline void __trim_trailing(char *line) {
    int len = strlen(line);
    while (len > 0 && (line[len-1] == '\n' || line[len-1] == '\r' || line[len-1] == ' ')) {
        line[--len] = '\0';
    }
}

static size_t __display_width(const char *str) {
    size_t width = 0;
    while (*str) {
        unsigned char c = *str;
        if ((c & 0x80) == 0) { width++; str++; }
        else if ((c & 0xE0) == 0xC0) { width++; str += 2; }
        else if ((c & 0xF0) == 0xE0) { width += 2; str += 3; }
        else if ((c & 0xF8) == 0xF0) { width += 2; str += 4; }
        else { str++; }
    }
    return width;
}

/* ========== Printing Helpers ========== */

static void __print_styled(const char *text, size_t len, nx_style_flags_t style, nx_rgb_t color) {
    if (len == 0) return;
    char buf[AJITA_MAX_LINE];
    if (len >= AJITA_MAX_LINE) len = AJITA_MAX_LINE - 1;
    strncpy(buf, text, len);
    buf[len] = '\0';
    
    nx_styled_t s = nx_style(buf);
    s = nx_fg_rgb(s, color);
    if (style & NX_STYLE_BOLD) s = nx_bold(s);
    if (style & NX_STYLE_ITALIC) s = nx_italic(s);
    if (style & NX_STYLE_UNDERLINE) s = nx_underline(s);
    if (style & NX_STYLE_STRIKE) s = nx_strike(s);
    if (style & NX_STYLE_DIM) s = nx_dim(s);
    nx_print(s);
}

static void __print_colored(const char *text, nx_rgb_t color) {
    nx_print(nx_fg_rgb(nx_style(text), color));
}

/* ========== Inline Rendering ========== */

static void __render_inline(const char *text, nx_rgb_t default_color) {
    const char *p = text;
    const char *start = p;
    
    while (*p) {
        /* Escape sequences */
        if (*p == '\\' && p[1] && strchr("\\`*_{}[]()#+-.!", p[1])) {
            if (p > start) __print_styled(start, p - start, NX_STYLE_NONE, default_color);
            p++;
            char escaped[2] = {*p++, '\0'};
            __print_styled(escaped, 1, NX_STYLE_NONE, default_color);
            start = p;
            continue;
        }
        
        /* Footnote references [^1] */
        if (p[0] == '[' && p[1] == '^') {
            const char *end = strchr(p + 2, ']');
            if (end) {
                if (p > start) __print_styled(start, p - start, NX_STYLE_NONE, default_color);
                printf("[");
                __print_styled(p + 2, end - p - 2, NX_STYLE_BOLD, theme.footnote);
                printf("]");
                p = end + 1;
                start = p;
                continue;
            }
        }
        
        /* Bold+Italic: ***text*** */
        if (p[0] == '*' && p[1] == '*' && p[2] == '*' && p[3] != '*') {
            if (p > start) __print_styled(start, p - start, NX_STYLE_NONE, default_color);
            p += 3;
            const char *end = strstr(p, "***");
            if (end) {
                __print_styled(p, end - p, NX_STYLE_BOLD | NX_STYLE_ITALIC, theme.bold);
                p = end + 3;
            } else { printf("***"); }
            start = p;
            continue;
        }
        
        /* Bold: **text** */
        if (p[0] == '*' && p[1] == '*' && p[2] != '*') {
            if (p > start) __print_styled(start, p - start, NX_STYLE_NONE, default_color);
            p += 2;
            const char *end = strstr(p, "**");
            if (end) {
                __print_styled(p, end - p, NX_STYLE_BOLD, theme.bold);
                p = end + 2;
            } else { printf("**"); }
            start = p;
            continue;
        }
        
        /* Bold: __text__ */
        if (p[0] == '_' && p[1] == '_' && p[2] != '_') {
            if (p > start) __print_styled(start, p - start, NX_STYLE_NONE, default_color);
            p += 2;
            const char *end = strstr(p, "__");
            if (end) {
                __print_styled(p, end - p, NX_STYLE_BOLD, theme.bold);
                p = end + 2;
            } else { printf("__"); }
            start = p;
            continue;
        }
        
        /* Strikethrough: ~~text~~ */
        if (p[0] == '~' && p[1] == '~') {
            if (p > start) __print_styled(start, p - start, NX_STYLE_NONE, default_color);
            p += 2;
            const char *end = strstr(p, "~~");
            if (end) {
                __print_styled(p, end - p, NX_STYLE_STRIKE, theme.strike);
                p = end + 2;
            } else { printf("~~"); }
            start = p;
            continue;
        }
        
        /* Italic: *text* */
        if (*p == '*' && p[1] != '*' && p[1] != ' ' && p[1] != '\0') {
            if (p > text && isalnum((unsigned char)p[-1])) { p++; continue; }
            if (p > start) __print_styled(start, p - start, NX_STYLE_NONE, default_color);
            p++;
            const char *end = strchr(p, '*');
            while (end && (end[1] == '*' || (end > p && end[-1] == ' '))) {
                end = strchr(end + 1, '*');
            }
            if (end && end > p) {
                __print_styled(p, end - p, NX_STYLE_ITALIC, theme.italic);
                p = end + 1;
            } else { printf("*"); }
            start = p;
            continue;
        }
        
        /* Italic: _text_ */
        if (*p == '_' && p[1] != '_' && p[1] != ' ' && p[1] != '\0') {
            if (p > text && isalnum((unsigned char)p[-1])) { p++; continue; }
            if (p > start) __print_styled(start, p - start, NX_STYLE_NONE, default_color);
            p++;
            const char *end = strchr(p, '_');
            while (end && (end[1] == '_' || (end > p && end[-1] == ' '))) {
                end = strchr(end + 1, '_');
            }
            if (end && end > p) {
                __print_styled(p, end - p, NX_STYLE_ITALIC, theme.italic);
                p = end + 1;
            } else { printf("_"); }
            start = p;
            continue;
        }
        
        /* Inline code: `code` */
        if (*p == '`') {
            if (p > start) __print_styled(start, p - start, NX_STYLE_NONE, default_color);
            int ticks = 1;
            while (p[ticks] == '`') ticks++;
            p += ticks;
            
            const char *end = p;
            while (*end) {
                if (*end == '`') {
                    int closing = 0;
                    while (end[closing] == '`') closing++;
                    if (closing == ticks) break;
                }
                end++;
            }
            
            if (*end == '`') {
                char buf[AJITA_MAX_LINE];
                size_t len = end - p;
                if (len >= AJITA_MAX_LINE) len = AJITA_MAX_LINE - 1;
                strncpy(buf, p, len);
                buf[len] = '\0';
                
                nx_styled_t s = nx_fg_rgb(nx_bg_rgb(nx_style(buf), theme.code_fg), theme.code_bg);
                printf(" ");
                nx_print(s);
                printf(" ");
                p = end + ticks;
            } else {
                for (int i = 0; i < ticks; i++) printf("`");
            }
            start = p;
            continue;
        }
        
        /* Images: ![alt](url) */
        if (p[0] == '!' && p[1] == '[') {
            const char *alt_end = strchr(p + 2, ']');
            if (alt_end && alt_end[1] == '(') {
                const char *url_end = strchr(alt_end + 2, ')');
                if (url_end) {
                    if (p > start) __print_styled(start, p - start, NX_STYLE_NONE, default_color);
                    
                    size_t alt_len = alt_end - p - 2;
                    size_t url_len = url_end - alt_end - 2;
                    /* Handle title in URL */
                    const char *title = strchr(alt_end + 2, '"');
                    if (title && title < url_end) url_len = title - alt_end - 3;
                    
                    __print_colored("🖼  ", theme.image);
                    __print_styled(p + 2, alt_len, NX_STYLE_ITALIC, theme.image);
                    __print_colored(" (", theme.link_url);
                    __print_styled(alt_end + 2, url_len, NX_STYLE_DIM, theme.link_url);
                    __print_colored(")", theme.link_url);
                    
                    p = url_end + 1;
                    start = p;
                    continue;
                }
            }
        }
        
        /* Links: [text](url) */
        if (*p == '[') {
            const char *text_end = strchr(p + 1, ']');
            if (text_end && text_end[1] == '(') {
                const char *url_end = strchr(text_end + 2, ')');
                if (url_end) {
                    if (p > start) __print_styled(start, p - start, NX_STYLE_NONE, default_color);
                    
                    size_t text_len = text_end - p - 1;
                    size_t url_len = url_end - text_end - 2;
                    const char *title = strchr(text_end + 2, '"');
                    if (title && title < url_end) url_len = title - text_end - 3;
                    
                    __print_styled(p + 1, text_len, NX_STYLE_UNDERLINE, theme.link);
                    __print_colored(" (", theme.link_url);
                    __print_styled(text_end + 2, url_len, NX_STYLE_DIM, theme.link_url);
                    __print_colored(")", theme.link_url);
                    
                    p = url_end + 1;
                    start = p;
                    continue;
                }
            }
        }
        
        /* Autolinks: <url> */
        if (*p == '<') {
            const char *end = strchr(p + 1, '>');
            if (end && end - p < 256) {
                char content[256];
                strncpy(content, p + 1, end - p - 1);
                content[end - p - 1] = '\0';
                if (strstr(content, "://") || strchr(content, '@')) {
                    if (p > start) __print_styled(start, p - start, NX_STYLE_NONE, default_color);
                    __print_styled(content, strlen(content), NX_STYLE_UNDERLINE, theme.link);
                    p = end + 1;
                    start = p;
                    continue;
                }
            }
        }
        
        /* Bare URLs */
        if (p[0] == 'h' && p[1] == 't' && p[2] == 't' && p[3] == 'p' &&
            (p[4] == ':' || (p[4] == 's' && p[5] == ':'))) {
            if (p > start) __print_styled(start, p - start, NX_STYLE_NONE, default_color);
            const char *url_end = p;
            while (*url_end && !isspace((unsigned char)*url_end) && 
                   !strchr(")>\"']", *url_end)) url_end++;
            while (url_end > p && strchr(".,;:!?", url_end[-1])) url_end--;
            __print_styled(p, url_end - p, NX_STYLE_UNDERLINE, theme.link);
            p = url_end;
            start = p;
            continue;
        }
        
        p++;
    }
    
    if (p > start) __print_styled(start, p - start, NX_STYLE_NONE, default_color);
}

/* ========== Header Rendering ========== */

static void __render_header(const char *line) {
    int level = __count_leading(line, '#');
    if (level > 6) level = 6;
    if (level == 0) return;
    
    const char *text = __skip_spaces(line + level);
    char clean[AJITA_MAX_LINE];
    strncpy(clean, text, AJITA_MAX_LINE - 1);
    clean[AJITA_MAX_LINE - 1] = '\0';
    size_t len = strlen(clean);
    while (len > 0 && (clean[len-1] == '#' || clean[len-1] == ' ')) clean[--len] = '\0';
    
    nx_rgb_t colors[] = { theme.h1, theme.h2, theme.h3, theme.h4, theme.h5, theme.h6 };
    nx_rgb_t color = colors[level - 1];
    
    const char *prefixes[] = {"█ ", "▌ ", "▎ ", "┃ ", "│ ", "┆ "};
    const char *underlines[] = {"━", "─", "─", "╌", "╌", "┄"};
    
    /* Only add blank line before if last line wasn't blank */
    if (!state.last_was_blank) printf("\n");
    
    __print_colored(prefixes[level - 1], color);
    __print_styled(clean, strlen(clean), NX_STYLE_BOLD, color);
    printf("\n");
    
    /* Underline for H1-H3 */
    if (level <= 3) {
        size_t text_len = __display_width(clean) + 2;
        nx_term_size_t term = nx_term_size();
        if (text_len > (size_t)term.width - 4) text_len = term.width - 4;
        for (size_t i = 0; i < text_len; i++) __print_colored(underlines[level - 1], color);
        printf("\n");
    }
}

/* ========== Table Rendering ========== */

static void __table_reset(void) {
    for (int r = 0; r < state.table_row_count; r++) {
        for (int c = 0; c < state.table_col_count; c++) {
            free(state.table_rows[r][c]);
            state.table_rows[r][c] = NULL;
        }
    }
    state.in_table = false;
    state.table_col_count = 0;
    state.table_row_count = 0;
    state.table_has_separator = false;
    memset(state.table_col_widths, 0, sizeof(state.table_col_widths));
    memset(state.table_alignments, 0, sizeof(state.table_alignments));
}

static int __table_parse_row(const char *line, char **cells) {
    const char *p = line;
    int col = 0;
    
    if (*p == '|') p++;
    
    while (*p && col < MD_MAX_COLS) {
        while (*p == ' ') p++;
        const char *cell_start = p;
        int in_code = 0;
        while (*p && !(*p == '|' && !in_code)) {
            if (*p == '`') in_code = !in_code;
            p++;
        }
        
        size_t len = p - cell_start;
        while (len > 0 && cell_start[len-1] == ' ') len--;
        
        cells[col] = malloc(len + 1);
        strncpy(cells[col], cell_start, len);
        cells[col][len] = '\0';
        col++;
        
        if (*p == '|') p++;
    }
    return col;
}

static bool __table_is_separator(const char *line) {
    const char *p = __skip_spaces(line);
    if (*p == '|') p++;
    
    bool found_dashes = false;
    while (*p && *p != '\n') {
        p = __skip_spaces(p);
        if (*p == '\0' || *p == '\n') break;
        
        if (*p == ':') p++;
        int dashes = 0;
        while (*p == '-') { dashes++; p++; }
        if (dashes < 1) return false;
        found_dashes = true;
        if (*p == ':') p++;
        
        p = __skip_spaces(p);
        if (*p != '|' && *p != '\0' && *p != '\n') return false;
        if (*p == '|') p++;
    }
    return found_dashes;
}

static void __table_parse_alignments(const char *line) {
    const char *p = __skip_spaces(line);
    if (*p == '|') p++;
    
    int col = 0;
    while (*p && col < state.table_col_count) {
        p = __skip_spaces(p);
        bool left = (*p == ':');
        if (left) p++;
        while (*p == '-') p++;
        bool right = (*p == ':');
        if (right) p++;
        
        state.table_alignments[col] = (left && right) ? 0 : (right ? 1 : -1);
        col++;
        p = __skip_spaces(p);
        if (*p == '|') p++;
    }
}

static void __table_print(void) {
    if (state.table_row_count == 0) return;
    
    /* Calculate column widths */
    for (int c = 0; c < state.table_col_count; c++) {
        state.table_col_widths[c] = 3;
        for (int r = 0; r < state.table_row_count; r++) {
            if (state.table_rows[r][c]) {
                size_t w = __display_width(state.table_rows[r][c]);
                if ((int)w > state.table_col_widths[c]) state.table_col_widths[c] = w;
            }
        }
    }
    
    printf("  ");
    
    /* Top border */
    __print_colored("╭", theme.table_border);
    for (int c = 0; c < state.table_col_count; c++) {
        for (int i = 0; i < state.table_col_widths[c] + 2; i++) __print_colored("─", theme.table_border);
        __print_colored(c < state.table_col_count - 1 ? "┬" : "╮", theme.table_border);
    }
    printf("\n");
    
    /* Rows */
    for (int r = 0; r < state.table_row_count; r++) {
        printf("  ");
        __print_colored("│", theme.table_border);
        
        for (int c = 0; c < state.table_col_count; c++) {
            const char *cell = state.table_rows[r][c] ? state.table_rows[r][c] : "";
            size_t cell_width = __display_width(cell);
            int padding = state.table_col_widths[c] - cell_width;
            int left_pad = 0, right_pad = padding;
            
            if (state.table_alignments[c] == 0) { left_pad = padding / 2; right_pad = padding - left_pad; }
            else if (state.table_alignments[c] == 1) { left_pad = padding; right_pad = 0; }
            
            printf(" ");
            for (int i = 0; i < left_pad; i++) printf(" ");
            
            if (r == 0) __print_styled(cell, strlen(cell), NX_STYLE_BOLD, theme.table_header);
            else __render_inline(cell, NX_WHITE);
            
            for (int i = 0; i < right_pad; i++) printf(" ");
            printf(" ");
            __print_colored("│", theme.table_border);
        }
        printf("\n");
        
        /* Header separator */
        if (r == 0 && state.table_has_separator) {
            printf("  ");
            __print_colored("├", theme.table_border);
            for (int c = 0; c < state.table_col_count; c++) {
                for (int i = 0; i < state.table_col_widths[c] + 2; i++) __print_colored("─", theme.table_border);
                __print_colored(c < state.table_col_count - 1 ? "┼" : "┤", theme.table_border);
            }
            printf("\n");
        }
    }
    
    /* Bottom border */
    printf("  ");
    __print_colored("╰", theme.table_border);
    for (int c = 0; c < state.table_col_count; c++) {
        for (int i = 0; i < state.table_col_widths[c] + 2; i++) __print_colored("─", theme.table_border);
        __print_colored(c < state.table_col_count - 1 ? "┴" : "╯", theme.table_border);
    }
    printf("\n");
}

/* ========== Other Block Rendering ========== */

static void __render_hr(void) {
    nx_term_size_t term = nx_term_size();
    int width = term.width - 6;
    if (width > 60) width = 60;
    if (!state.last_was_blank) printf("\n");
    printf("  ");
    for (int i = 0; i < width; i++) __print_colored("─", theme.hr);
    printf("\n");
}

static void __render_code_line(const char *line) {
    /* Claude Code style: simple gray background with left border */
    printf("  ");
    printf("\x1b[48;2;40;42;54m");  /* Dark background */
    printf("\x1b[38;2;98;114;164m│\x1b[0m");  /* Left border */
    printf("\x1b[48;2;40;42;54m");  /* Continue background */
    printf("\x1b[38;2;248;248;242m");  /* Light text */
    printf(" %s", line);
    
    /* Pad to consistent width */
    nx_term_size_t term = nx_term_size();
    int pad_width = term.width - 8;
    if (pad_width > 96) pad_width = 96;
    
    int line_len = (int)strlen(line);
    for (int i = line_len; i < pad_width; i++) {
        printf(" ");
    }
    printf(" \x1b[0m\n");
}

/* ========== Alert Helpers ========== */

static alert_type_t __detect_alert_type(const char *text) {
    if (strncmp(text, "[!NOTE]", 7) == 0) return ALERT_NOTE;
    if (strncmp(text, "[!TIP]", 6) == 0) return ALERT_TIP;
    if (strncmp(text, "[!IMPORTANT]", 12) == 0) return ALERT_IMPORTANT;
    if (strncmp(text, "[!WARNING]", 10) == 0) return ALERT_WARNING;
    if (strncmp(text, "[!CAUTION]", 10) == 0) return ALERT_CAUTION;
    return ALERT_NONE;
}

static void __get_alert_info(alert_type_t type, const char **icon, const char **title, nx_rgb_t *color) {
    switch (type) {
        case ALERT_NOTE:
            *icon = "ℹ️ "; *title = "Note"; *color = theme.alert_note; break;
        case ALERT_TIP:
            *icon = "💡"; *title = "Tip"; *color = theme.alert_tip; break;
        case ALERT_IMPORTANT:
            *icon = "❗"; *title = "Important"; *color = theme.alert_important; break;
        case ALERT_WARNING:
            *icon = "⚠️ "; *title = "Warning"; *color = theme.alert_warning; break;
        case ALERT_CAUTION:
            *icon = "🔴"; *title = "Caution"; *color = theme.alert_caution; break;
        default:
            *icon = ""; *title = ""; *color = theme.quote; break;
    }
}

static void __render_alert_header(alert_type_t type) {
    const char *icon, *title;
    nx_rgb_t color;
    __get_alert_info(type, &icon, &title, &color);
    
    printf("\n  ");
    __print_colored("┃ ", color);
    printf("%s ", icon);
    __print_styled(title, strlen(title), NX_STYLE_BOLD, color);
    printf("\n");
}

static void __render_alert_line(const char *content, alert_type_t type) {
    const char *icon, *title;
    nx_rgb_t color;
    __get_alert_info(type, &icon, &title, &color);
    
    printf("  ");
    __print_colored("┃ ", color);
    __render_inline(content, NX_WHITE);
    printf("\n");
}

static void __render_blockquote(const char *line) {
    const char *p = line;
    int depth = 0;
    while (*p) {
        p = __skip_spaces(p);
        if (*p == '>') { depth++; p++; }
        else break;
    }
    
    p = __skip_spaces(p);
    
    /* Check for alert start */
    if (state.in_alert == ALERT_NONE) {
        alert_type_t alert = __detect_alert_type(p);
        if (alert != ALERT_NONE) {
            state.in_alert = alert;
            state.alert_first_line = true;
            __render_alert_header(alert);
            return;
        }
    }
    
    /* Render alert content */
    if (state.in_alert != ALERT_NONE) {
        __render_alert_line(p, state.in_alert);
        return;
    }
    
    /* Normal blockquote */
    printf("  ");
    for (int i = 0; i < depth; i++) __print_colored("┃ ", theme.quote_bar);
    __render_inline(p, theme.quote);
    printf("\n");
}

static void __render_list_item(const char *line, bool is_ordered, int number) {
    int indent = __count_indent(line);
    int depth = indent / 2;
    if (depth > 4) depth = 4;
    
    const char *p = __skip_spaces(line);
    if (is_ordered) { while (*p && isdigit((unsigned char)*p)) p++; if (*p == '.') p++; }
    else p++;
    p = __skip_spaces(p);
    
    /* Task list check */
    bool is_task = false, task_done = false;
    if (p[0] == '[' && (p[1] == ' ' || p[1] == 'x' || p[1] == 'X') && p[2] == ']') {
        is_task = true;
        task_done = (p[1] != ' ');
        p = __skip_spaces(p + 3);
    }
    
    printf("  ");
    for (int i = 0; i < depth; i++) printf("  ");
    
    if (is_task) {
        __print_colored(task_done ? "[✓] " : "[ ] ", task_done ? theme.task_done : theme.task_pending);
    } else if (is_ordered) {
        char num[16];
        snprintf(num, sizeof(num), "%d. ", number);
        __print_colored(num, theme.list_bullet);
    } else {
        const char *bullets[] = {"•", "◦", "▪", "▫", "‣"};
        __print_colored(bullets[depth % 5], theme.list_bullet);
        printf(" ");
    }
    
    __render_inline(p, NX_WHITE);
    printf("\n");
}

static void __render_paragraph(const char *line) {
    printf("  ");
    __render_inline(line, NX_WHITE);
    printf("\n");
}

static void __render_footnote_def(const char *line) {
    const char *p = line + 2;
    const char *id_end = strchr(p, ']');
    if (!id_end) return;
    
    printf("  [");
    __print_styled(p, id_end - p, NX_STYLE_BOLD, theme.footnote);
    printf("]: ");
    __render_inline(__skip_spaces(id_end + 2), theme.quote);
    printf("\n");
}

/* ========== Line Detection ========== */

typedef enum {
    LINE_BLANK, LINE_HEADER, LINE_HR, LINE_CODE_FENCE, LINE_CODE_CONTENT,
    LINE_BLOCKQUOTE, LINE_LIST_UNORDERED, LINE_LIST_ORDERED,
    LINE_TABLE, LINE_TABLE_SEP, LINE_FOOTNOTE_DEF, LINE_IMAGE, LINE_PARAGRAPH
} line_type_t;

static line_type_t __detect_line(const char *line) {
    if (__is_blank(line)) return LINE_BLANK;
    
    const char *p = __skip_spaces(line);
    
    if (strncmp(p, "```", 3) == 0 || strncmp(p, "~~~", 3) == 0) return LINE_CODE_FENCE;
    if (state.in_code_block) return LINE_CODE_CONTENT;
    
    if (p[0] == '[' && p[1] == '^') {
        const char *end = strchr(p + 2, ']');
        if (end && end[1] == ':') return LINE_FOOTNOTE_DEF;
    }
    
    if (*p == '#') {
        int n = __count_leading(p, '#');
        if (n >= 1 && n <= 6) {
            char next = p[n];
            if (next == ' ' || next == '\t' || next == '\0' || next == '\n') return LINE_HEADER;
        }
    }
    
    if (strncmp(p, "---", 3) == 0 || strncmp(p, "***", 3) == 0 || strncmp(p, "___", 3) == 0) {
        char ch = p[0];
        const char *q = p + 3;
        bool is_hr = true;
        while (*q && *q != '\n') { if (*q != ch && *q != ' ') { is_hr = false; break; } q++; }
        if (is_hr) return LINE_HR;
    }
    
    if (strchr(p, '|')) {
        if (__table_is_separator(p)) return LINE_TABLE_SEP;
        int pipes = 0;
        for (const char *q = p; *q; q++) if (*q == '|') pipes++;
        if (pipes >= 1) return LINE_TABLE;
    }
    
    if (*p == '>') return LINE_BLOCKQUOTE;
    
    if ((*p == '-' || *p == '*' || *p == '+') && (p[1] == ' ' || p[1] == '\t')) {
        if (*p == '-' || *p == '*') {
            int cnt = __count_leading(p, *p);
            if (cnt >= 3) {
                bool all = true;
                for (const char *q = p + cnt; *q && *q != '\n'; q++) if (*q != *p && *q != ' ') { all = false; break; }
                if (all) return LINE_HR;
            }
        }
        return LINE_LIST_UNORDERED;
    }
    
    if (isdigit((unsigned char)*p)) {
        const char *q = p;
        while (isdigit((unsigned char)*q)) q++;
        if (*q == '.' && (q[1] == ' ' || q[1] == '\t')) return LINE_LIST_ORDERED;
    }
    
    /* Image: ![alt](path) on its own line */
    if (p[0] == '!' && p[1] == '[') {
        const char *alt_end = strchr(p + 2, ']');
        if (alt_end && alt_end[1] == '(') {
            const char *url_end = strchr(alt_end + 2, ')');
            if (url_end) {
                /* Check if rest of line is blank */
                const char *rest = url_end + 1;
                while (*rest && (*rest == ' ' || *rest == '\t' || *rest == '\n' || *rest == '\r')) rest++;
                if (*rest == '\0') return LINE_IMAGE;
            }
        }
    }
    
    return LINE_PARAGRAPH;
}

/* ========== Main Rendering ========== */

static void __render_line(const char *line) {
    char buf[AJITA_MAX_LINE];
    strncpy(buf, line, AJITA_MAX_LINE - 1);
    buf[AJITA_MAX_LINE - 1] = '\0';
    __trim_trailing(buf);
    
    line_type_t type = __detect_line(buf);
    
    /* End table if needed */
    if (state.in_table && type != LINE_TABLE && type != LINE_TABLE_SEP) {
        __table_print();
        __table_reset();
        state.last_was_blank = true;  /* Table ends with newline */
    }
    
    /* End alert if not blockquote (except blank lines in alert) */
    if (state.in_alert != ALERT_NONE && type != LINE_BLOCKQUOTE) {
        if (type == LINE_BLANK) {
            /* Blank line might continue alert, check next line behavior */
            /* For now, end the alert on blank line */
        }
        state.in_alert = ALERT_NONE;
        state.alert_first_line = false;
        printf("\n");
    }
    
    switch (type) {
        case LINE_BLANK:
            if (state.in_code_block) {
                __render_code_line("");
            } else if (!state.last_was_blank) {
                printf("\n");
                state.last_was_blank = true;
            }
            return;  /* Early return to not reset last_was_blank */
            
        case LINE_CODE_FENCE:
            if (!state.in_code_block) {
                state.in_code_block = true;
                const char *lang = __skip_spaces(buf);
                while (*lang == '`' || *lang == '~') lang++;
                strncpy(state.code_lang, __skip_spaces(lang), 63);
                if (state.code_lang[0]) { printf("  "); __print_colored(state.code_lang, theme.code_lang); printf("\n"); }
            } else {
                state.in_code_block = false;
                state.code_lang[0] = '\0';
            }
            break;
            
        case LINE_CODE_CONTENT: __render_code_line(buf); break;
        case LINE_HEADER: __render_header(buf); break;
        case LINE_HR: __render_hr(); break;
        case LINE_BLOCKQUOTE: __render_blockquote(buf); break;
        case LINE_LIST_UNORDERED: __render_list_item(buf, false, 0); break;
        case LINE_LIST_ORDERED: __render_list_item(buf, true, atoi(__skip_spaces(buf))); break;
            
        case LINE_TABLE_SEP:
            __table_parse_alignments(buf);
            state.table_has_separator = true;
            break;
            
        case LINE_TABLE: {
            state.in_table = true;
            char *cells[MD_MAX_COLS] = {0};
            int cols = __table_parse_row(buf, cells);
            if (state.table_row_count == 0) state.table_col_count = cols;
            if (state.table_row_count < MD_MAX_ROWS) {
                for (int c = 0; c < cols && c < MD_MAX_COLS; c++)
                    state.table_rows[state.table_row_count][c] = cells[c];
                state.table_row_count++;
            } else {
                for (int c = 0; c < cols; c++) free(cells[c]);
            }
            break;
        }
            
        case LINE_FOOTNOTE_DEF: __render_footnote_def(buf); break;
        case LINE_IMAGE: {
            /* Extract path from ![alt](path) */
            const char *p = __skip_spaces(buf);
            if (p[0] == '!' && p[1] == '[') {
                const char *alt_end = strchr(p + 2, ']');
                if (alt_end && alt_end[1] == '(') {
                    const char *url_start = alt_end + 2;
                    const char *url_end = strchr(url_start, ')');
                    if (url_end) {
                        size_t url_len = url_end - url_start;
                        char path[512];
                        if (url_len < sizeof(path)) {
                            strncpy(path, url_start, url_len);
                            path[url_len] = '\0';
                            
                            /* Check if local file and supported format */
                            if (strncmp(path, "http://", 7) != 0 && 
                                strncmp(path, "https://", 8) != 0 &&
                                mango_is_supported(path)) {
                                /* Try to render with mango */
                                printf("\n");
                                mango_options_t opts = mango_default_options();
                                opts.max_width = 60;
                                mango_result_t result = mango_render_file(path, opts);
                                if (!result.success) {
                                    /* Fallback to text display */
                                    printf("  ");
                                    __print_colored("🖼  ", theme.image);
                                    __print_colored(path, theme.link_url);
                                    printf(" (not found)\n");
                                }
                            } else {
                                /* Remote URL or unsupported format - show as text */
                                printf("  ");
                                __print_colored("🖼  ", theme.image);
                                size_t alt_len = alt_end - p - 2;
                                __print_styled(p + 2, alt_len, NX_STYLE_ITALIC, theme.image);
                                __print_colored(" (", theme.link_url);
                                __print_colored(path, theme.link_url);
                                __print_colored(")\n", theme.link_url);
                            }
                        }
                    }
                }
            }
            break;
        }
        case LINE_PARAGRAPH: __render_paragraph(buf); break;
    }
    
    /* Reset blank line flag after non-blank content */
    state.last_was_blank = false;
}

/* ========== Public API ========== */

ajita_result_t markdown_render_stream(FILE *fp, const ajita_options_t *opts) {
    (void)opts;  /* TODO: use options */
    
    char line[AJITA_MAX_LINE];
    memset(&state, 0, sizeof(state));
    
    while (fgets(line, sizeof(line), fp)) __render_line(line);
    
    if (state.in_table) { __table_print(); __table_reset(); }
    if (state.in_code_block) { state.in_code_block = false; printf("\n"); }
    
    return AJITA_OK;
}

ajita_result_t markdown_render_file(const char *path, const ajita_options_t *opts) {
    FILE *fp = fopen(path, "r");
    if (!fp) return AJITA_ERR_FILE;
    
    ajita_result_t result = markdown_render_stream(fp, opts);
    fclose(fp);
    return result;
}

ajita_result_t markdown_render_string(const char *content, const ajita_options_t *opts) {
    (void)opts;
    
    if (!content) return AJITA_ERR_FILE;
    
    memset(&state, 0, sizeof(state));
    
    const char *p = content;
    char line[AJITA_MAX_LINE];
    
    while (*p) {
        /* Extract line */
        const char *eol = strchr(p, '\n');
        size_t len = eol ? (size_t)(eol - p) : strlen(p);
        if (len >= AJITA_MAX_LINE) len = AJITA_MAX_LINE - 1;
        
        memcpy(line, p, len);
        line[len] = '\n';
        line[len + 1] = '\0';
        
        __render_line(line);
        
        p = eol ? eol + 1 : p + len;
    }
    
    if (state.in_table) { __table_print(); __table_reset(); }
    if (state.in_code_block) { state.in_code_block = false; printf("\n"); }
    
    return AJITA_OK;
}
