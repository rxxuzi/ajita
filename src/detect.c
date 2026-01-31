/*
 * detect.c - Format detection for ajita
 */

#include "detect.h"
#include <strings.h>
#include <ctype.h>

/* ========== Path-based Detection ========== */

ajita_format_t detect_from_path(const char *path) {
    if (!path) return FORMAT_UNKNOWN;
    
    const char *ext = strrchr(path, '.');
    if (!ext) return FORMAT_UNKNOWN;
    
    /* Markdown */
    if (strcasecmp(ext, ".md") == 0 ||
        strcasecmp(ext, ".markdown") == 0 ||
        strcasecmp(ext, ".mdown") == 0 ||
        strcasecmp(ext, ".mkd") == 0) {
        return FORMAT_MARKDOWN;
    }
    
    /* HTML */
    if (strcasecmp(ext, ".html") == 0 ||
        strcasecmp(ext, ".htm") == 0 ||
        strcasecmp(ext, ".xhtml") == 0) {
        return FORMAT_HTML;
    }
    
    /* Images */
    if (strcasecmp(ext, ".png") == 0 ||
        strcasecmp(ext, ".jpg") == 0 ||
        strcasecmp(ext, ".jpeg") == 0 ||
        strcasecmp(ext, ".gif") == 0 ||
        strcasecmp(ext, ".bmp") == 0 ||
        strcasecmp(ext, ".tga") == 0 ||
        strcasecmp(ext, ".ppm") == 0) {
        return FORMAT_IMAGE;
    }
    
    /* Plain text */
    if (strcasecmp(ext, ".txt") == 0) {
        return FORMAT_TEXT;
    }
    
    return FORMAT_UNKNOWN;
}

/* ========== Content-based Detection ========== */

/* Check for image magic bytes */
static bool is_image_magic(const unsigned char *buf, size_t len) {
    if (len < 8) return false;
    
    /* PNG: 89 50 4E 47 0D 0A 1A 0A */
    if (buf[0] == 0x89 && buf[1] == 'P' && buf[2] == 'N' && buf[3] == 'G') {
        return true;
    }
    
    /* JPEG: FF D8 FF */
    if (buf[0] == 0xFF && buf[1] == 0xD8 && buf[2] == 0xFF) {
        return true;
    }
    
    /* GIF: GIF87a or GIF89a */
    if (buf[0] == 'G' && buf[1] == 'I' && buf[2] == 'F' && buf[3] == '8') {
        return true;
    }
    
    /* BMP: BM */
    if (buf[0] == 'B' && buf[1] == 'M') {
        return true;
    }
    
    return false;
}

/* Check for HTML content */
static bool looks_like_html(const char *buf, size_t len) {
    /* Skip leading whitespace */
    size_t i = 0;
    while (i < len && isspace((unsigned char)buf[i])) i++;
    
    if (i >= len) return false;
    
    /* Check for DOCTYPE or common HTML tags */
    const char *p = buf + i;
    size_t remaining = len - i;
    
    /* Case-insensitive checks */
    if (remaining >= 9 && strncasecmp(p, "<!DOCTYPE", 9) == 0) return true;
    if (remaining >= 5 && strncasecmp(p, "<html", 5) == 0) return true;
    if (remaining >= 5 && strncasecmp(p, "<head", 5) == 0) return true;
    if (remaining >= 5 && strncasecmp(p, "<body", 5) == 0) return true;
    if (remaining >= 5 && strncasecmp(p, "<?xml", 5) == 0) return true;
    
    /* Look for HTML tags anywhere in first chunk */
    if (strstr(buf, "<html") || strstr(buf, "<HTML") ||
        strstr(buf, "<div") || strstr(buf, "<DIV") ||
        strstr(buf, "<span") || strstr(buf, "<SPAN") ||
        strstr(buf, "<p>") || strstr(buf, "<P>")) {
        return true;
    }
    
    return false;
}

ajita_format_t detect_from_content(const char *buf, size_t len) {
    if (!buf || len == 0) return FORMAT_UNKNOWN;
    
    /* Check for binary image formats first */
    if (is_image_magic((const unsigned char *)buf, len)) {
        return FORMAT_IMAGE;
    }
    
    /* Check for HTML */
    if (looks_like_html(buf, len)) {
        return FORMAT_HTML;
    }
    
    /* Default to Markdown for text content */
    return FORMAT_MARKDOWN;
}

/* ========== Utilities ========== */

const char *format_name(ajita_format_t fmt) {
    switch (fmt) {
        case FORMAT_MARKDOWN: return "Markdown";
        case FORMAT_HTML:     return "HTML";
        case FORMAT_IMAGE:    return "Image";
        case FORMAT_TEXT:     return "Text";
        default:              return "Unknown";
    }
}
