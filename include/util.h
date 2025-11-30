#ifndef UTIL_H
#define UTIL_H

#include <archive.h>      
#include <archive_entry.h>

/* basic string/path helpers */
int is_pinned_name(const char *name);
int resolve_asc_name(const char *name, char *out, size_t outsz);
int copy_data(struct archive *ar, struct archive *aw);

#endif
