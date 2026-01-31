/*
 * ajita - Terminal Document Viewer
 * 
 * Renders Markdown, HTML, and images beautifully in the terminal.
 * 
 * License: Public Domain (Unlicense)
 */

#include "ajita.h"
#include "detect.h"
#include "render.h"
#include "format/markdown.h"
#include "format/html.h"
#include "format/image.h"
#include "next_ui.h"

#include <errno.h>
#include <unistd.h>

/* ========== Usage ========== */

static void print_usage(const char *prog) {
    const render_theme_t *t = render_get_theme();
    
    printf("\n");
    render_styled("ajita", 5, NX_STYLE_BOLD, t->h1);
    printf(" - Terminal Document Viewer\n\n");
    
    printf("USAGE:\n");
    printf("  %s <file>            Render file (auto-detect format)\n", prog);
    printf("  %s <image>           Display image in terminal\n", prog);
    printf("  %s -                 Read from stdin\n", prog);
    printf("  curl URL | %s        Pipe with auto-detection\n", prog);
    printf("\n");
    
    printf("OPTIONS:\n");
    printf("  -h, --help           Show this help\n");
    printf("  -v, --version        Show version\n");
    printf("  -w, --width <N>      Set image width (default: 60)\n");
    printf("  --md                 Force Markdown format\n");
    printf("  --html               Force HTML format\n");
    printf("\n");
    
    printf("SUPPORTED FORMATS:\n");
    printf("  Markdown:  .md, .markdown, .mdown, .mkd\n");
    printf("  HTML:      .html, .htm, .xhtml\n");
    printf("  Images:    .png, .jpg, .jpeg, .gif, .bmp, .tga, .ppm\n");
    printf("\n");
    
    printf("EXAMPLES:\n");
    printf("  %s README.md\n", prog);
    printf("  %s index.html\n", prog);
    printf("  %s photo.png\n", prog);
    printf("  curl https://example.com | %s --html\n", prog);
    printf("\n");
}

static void print_version(void) {
    printf("ajita %s\n", AJITA_VERSION);
}

/* ========== File Rendering ========== */

static ajita_result_t render_file(const char *path, ajita_options_t *opts) {
    ajita_format_t fmt = opts->force_format;
    
    /* Auto-detect if not forced */
    if (fmt == FORMAT_UNKNOWN) {
        fmt = detect_from_path(path);
    }
    
    /* Still unknown? Try to guess from content */
    if (fmt == FORMAT_UNKNOWN) {
        FILE *fp = fopen(path, "rb");
        if (fp) {
            char buf[4096];
            size_t n = fread(buf, 1, sizeof(buf) - 1, fp);
            buf[n] = '\0';
            fclose(fp);
            fmt = detect_from_content(buf, n);
        }
    }
    
    /* Render based on format */
    switch (fmt) {
        case FORMAT_IMAGE:
            return image_render_file(path, opts->image_width);
            
        case FORMAT_HTML:
            return html_render_file(path, opts);
            
        case FORMAT_MARKDOWN:
        case FORMAT_TEXT:
        default:
            return markdown_render_file(path, opts);
    }
}

static ajita_result_t render_stream(FILE *fp, ajita_options_t *opts) {
    ajita_format_t fmt = opts->force_format;
    
    if (fmt == FORMAT_UNKNOWN) {
        /* Read into buffer for detection */
        size_t capacity = 65536;
        size_t len = 0;
        char *buf = malloc(capacity);
        if (!buf) return AJITA_ERR_MEMORY;
        
        int c;
        while ((c = fgetc(fp)) != EOF) {
            if (len + 1 >= capacity) {
                capacity *= 2;
                char *newbuf = realloc(buf, capacity);
                if (!newbuf) { free(buf); return AJITA_ERR_MEMORY; }
                buf = newbuf;
            }
            buf[len++] = c;
        }
        buf[len] = '\0';
        
        /* Detect format */
        fmt = detect_from_content(buf, len);
        
        /* Render from buffer */
        ajita_result_t result;
        switch (fmt) {
            case FORMAT_IMAGE:
                result = image_render_buffer((unsigned char *)buf, len, opts->image_width);
                break;
            case FORMAT_HTML:
                result = html_render_string(buf, opts);
                break;
            case FORMAT_MARKDOWN:
            case FORMAT_TEXT:
            default:
                result = markdown_render_string(buf, opts);
                break;
        }
        
        free(buf);
        return result;
    }
    
    /* Format is known, render directly */
    switch (fmt) {
        case FORMAT_HTML:
            return html_render_stream(fp, opts);
        case FORMAT_MARKDOWN:
        case FORMAT_TEXT:
        default:
            return markdown_render_stream(fp, opts);
    }
}

/* ========== Main ========== */

int main(int argc, char *argv[]) {
    ajita_options_t opts = ajita_default_options();
    
    /* No arguments - check for pipe */
    if (argc < 2) {
        if (!isatty(STDIN_FILENO)) {
            render_stream(stdin, &opts);
            return 0;
        }
        print_usage(argv[0]);
        return 1;
    }
    
    /* Parse arguments */
    int file_count = 0;
    
    for (int i = 1; i < argc; i++) {
        /* Help */
        if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            print_usage(argv[0]);
            return 0;
        }
        
        /* Version */
        if (strcmp(argv[i], "-v") == 0 || strcmp(argv[i], "--version") == 0) {
            print_version();
            return 0;
        }
        
        /* Width */
        if ((strcmp(argv[i], "-w") == 0 || strcmp(argv[i], "--width") == 0) && i + 1 < argc) {
            opts.image_width = atoi(argv[++i]);
            if (opts.image_width < 10) opts.image_width = 10;
            if (opts.image_width > 400) opts.image_width = 400;
            continue;
        }
        
        /* Force format */
        if (strcmp(argv[i], "--md") == 0 || strcmp(argv[i], "--markdown") == 0) {
            opts.force_format = FORMAT_MARKDOWN;
            continue;
        }
        if (strcmp(argv[i], "--html") == 0) {
            opts.force_format = FORMAT_HTML;
            continue;
        }
        
        /* Stdin */
        if (strcmp(argv[i], "-") == 0) {
            render_stream(stdin, &opts);
            file_count++;
            continue;
        }
        
        /* File */
        FILE *check = fopen(argv[i], "r");
        if (!check) {
            fprintf(stderr, "ajita: cannot open '%s': %s\n", argv[i], strerror(errno));
            continue;
        }
        fclose(check);
        
        /* Print filename header if multiple files */
        if (argc > 2) {
            const render_theme_t *t = render_get_theme();
            printf("\n");
            render_colored("━━━ 📄 ", t->hr);
            render_styled(argv[i], strlen(argv[i]), NX_STYLE_BOLD, t->h2);
            render_colored(" ━━━", t->hr);
            printf("\n");
        }
        
        ajita_result_t result = render_file(argv[i], &opts);
        if (result != AJITA_OK) {
            fprintf(stderr, "ajita: %s: %s\n", argv[i], ajita_strerror(result));
        }
        file_count++;
    }
    
    /* If no files processed but stdin is a pipe, read from stdin */
    if (file_count == 0 && !isatty(STDIN_FILENO)) {
        render_stream(stdin, &opts);
        file_count++;
    }
    
    if (file_count > 0) {
        printf("\n");
    }
    
    return 0;
}
