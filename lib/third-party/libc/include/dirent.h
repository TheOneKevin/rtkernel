#pragma once

#include <sys/types.h>

#ifdef __cplusplus
extern "C" {
#endif

struct dirent {
   ino_t d_ino;
   char d_name[];
};

struct DIR;

DIR *opendir(const char *);
DIR *fdopendir(int);
struct dirent *readdir(DIR *);
void rewinddir(DIR *);
int closedir(DIR *);

#ifdef __cplusplus
}
#endif
