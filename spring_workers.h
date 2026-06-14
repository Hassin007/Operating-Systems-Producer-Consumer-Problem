/* ================================================================
 * spring_workers.h  –  Header for Spring Workers
 * ================================================================ */

#ifndef SPRING_WORKERS_H
#define SPRING_WORKERS_H

#include <pthread.h>

/* ----------------------------------------------------------------
 * Constants
 * ---------------------------------------------------------------- */
#define NUM_PICKERS   3
#define CRATE_SIZE    12
#define MAX_FRUITS    4096
#define MAX_CRATES    512

/* Delays (microseconds) */
#define FILL_DELAY_US    100000
#define LOAD_DELAY_US    250000

/* ----------------------------------------------------------------
 * Shared state  (defined in spring_workers.c)
 * ---------------------------------------------------------------- */
extern int tree[MAX_FRUITS];
extern int tree_size;
extern int tree_index;

extern int crate[CRATE_SIZE];
extern int crate_count;
extern int crate_full;

extern int truck[MAX_CRATES][CRATE_SIZE];
extern int truck_sizes[MAX_CRATES];
extern int truck_count;

extern int pickers_done;

/* ----------------------------------------------------------------
 * Synchronization primitives
 * ---------------------------------------------------------------- */
extern pthread_mutex_t mutex;
extern pthread_cond_t  cond_loader;
extern pthread_cond_t  cond_pickers;

/* ----------------------------------------------------------------
 * Function prototypes
 * ---------------------------------------------------------------- */
void reset_state(void);
void init_tree(int n);
void commit_crate(void);
void print_truck(void);
void *picker_thread(void *arg);
void *loader_thread(void *arg);
int  run(int n_fruits);

#endif /* SPRING_WORKERS_H */
