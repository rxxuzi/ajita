/*
 * image.c - Image rendering for ajita
 * 
 * Uses mango library for half-block character rendering.
 */

/* stb implementations (only include once in entire project) */
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_RESIZE_IMPLEMENTATION
#define MANGO_IMPLEMENTATION

#include "image.h"
#include "mango.h"

ajita_result_t image_render_file(const char *path, int max_width) {
    if (!path) return AJITA_ERR_FILE;
    
    mango_options_t opts = mango_default_options();
    opts.max_width = max_width > 0 ? max_width : 60;
    opts.padding = 2;
    
    mango_result_t result = mango_render_file(path, opts);
    
    if (!result.success) {
        fprintf(stderr, "ajita: %s: %s\n", path, result.error);
        return AJITA_ERR_RENDER;
    }
    
    return AJITA_OK;
}

ajita_result_t image_render_buffer(const unsigned char *data, size_t len, int max_width) {
    if (!data || len == 0) return AJITA_ERR_FILE;
    
    /* Load image from memory */
    int width, height, channels;
    unsigned char *img = stbi_load_from_memory(data, (int)len, &width, &height, &channels, 4);
    
    if (!img) {
        return AJITA_ERR_FORMAT;
    }
    
    mango_options_t opts = mango_default_options();
    opts.max_width = max_width > 0 ? max_width : 60;
    opts.padding = 2;
    
    mango_result_t result = mango_render_rgba(img, width, height, opts);
    stbi_image_free(img);
    
    return result.success ? AJITA_OK : AJITA_ERR_RENDER;
}

bool image_is_supported(const char *path) {
    return mango_is_supported(path);
}
