/* ascart.h — lightweight Nix-style package manager */
#ifndef ASCART_H
#define ASCART_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <time.h>
#include <ctype.h>

/* default paths */
#define PKG_DB_PATH_DEFAULT    "/var/db/ascart"
#define PKG_CACHE_PATH_DEFAULT "/var/cache/ascart"

/* config paths (mutable at runtime) */
extern char PKG_DB_PATH[256];
extern char PKG_CACHE_PATH[256];
extern char PKG_REPO_URL[512];

/* package metadata */
typedef struct {
    char name[256];
    char version[64];
    char arch[16];
    char depends[1024];
    char description[512];
    size_t size;
    time_t install_time;
} Package;


/* trim leading/trailing whitespace in-place */
static inline void trim(char *s) {
    if (!s || !*s) return;
    char *p = s;
    while (isspace((unsigned char)*p)) p++;
    if (p != s) memmove(s, p, strlen(p) + 1);
    char *end = s + strlen(s) - 1;
    while (end >= s && isspace((unsigned char)*end)) *end-- = '\0';
}

#endif /* ASCART_H */
