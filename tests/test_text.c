#include "text.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

/* Fake proportional measure: narrow i/l/space, wide W, UTF-8 = 10. */
static float measure(void *ctx, const char *text)
{
    (void)ctx;
    float width = 0;
    const char *p = text;
    while (*p) {
        uint32_t cp;
        p += text_utf8_decode(p, &cp);
        if (cp == 'i' || cp == 'l' || cp == ' ')
            width += 3;
        else if (cp == 'W')
            width += 14;
        else if (cp > 127)
            width += 10;
        else
            width += 7;
    }
    return width;
}

int main(void)
{
    char out[256];

    assert(text_utf8_valid("plain ascii"));
    assert(text_utf8_valid("caf\xC3\xA9 \xE2\x80\xA6"));
    assert(!text_utf8_valid("bad \xC3\x28"));
    assert(!text_utf8_valid("overlong \xC0\x80"));
    assert(text_utf8_count("a\xC3\xA9\xE2\x82\xAC") == 3);

    /* Invalid bytes become U+FFFD, controls are dropped. */
    text_sanitize(out, sizeof out, "a\xFF" "b\tc\x01" "d");
    assert(!strcmp(out, "a\xEF\xBF\xBD" "b cd"));
    assert(text_utf8_valid(out));

    /* ASCII fallback for bitmap fonts. */
    text_ascii(out, sizeof out, "caf\xC3\xA9");
    assert(!strcmp(out, "caf?"));

    /* Measured fit: full text when it fits. */
    assert(text_fit(out, sizeof out, "Wi", 20, measure, NULL, false));
    assert(!strcmp(out, "Wi"));

    /* Truncation cuts at a codepoint boundary and adds ellipsis. */
    assert(!text_fit(out, sizeof out, "WWWWWW", 40, measure, NULL, false));
    assert(!strcmp(out, "WW\xE2\x80\xA6"));
    assert(text_utf8_valid(out));

    /* Multi-byte characters are never split. */
    assert(!text_fit(out, sizeof out,
                     "\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9\xC3\xA9",
                     25, measure, NULL, false));
    assert(text_utf8_valid(out));
    assert(strstr(out, "\xE2\x80\xA6") != NULL);

    /* ASCII mode uses three dots. */
    assert(!text_fit(out, sizeof out, "WWWWWW", 40, measure, NULL, true));
    assert(!strcmp(out, "W..."));

    /* Backspace removes a whole codepoint. */
    char query[64] = "caf\xC3\xA9";
    assert(text_backspace(query));
    assert(!strcmp(query, "caf"));
    assert(text_backspace(query));
    assert(!strcmp(query, "ca"));

    /* Append accepts UTF-8, rejects controls and overflow. */
    char buf[16] = "caf";
    assert(text_append(buf, sizeof buf, "\xC3\xA9", 2));
    assert(!strcmp(buf, "caf\xC3\xA9"));
    assert(!text_append(buf, sizeof buf, "\x01", 1));
    assert(!text_append(buf, sizeof buf, "\xFF", 1));
    char small[6] = "abcde";
    assert(!text_append(small, sizeof small, "f", 1));

    puts("UTF-8 sanitize, measured fit and editing passed");
    return 0;
}
