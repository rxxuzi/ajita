/*
 * html.h - HTML rendering for ajita
 * 
 * Basic HTML rendering with support for common tags.
 */

#ifndef AJITA_FORMAT_HTML_H
#define AJITA_FORMAT_HTML_H

#include "../ajita.h"

/* Render HTML file */
ajita_result_t html_render_file(const char *path, const ajita_options_t *opts);

/* Render HTML from stream */
ajita_result_t html_render_stream(FILE *fp, const ajita_options_t *opts);

/* Render HTML from string */
ajita_result_t html_render_string(const char *content, const ajita_options_t *opts);

#endif /* AJITA_FORMAT_HTML_H */
