/*
 * html.c - HTML rendering for ajita
 * 
 * Simple HTML parser that converts HTML to terminal output.
 * Supports basic tags: h1-h6, p, a, strong, em, code, pre, ul, ol, li,
 * blockquote, img, hr, br, table, tr, td, th
 */

#define _GNU_SOURCE
#include "html.h"
#include "../render.h"
#include "image.h"
#include "next_ui.h"
#include <ctype.h>
#include <strings.h>
#include <string.h>

/* ========== Parser State ========== */

typedef struct {
    bool in_pre;
    bool in_code;
    bool in_strong;
    bool in_em;
    bool in_list;
    bool in_ordered_list;
    int list_item_num;
    int heading_level;
    char link_url[1024];
    bool in_link;
    int indent;
} html_state_t;

static html_state_t state;

/* ========== Helpers ========== */

static void skip_whitespace(const char **p) {
    while (**p && isspace((unsigned char)**p)) (*p)++;
}

static bool starts_with_i(const char *str, const char *prefix) {
    return strncasecmp(str, prefix, strlen(prefix)) == 0;
}

/* Extract tag name from <tagname ...> */
static int extract_tag(const char *p, char *tag, size_t tag_size) {
    if (*p != '<') return 0;
    p++;
    
    bool closing = (*p == '/');
    if (closing) p++;
    
    skip_whitespace(&p);
    
    size_t i = 0;
    while (*p && !isspace((unsigned char)*p) && *p != '>' && *p != '/' && i < tag_size - 1) {
        tag[i++] = tolower((unsigned char)*p++);
    }
    tag[i] = '\0';
    
    return closing ? -1 : 1;
}

/* Extract attribute value: attr="value" */
static bool extract_attr(const char *tag_content, const char *attr, char *value, size_t value_size) {
    char search[64];
    snprintf(search, sizeof(search), "%s=\"", attr);
    
    const char *p = strcasestr(tag_content, search);
    if (!p) {
        snprintf(search, sizeof(search), "%s='", attr);
        p = strcasestr(tag_content, search);
    }
    if (!p) return false;
    
    p += strlen(search);
    char quote = *(p - 1);
    
    size_t i = 0;
    while (*p && *p != quote && i < value_size - 1) {
        value[i++] = *p++;
    }
    value[i] = '\0';
    return true;
}

/* Find end of tag > */
static const char *find_tag_end(const char *p) {
    while (*p && *p != '>') p++;
    return *p ? p + 1 : p;
}

/* ========== Rendering ========== */

static void flush_text(const char *start, const char *end) {
    if (start >= end) return;
    
    const render_theme_t *t = render_get_theme();
    
    /* Collect text */
    size_t len = end - start;
    char *buf = malloc(len + 1);
    if (!buf) return;
    
    /* Normalize whitespace if not in pre */
    size_t j = 0;
    bool last_space = false;
    for (size_t i = 0; i < len; i++) {
        char c = start[i];
        if (!state.in_pre && isspace((unsigned char)c)) {
            if (!last_space) {
                buf[j++] = ' ';
                last_space = true;
            }
        } else {
            buf[j++] = c;
            last_space = false;
        }
    }
    buf[j] = '\0';
    
    if (j == 0 || (j == 1 && buf[0] == ' ')) {
        free(buf);
        return;
    }
    
    /* Apply styles */
    nx_rgb_t color = t->text;
    int style = NX_STYLE_NONE;
    
    if (state.in_strong) {
        color = t->bold;
        style = NX_STYLE_BOLD;
    }
    if (state.in_em) {
        style = NX_STYLE_ITALIC;
    }
    if (state.in_code || state.in_pre) {
        color = t->code_fg;
    }
    if (state.in_link) {
        color = t->link;
        style = NX_STYLE_UNDERLINE;
    }
    
    render_styled(buf, strlen(buf), style, color);
    free(buf);
}

static void handle_tag(const char *tag, bool closing, const char *tag_content) {
    const render_theme_t *t = render_get_theme();
    
    /* Headers */
    if (tag[0] == 'h' && tag[1] >= '1' && tag[1] <= '6' && tag[2] == '\0') {
        if (!closing) {
            state.heading_level = tag[1] - '0';
            printf("\n");
        } else {
            printf("\n");
            if (state.heading_level <= 2) {
                const char *ch = (state.heading_level == 1) ? "═" : "─";
                for (int i = 0; i < 40; i++) render_colored(ch, t->h1);
                printf("\n");
            }
            printf("\n");
            state.heading_level = 0;
        }
        return;
    }
    
    /* Paragraph */
    if (strcmp(tag, "p") == 0) {
        if (closing) printf("\n\n");
        return;
    }
    
    /* Line break */
    if (strcmp(tag, "br") == 0) {
        printf("\n");
        return;
    }
    
    /* Horizontal rule */
    if (strcmp(tag, "hr") == 0) {
        render_hr();
        return;
    }
    
    /* Strong/Bold */
    if (strcmp(tag, "strong") == 0 || strcmp(tag, "b") == 0) {
        state.in_strong = !closing;
        return;
    }
    
    /* Emphasis/Italic */
    if (strcmp(tag, "em") == 0 || strcmp(tag, "i") == 0) {
        state.in_em = !closing;
        return;
    }
    
    /* Code */
    if (strcmp(tag, "code") == 0) {
        state.in_code = !closing;
        if (!closing && !state.in_pre) printf(" ");
        if (closing && !state.in_pre) printf(" ");
        return;
    }
    
    /* Preformatted */
    if (strcmp(tag, "pre") == 0) {
        state.in_pre = !closing;
        if (!closing) printf("\n");
        if (closing) printf("\n");
        return;
    }
    
    /* Lists */
    if (strcmp(tag, "ul") == 0) {
        state.in_list = !closing;
        state.in_ordered_list = false;
        if (!closing) state.indent++;
        if (closing) state.indent--;
        return;
    }
    
    if (strcmp(tag, "ol") == 0) {
        state.in_list = !closing;
        state.in_ordered_list = !closing;
        state.list_item_num = 0;
        if (!closing) state.indent++;
        if (closing) state.indent--;
        return;
    }
    
    if (strcmp(tag, "li") == 0) {
        if (!closing) {
            printf("\n");
            for (int i = 0; i < state.indent; i++) printf("  ");
            if (state.in_ordered_list) {
                state.list_item_num++;
                char buf[16];
                snprintf(buf, sizeof(buf), "%d. ", state.list_item_num);
                render_colored(buf, t->list_bullet);
            } else {
                render_colored("• ", t->list_bullet);
            }
        }
        return;
    }
    
    /* Blockquote */
    if (strcmp(tag, "blockquote") == 0) {
        if (!closing) {
            printf("\n");
            state.indent++;
        } else {
            state.indent--;
            printf("\n");
        }
        return;
    }
    
    /* Links */
    if (strcmp(tag, "a") == 0) {
        if (!closing) {
            extract_attr(tag_content, "href", state.link_url, sizeof(state.link_url));
            state.in_link = true;
        } else {
            if (state.link_url[0]) {
                render_colored(" (", t->link_url);
                render_colored(state.link_url, t->link_url);
                render_colored(")", t->link_url);
            }
            state.in_link = false;
            state.link_url[0] = '\0';
        }
        return;
    }
    
    /* Images */
    if (strcmp(tag, "img") == 0) {
        char src[1024] = {0};
        char alt[256] = {0};
        extract_attr(tag_content, "src", src, sizeof(src));
        extract_attr(tag_content, "alt", alt, sizeof(alt));
        
        printf("\n");
        if (image_is_supported(src)) {
            image_render_file(src, 60);
        } else {
            render_colored("🖼  ", t->image);
            if (alt[0]) render_colored(alt, t->image);
            render_colored(" (", t->link_url);
            render_colored(src, t->link_url);
            render_colored(")", t->link_url);
        }
        printf("\n");
        return;
    }
}

/* ========== Main Parser ========== */

/* Skip content until closing tag */
static const char *skip_until_close(const char *p, const char *tag) {
    char search[64];
    snprintf(search, sizeof(search), "</%s>", tag);
    
    const char *end = strcasestr(p, search);
    if (end) {
        return end + strlen(search);
    }
    return NULL;
}

static void parse_html(const char *html) {
    memset(&state, 0, sizeof(state));
    
    const char *p = html;
    const char *text_start = p;
    
    while (*p) {
        if (*p == '<') {
            /* Flush pending text */
            flush_text(text_start, p);
            
            /* Check for comment */
            if (strncmp(p, "<!--", 4) == 0) {
                const char *end = strstr(p + 4, "-->");
                if (end) {
                    p = end + 3;
                    text_start = p;
                    continue;
                }
            }
            
            /* Skip script tags */
            if (strncasecmp(p, "<script", 7) == 0) {
                const char *end = skip_until_close(p, "script");
                if (end) {
                    p = end;
                    text_start = p;
                    continue;
                }
            }
            
            /* Skip style tags */
            if (strncasecmp(p, "<style", 6) == 0) {
                const char *end = skip_until_close(p, "style");
                if (end) {
                    p = end;
                    text_start = p;
                    continue;
                }
            }
            
            /* Skip noscript tags */
            if (strncasecmp(p, "<noscript", 9) == 0) {
                const char *end = skip_until_close(p, "noscript");
                if (end) {
                    p = end;
                    text_start = p;
                    continue;
                }
            }
            
            /* Skip SVG tags */
            if (strncasecmp(p, "<svg", 4) == 0) {
                const char *end = skip_until_close(p, "svg");
                if (end) {
                    p = end;
                    text_start = p;
                    continue;
                }
            }
            
            /* Skip head section (meta, link, title already handled elsewhere) */
            if (strncasecmp(p, "<head", 5) == 0) {
                const char *end = skip_until_close(p, "head");
                if (end) {
                    p = end;
                    text_start = p;
                    continue;
                }
            }
            
            /* Parse tag */
            char tag[64];
            char tag_content[1024];
            
            /* Copy tag content */
            const char *tag_end = find_tag_end(p);
            size_t tag_len = tag_end - p;
            if (tag_len >= sizeof(tag_content)) tag_len = sizeof(tag_content) - 1;
            memcpy(tag_content, p, tag_len);
            tag_content[tag_len] = '\0';
            
            int tag_type = extract_tag(p, tag, sizeof(tag));
            
            if (tag[0]) {
                handle_tag(tag, tag_type < 0, tag_content);
            }
            
            p = tag_end;
            text_start = p;
        } else {
            p++;
        }
    }
    
    /* Flush remaining text */
    flush_text(text_start, p);
    printf("\n");
}

/* ========== Public API ========== */

ajita_result_t html_render_string(const char *content, const ajita_options_t *opts) {
    (void)opts;
    if (!content) return AJITA_ERR_FILE;
    parse_html(content);
    return AJITA_OK;
}

ajita_result_t html_render_stream(FILE *fp, const ajita_options_t *opts) {
    /* Always read chunk by chunk for pipes/stdin */
    size_t capacity = 65536;
    size_t len = 0;
    char *buf = malloc(capacity);
    if (!buf) return AJITA_ERR_MEMORY;
    
    size_t n;
    char chunk[4096];
    while ((n = fread(chunk, 1, sizeof(chunk), fp)) > 0) {
        if (len + n + 1 >= capacity) {
            while (len + n + 1 >= capacity) capacity *= 2;
            char *newbuf = realloc(buf, capacity);
            if (!newbuf) { free(buf); return AJITA_ERR_MEMORY; }
            buf = newbuf;
        }
        memcpy(buf + len, chunk, n);
        len += n;
    }
    buf[len] = '\0';
    
    ajita_result_t result = html_render_string(buf, opts);
    free(buf);
    return result;
}

ajita_result_t html_render_file(const char *path, const ajita_options_t *opts) {
    FILE *fp = fopen(path, "r");
    if (!fp) return AJITA_ERR_FILE;
    
    ajita_result_t result = html_render_stream(fp, opts);
    fclose(fp);
    return result;
}
