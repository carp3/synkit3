/* SPDX-License-Identifier: MIT - synkit3: our own text. Names from the public POSIX and C standards; numbers and layouts
   are what the unit uses (checked by comparison and by tests/libc on the unit). No text comes from QNX headers. */
#pragma once
#include <sys/types.h>
#ifdef __cplusplus
extern "C" {
#endif
/* a record is longer than this: d_name goes on for d_namelen characters and a zero */
struct dirent {
    ino_t d_ino; uint32_t d_ino_high;
    off_t d_offset; int32_t d_offset_high;
    int16_t d_reclen, d_namelen;
    char d_name[1];
};
typedef struct _synkit_dir DIR;
DIR *opendir(const char *);
struct dirent *readdir(DIR *);
int readdir_r(DIR *, struct dirent *, struct dirent **);       /* give it sizeof(struct dirent) + NAME_MAX + 1 bytes */
void rewinddir(DIR *);
void seekdir(DIR *, long);
long telldir(DIR *);
int closedir(DIR *);
#ifndef NAME_MAX
#define NAME_MAX 255
#endif
#ifdef __cplusplus
}
#endif
