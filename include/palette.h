#ifndef AURORA_PALETTE_H
#define AURORA_PALETTE_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
typedef struct { uint32_t bg,surface,border,shadow,primary,on_primary,tonal,ink,text,muted; } aurora_palette;
extern aurora_palette aurora_colors;
bool palette_accent_valid(const char *s);
uint32_t palette_parse(const char *s);
uint32_t palette_extract(const unsigned char *rgb,size_t pixels);
void palette_apply(uint32_t seed,bool light);
void palette_apply_from_settings(void);
double palette_contrast(uint32_t a,uint32_t b);
#endif
