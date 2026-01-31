/*
 * markdown.h - Markdown rendering for ajita
 * 
 * Supports GitHub Flavored Markdown (GFM).
 */

#ifndef AJITA_FORMAT_MARKDOWN_H
#define AJITA_FORMAT_MARKDOWN_H

#include "../ajita.h"

/* Render Markdown file */
ajita_result_t markdown_render_file(const char *path, const ajita_options_t *opts);

/* Render Markdown from stream */
ajita_result_t markdown_render_stream(FILE *fp, const ajita_options_t *opts);

/* Render Markdown from string */
ajita_result_t markdown_render_string(const char *content, const ajita_options_t *opts);

#endif /* AJITA_FORMAT_MARKDOWN_H */
