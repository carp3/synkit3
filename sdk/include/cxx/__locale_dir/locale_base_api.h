// SPDX-License-Identifier: MIT - synkit3's own version of the header with this name in LLVM's libc++: what <locale> and
// the streams need from the system. The unit knows one language setting, "C". Wide text is converted to and from UTF-8.
#ifndef _LIBCPP___LOCALE_DIR_LOCALE_BASE_API_H
#define _LIBCPP___LOCALE_DIR_LOCALE_BASE_API_H
#include <__config>
#if _LIBCPP_HAS_LOCALIZATION
#include <__cstddef/size_t.h>
#include <__utility/forward.h>
#include <clocale>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <limits.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#pragma GCC system_header

#define _LIBCPP_COLLATE_MASK 1
#define _LIBCPP_CTYPE_MASK 2
#define _LIBCPP_MONETARY_MASK 4
#define _LIBCPP_NUMERIC_MASK 8
#define _LIBCPP_TIME_MASK 16
#define _LIBCPP_MESSAGES_MASK 32
#define _LIBCPP_ALL_MASK 63
#define _LIBCPP_LC_ALL LC_ALL

_LIBCPP_BEGIN_NAMESPACE_STD
namespace __locale {
using __locale_t _LIBCPP_NODEBUG = const char*;                 // the name; there is nothing else to it

#if defined(_LIBCPP_BUILDING_LIBRARY)
using __lconv_t _LIBCPP_NODEBUG = std::lconv;
struct __locale_guard { _LIBCPP_HIDE_FROM_ABI explicit __locale_guard(__locale_t&) {} };
// "" is what the user has chosen: the same here. Every language and country is refused, except that UTF-8 is what we do anyway
inline _LIBCPP_HIDE_FROM_ABI __locale_t __newlocale(int, const char* __n, __locale_t) {
  const char* __dot = ::strchr(__n, '.');
  bool __utf8 = __dot && (!::strcasecmp(__dot, ".UTF-8") || !::strcasecmp(__dot, ".UTF8")) && !::strncmp(__n, "C.", 2);
  return !*__n || !::strcmp(__n, "C") || !::strcmp(__n, "POSIX") || __utf8 ? "C" : nullptr;
}
inline _LIBCPP_HIDE_FROM_ABI void __freelocale(__locale_t) {}
inline _LIBCPP_HIDE_FROM_ABI char* __setlocale(int __c, char const* __n) { return ::setlocale(__c, __n); }
inline _LIBCPP_HIDE_FROM_ABI const char* __get_locale_encoding(__locale_t) { return "UTF-8"; }
inline _LIBCPP_HIDE_FROM_ABI __lconv_t* __localeconv(__locale_t&) {  // our own: the unit writes 127 for "not set", which is not CHAR_MAX there
  static __lconv_t __l = [] {
    __lconv_t __x; ::memset(&__x, 0, sizeof __x); static char __none[] = "", __point[] = ".";
    __x.decimal_point = __point;
    __x.thousands_sep = __x.grouping = __x.int_curr_symbol = __x.currency_symbol = __x.mon_decimal_point = __x.mon_thousands_sep = __x.mon_grouping = __x.positive_sign = __x.negative_sign = __none;
    __x.int_frac_digits = __x.frac_digits = __x.p_cs_precedes = __x.p_sep_by_space = __x.n_cs_precedes = __x.n_sep_by_space = __x.p_sign_posn = __x.n_sign_posn = CHAR_MAX;
    __x.int_p_cs_precedes = __x.int_p_sep_by_space = __x.int_n_cs_precedes = __x.int_n_sep_by_space = __x.int_p_sign_posn = __x.int_n_sign_posn = CHAR_MAX;
    return __x;
  }();
  return &__l;
}

// ---- wide characters and UTF-8. Nothing is kept between calls: an unfinished character is simply not taken yet.
inline _LIBCPP_HIDE_FROM_ABI size_t __mb_len_max(__locale_t) { return 4; }
inline _LIBCPP_HIDE_FROM_ABI wint_t __btowc(int __c, __locale_t) { return __c >= 0 && __c < 128 ? __c : WEOF; }
inline _LIBCPP_HIDE_FROM_ABI int __wctob(wint_t __c, __locale_t) { return __c >= 0 && __c < 128 ? __c : EOF; }
inline _LIBCPP_HIDE_FROM_ABI size_t __mbrtowc(wchar_t* __to, const char* __s, size_t __n, mbstate_t*, __locale_t) {
  if (!__s) return 0;
  if (!__n) return -2;
  const unsigned char* __p = (const unsigned char*)__s; unsigned __c = *__p; size_t __len = __c < 0x80 ? 1 : __c >= 0xC2 && __c < 0xE0 ? 2 : (__c & 0xF0) == 0xE0 ? 3 : __c >= 0xF0 && __c < 0xF5 ? 4 : 0;
  if (!__len) return -1;
  if (__len > 1) __c &= 0x7F >> __len;
  for (size_t __i = 1; __i < __len; ++__i) { if (__i == __n) return -2; if ((__p[__i] & 0xC0) != 0x80) return -1; __c = __c << 6 | (__p[__i] & 0x3F); }
  if ((__len == 3 && (__c < 0x800 || (__c >= 0xD800 && __c < 0xE000))) || (__len == 4 && (__c < 0x10000 || __c > 0x10FFFF))) return -1;
  if (__to) *__to = __c;
  return __c ? __len : 0;
}
inline _LIBCPP_HIDE_FROM_ABI size_t __wcrtomb(char* __s, wchar_t __w, mbstate_t*, __locale_t) {
  unsigned __c = __w;
  if (!__s) return 1;
  if (__c < 0x80) { *__s = __c; return 1; }
  if (__c > 0x10FFFF || (__c >= 0xD800 && __c < 0xE000)) return -1;
  size_t __len = __c < 0x800 ? 2 : __c < 0x10000 ? 3 : 4;
  for (size_t __i = __len - 1; __i; --__i) { __s[__i] = 0x80 | (__c & 0x3F); __c >>= 6; }
  *__s = (0xF00 >> __len) | __c;
  return __len;
}
inline _LIBCPP_HIDE_FROM_ABI size_t __mbsnrtowcs(wchar_t* __to, const char** __src, size_t __n, size_t __len, mbstate_t* __st, __locale_t __l) {
  const char *__s = *__src, *__end = __s + __n; size_t __i = 0;
  for (; __s != __end && (!__to || __i < __len); ++__i) {
    wchar_t __w; size_t __k = __locale::__mbrtowc(&__w, __s, __end - __s, __st, __l);
    if (__k == size_t(-1) || __k == size_t(-2)) { if (__to) *__src = __k == size_t(-1) ? __s + 1 : __s; return -1; }  // codecvt goes back over it and finds out which
    if (__to) __to[__i] = __w;
    if (!__k) { if (__to) *__src = nullptr; return __i; }
    __s += __k;
  }
  if (__to) *__src = __s;
  return __i;
}
inline _LIBCPP_HIDE_FROM_ABI size_t __wcsnrtombs(char* __to, const wchar_t** __src, size_t __n, size_t __len, mbstate_t* __st, __locale_t __l) {
  const wchar_t *__s = *__src, *__end = __s + __n; size_t __i = 0;
  for (; __s != __end; ++__s) {
    char __b[4]; size_t __k = __locale::__wcrtomb(__b, *__s, __st, __l);
    if (__k == size_t(-1)) { if (__to) *__src = __s + 1; return -1; }
    if (__to) { if (__i + __k > __len) break; ::memcpy(__to + __i, __b, __k); }
    if (!*__s) { if (__to) *__src = nullptr; return __i; }
    __i += __k;
  }
  if (__to) *__src = __s;
  return __i;
}
inline _LIBCPP_HIDE_FROM_ABI size_t __mbsrtowcs(wchar_t* __to, const char** __src, size_t __len, mbstate_t* __st, __locale_t __l) { return __locale::__mbsnrtowcs(__to, __src, ::strlen(*__src) + 1, __len, __st, __l); }
inline _LIBCPP_HIDE_FROM_ABI int __mbtowc(wchar_t* __to, const char* __s, size_t __n, __locale_t __l) { size_t __k = __locale::__mbrtowc(__to, __s, __n, nullptr, __l); return __k == size_t(-2) ? -1 : (int)__k; }
inline _LIBCPP_HIDE_FROM_ABI size_t __mbrlen(const char* __s, size_t __n, mbstate_t* __st, __locale_t __l) { return __locale::__mbrtowc(nullptr, __s, __n, __st, __l); }
#endif // _LIBCPP_BUILDING_LIBRARY

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wformat-nonliteral"
#pragma clang diagnostic ignored "-Wgcc-compat"
template <class... _Args>
_LIBCPP_HIDE_FROM_ABI _LIBCPP_ATTRIBUTE_FORMAT(__printf__, 4, 5) int __snprintf(char* __s, size_t __n, __locale_t, const char* __f, _Args&&... __a) {
  return ::snprintf(__s, __n, __f, std::forward<_Args>(__a)...);
}
template <class... _Args>
_LIBCPP_HIDE_FROM_ABI _LIBCPP_ATTRIBUTE_FORMAT(__printf__, 3, 4) int __asprintf(char** __s, __locale_t, const char* __f, _Args&&... __a) {  // the unit has no asprintf
  int __n = ::snprintf(nullptr, 0, __f, __a...);
  *__s    = __n < 0 ? nullptr : (char*)::malloc(__n + 1);
  return *__s ? ::snprintf(*__s, __n + 1, __f, __a...) : -1;
}
#pragma clang diagnostic pop
} // namespace __locale
_LIBCPP_END_NAMESPACE_STD
#include <__locale_dir/support/no_locale/characters.h>
#include <__locale_dir/support/no_locale/strtonum.h>
#endif
#endif
