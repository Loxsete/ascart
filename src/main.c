#define _XOPEN_SOURCE 700
#define _GNU_SOURCE
#include "ascart.h"
#include "config.h"
#include "install.h"
#include "remove.h"
#include "repo.h"
#include "db.h"
#include "pkg.h"
#include "log.h"
#include "util.h"
#include <dirent.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <time.h>

static void list_installed(void) {
    DIR *d = opendir(PKG_DB_PATH);
    if (!d) return;

    printf("installed packages:\n");
    struct dirent *e;
    while ((e = readdir(d))) {
        if (!strstr(e->d_name, ".installed")) continue;

        char pkgid[256];
        snprintf(pkgid, sizeof(pkgid), "%.*s",
                 (int)(strstr(e->d_name, ".installed") - e->d_name), e->d_name);

        char name[256], version[128];
        if (parse_pkgid(pkgid, name, version) != 0) continue;

        Package *p = read_installed_package_by_id(pkgid);
        if (p) {
            printf(" %s-%s (%s)\n", p->name, p->version,
                   p->description[0] ? p->description : "no description");
            free(p);
        } else {
            printf(" %s-%s\n", name, version);
        }
    }
    closedir(d);
}

static void search_packages(const char *q) {
    DIR *d = opendir(PKG_DB_PATH);
    if (d) {
        printf("search (installed):\n");
        struct dirent *e;
        while ((e = readdir(d))) {
            if (strstr(e->d_name, ".installed") && strstr(e->d_name, q)) {
                char name[256];
                strncpy(name, e->d_name, sizeof(name) - 1);
                name[sizeof(name)-1] = '\0';
                *strstr(name, ".installed") = '\0';
                Package *p = read_installed_package(name);
                if (p) {
                    printf(" %s-%s (%s)\n", p->name, p->version, p->description);
                    free(p);
                } else printf(" %s\n", name);
            }
        }
        closedir(d);
    }
    char db[512];
    snprintf(db, sizeof(db), "%s/repo.db", PKG_DB_PATH);
    FILE *f = fopen(db, "r");
    if (!f) return;
    char line[1024], name[256], ver[64], desc[512];
    while (fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\n")] = 0;
        if (strncmp(line, "name=", 5) == 0 && strstr(line + 5, q)) {
            strncpy(name, line + 5, sizeof(name) - 1);
            name[sizeof(name)-1] = '\0';
            ver[0] = desc[0] = '\0';
            while (fgets(line, sizeof(line), f)) {
                line[strcspn(line, "\n")] = 0;
                if (strncmp(line, "version=", 8) == 0)
                    strncpy(ver, line + 8, sizeof(ver) - 1);
                else if (strncmp(line, "description=", 12) == 0)
                    strncpy(desc, line + 12, sizeof(desc) - 1);
                if (ver[0] && desc[0]) break;
            }
            printf(" %s-%s (%s) [repo]\n", name, ver, desc);
        }
    }
    fclose(f);
}

static void show_package_info(const char *spec) {
    char name[256] = {0}, version[128] = {0};
    const char *at = strchr(spec, '@');
    if (at) {
        strncpy(name, spec, at - spec);
        name[at - spec] = '\0';
        strcpy(version, at + 1);
    } else {
        strcpy(name, spec);
    }

    if (version[0]) {
        if (!is_version_installed(name, version)) {
            printf("%s-%s not installed\n", name, version);
            return;
        }
        PkgId pkgid;
        make_pkgid(name, version, pkgid);
        Package *p = read_installed_package_by_id(pkgid);
        if (!p) { printf("metadata missing\n"); return; }
        printf("name: %s\nversion: %s\narch: %s\ndescription: %s\n",
               p->name, p->version, p->arch[0] ? p->arch : "x86_64",
               p->description[0] ? p->description : "none");
        if (p->depends[0]) printf("depends: %s\n", p->depends);
        printf("size: %zu bytes\n", p->size);
        free(p);
    } else {
        // Показываем все версии
        DIR *d = opendir(PKG_DB_PATH);
        if (!d) { printf("not installed\n"); return; }
        int found = 0;
        struct dirent *e;
        while ((e = readdir(d))) {
            if (!strstr(e->d_name, ".installed")) continue;
            char pkgid[256];
            snprintf(pkgid, sizeof(pkgid), "%.*s",
                     (int)(strstr(e->d_name, ".installed") - e->d_name), e->d_name);
            char n[256], v[128];
            if (parse_pkgid(pkgid, n, v) != 0) continue;
            if (strcmp(n, name) != 0) continue;
            found = 1;
            Package *p = read_installed_package_by_id(pkgid);
            printf("%s-%s", n, v);
            if (p && p->description[0]) printf(" — %s", p->description);
            printf("\n");
            if (p) free(p);
        }
        closedir(d);
        if (!found) printf("%s not installed\n", name);
    }
}

static int self_update(void) {
    char path[512] = {0};
    if (download_package("ascart", path, sizeof(path))) return -1;

    char resolved[512];
    if (resolve_asc_name("ascart", resolved, sizeof(resolved))) return -1;

    char cache[512];
    snprintf(cache, sizeof(cache), "%s/%s.tar.xz", PKG_CACHE_PATH, resolved);

    Package *p = read_package_info(cache);
    if (!p) return -1;

    char tmpdir[] = "/tmp/ascartXXXXXX";
    if (!mkdtemp(tmpdir)) { free(p); return -1; }

    char cmd[1024];
    snprintf(cmd, sizeof(cmd), "tar -xf %s -C %s", cache, tmpdir);
    if (system(cmd)) { free(p); return -1; }

    snprintf(cmd, sizeof(cmd), "cp %s/bin/ascart /bin/ascart && chmod 755 /bin/ascart", tmpdir);
    if (system(cmd)) { free(p); return -1; }

    printf("updated ascart to %s\n", p->version);
    free(p);

    snprintf(cmd, sizeof(cmd), "rm -rf %s", tmpdir);
    system(cmd);
    return 0;
}

static void show_stats(void) {
    DIR *d = opendir(PKG_DB_PATH);
    if (!d) return;
    int pkgs = 0; size_t total = 0;
    struct { char name[256]; size_t sz; } top[5] = {{0}};
    struct dirent *e;
    while ((e = readdir(d))) {
        if (!strstr(e->d_name, ".installed")) continue;
        char name[256];
        strncpy(name, e->d_name, sizeof(name) - 1);
        name[sizeof(name)-1] = '\0';
        *strstr(name, ".installed") = '\0';
        Package *p = read_installed_package(name);
        if (!p) continue;
        pkgs++; total += p->size;
        for (int i = 0; i < 5; i++) {
            if (p->size > top[i].sz) {
                memmove(&top[i + 1], &top[i], (4 - i) * sizeof(top[0]));
                strncpy(top[i].name, name, sizeof(top[i].name) - 1);
                top[i].sz = p->size;
                break;
            }
        }
        free(p);
    }
    closedir(d);
    printf("packages: %d\ntotal size: %zu\n", pkgs, total);
    for (int i = 0; i < 5 && top[i].sz; i++)
        printf(" #%d: %s (%zu)\n", i + 1, top[i].name, top[i].sz);
}

static int clean_aggressive(void) {
    DIR *d = opendir(PKG_DB_PATH);
    if (!d) return -1;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (!strstr(e->d_name, ".installed")) continue;
        char name[256];
        strncpy(name, e->d_name, sizeof(name) - 1);
        name[sizeof(name)-1] = '\0';
        *strstr(name, ".installed") = '\0';
        if (strcmp(name, "ascart") && strcmp(name, "busybox"))
            remove_package(name);
    }
    closedir(d);
    printf("aggressive clean done\n");
    return 0;
}

static void run_doctor(void) {
    printf("running doctor...\n");
    DIR *d = opendir(PKG_DB_PATH);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (!strstr(e->d_name, ".files")) continue;
        char name[256];
        strncpy(name, e->d_name, sizeof(name) - 1);
        name[sizeof(name)-1] = '\0';
        *strstr(name, ".files") = '\0';
        char path[512];
        snprintf(path, sizeof(path), "%s/%s", PKG_DB_PATH, e->d_name);
        FILE *f = fopen(path, "r");
        if (!f) continue;
        char line[1024];
        while (fgets(line, sizeof(line), f)) {
            line[strcspn(line, "\n")] = 0;
            if (access(line, F_OK) != 0)
                printf("missing: %s (owned by %s)\n", line, name);
        }
        fclose(f);
    }
    closedir(d);
    printf("done.\n");
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("usage: ascart <cmd> [args]\n");
        printf(" cmds: install remove list info update search ghost\n");
        printf(" self-update stats clean --aggressive doctor\n");
        return 1;
    }
    if (db_init()) return 1;
    const char *cmd = argv[1];
    if (strcmp(cmd, "install") == 0) {
        if (argc < 3) return 1;
        return install_multiple_packages(argc - 2, argv + 2);
    }
    if (strcmp(cmd, "remove") == 0)
        return argc < 3 ? 1 : remove_package(argv[2]);
    if (strcmp(cmd, "list") == 0)
        { list_installed(); return 0; }
    if (strcmp(cmd, "info") == 0)
        return argc < 3 ? 1 : (show_package_info(argv[2]), 0);
    if (strcmp(cmd, "update") == 0)
        return argc < 3 ? sync_repository() : update_package(argv[2]);
    if (strcmp(cmd, "search") == 0)
        return argc < 3 ? 1 : (search_packages(argv[2]), 0);
    if (strcmp(cmd, "ghost") == 0)
        return argc < 3 ? 1 : ghost_install(argv[2]);
    if (strcmp(cmd, "self-update") == 0)
        return self_update();
    if (strcmp(cmd, "stats") == 0)
        { show_stats(); return 0; }
    if (strcmp(cmd, "clean") == 0 && argc > 2 && strcmp(argv[2], "--aggressive") == 0)
        return clean_aggressive();
    if (strcmp(cmd, "doctor") == 0)
        { run_doctor(); return 0; }
    fprintf(stderr, "unknown command: %s\n", cmd);
    return 1;
}
