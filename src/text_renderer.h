#ifndef TEXT_RENDERER_H
#define TEXT_RENDERER_H

#include "xport.h"

extern const uint8 text_format_prefix[9];

void text_render_initialize_state(void);

uint32 text_render_with_page(const uint8 *text, uint32 *tex_page_output, ...);
uint32 text_render_native(const uint8 *text, ...);
uint32 text_render_native_strings(const uint8 *text, ...);

void *text_copy_to_buffer(void *dst, const uint8 *src);

#endif
