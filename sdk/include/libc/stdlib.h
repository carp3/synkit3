/* SPDX-License-Identifier: MIT - synkit3: our own text. Names from the public POSIX and C standards; numbers and layouts
   are what the unit uses (checked by comparison and by tests/libc on the unit). No text comes from QNX headers. */
#pragma once
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct{int quot,rem;}div_t;
typedef struct{long quot,rem;}ldiv_t;
typedef struct{long long quot,rem;}lldiv_t;
void*malloc(size_t);
void*calloc(size_t,size_t);
void*realloc(void*,size_t);
void free(void*);
void abort(void)__attribute__((noreturn));
void exit(int)__attribute__((noreturn));
void _exit(int)__attribute__((noreturn));
int atexit(void(*)(void));
char*getenv(const char*);
int system(const char*);
int atoi(const char*);
long atol(const char*);
long long atoll(const char*);
double atof(const char*);
double strtod(const char*,char**);
float strtof(const char*,char**);
long double strtold(const char*,char**);
long strtol(const char*,char**,int);
unsigned long strtoul(const char*,char**,int);
long long strtoll(const char*,char**,int);
unsigned long long strtoull(const char*,char**,int);
int rand(void);
void srand(unsigned);
void qsort(void*,size_t,size_t,int(*)(const void*,const void*));
void*bsearch(const void*,const void*,size_t,size_t,int(*)(const void*,const void*));
int abs(int);
long labs(long);
long long llabs(long long);
div_t div(int,int);
ldiv_t ldiv(long,long);
lldiv_t lldiv(long long,long long);
int mblen(const char*,size_t);
int mbtowc(wchar_t*,const char*,size_t);
int wctomb(char*,wchar_t);
size_t mbstowcs(wchar_t*,const char*,size_t);
size_t wcstombs(char*,const wchar_t*,size_t);
#define EXIT_SUCCESS 0
#define EXIT_FAILURE 1
#ifndef RAND_MAX
#define RAND_MAX 32767
#endif
void _Exit(int) __attribute__((noreturn));
int setenv(const char *, const char *, int);
int unsetenv(const char *);
int putenv(char *);
int clearenv(void);
int rand_r(unsigned int *);
double drand48(void);
double erand48(unsigned short *);
long lrand48(void);
void srand48(long);
char *realpath(const char *, char *);
int mkstemp(char *);
char *mktemp(char *);
int posix_memalign(void **, size_t, size_t);
#ifdef __cplusplus
}
#endif
