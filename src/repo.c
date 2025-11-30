#include "ascart.h"
#include "repo.h"
#include "pkg.h"
#include "db.h"
#include "log.h"
#include "util.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <dirent.h>
#include <unistd.h>

int sync_repository(void) {
    char cmd[1024];
    snprintf(cmd, sizeof(cmd),
             "curl -L -o %s/repo.db.tmp %s/repo.db && "
             "mv %s/repo.db.tmp %s/repo.db",
             PKG_DB_PATH, PKG_REPO_URL, PKG_DB_PATH, PKG_DB_PATH);
    if (system(cmd)) {
        fprintf(stderr, "repo sync failed\n");
        return -1;
    }
    log_action("sync", "repository", 0);
    return 0;
}

int download_package(const char *spec, char *out_path, size_t out_size) {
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

    char fullname[512] = {0};
    char db_path[512];
    snprintf(db_path, sizeof(db_path), "%s/repo.db", PKG_DB_PATH);

    FILE *f = fopen(db_path, "r");
    if (f) {
        char line[1024];
        int in_pkg = 0;
        char pkg_name[256] = {0}, pkg_version[128] = {0};
        while (fgets(line, sizeof(line), f)) {
            line[strcspn(line, "\n")] = '\0';

            if (strncmp(line, "name=", 5) == 0) {
                strncpy(pkg_name, line + 5, sizeof(pkg_name) - 1);
                pkg_name[sizeof(pkg_name) - 1] = '\0';
                in_pkg = (strcmp(pkg_name, name) == 0);
            } else if (in_pkg && strncmp(line, "version=", 8) == 0) {
                strncpy(pkg_version, line + 8, sizeof(pkg_version) - 1);
                pkg_version[sizeof(pkg_version) - 1] = '\0';
                if (version[0] && strcmp(pkg_version, version) != 0)
                    in_pkg = 0;
            } else if (in_pkg && strncmp(line, "fullname=", 9) == 0) {
                strncpy(fullname, line + 9, sizeof(fullname) - 1);
                fullname[sizeof(fullname) - 1] = '\0';
                break;
            }
        }
        fclose(f);
    }

    if (!fullname[0]) {
        fprintf(stderr, "package %s%s%s not found in repo.db\n",
                name, version[0] ? "@" : "", version);
        return -1;
    }

    char url[2048];
    snprintf(url, sizeof(url), "%s/%s.tar.xz", PKG_REPO_URL, fullname);
    snprintf(out_path, out_size, "%s/%s.tar.xz", PKG_CACHE_PATH, fullname);

    char cmd[4096];
    snprintf(cmd, sizeof(cmd),
             "mkdir -p %s && curl -L -f --progress-bar -o %s %s",
             PKG_CACHE_PATH, out_path, url);

    if (system(cmd)) {
        fprintf(stderr, "download failed: %s\n", fullname);
        return -1;
    }

    return 0;
}


int update_package(const char *spec) {
    char name[256] = {0}, requested_ver[128] = {0};
    const char *at = strchr(spec, '@');
    if (at) {
        size_t len = at - spec;
        strncpy(name, spec, len);
        name[len] = '\0';
        strcpy(requested_ver, at + 1);
    } else {
        strcpy(name, spec);
    }

    DIR *d = opendir(PKG_DB_PATH);
    if (!d) {
        fprintf(stderr, "%s not installed\n", name);
        return -1;
    }

    struct dirent *e;
    int updated = 0;

    while ((e = readdir(d))) {
        if (!strstr(e->d_name, ".installed")) continue;

        char pkgid[256];
        snprintf(pkgid, sizeof(pkgid), "%.*s",
                 (int)(strstr(e->d_name, ".installed") - e->d_name), e->d_name);

        char installed_name[256], installed_ver[128];
        if (parse_pkgid(pkgid, installed_name, installed_ver) != 0) continue;
        if (strcmp(installed_name, name) != 0) continue;
        if (requested_ver[0] && strcmp(installed_ver, requested_ver) != 0) continue;

        Package *local = read_installed_package_by_id(pkgid);
        if (!local) continue;

        char latest_ver[128] = {0};
        char db_path[512];
        snprintf(db_path, sizeof(db_path), "%s/repo.db", PKG_DB_PATH);
        FILE *f = fopen(db_path, "r");
        if (f) {
            char line[1024];
            int in_pkg = 0;
            while (fgets(line, sizeof(line), f)) {
                line[strcspn(line, "\n")] = '\0';
                if (strncmp(line, "name=", 5) == 0) {
                    in_pkg = (strcmp(line + 5, name) == 0);
                }
                if (in_pkg && strncmp(line, "version=", 8) == 0) {
                    strncpy(latest_ver, line + 8, sizeof(latest_ver) - 1);
                    break;
                }
            }
            fclose(f);
        }

        if (latest_ver[0] && strcmp(local->version, latest_ver) != 0) {
            printf("updating %s: %s → %s\n", name, local->version, latest_ver);

            char new_spec[512];
            snprintf(new_spec, sizeof(new_spec), "%s@%s", name, latest_ver);

            char downloaded[512];
            if (download_package(new_spec, downloaded, sizeof(downloaded))) {
                free(local);
                continue;
            }

            Package *newpkg = read_package_info(downloaded);
            if (!newpkg) {
                free(local);
                continue;
            }

            const char *arch = newpkg->arch[0] ? newpkg->arch : "x86_64";
            char archive_name[512];
            snprintf(archive_name, sizeof(archive_name), "%s-%s-%s.tar.xz",
                     newpkg->name, newpkg->version, arch);

            if (extract_package(archive_name) == 0) {
                PkgId new_pkgid;
                make_pkgid(newpkg->name, newpkg->version, new_pkgid);
                mark_installed_id(new_pkgid, newpkg);
                log_action("update", new_pkgid, 0);
                updated = 1;
            }
            free(newpkg);
        } else {
            printf("%s-%s is up to date\n", name, local->version);
        }
        free(local);
    }

    closedir(d);

    if (!updated && requested_ver[0] == '\0') {
        printf("no updates found for %s\n", name);
    }
    return 0;
}
