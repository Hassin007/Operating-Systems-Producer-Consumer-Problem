# Spring Workers

**CS 329 – Operating Systems**

A POSIX-threads synchronization problem modelling a fruit-picking crew. Multiple picker threads harvest fruits from a shared tree into a single crate; a loader thread transfers full crates onto a truck and handles the leftover partial crate when all pickers are done.

---

## Problem overview

```
   Tree          Crate          Truck
  ┌─────┐       ┌──────┐      ┌──────────────┐
  │ 1   │──┐    │ 1  2 │      │ Crate #1 ✓   │
  │ 2   │  ├──► │ 3  4 │ ───► │ Crate #2 ✓   │
  │ 3   │  │    │ 5  6 │      │ Crate #3 ...  │
  │ ... │──┘    │ ...  │      └──────────────┘
  └─────┘       └──────┘
  NUM_PICKERS      CRATE_SIZE
  picker threads   shared buffer    loader thread
```

This is a **bounded-buffer producer–consumer** variant:

- `NUM_PICKERS` **picker threads** (producers) compete for the mutex on every iteration, grab the next fruit from the tree, and deposit it into the shared crate.
- **One loader thread** (consumer) sleeps on `cond_loader` until either the crate is full or all pickers have finished, then transfers the crate to the truck and wakes the pickers via `cond_pickers`.
- At the end, the loader handles any remaining partial crate before exiting.

---

## File structure

```
spring_workers/
├── spring_workers.h      # Constants (NUM_PICKERS, CRATE_SIZE, MAX_FRUITS,
│                         #   MAX_CRATES, FILL_DELAY_US, LOAD_DELAY_US)
│                         # Global variable declarations
│                         # Function prototypes
│
├── spring_workers.c      # Implementation
│   ├── Shared state      #   tree[], crate[], truck[][], pickers_done, …
│   ├── Sync primitives   #   mutex, cond_loader, cond_pickers
│   ├── picker_thread()   #   Producer: pick → place → signal if full
│   ├── loader_thread()   #   Consumer: wait → commit → broadcast
│   └── run()             #   Spawn threads, join, print truck contents
│
├── test_cases.c          # Test suite (provides main())
│                         #   5 scenarios + automated verification
│
└── spring_workers_gui.html  # Browser-based visualizer (no server needed)
```

---

## Building and running

### Requirements

- GCC with C11 support
- POSIX threads (`-pthread`)
- Linux or macOS (any POSIX-compliant system)

### Compile

```bash
gcc -Wall -Wextra -pthread -o test_cases spring_workers.c test_cases.c
```

### Run the test suite

```bash
./test_cases
```

Expected output (all five cases passing):

```
=============================================================
          Spring Workers - Test Suite
          3 pickers  |  crate size = 12
=============================================================

#############################################################
  TC-1: Exactly one full crate (12 fruits)
  ...
  >>> TC-1: PASS <<<

...

=============================================================
  Results: 5 / 5 tests passed.
=============================================================
```

---

## Synchronization design

### Shared state

| Variable | Type | Description |
|---|---|---|
| `tree[MAX_FRUITS]` | `int[]` | Fruits numbered 1…n |
| `tree_index` | `int` | Next fruit to pick (advances monotonically) |
| `crate[CRATE_SIZE]` | `int[]` | Shared buffer between pickers and loader |
| `crate_count` | `int` | Number of fruits currently in the crate |
| `crate_full` | `int` | Flag: 1 when crate has reached CRATE_SIZE |
| `truck[MAX_CRATES][CRATE_SIZE]` | `int[][]` | Committed crates |
| `truck_count` | `int` | Number of crates on the truck |
| `pickers_done` | `int` | How many picker threads have exited |

All shared state is protected by a single `pthread_mutex_t mutex`.

### Synchronization primitives

```c
pthread_mutex_t mutex        = PTHREAD_MUTEX_INITIALIZER;
pthread_cond_t  cond_loader  = PTHREAD_COND_INITIALIZER;
pthread_cond_t  cond_pickers = PTHREAD_COND_INITIALIZER;
```

| Primitive | Signalled by | Waited on by | Meaning |
|---|---|---|---|
| `cond_loader` | Picker (crate full) or last picker done | Loader | "something for you to do" |
| `cond_pickers` | Loader (after emptying crate) | Pickers | "fresh crate ready" |

### Picker thread logic

```
loop:
    lock(mutex)
    while crate_full:
        wait(cond_pickers, mutex)       ← blocked until loader clears crate

    if tree exhausted:
        pickers_done++
        if last picker: signal(cond_loader)
        unlock(mutex); exit

    fruit = tree[tree_index++]
    crate[crate_count++] = fruit

    if crate_count == CRATE_SIZE:
        crate_full = 1
        signal(cond_loader)             ← wake loader

    unlock(mutex)
```

### Loader thread logic

```
lock(mutex)                             ← held for the loader's entire lifetime
loop:
    while not crate_full and pickers_done < NUM_PICKERS:
        wait(cond_loader, mutex)        ← sleep until woken

    if crate_full:
        commit_crate()                  ← copy crate → truck
        crate_count = 0; crate_full = 0
        broadcast(cond_pickers)         ← wake all pickers

    if pickers_done == NUM_PICKERS and not crate_full:
        break

if crate_count > 0:
    commit_crate()                      ← partial crate at the end

unlock(mutex)
```

### Why the loader holds the mutex for its whole lifetime

The loader processes one crate at a time and immediately calls `pthread_cond_wait`, which atomically releases the mutex while it sleeps. Pickers therefore get the mutex in between loader wakeups — there is no deadlock. Holding the mutex across iterations avoids a missed-wakeup race where a picker could signal `cond_loader` after the loader checked the condition but before it called `wait`.

---

## Test cases

| # | Name | Fruits | Expected crates | Last crate |
|---|---|---|---|---|
| TC-1 | Exactly one full crate | 12 | 1 | 12 slots |
| TC-2 | Three full crates, no partial | 36 | 3 | 12 slots |
| TC-3 | Only a partial crate | 7 | 1 | 7 slots |
| TC-4 | Two full crates + partial | 25 | 3 | 1 slot |
| TC-5 | Empty tree, no fruits | 0 | 0 | — |

### Verification checks (in `verify()`)

1. **Crate count** — `truck_count == ceil(n / CRATE_SIZE)`
2. **Intermediate crate sizes** — every crate except the last must have exactly `CRATE_SIZE` fruits
3. **Last crate size** — must equal `n % CRATE_SIZE` (or `CRATE_SIZE` when divisible)
4. **Completeness and uniqueness** — every fruit 1…n appears in the truck exactly once; no duplicates, no omissions

---

## Configuration

All tuneable constants live in `spring_workers.h`:

| Constant | Purpose |
|---|---|
| `NUM_PICKERS` | Number of picker threads spawned by `run()` |
| `CRATE_SIZE` | Capacity of the shared crate buffer |
| `MAX_FRUITS` | Upper bound on tree size (sizes the `tree[]` array) |
| `MAX_CRATES` | Upper bound on crates per run (sizes the `truck[][]` array) |
| `FILL_DELAY_US` | Microsecond sleep a picker takes after placing a fruit (simulates picking time) |
| `LOAD_DELAY_US` | Microsecond sleep the loader takes when moving a crate (simulates loading time) |

---

## Browser visualizer

`spring_workers_gui.html` is a standalone HTML file — open it in any browser, no server or build step required.

**Features:**

- Adjustable sliders for number of fruits (0–48), pickers (1–6), and crate size (2–20)
- Step-by-step or continuous playback with speed control
- Live tree grid, crate slot-by-slot view, and truck crate list
- Mutex state indicator showing which thread holds the lock at each step
- Colour-coded event log mirroring the `printf` output of `spring_workers.c`

---

## Common pitfalls

**Missed wakeup** — if a picker signals `cond_loader` without the loader holding the mutex and waiting, the signal is lost. The implementation avoids this because the loader always returns to `pthread_cond_wait` inside the locked region before any picker can produce a new full crate.

**Spurious wakeups** — both wait sites use `while` loops (not `if`) so that a spurious OS wakeup re-checks the condition before proceeding.

**Partial crate race** — the loader checks `pickers_done == NUM_PICKERS && !crate_full` *after* the inner `if (crate_full)` block. This guarantees a crate that became full on the same wakeup is committed before the loader exits the loop.

---

## License

Course assignment — CS 329, Operating Systems.
