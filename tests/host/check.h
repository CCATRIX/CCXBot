// CCXBot · mini framework de tests en host (AC-SIS-13)
#pragma once
#include <stdio.h>
#include <string.h>

extern int g_checks, g_failures;
#define CHECK(cond)                                                                 \
    do {                                                                            \
        g_checks++;                                                                 \
        if (!(cond)) {                                                              \
            g_failures++;                                                           \
            printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                \
        }                                                                           \
    } while (0)
#define CHECK_STR(a, b) CHECK(strcmp((a), (b)) == 0)
