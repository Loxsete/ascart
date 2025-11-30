#include "ascart.h"
#include "pkg.h"
#include "db.h"
#include "util.h"
#include <archive.h>
#include <archive_entry.h>
#include <dirent.h>

Package *read_package_info(const char *archive_path) {
    struct archive *a = archive_read_new();
    archive_read_support_format_all(a);
    archive_read_support_filter_all(a);

    if (archive_read_open_filename(a, archive_path, 10240)) {
        archive_read_free(a);
        return NULL;
    }

    struct archive_entry *entry;
    Package *pkg = NULL;

    while (archive_read_next_header(a, &entry) == ARCHIVE_OK) {
        const char *name = archive_entry_pathname(entry);
        if (strcmp(name, "PKGINFO") && strcmp(name, "./PKGINFO")) {
            archive_read_data_skip(a);
            continue;
        }

        pkg = calloc(1, sizeof(Package));
        if (!pkg) break;

        size_t sz = (size_t)archive_entry_size(entry);
        char *buf = malloc(sz + 1);
        if (!buf) { free(pkg); pkg = NULL; break; }

        archive_read_data(a, buf, sz);
        buf[sz] = '\0';

        char *line = strtok(buf, "\n");
        while (line) {
            if (strncmp(line, "name=", 5) == 0)
                strncpy(pkg->name, line + 5, sizeof(pkg->name) - 1);
            else if (strncmp(line, "version=", 8) == 0)
                strncpy(pkg->version, line + 8, sizeof(pkg->version) - 1);
            else if (strncmp(line, "arch=", 5) == 0)
                strncpy(pkg->arch, line + 5, sizeof(pkg->arch) - 1);
            else if (strncmp(line, "description=", 12) == 0)
                strncpy(pkg->description, line + 12, sizeof(pkg->description) - 1);
            else if (strncmp(line, "depends=", 8) == 0)
                strncpy(pkg->depends, line + 8, sizeof(pkg->depends) - 1);
            else if (strncmp(line, "size=", 5) == 0)
                pkg->size = (size_t)atol(line + 5);
            line = strtok(NULL, "\n");
        }
        free(buf);
        break;
    }

    archive_read_close(a);
    archive_read_free(a);
    return pkg;
}

int check_dependencies(const char *depends) {
    if (!depends || !*depends) return 0;

    char copy[1024];
    strncpy(copy, depends, sizeof(copy) - 1);
    copy[sizeof(copy) - 1] = '\0';

    int miss = 0;
    char *dep = strtok(copy, ",");
    while (dep) {
        trim(dep);
        if (!is_package_installed_any_version(dep)) { 
            fprintf(stderr, "missing dep: %s\n", dep);
            miss++;
        }
        dep = strtok(NULL, ",");
    }
    return miss ? -1 : 0;
}

int check_conflicts(const char *package_name) {
    char nfiles[512];
    snprintf(nfiles, sizeof(nfiles), "%s/%s.files", PKG_DB_PATH, package_name);
    FILE *nf = fopen(nfiles, "r");
    if (!nf) return 0;

    DIR *d = opendir(PKG_DB_PATH);
    if (!d) { fclose(nf); return -1; }

    struct dirent *e;
    while ((e = readdir(d))) {
        if (!strstr(e->d_name, ".files") || strstr(e->d_name, package_name))
            continue;

        char ofile[512];
        snprintf(ofile, sizeof(ofile), "%s/%s", PKG_DB_PATH, e->d_name);
        FILE *of = fopen(ofile, "r");
        if (!of) continue;

        char npath[1024], opath[1024];
        while (fgets(npath, sizeof(npath), nf)) {
            npath[strcspn(npath, "\n")] = 0;
            rewind(of);
            while (fgets(opath, sizeof(opath), of)) {
                opath[strcspn(opath, "\n")] = 0;
                if (strcmp(npath, opath) == 0) {
                    fprintf(stderr, "conflict: %s owned by %s\n", npath, e->d_name);
                    fclose(of); fclose(nf); closedir(d);
                    return -1;
                }
            }
        }
        fclose(of);
    }

    fclose(nf);
    closedir(d);
    return 0;
}

int extract_package(const char *archive_name) {  // archive_name = "nano-7.2-x86_64.tar.xz"
    if (!archive_name || !*archive_name) {
        fprintf(stderr, "extract_package: empty archive name\n");
        return -1;
    }

    char archpath[512];
    snprintf(archpath, sizeof(archpath), "%s/%s", PKG_CACHE_PATH, archive_name);

    if (access(archpath, R_OK) != 0) {
        fprintf(stderr, "package file not found or not readable: %s\n", archpath);
        return -1;
    }

    struct archive *a = archive_read_new();
    archive_read_support_format_all(a);
    archive_read_support_filter_all(a);

    struct archive *ext = archive_write_disk_new();
    archive_write_disk_set_options(ext,
        ARCHIVE_EXTRACT_TIME |
        ARCHIVE_EXTRACT_PERM |
        ARCHIVE_EXTRACT_OWNER |
        ARCHIVE_EXTRACT_ACL |
        ARCHIVE_EXTRACT_XATTR);

    if (archive_read_open_filename(a, archpath, 10240)) {
        fprintf(stderr, "failed to open archive: %s\n", archive_error_string(a));
        archive_read_free(a);
        archive_write_free(ext);
        return -1;
    }

    char pkgname[256] = {0};
    const char *base = strrchr(archive_name, '/');
    if (!base) base = archive_name;
    else base++;

    strncpy(pkgname, base, sizeof(pkgname) - 1);
    char *dash = strchr(pkgname, '-');
    if (dash) *dash = '\0';  

    char logpath[512];
    snprintf(logpath, sizeof(logpath), "%s/%s.files", PKG_DB_PATH, pkgname);

    FILE *fl = fopen(logpath, "w");
    if (!fl) {
        fprintf(stderr, "cannot write file list: %s\n", logpath);
        archive_read_close(a); archive_read_free(a);
        archive_write_close(ext); archive_write_free(ext);
        return -1;
    }

    char *old_cwd = getcwd(NULL, 0);
    if (chdir("/") != 0) {
        perror("chdir(/)");
        fclose(fl);
        archive_read_close(a); archive_read_free(a);
        archive_write_close(ext); archive_write_free(ext);
        free(old_cwd);
        return -1;
    }

    struct archive_entry *entry;
    int ret = 0;

    while (archive_read_next_header(a, &entry) == ARCHIVE_OK) {
        const char *ename = archive_entry_pathname(entry);

        if (!strcmp(ename, "PKGINFO") || !strcmp(ename, "./PKGINFO") ||
            !strcmp(ename, "FILES")   || !strcmp(ename, "./FILES") ||
            !strcmp(ename, ".MTREE")  || !strcmp(ename, ".PKGINFO")) {
            archive_read_data_skip(a);
            continue;
        }

        if (archive_entry_filetype(entry) == AE_IFREG) {
            const char *p = ename;
            if (strncmp(p, "./", 2) == 0) p += 2;
            fprintf(fl, "%s%s\n", (p[0] == '/') ? "" : "/", p);
        }

        if (archive_write_header(ext, entry) != ARCHIVE_OK) {
            fprintf(stderr, "archive_write_header failed: %s\n", archive_error_string(ext));
            ret = -1;
            break;
        }

        if (copy_data(a, ext) != ARCHIVE_OK) {
            fprintf(stderr, "failed to extract data: %s\n", archive_error_string(a));
            ret = -1;
            break;
        }

        if (archive_write_finish_entry(ext) != ARCHIVE_OK) {
            fprintf(stderr, "archive_write_finish_entry failed: %s\n", archive_error_string(ext));
            ret = -1;
            break;
        }
    }

    if (old_cwd) {
        chdir(old_cwd);
        free(old_cwd);
    }

    fclose(fl);
    archive_read_close(a);
    archive_read_free(a);
    archive_write_close(ext);
    archive_write_free(ext);

    if (ret == 0) {
        printf("extracted: %s\n", archive_name);
    } else {
        fprintf(stderr, "Failed to extract package: %s\n", archive_name);
    }

    return ret;
}



