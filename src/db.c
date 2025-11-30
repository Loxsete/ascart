#include "ascart.h"
#include "db.h"
#include "pkg.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <unistd.h>
#include <sys/stat.h>


int db_init(void) {
    mkdir(PKG_DB_PATH, 0755);
    mkdir(PKG_CACHE_PATH, 0755);
    return 0;
}

void make_pkgid(const char *name, const char *version, PkgId out) {
    snprintf(out, sizeof(PkgId), "%s--%s", name, version);
}

int is_version_installed(const char *name, const char *version) {
    PkgId id;
    make_pkgid(name, version, id);
    char path[512];
    snprintf(path, sizeof(path), "%s/%s.installed", PKG_DB_PATH, id);
    return access(path, F_OK) == 0;
}

int is_package_installed_any_version(const char *name) {
    DIR *d = opendir(PKG_DB_PATH);
    if (!d) return 0;

    size_t namelen = strlen(name);
    struct dirent *e;
    while ((e = readdir(d))) {
        if (strstr(e->d_name, ".installed") &&
            strncmp(e->d_name, name, namelen) == 0 &&
            e->d_name[namelen] == '-' && e->d_name[namelen + 1] == '-') {
            closedir(d);
            return 1;
        }
    }
    closedir(d);
    return 0;
}

Package *read_installed_package_by_id(const char *pkgid) {
    char path[512];
    snprintf(path, sizeof(path), "%s/%s.installed", PKG_DB_PATH, pkgid);
    FILE *f = fopen(path, "r");
    if (!f) return NULL;

    Package *pkg = calloc(1, sizeof(Package));
    if (!pkg) { fclose(f); return NULL; }

    char line[1024];
    while (fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\n")] = '\0';
        if (strncmp(line, "name=", 5) == 0)        strncpy(pkg->name, line + 5, sizeof(pkg->name) - 1);
        else if (strncmp(line, "version=", 8) == 0) strncpy(pkg->version, line + 8, sizeof(pkg->version) - 1);
        else if (strncmp(line, "arch=", 5) == 0)    strncpy(pkg->arch, line + 5, sizeof(pkg->arch) - 1);
        else if (strncmp(line, "description=", 12) == 0) strncpy(pkg->description, line + 12, sizeof(pkg->description) - 1);
        else if (strncmp(line, "depends=", 8) == 0) strncpy(pkg->depends, line + 8, sizeof(pkg->depends) - 1);
        else if (strncmp(line, "size=", 5) == 0)    pkg->size = atol(line + 5);
        else if (strncmp(line, "install_time=", 13) == 0) pkg->install_time = atol(line + 13);
    }
    fclose(f);
    return pkg;
}

Package *read_installed_package(const char *name) {
    DIR *d = opendir(PKG_DB_PATH);
    if (!d) return NULL;

    size_t namelen = strlen(name);
    struct dirent *e;
    Package *found = NULL;

    while ((e = readdir(d)) && !found) {
        if (strstr(e->d_name, ".installed") &&
            strncmp(e->d_name, name, namelen) == 0 &&
            e->d_name[namelen] == '-' && e->d_name[namelen + 1] == '-') {

            char pkgid[256];
            snprintf(pkgid, sizeof(pkgid), "%.*s",
                     (int)(strstr(e->d_name, ".installed") - e->d_name), e->d_name);
            found = read_installed_package_by_id(pkgid);
        }
    }
    closedir(d);
    return found;
}

int mark_installed_id(const char *pkgid, const Package *pkg) {
    char path[512];
    snprintf(path, sizeof(path), "%s/%s.installed", PKG_DB_PATH, pkgid);
    FILE *f = fopen(path, "w");
    if (!f) return -1;

    time_t now = time(NULL);
    fprintf(f, "name=%s\n", pkg->name);
    fprintf(f, "version=%s\n", pkg->version);
    fprintf(f, "arch=%s\n", pkg->arch[0] ? pkg->arch : "x86_64");
    fprintf(f, "description=%s\n", pkg->description[0] ? pkg->description : "");
    fprintf(f, "depends=%s\n", pkg->depends[0] ? pkg->depends : "");
    fprintf(f, "size=%zu\n", pkg->size);
    fprintf(f, "install_time=%ld\n", (long)now);
    fclose(f);
    return 0;
}

int unmark_installed_id(const char *pkgid) {
    char path[512];
    snprintf(path, sizeof(path), "%s/%s.installed", PKG_DB_PATH, pkgid);
    return unlink(path);
}

int parse_pkgid(const char *pkgid, char *name_out, char *version_out) {
    const char *sep = strstr(pkgid, "--");
    if (!sep) return -1;

    size_t namelen = sep - pkgid;
    if (namelen >= 256) return -1;

    strncpy(name_out, pkgid, namelen);
    name_out[namelen] = '\0';
    strncpy(version_out, sep + 2, 255);
    version_out[255] = '\0';
    return 0;
}
