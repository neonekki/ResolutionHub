// Force-included into the original CRU model sources so they build under MSVC unchanged.
#pragma once
#define _CRT_SECURE_NO_WARNINGS
#define NOMINMAX
#include <windows.h>
#include <cstring>
#include <cstdio>

namespace std {
inline char *strrev(char *s) { return ::_strrev(s); }
}
