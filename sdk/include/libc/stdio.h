/* SPDX-License-Identifier: MIT - synkit3: our own text. Names from the public POSIX and C standards; numbers and layouts
   are what the unit uses (checked by comparison and by tests/libc on the unit). No text comes from QNX headers. */
#pragma once
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
#include <stdarg.h>
#include <sys/types.h>
#ifndef SYNKIT_FILE
#define SYNKIT_FILE
typedef struct _synkit_file FILE;
#endif
extern FILE _Stdin, _Stdout, _Stderr;
#define stdin (&_Stdin)
#define stdout (&_Stdout)
#define stderr (&_Stderr)
#define _IOFBF 0
#define _IOLBF 1
#define _IONBF 2
#define EOF (-1)
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
typedef struct { long long _synkit[2]; } fpos_t;
int fclose(FILE*);
int fflush(FILE*);
FILE*fopen(const char*,const char*);
FILE*freopen(const char*,const char*,FILE*);
void setbuf(FILE*,char*);
int setvbuf(FILE*,char*,int,size_t);
int fprintf(FILE*,const char*,...);
int fscanf(FILE*,const char*,...);
int sscanf(const char*,const char*,...);
int vfprintf(FILE*,const char*,va_list);
int vfscanf(FILE*,const char*,va_list);
int vsscanf(const char*,const char*,va_list);
int vsprintf(char*,const char*,va_list);
int fgetc(FILE*);
char*fgets(char*,int,FILE*);
int fputc(int,FILE*);
int fputs(const char*,FILE*);
int getc(FILE*);
int putc(int,FILE*);
int ungetc(int,FILE*);
size_t fread(void*,size_t,size_t,FILE*);
size_t fwrite(const void*,size_t,size_t,FILE*);
int fgetpos(FILE*,fpos_t*);
int fseek(FILE*,long,int);
int fsetpos(FILE*,const fpos_t*);
long ftell(FILE*);
void rewind(FILE*);
void clearerr(FILE*);
int feof(FILE*);
int ferror(FILE*);
void perror(const char*);
int remove(const char*);
int rename(const char*,const char*);
FILE*tmpfile(void);
char*tmpnam(char*);
int getchar(void);
int scanf(const char*,...);
int vscanf(const char*,va_list);
int printf(const char*,...);
int snprintf(char*,size_t,const char*,...);
int sprintf(char*,const char*,...);
int vsnprintf(char*,size_t,const char*,va_list);
int vprintf(const char*,va_list);
int puts(const char*);
int putchar(int);
FILE *fdopen(int, const char *);
int fileno(FILE *);
FILE *fopen64(const char *, const char *);
int fseeko(FILE *, off_t, int);
off_t ftello(FILE *);
int fseeko64(FILE *, off64_t, int);
off64_t ftello64(FILE *);
void flockfile(FILE *);
int ftrylockfile(FILE *);
void funlockfile(FILE *);
int getc_unlocked(FILE *);
int getchar_unlocked(void);
int putc_unlocked(int, FILE *);
int putchar_unlocked(int);
char *tempnam(const char *, const char *);
#define BUFSIZ 1024
#define FILENAME_MAX 255
#define FOPEN_MAX 16
#define L_tmpnam 255
#define TMP_MAX 17576
#ifdef __cplusplus
}
#endif
