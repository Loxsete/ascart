#ifndef DB_H
#define DB_H

#include <stddef.h>

typedef char PkgId[256];  // например: "nano--7.2"

void make_pkgid(const char *name, const char *version, PkgId out);

// Проверяет конкретную версию
int is_version_installed(const char *name, const char *version);

// Есть ли хоть одна версия пакета
int is_package_installed_any_version(const char *name);

// Читает по полному pkgid (nano--7.2)
Package *read_installed_package_by_id(const char *pkgid);

// Читает первую найденную версию по имени (для обратной совместимости)
Package *read_installed_package(const char *name);

// Записывает метаданные
int mark_installed_id(const char *pkgid, const Package *pkg);

// Удаляет запись
int unmark_installed_id(const char *pkgid);

// Парсит pkgid → name + version (без size параметров — теперь проще и безопаснее)
int parse_pkgid(const char *pkgid, char *name_out, char *version_out);

int db_init(void);

#endif
