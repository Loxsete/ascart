#include "ascart.h"
#include "util.h"
#include <ctype.h>
#include <archive.h>
#include <archive_entry.h>

/* trim leading/trailing whitespace */


int is_pinned_name(const char *name) {
    const char *last = strrchr(name, '-');
    if (!last) return 0;
    const char *h = last + 1;
    size_t len = strlen(h);
    if (len < 32 || len > 64) return 0;
    for (size_t i = 0; i < len; ++i)
        if (!isxdigit((unsigned char)h[i]))
            return 0;
    return 1;
}

int resolve_asc_name(const char *name, char *out, size_t outsz) {
    if (is_pinned_name(name)) {
        snprintf(out, outsz, "%s", name);
        return 0;
    }

    char dbpath[512];
    snprintf(dbpath, sizeof(dbpath), "%s/repo.db", PKG_DB_PATH);
    FILE *f = fopen(dbpath, "r");
    if (!f) {
        fprintf(stderr, "repo.db not found\n");
        return -1;
    }

    char line[1024];
    char version[128] = "", hash[128] = "";
    while (fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\n")] = 0;
        if (strncmp(line, "name=", 5) == 0 && strcmp(line + 5, name) == 0) {
            while (fgets(line, sizeof(line), f)) {
                line[strcspn(line, "\n")] = 0;
                if (strncmp(line, "version=", 8) == 0)
                    strncpy(version, line + 8, sizeof(version) - 1);
                else if (strncmp(line, "hash=", 5) == 0 || strncmp(line, "sha256=", 7) == 0)
                    strncpy(hash, strchr(line, '=') + 1, sizeof(hash) - 1);
                else if (strncmp(line, "name=", 5) == 0)
                    break;
                if (version[0] && hash[0]) break;
            }
            break;
        }
    }
    fclose(f);

    if (!version[0] || !hash[0]) {
        fprintf(stderr, "can't resolve %s: version/hash missing\n", name);
        return -1;
    }

    /* sanitize hash: keep hex only */
    char clean_hash[128] = "";
    size_t ci = 0;
    for (size_t i = 0; hash[i] && ci + 1 < sizeof(clean_hash); ++i)
        if (isxdigit((unsigned char)hash[i]))
            clean_hash[ci++] = hash[i];
    clean_hash[ci] = '\0';

    if (!ci) {
        fprintf(stderr, "invalid hash for %s\n", name);
        return -1;
    }

    snprintf(out, outsz, "%s-%s-%s", name, version, clean_hash);
    return 0;
}

/* libarchive helper: copy from r to w */
int copy_data(struct archive *ar, struct archive *aw) {
    const void *buf;
    size_t sz;
    la_int64_t off;
    for (;;) {
        int r = archive_read_data_block(ar, &buf, &sz, &off);
        if (r == ARCHIVE_EOF) return ARCHIVE_OK;
        if (r < ARCHIVE_OK) return r;
        r = archive_write_data_block(aw, buf, sz, off);
        if (r < ARCHIVE_OK) return r;
    }
}
