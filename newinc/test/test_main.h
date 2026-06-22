// newinc/test/test_main.h
#pragma once
#include <stdio.h>
#include <string.h>

extern int testFails;

#define CHECK(cond) do { \
    if (!(cond)) { testFails++; \
        printf("  CHECK FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } \
} while (0)

#define CHECK_EQ(a, b) do { \
    long _va = (long)(a), _vb = (long)(b); \
    if (_va != _vb) { testFails++; \
        printf("  CHECK_EQ FAIL %s:%d  %s=%ld != %s=%ld\n", \
               __FILE__, __LINE__, #a, _va, #b, _vb); } \
} while (0)

#define CHECK_STR(a, b) do { \
    if (strcmp((a), (b)) != 0) { testFails++; \
        printf("  CHECK_STR FAIL %s:%d  \"%s\" != \"%s\"\n", \
               __FILE__, __LINE__, (a), (b)); } \
} while (0)

#define RUN(fn) do { printf("== %s ==\n", #fn); fn(); } while (0)
