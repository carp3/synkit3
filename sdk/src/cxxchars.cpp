// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception - std::to_chars for float and double (also behind std::format):
// shortened from charconv.cpp of LLVM's libc++, on top of its source (tools/llvm.py). std::from_chars is there for whole numbers only.
#include <charconv>
#include <string.h>
#include "include/to_chars_floating_point.h"
_LIBCPP_BEGIN_NAMESPACE_STD
_LIBCPP_BEGIN_EXPLICIT_ABI_ANNOTATIONS
to_chars_result to_chars(char *a, char *b, float v) { return _Floating_to_chars<_Floating_to_chars_overload::_Plain>(a, b, v, chars_format{}, 0); }
to_chars_result to_chars(char *a, char *b, double v) { return _Floating_to_chars<_Floating_to_chars_overload::_Plain>(a, b, v, chars_format{}, 0); }
to_chars_result to_chars(char *a, char *b, float v, chars_format f) { return _Floating_to_chars<_Floating_to_chars_overload::_Format_only>(a, b, v, f, 0); }
to_chars_result to_chars(char *a, char *b, double v, chars_format f) { return _Floating_to_chars<_Floating_to_chars_overload::_Format_only>(a, b, v, f, 0); }
to_chars_result to_chars(char *a, char *b, float v, chars_format f, int n) { return _Floating_to_chars<_Floating_to_chars_overload::_Format_precision>(a, b, v, f, n); }
to_chars_result to_chars(char *a, char *b, double v, chars_format f, int n) { return _Floating_to_chars<_Floating_to_chars_overload::_Format_precision>(a, b, v, f, n); }
to_chars_result to_chars(char *a, char *b, long double v) { return to_chars(a, b, (double)v); }           // the same as double on the unit
to_chars_result to_chars(char *a, char *b, long double v, chars_format f) { return to_chars(a, b, (double)v, f); }
to_chars_result to_chars(char *a, char *b, long double v, chars_format f, int n) { return to_chars(a, b, (double)v, f, n); }
_LIBCPP_END_EXPLICIT_ABI_ANNOTATIONS
_LIBCPP_END_NAMESPACE_STD
