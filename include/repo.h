#ifndef REPO_H
#define REPO_H

int sync_repository(void);
int download_package(const char *spec, char *out_path, size_t out_size);
int update_package(const char *spec);  // теперь принимает nano или nano@ver

#endif
