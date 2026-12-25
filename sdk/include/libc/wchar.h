/* SPDX-License-Identifier: MIT - synkit3: our own text. Names from the public POSIX and C standards; numbers and layouts
   are what the unit uses (checked by comparison and by tests/libc on the unit). No text comes from QNX headers. */
#pragma once
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
#include <stdarg.h>
#ifndef SYNKIT_FILE
#define SYNKIT_FILE
typedef struct _synkit_file FILE;
#endif
typedef struct { unsigned _synkit[2]; } mbstate_t;
typedef int wint_t;
#define WEOF ((wint_t)-1)
struct tm;
size_t wcslen(const wchar_t*);
int wcscmp(const wchar_t*,const wchar_t*);
int wcsncmp(const wchar_t*,const wchar_t*,size_t);
int wmemcmp(const wchar_t*,const wchar_t*,size_t);
wchar_t*wmemcpy(wchar_t*,const wchar_t*,size_t);
wchar_t*wmemmove(wchar_t*,const wchar_t*,size_t);
wchar_t*wmemset(wchar_t*,wchar_t,size_t);
wchar_t*wmemchr(const wchar_t*,wchar_t,size_t);
wchar_t*wcschr(const wchar_t*,wchar_t);
wchar_t*wcspbrk(const wchar_t*,const wchar_t*);
wchar_t*wcsrchr(const wchar_t*,wchar_t);
wchar_t*wcsstr(const wchar_t*,const wchar_t*);
wchar_t *wcscpy(wchar_t *, const wchar_t *);
wchar_t *wcsncpy(wchar_t *, const wchar_t *, size_t);
wchar_t *wcscat(wchar_t *, const wchar_t *);
wchar_t *wcsncat(wchar_t *, const wchar_t *, size_t);
wchar_t *wcstok(wchar_t *, const wchar_t *, wchar_t **);
size_t wcsspn(const wchar_t *, const wchar_t *);
size_t wcscspn(const wchar_t *, const wchar_t *);
int wcscoll(const wchar_t *, const wchar_t *);
size_t wcsxfrm(wchar_t *, const wchar_t *, size_t);
size_t wcsftime(wchar_t *, size_t, const wchar_t *, const struct tm *);
long wcstol(const wchar_t *, wchar_t **, int);
unsigned long wcstoul(const wchar_t *, wchar_t **, int);
long long wcstoll(const wchar_t *, wchar_t **, int);
unsigned long long wcstoull(const wchar_t *, wchar_t **, int);
double wcstod(const wchar_t *, wchar_t **);
float wcstof(const wchar_t *, wchar_t **);
long double wcstold(const wchar_t *, wchar_t **);
wint_t btowc(int);
int wctob(wint_t);
int mbsinit(const mbstate_t *);
size_t mbrlen(const char *, size_t, mbstate_t *);
size_t mbrtowc(wchar_t *, const char *, size_t, mbstate_t *);
size_t wcrtomb(char *, wchar_t, mbstate_t *);
size_t mbsrtowcs(wchar_t *, const char **, size_t, mbstate_t *);
size_t wcsrtombs(char *, const wchar_t **, size_t, mbstate_t *);
int wprintf(const wchar_t *, ...);
int fwprintf(FILE *, const wchar_t *, ...);
int swprintf(wchar_t *, size_t, const wchar_t *, ...);
int vwprintf(const wchar_t *, va_list);
int vfwprintf(FILE *, const wchar_t *, va_list);
int vswprintf(wchar_t *, size_t, const wchar_t *, va_list);
int swscanf(const wchar_t *, const wchar_t *, ...);
wint_t fgetwc(FILE *);
wint_t fputwc(wchar_t, FILE *);
wint_t getwc(FILE *);
wint_t putwc(wchar_t, FILE *);
wint_t ungetwc(wint_t, FILE *);
wchar_t *fgetws(wchar_t *, int, FILE *);
int fputws(const wchar_t *, FILE *);
int fwide(FILE *, int);
#ifdef __cplusplus
}
#endif
