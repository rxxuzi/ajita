/*
 * detect.h - Format detection for ajita
 */

#ifndef AJITA_DETECT_H
#define AJITA_DETECT_H

#include "ajita.h"

/* Detect format from file path (extension) */
ajita_format_t detect_from_path(const char *path);

/* Detect format from content (magic bytes, tags) */
ajita_format_t detect_from_content(const char *buf, size_t len);

/* Get format name string */
const char *format_name(ajita_format_t fmt);

#endif /* AJITA_DETECT_H */
