#ifndef PKG_H
#define PKG_H

/* read metadata from local archive (.tar.xz) */
Package *read_package_info(const char *archive_path);

/* check deps (simple: just installed?) */
int check_dependencies(const char *depends);

/* conflict detection via .files db */
int check_conflicts(const char *package_name);

/* extract to /, log files to .files */
int extract_package(const char *package_name);

#endif
