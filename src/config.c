#include "ascart.h"
#include "config.h"
#include "util.h"

char PKG_DB_PATH[256] = PKG_DB_PATH_DEFAULT;
char PKG_CACHE_PATH[256] = PKG_CACHE_PATH_DEFAULT;
char PKG_REPO_URL[512] = "https://raw.githubusercontent.com/Loxsete/ascart-repo/main";

int read_config(void) {
    FILE *f = fopen(CONFIG_FILE, "r");
    if (!f) return 0;

    char line[512];
    while (fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\n")] = 0;
        trim(line);
        if (line[0] == '#' || line[0] == '\0') continue;

        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        char *key = line, *value = eq + 1;
        trim(key); trim(value);

        if (strcmp(key, "PKG_DB_PATH") == 0)
            strncpy(PKG_DB_PATH, value, sizeof(PKG_DB_PATH) - 1);
        else if (strcmp(key, "PKG_CACHE_PATH") == 0)
            strncpy(PKG_CACHE_PATH, value, sizeof(PKG_CACHE_PATH) - 1);
        else if (strcmp(key, "PKG_REPO_URL") == 0)
            strncpy(PKG_REPO_URL, value, sizeof(PKG_REPO_URL) - 1);
    }
    fclose(f);
    return 0;
}

