#ifndef AURORA_SETTINGS_H
#define AURORA_SETTINGS_H
#include <stdbool.h>
#include <stddef.h>
/* Values are enumerated, one private file per key. */
bool settings_read(const char *key,char *out,size_t cap);
bool settings_write(const char *key,const char *value);
#endif
