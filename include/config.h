#ifndef CONFIG_H
#define CONFIG_H

#define CONFIG_FILE "/etc/ascart.conf"
#define LOG_FILE "/var/log/ascart.log"
#define HISTORY_DIR "/var/db/ascart/history"

int read_config(void);
int db_init(void);

#endif
