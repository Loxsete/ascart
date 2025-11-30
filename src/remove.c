// src/remove.c
#include "ascart.h"
#include "remove.h"
#include "db.h"
#include "log.h"
#include <stdio.h>
#include <string.h>
#include <dirent.h>
#include <unistd.h>

int remove_package(const char *spec) {
    char name[256] = {0}, version[128] = {0};
    const char *at = strchr(spec, '@');

    if (at) {
        size_t len = at - spec;
        strncpy(name, spec, len);
        name[len] = '\0';
        strcpy(version, at + 1);
    } else {
        strcpy(name, spec);
    }

    if (version[0]) {
        if (!is_version_installed(name, version)) {
            printf("%s-%s is not installed\n", name, version);
            return -1;
        }

        PkgId pkgid;
        make_pkgid(name, version, pkgid);

       char files_path[512];
        snprintf(files_path, sizeof(files_path), "%s/%s.files", PKG_DB_PATH, pkgid);
        unlink(files_path);

        unmark_installed_id(pkgid);
        log_action("remove", pkgid, 0);
        printf("Removed %s-%s\n", name, version);
    } else {
        DIR *d = opendir(PKG_DB_PATH);
        if (!d) {
            printf("no versions of %s found\n", name);
            return -1;
        }

        struct dirent *e;
        int removed = 0;

        while ((e = readdir(d))) {
            if (!strstr(e->d_name, ".installed")) continue;

            char pkgid[256];
            snprintf(pkgid, sizeof(pkgid), "%.*s",
                     (int)(strstr(e->d_name, ".installed") - e->d_name), e->d_name);

            char inst_name[256], inst_ver[128];
            if (parse_pkgid(pkgid, inst_name, inst_ver) != 0) continue;
            if (strcmp(inst_name, name) != 0) continue;

            char files_path[512];
            snprintf(files_path, sizeof(files_path), "%s/%s.files", PKG_DB_PATH, pkgid);
            unlink(files_path);

            unmark_installed_id(pkgid);
            log_action("remove", pkgid, 0);
            printf("Removed %s-%s\n", name, inst_ver);
            removed++;
        }
        closedir(d);

        if (!removed) {
            printf("no versions of %s installed\n", name);
            return -1;
        }
    }
    return 0;
}
