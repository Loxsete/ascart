// src/install.c
#include "ascart.h"
#include "install.h"
#include "repo.h"
#include "pkg.h"
#include "db.h"
#include "log.h"
#include "util.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static int perform_install(const char *spec, int ghost) {
    char name[256] = {0}, requested_version[128] = {0};
    const char *at = strchr(spec, '@');
    if (at) {
        size_t len = at - spec;
        strncpy(name, spec, len);
        name[len] = '\0';
        strcpy(requested_version, at + 1);
    } else {
        strcpy(name, spec);
    }

    char downloaded[512] = {0};
    if (download_package(spec, downloaded, sizeof(downloaded))) {
        fprintf(stderr, "Failed to download: %s\n", spec);
        return -1;
    }

    Package *pkg = read_package_info(downloaded);
    if (!pkg) {
        fprintf(stderr, "Cannot read package metadata from %s\n", downloaded);
        return -1;
    }

    if (requested_version[0] && strcmp(pkg->version, requested_version) != 0) {
        fprintf(stderr, "Version mismatch: requested %s, got %s\n", requested_version, pkg->version);
        free(pkg);
        return -1;
    }

    if (!ghost) {
        if (is_version_installed(pkg->name, pkg->version)) {
            printf("%s-%s already installed\n", pkg->name, pkg->version);
            free(pkg);
            return 0;
        }

        if (check_conflicts(pkg->name)) {
            free(pkg);
            return -1;
        }
    }

    char archive_name[512];
    const char *arch = pkg->arch[0] ? pkg->arch : "x86_64";
    snprintf(archive_name, sizeof(archive_name), "%s-%s-%s.tar.xz",
             pkg->name, pkg->version, arch);

    if (extract_package(archive_name)) {
        fprintf(stderr, "Failed to extract package: %s\n", archive_name);
        free(pkg);
        return -1;
    }

    if (!ghost) {
        PkgId pkgid;
        make_pkgid(pkg->name, pkg->version, pkgid);
        mark_installed_id(pkgid, pkg);
        log_action("install", pkgid, 0);
        printf("Installed %s-%s\n", pkg->name, pkg->version);
    } else {
        printf("Ghost-installed %s-%s (not tracked)\n", pkg->name, pkg->version);
    }

    free(pkg);
    return 0;
}

int install_package(const char *spec) {
    return perform_install(spec, 0);
}

int install_multiple_packages(int count, char *packages[]) {
    int errors = 0;
    for (int i = 0; i < count; i++) {
        if (perform_install(packages[i], 0)) errors++;
    }
    return errors;
}

int ghost_install(const char *spec) {
    printf("Ghost mode enabled — no registration, no dependency checks\n");
    return perform_install(spec, 1);
}

