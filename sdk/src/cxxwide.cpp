// SPDX-License-Identifier: MIT - std::wstring and its numbers, for the streams and <regex>. Hidden, like everything in cxxrt.cpp.
#pragma clang diagnostic ignored "-Wpragma-clang-attribute"
#include <stdexcept>
#include <string>
_LIBCPP_BEGIN_NAMESPACE_STD
_LIBCPP_BEGIN_EXPLICIT_ABI_ANNOTATIONS
template class basic_string<wchar_t>;
static string narrow(const wstring &s) { string r; for (wchar_t c : s) r += c > 0 && c < 128 ? (char)c : '?'; return r; }        // numbers are plain ASCII
static wstring widen(const string &s) { return wstring(s.begin(), s.end()); }
int stoi(const wstring &s, size_t *e, int b) { return stoi(narrow(s), e, b); }
long stol(const wstring &s, size_t *e, int b) { return stol(narrow(s), e, b); }
unsigned long stoul(const wstring &s, size_t *e, int b) { return stoul(narrow(s), e, b); }
long long stoll(const wstring &s, size_t *e, int b) { return stoll(narrow(s), e, b); }
unsigned long long stoull(const wstring &s, size_t *e, int b) { return stoull(narrow(s), e, b); }
float stof(const wstring &s, size_t *e) { return stof(narrow(s), e); }
double stod(const wstring &s, size_t *e) { return stod(narrow(s), e); }
long double stold(const wstring &s, size_t *e) { return stod(narrow(s), e); }                                                       // the same as double on the unit
wstring to_wstring(int v) { return widen(to_string(v)); }
wstring to_wstring(unsigned v) { return widen(to_string(v)); }
wstring to_wstring(long v) { return widen(to_string(v)); }
wstring to_wstring(unsigned long v) { return widen(to_string(v)); }
wstring to_wstring(long long v) { return widen(to_string(v)); }
wstring to_wstring(unsigned long long v) { return widen(to_string(v)); }
wstring to_wstring(float v) { return widen(to_string(v)); }
wstring to_wstring(double v) { return widen(to_string(v)); }
wstring to_wstring(long double v) { return widen(to_string((double)v)); }
_LIBCPP_END_EXPLICIT_ABI_ANNOTATIONS
_LIBCPP_END_NAMESPACE_STD
