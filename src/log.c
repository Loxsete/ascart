#include "ascart.h"
#include "log.h"
#include <time.h>

#define LOG_FILE "/var/log/ascart.log"

void log_action(const char *action, const char *package_name, int status) {
    FILE *f = fopen(LOG_FILE, "a");
    if (!f) return;

    time_t t = time(NULL);
    char buf[32];
    struct tm *tm = localtime(&t);
    strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", tm);
    fprintf(f, "[%s] %s %s: %s\n", buf, action, package_name, status ? "fail" : "ok");
    fclose(f);
}
