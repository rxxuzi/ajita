/*
 * image.h - Image rendering for ajita
 */

#ifndef AJITA_FORMAT_IMAGE_H
#define AJITA_FORMAT_IMAGE_H

#include "../ajita.h"

/* Render image file to terminal */
ajita_result_t image_render_file(const char *path, int max_width);

/* Render image from memory buffer */
ajita_result_t image_render_buffer(const unsigned char *data, size_t len, int max_width);

/* Check if file extension is supported image format */
bool image_is_supported(const char *path);

#endif /* AJITA_FORMAT_IMAGE_H */
