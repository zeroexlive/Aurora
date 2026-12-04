#include "palette.h"
#include <string.h>
#include <math.h>
#include <ctype.h>
#include <stdlib.h>
#include <stdio.h>
aurora_palette aurora_colors={0x291e46,0x51416f,0x8e78af,0x211831,0x8f4ae0,0xffffff,0xd9c8eb,0x241739,0xffffff,0xded1f0};
static unsigned ch(uint32_t c,int s){return (c>>s)&255;}
static uint32_t mix(uint32_t a,uint32_t b,unsigned p){uint32_t c=0;for(int s=0;s<=16;s+=8)c|=((ch(a,s)*(100-p)+ch(b,s)*p+50)/100)<<s;return c;}
static double lin(unsigned c){double x=c/255.0;return x<=0.04045?x/12.92:pow((x+0.055)/1.055,2.4);}
static double lum(uint32_t c){return .2126*lin(ch(c,16))+.7152*lin(ch(c,8))+.0722*lin(ch(c,0));}
double palette_contrast(uint32_t a,uint32_t b){double x=lum(a),y=lum(b);return (fmax(x,y)+.05)/(fmin(x,y)+.05);}
bool palette_accent_valid(const char*s){if(!s)return false;if(!strcmp(s,"auto"))return true;if(strlen(s)!=6)return false;for(int i=0;i<6;i++)if(!isxdigit((unsigned char)s[i]))return false;return true;}
uint32_t palette_parse(const char*s){return palette_accent_valid(s)&&strcmp(s,"auto")?(uint32_t)strtoul(s,NULL,16):0x9853e7;}
uint32_t palette_extract(const unsigned char *rgb,size_t n){if(!rgb||!n)return 0x9853e7;unsigned counts[512]={0},r[512]={0},g[512]={0},b[512]={0};size_t step=1+(n-1)/4096;for(size_t i=0;i<n;i+=step){unsigned x=rgb[3*i],y=rgb[3*i+1],z=rgb[3*i+2];unsigned hi=x>y?x:y,lo=x<y?x:y;if(z>hi)hi=z;if(z<lo)lo=z;if(hi-lo<24||hi<45)continue;unsigned k=(x>>5)*64+(y>>5)*8+(z>>5);counts[k]++;r[k]+=x;g[k]+=y;b[k]+=z;}unsigned best=0;for(unsigned i=1;i<512;i++)if(counts[i]>counts[best])best=i;if(!counts[best])return 0x9853e7;return (r[best]/counts[best]<<16)|(g[best]/counts[best]<<8)|(b[best]/counts[best]);}
void palette_apply(uint32_t seed,bool light){aurora_palette p;seed&=0xffffff;p.bg=mix(seed,light?0xffffff:0x101018,light?90:86);p.surface=mix(seed,light?0xffffff:0x191923,light?86:76);p.shadow=mix(seed,light?0xdedee3:0x080810,90);p.border=mix(seed,light?0x777777:0xaaaaaa,55);p.text=light?0x1d1430:0xffffff;p.muted=light?mix(seed,0x2b2140,30):mix(seed,0xffffff,25);p.tonal=mix(seed,0xffffff,78);p.ink=0x101018;p.primary=seed;p.on_primary=0xffffff;for(unsigned i=0;i<100&&palette_contrast(p.primary,p.on_primary)<4.5;i++)p.primary=mix(seed,0x000000,i+1);{uint32_t base=p.muted;for(unsigned i=0;i<100&&(palette_contrast(p.muted,p.surface)<4.5||palette_contrast(p.muted,p.bg)<4.5);i++)p.muted=mix(base,light?0x000000:0xffffff,i+1);}aurora_colors=p;}

/* Standalone apps: apply the user's theme/accent settings so
 * Files/Settings/etc. match the shell instead of default dark. */
static bool read_setting(const char *key, char *out, size_t size)
{
    const char *config = getenv("XDG_CONFIG_HOME");
    const char *home = getenv("HOME");
    char path[1024];
    int written;
    if (config && config[0] == '/')
        written = snprintf(path, sizeof path,
                           "%s/aurora-native/%s", config, key);
    else if (home && home[0] == '/')
        written = snprintf(path, sizeof path,
                           "%s/.config/aurora-native/%s", home,
                           key);
    else
        return false;
    if (written < 0 || (size_t)written >= sizeof path)
        return false;
    FILE *f = fopen(path, "r");
    if (!f)
        return false;
    bool ok = fgets(out, (int)size, f) != NULL;
    fclose(f);
    if (ok)
        out[strcspn(out, "\r\n")] = '\0';
    return ok;
}

void palette_apply_from_settings(void)
{
    char theme[32] = "light", accent[32] = "auto";
    read_setting("theme", theme, sizeof theme);
    read_setting("accent", accent, sizeof accent);
    palette_apply(palette_parse(accent),
                  strcmp(theme, "dark") != 0);
}
