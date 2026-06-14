/* ================================================================
 * spring_workers.c  –  Spring Workers Synchronization Problem
 * CS 329 – Operating Systems
 *
 * Compile with test suite:
 *   gcc -Wall -Wextra -pthread -o test_cases spring_workers.c test_cases.c
 * ================================================================ */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <pthread.h>
#include "spring_workers.h"

/* ----------------------------------------------------------------
 * Shared state definitions
 * ---------------------------------------------------------------- */
int tree[MAX_FRUITS];
int tree_size  = 0;
int tree_index = 0;

int crate[CRATE_SIZE];
int crate_count = 0;
int crate_full  = 0;

int truck[MAX_CRATES][CRATE_SIZE];
int truck_sizes[MAX_CRATES];
int truck_count = 0;

int pickers_done = 0;

/* ----------------------------------------------------------------
 * Synchronization primitives
 * ---------------------------------------------------------------- */
pthread_mutex_t mutex        = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t  cond_loader  = PTHREAD_COND_INITIALIZER;
pthread_cond_t  cond_pickers = PTHREAD_COND_INITIALIZER;

/* ================================================================
 * Helpers
 * ================================================================ */

void reset_state(void)
{
    tree_index   = 0;
    crate_count  = 0;
    crate_full   = 0;
    truck_count  = 0;
    pickers_done = 0;
    memset(crate,      0, sizeof(crate));
    memset(truck,      0, sizeof(truck));
    memset(truck_sizes,0, sizeof(truck_sizes));
}

void init_tree(int n)
{
    tree_size = n;
    for (int i = 0; i < n; i++)
        tree[i] = i + 1;
}

void commit_crate(void)
{
    int idx = truck_count;
    memcpy(truck[idx], crate, crate_count * sizeof(int));
    truck_sizes[idx] = crate_count;
    truck_count++;

    printf("[Loader]   Crate #%d (%d/%d slots filled) loaded into truck.\n",
           truck_count, crate_count, CRATE_SIZE);
}

void print_truck(void)
{
    printf("\n--- Truck Contents ------------------------------------------\n");
    int total = 0;
    for (int c = 0; c < truck_count; c++) {
        printf("  Crate #%-3d [%2d fruit%s]: ",
               c + 1,
               truck_sizes[c],
               truck_sizes[c] == 1 ? " " : "s");
        for (int f = 0; f < truck_sizes[c]; f++)
            printf("%3d", truck[c][f]);
        printf("\n");
        total += truck_sizes[c];
    }
    printf("  Total: %d fruit%s across %d crate%s.\n",
           total,        total        == 1 ? "" : "s",
           truck_count,  truck_count  == 1 ? "" : "s");
    printf("-------------------------------------------------------------\n");
}

/* ================================================================
 * Picker thread
 * ================================================================ */
void *picker_thread(void *arg)
{
    int id = (int)(intptr_t)arg;

    for (;;) {
        pthread_mutex_lock(&mutex);

        while (crate_full)
            pthread_cond_wait(&cond_pickers, &mutex);

        if (tree_index >= tree_size) {
            pickers_done++;
            printf("[Picker %d] Tree is bare - going home "
                   "(%d / %d pickers done).\n",
                   id, pickers_done, NUM_PICKERS);
            if (pickers_done == NUM_PICKERS)
                pthread_cond_signal(&cond_loader);
            pthread_mutex_unlock(&mutex);
            break;
        }

        int fruit = tree[tree_index];
        tree_index++;
        printf("[Picker %d] Picked   fruit #%2d  "
               "(%d fruit%s remaining on tree).\n",
               id, fruit,
               tree_size - tree_index,
               (tree_size - tree_index) == 1 ? "" : "s");

        int slot = crate_count;
        crate[slot] = fruit;
        crate_count++;
        printf("[Picker %d] Placed   fruit #%2d  "
               "into crate slot %2d / %d.\n",
               id, fruit, slot + 1, CRATE_SIZE);

        if (crate_count == CRATE_SIZE) {
            crate_full = 1;
            printf("[Picker %d] Crate is full - notifying loader.\n", id);
            pthread_cond_signal(&cond_loader);
        } else {
            usleep(FILL_DELAY_US);
        }

        pthread_mutex_unlock(&mutex);
    }

    return NULL;
}

/* ================================================================
 * Loader thread
 * ================================================================ */
void *loader_thread(void *arg)
{
    (void)arg;

    pthread_mutex_lock(&mutex);

    for (;;) {
        while (!crate_full && pickers_done < NUM_PICKERS)
            pthread_cond_wait(&cond_loader, &mutex);

        if (crate_full) {
            printf("[Loader]   Moving full crate to truck...\n");
            usleep(LOAD_DELAY_US);
            commit_crate();

            crate_count = 0;
            crate_full  = 0;
            printf("[Loader]   Fresh empty crate provided - pickers may continue.\n");
            pthread_cond_broadcast(&cond_pickers);
        }

        if (pickers_done == NUM_PICKERS && !crate_full)
            break;
    }

    if (crate_count > 0) {
        printf("[Loader]   Loading final partial crate into truck.\n");
        usleep(LOAD_DELAY_US);
        commit_crate();
    } else {
        printf("[Loader]   No remaining fruits - no partial crate.\n");
    }

    pthread_mutex_unlock(&mutex);
    return NULL;
}

/* ================================================================
 * run() - execute one complete simulation
 * ================================================================ */
int run(int n_fruits)
{
    reset_state();
    init_tree(n_fruits);

    printf("\n=============================================================\n");
    printf("  Spring Workers Simulation  |  %d fruit%s on the tree\n",
           n_fruits, n_fruits == 1 ? "" : "s");
    printf("  %d pickers,  crate size = %d slots\n", NUM_PICKERS, CRATE_SIZE);
    printf("=============================================================\n\n");

    pthread_t picker_ids[NUM_PICKERS];
    pthread_t loader_id;

    pthread_create(&loader_id, NULL, loader_thread, NULL);
    for (int i = 0; i < NUM_PICKERS; i++)
        pthread_create(&picker_ids[i], NULL, picker_thread,
                       (void *)(intptr_t)(i + 1));

    for (int i = 0; i < NUM_PICKERS; i++)
        pthread_join(picker_ids[i], NULL);
    pthread_join(loader_id, NULL);

    print_truck();
    return truck_count;
}
