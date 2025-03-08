#pragma once

#include <stddef.h>

#define PATH_MAX 256
#define _PC_PATH_MAX 1

extern "C" {

int chdir(const char *path);
char *getcwd(char *buf, size_t size);
long pathconf(const char *path, int name);
char *realpath(const char *file_name, char *resolved_name);

}
