#include "palette.h"
#include <assert.h>
int main(void){assert(palette_contrast(aurora_colors.primary,aurora_colors.on_primary)>=4.5);assert(palette_contrast(aurora_colors.surface,aurora_colors.muted)>=4.5);unsigned char rgb[]={240,80,40,240,80,40,40,80,240};assert(palette_extract(rgb,3)==0xf05028);assert(palette_accent_valid("1177aa"));assert(!palette_accent_valid("#1177aa"));for(unsigned i=0;i<256;i+=17)for(int l=0;l<2;l++){palette_apply(i*0x010101u,l);assert(palette_contrast(aurora_colors.primary,aurora_colors.on_primary)>=4.5);assert(palette_contrast(aurora_colors.bg,aurora_colors.text)>=4.5);assert(palette_contrast(aurora_colors.surface,aurora_colors.text)>=4.5);assert(palette_contrast(aurora_colors.tonal,aurora_colors.ink)>=4.5);}
 /* Saturated accent hues, both themes: WCAG AA for text pairs. */
 static const unsigned hues[]={0xff0000,0xff8000,0xffff00,0x00ff00,0x00ffff,0x0000ff,0xff00ff,0x9853e7,0x1177aa,0x22aa55};
 for(unsigned i=0;i<sizeof hues/sizeof hues[0];i++)for(int l=0;l<2;l++){palette_apply(hues[i],l);assert(palette_contrast(aurora_colors.primary,aurora_colors.on_primary)>=4.5);assert(palette_contrast(aurora_colors.bg,aurora_colors.muted)>=4.5);assert(palette_contrast(aurora_colors.surface,aurora_colors.muted)>=4.5);}
 return 0;}
