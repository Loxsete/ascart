#ifndef INSTALL_H
#define INSTALL_H

int install_package(const char *spec);  // nano или nano@7.2
int install_multiple_packages(int count, char *packages[]);
int ghost_install(const char *spec);

#endif
