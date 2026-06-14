/* ================================================================
 * test_cases.c  -  Test suite for Spring Workers
 * CS 329 - Operating Systems
 *
 * Compile:
 *   gcc -Wall -Wextra -pthread -o test_cases spring_workers.c test_cases.c
 *
 * Run:
 *   ./test_cases
 *
 * How it works:
 *   spring_workers.h declares the globals and function prototypes.
 *   spring_workers.c provides the implementation.
 *   This file provides main() and the verification logic.
 * ================================================================ */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "spring_workers.h"

/* ================================================================
 * Verification logic
 * ================================================================ */

static int last_crate_size(int n_fruits)
{
    int rem = n_fruits % CRATE_SIZE;
    return rem == 0 ? CRATE_SIZE : rem;
}

static int verify(int n_fruits)
{
    int pass = 1;

    /* 1. Crate count */
    int expected_count = (n_fruits == 0)
                         ? 0
                         : (n_fruits + CRATE_SIZE - 1) / CRATE_SIZE;

    if (truck_count != expected_count) {
        printf("  [FAIL] Crate count: expected %d, got %d.\n",
               expected_count, truck_count);
        pass = 0;
    } else {
        printf("  [OK]   Crate count: %d.\n", truck_count);
    }

    if (truck_count == 0)
        return pass;

    /* 2 & 3. Crate sizes */
    for (int c = 0; c < truck_count; c++) {
        int exp_size = (c < truck_count - 1) ? CRATE_SIZE : last_crate_size(n_fruits);
        if (truck_sizes[c] != exp_size) {
            printf("  [FAIL] Crate #%d size: expected %d, got %d.\n",
                   c + 1, exp_size, truck_sizes[c]);
            pass = 0;
        }
    }
    if (pass)
        printf("  [OK]   All crate sizes correct.\n");

    /* 4. Each fruit present exactly once */
    static int seen[MAX_FRUITS + 1];
    memset(seen, 0, (n_fruits + 1) * sizeof(int));

    for (int c = 0; c < truck_count; c++) {
        for (int f = 0; f < truck_sizes[c]; f++) {
            int v = truck[c][f];
            if (v < 1 || v > n_fruits) {
                printf("  [FAIL] Fruit value %d is out of range [1, %d].\n",
                       v, n_fruits);
                pass = 0;
            } else if (seen[v]) {
                printf("  [FAIL] Fruit #%d was picked more than once.\n", v);
                pass = 0;
            } else {
                seen[v] = 1;
            }
        }
    }
    for (int i = 1; i <= n_fruits; i++) {
        if (!seen[i]) {
            printf("  [FAIL] Fruit #%d was never picked.\n", i);
            pass = 0;
        }
    }
    if (pass)
        printf("  [OK]   All %d fruit%s present exactly once.\n",
               n_fruits, n_fruits == 1 ? "" : "s");

    return pass;
}

/* ================================================================
 * Test runner
 * ================================================================ */
static int total_tests  = 0;
static int passed_tests = 0;

static void run_test(const char *name, int n_fruits)
{
    total_tests++;

    printf("\n#############################################################\n");
    printf("  TC-%d: %s\n", total_tests, name);
    printf("  Input : %d fruit%s\n", n_fruits, n_fruits == 1 ? "" : "s");
    printf("  Expect: %d crate%s  |  last crate: %d slot%s\n",
           n_fruits == 0 ? 0 : (n_fruits + CRATE_SIZE - 1) / CRATE_SIZE,
           (n_fruits == 0 || (n_fruits + CRATE_SIZE - 1) / CRATE_SIZE == 1) ? "" : "s",
           n_fruits == 0 ? 0 : last_crate_size(n_fruits),
           (n_fruits == 0 || last_crate_size(n_fruits) == 1) ? "" : "s");
    printf("#############################################################\n");

    run(n_fruits);

    printf("\n--- Verification ---\n");
    int ok = verify(n_fruits);

    printf("\n  >>> TC-%d: %s <<<\n", total_tests, ok ? "PASS" : "FAIL");

    if (ok) passed_tests++;
}

/* ================================================================
 * main - execute all test cases
 * ================================================================ */
int main(void)
{
    printf("\n=============================================================\n");
    printf("          Spring Workers - Test Suite\n");
    printf("          %d pickers  |  crate size = %d\n",
           NUM_PICKERS, CRATE_SIZE);
    printf("=============================================================\n");

    run_test("Exactly one full crate (12 fruits)", 12);
    run_test("Three full crates, no partial (36 fruits)", 36);
    run_test("Only a partial crate (7 fruits)", 7);
    run_test("Two full crates + partial (25 fruits)", 25);
    run_test("Empty tree, no fruits (0 fruits)", 0);

    printf("\n=============================================================\n");
    printf("  Results: %d / %d test%s passed.\n",
           passed_tests, total_tests, total_tests == 1 ? "" : "s");
    printf("=============================================================\n\n");

    return (passed_tests == total_tests) ? EXIT_SUCCESS : EXIT_FAILURE;
}
