#include "text.h"

#include <string.h>

size_t text_utf8_decode(const char *s, uint32_t *codepoint)
{
    const unsigned char *p = (const unsigned char *)s;
    uint32_t cp;
    size_t len;
    if (p[0] < 0x80) {
        cp = p[0];
        len = 1;
    } else if ((p[0] & 0xE0) == 0xC0) {
        cp = p[0] & 0x1F;
        len = 2;
    } else if ((p[0] & 0xF0) == 0xE0) {
        cp = p[0] & 0x0F;
        len = 3;
    } else if ((p[0] & 0xF8) == 0xF0) {
        cp = p[0] & 0x07;
        len = 4;
    } else {
        *codepoint = 0xFFFD;
        return 1;
    }
    for (size_t i = 1; i < len; i++) {
        if ((p[i] & 0xC0) != 0x80) {
            *codepoint = 0xFFFD;
            return 1;
        }
        cp = (cp << 6) | (p[i] & 0x3F);
    }
    /* Reject overlong forms, surrogates and out-of-range values. */
    static const uint32_t minimum[] = {0, 0, 0x80, 0x800, 0x10000};
    if (cp < minimum[len] || cp > 0x10FFFF ||
        (cp >= 0xD800 && cp <= 0xDFFF)) {
        *codepoint = 0xFFFD;
        return 1;
    }
    *codepoint = cp;
    return len;
}

size_t text_utf8_encode(uint32_t cp, char *out)
{
    unsigned char *p = (unsigned char *)out;
    if (cp < 0x80) {
        p[0] = (unsigned char)cp;
        return 1;
    }
    if (cp < 0x800) {
        p[0] = (unsigned char)(0xC0 | (cp >> 6));
        p[1] = (unsigned char)(0x80 | (cp & 0x3F));
        return 2;
    }
    if (cp < 0x10000) {
        p[0] = (unsigned char)(0xE0 | (cp >> 12));
        p[1] = (unsigned char)(0x80 | ((cp >> 6) & 0x3F));
        p[2] = (unsigned char)(0x80 | (cp & 0x3F));
        return 3;
    }
    p[0] = (unsigned char)(0xF0 | (cp >> 18));
    p[1] = (unsigned char)(0x80 | ((cp >> 12) & 0x3F));
    p[2] = (unsigned char)(0x80 | ((cp >> 6) & 0x3F));
    p[3] = (unsigned char)(0x80 | (cp & 0x3F));
    return 4;
}

bool text_utf8_valid(const char *s)
{
    if (!s)
        return false;
    while (*s) {
        uint32_t cp;
        size_t len = text_utf8_decode(s, &cp);
        if (cp == 0xFFFD) {
            /* A genuine U+FFFD is valid; anything else is not. */
            if (!((unsigned char)s[0] == 0xEF &&
                  (unsigned char)s[1] == 0xBF &&
                  (unsigned char)s[2] == 0xBD))
                return false;
            len = 3;
        }
        s += len;
    }
    return true;
}

size_t text_utf8_count(const char *s)
{
    size_t count = 0;
    if (!s)
        return 0;
    while (*s) {
        uint32_t cp;
        s += text_utf8_decode(s, &cp);
        count++;
    }
    return count;
}

static size_t sanitize_impl(char *dst, size_t dst_size, const char *src,
                            bool ascii)
{
    if (!dst || dst_size == 0)
        return 0;
    dst[0] = '\0';
    if (!src)
        return 0;
    size_t used = 0;
    const char *p = src;
    while (*p) {
        uint32_t cp;
        size_t len = text_utf8_decode(p, &cp);
        p += len;
        if (cp == '\t' || cp == '\n' || cp == '\r')
            cp = ' ';
        else if (cp < 0x20 || cp == 0x7F)
            continue;
        char encoded[4];
        size_t out_len;
        if (ascii && cp > 0x7E) {
            encoded[0] = '?';
            out_len = 1;
        } else {
            out_len = text_utf8_encode(cp, encoded);
        }
        if (used + out_len >= dst_size)
            break;
        memcpy(dst + used, encoded, out_len);
        used += out_len;
        dst[used] = '\0';
    }
    return used;
}

size_t text_sanitize(char *dst, size_t dst_size, const char *src)
{
    return sanitize_impl(dst, dst_size, src, false);
}

size_t text_ascii(char *dst, size_t dst_size, const char *src)
{
    return sanitize_impl(dst, dst_size, src, true);
}

bool text_fit(char *dst, size_t dst_size, const char *src,
              float max_width, text_measure_fn measure, void *ctx,
              bool ascii)
{
    if (!dst || dst_size == 0)
        return false;
    dst[0] = '\0';
    if (!src || !measure)
        return false;

    char clean[1024];
    if (ascii)
        text_ascii(clean, sizeof clean, src);
    else
        text_sanitize(clean, sizeof clean, src);

    if (measure(ctx, clean) <= max_width) {
        size_t n = strlen(clean);
        if (n >= dst_size)
            n = dst_size - 1;
        memcpy(dst, clean, n);
        dst[n] = '\0';
        return strlen(clean) < dst_size;
    }

    const char *ellipsis = ascii ? "..." : "\xE2\x80\xA6";
    size_t ellipsis_len = strlen(ellipsis);
    if (ellipsis_len >= dst_size)
        return false;

    /* Longest codepoint prefix that fits with the ellipsis. */
    size_t best = 0;
    size_t pos = 0;
    char trial[1024];
    while (clean[pos]) {
        uint32_t cp;
        size_t len = text_utf8_decode(clean + pos, &cp);
        size_t next = pos + len;
        if (next + ellipsis_len >= sizeof trial)
            break;
        memcpy(trial, clean, next);
        memcpy(trial + next, ellipsis, ellipsis_len + 1);
        if (measure(ctx, trial) > max_width)
            break;
        best = next;
        pos = next;
    }
    if (best + ellipsis_len >= dst_size)
        best = dst_size - ellipsis_len - 1;
    /* Never split a sequence when clamping to dst. */
    while (best > 0 && (clean[best] & 0xC0) == 0x80)
        best--;
    memcpy(dst, clean, best);
    memcpy(dst + best, ellipsis, ellipsis_len + 1);
    return false;
}

bool text_backspace(char *s)
{
    if (!s || !*s)
        return false;
    size_t pos = 0, last = 0;
    while (s[pos]) {
        uint32_t cp;
        last = pos;
        pos += text_utf8_decode(s + pos, &cp);
    }
    s[last] = '\0';
    return true;
}

bool text_append(char *dst, size_t dst_size, const char *bytes, size_t len)
{
    if (!dst || dst_size == 0 || !bytes || len == 0)
        return false;
    char incoming[64];
    if (len >= sizeof incoming)
        return false;
    memcpy(incoming, bytes, len);
    incoming[len] = '\0';
    if (!text_utf8_valid(incoming))
        return false;
    const char *p = incoming;
    while (*p) {
        uint32_t cp;
        p += text_utf8_decode(p, &cp);
        if (cp < 0x20 || cp == 0x7F)
            return false;
    }
    size_t used = strlen(dst);
    if (used + len >= dst_size)
        return false;
    memcpy(dst + used, incoming, len + 1);
    return true;
}
