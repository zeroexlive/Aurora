#ifndef AURORA_TEXT_H
#define AURORA_TEXT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 * UTF-8 text helpers for shell labels and search input.
 *
 * All functions treat input as untrusted: invalid sequences and
 * control characters are replaced or dropped, and truncation never
 * splits a multi-byte sequence. text_fit() truncates by measured
 * pixel width using a caller-supplied measure callback, appending
 * an ellipsis when text was cut.
 */

/* Decode one codepoint. Returns bytes consumed (>=1); invalid input
 * yields U+FFFD and consumes one byte. */
size_t text_utf8_decode(const char *s, uint32_t *codepoint);

/* Encode one codepoint into out (at least 4 bytes). Returns length. */
size_t text_utf8_encode(uint32_t codepoint, char *out);

bool text_utf8_valid(const char *s);
size_t text_utf8_count(const char *s);

/* Copy src to dst replacing invalid bytes with U+FFFD and dropping
 * control characters (tab/newline become spaces). Always
 * NUL-terminates when dst_size > 0. Returns bytes written. */
size_t text_sanitize(char *dst, size_t dst_size, const char *src);

/* Like text_sanitize but for bitmap-font fallback: codepoints
 * outside printable ASCII become '?'. */
size_t text_ascii(char *dst, size_t dst_size, const char *src);

typedef float (*text_measure_fn)(void *ctx, const char *text);

/* Fit src into max_width pixels. If it does not fit, cut at a
 * codepoint boundary and append an ellipsis (U+2026, or "..." when
 * ascii is true). Returns true when the full text fits. */
bool text_fit(char *dst, size_t dst_size, const char *src,
              float max_width, text_measure_fn measure, void *ctx,
              bool ascii);

/* Remove the last codepoint from a NUL-terminated string in place.
 * Returns false when the string is empty. */
bool text_backspace(char *s);

/* Append bytes to dst if they form printable text (no controls).
 * Returns false without changes when they do not fit or are invalid. */
bool text_append(char *dst, size_t dst_size, const char *bytes, size_t len);

#endif
