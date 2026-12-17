# AttendanceTracker: Student Attendance Tracking and Algorithmic Analysis System

A console application written in C99. It loads and stores student attendance records,
searches and sorts them, retrieves student records through a hash table, and detects the
longest streak of consecutive absences using Greedy and Divide-and-Conquer strategies.
It also benchmarks and compares how the algorithms perform.

## Requirements

- GCC (MinGW-w64 on Windows, or gcc on Linux/macOS)
- Git
- Optional: `make` (`mingw32-make` on Windows)

## Build and run

From the project root (the folder that contains `src/` and `include/`):

```sh
gcc -Wall -Wextra -std=c99 -O2 -Iinclude src/*.c -o attendance_tracker
```

| System                   | Run                        |
| ------------------------ | -------------------------- |
| Linux / macOS / Git Bash | `./attendance_tracker`     |
| Windows PowerShell       | `.\attendance_tracker.exe` |

Always run the program from the project root, because it reads `data/attendance.txt` and writes benchmarks to `results/`.

CLI flags (default with no flags opens the interactive menu):

| Flag             | What it does                                                   |
| ---------------- | -------------------------------------------------------------- |
| `--menu`         | Starts the interactive menu (default when no flags are passed) |
| `--demo`         | Runs the automated end-to-end demo                             |
| `--test`         | Runs all 26 built-in verification checks                       |
| `--bench`        | Runs all benchmarks and writes `results/*.csv`                 |
| `--bench-search` | Regenerates `results/search_breakeven.csv` only                |
| `--all`          | Runs `--test`, `--demo`, and `--bench` in order                |
| `--help`, `-h`   | Prints the CLI usage summary                                   |

With `make` (`mingw32-make` on Windows):

| Command         | What it does                                                          |
| --------------- | --------------------------------------------------------------------- |
| `make`          | Builds `attendance_tracker` from every file in `src/`                |
| `make run`      | Builds, then starts the interactive menu                              |
| `make demo`     | Builds, then runs `--demo`                                            |
| `make bench`    | Builds, then exports `results/*.csv`                                  |
| `make test`     | Builds and runs every `tests/test_*.c` plus `--test`                  |
| `make memaudit` | Builds with runtime heap leak and canary checks (`tests/mem_audit.c`) |
| `make clean`    | Deletes built files                                                   |

`make test` and `make clean` use Unix-style commands. On Windows, use Git Bash or WSL for them, or compile individual `tests/test_*.c` files directly.

## Project structure

```
attendance_tracker/
├── include/        Header files (declarations and shared types)
│   ├── engine.h        Includes every module + ATTENDANCE_FILE constant
│   ├── record.h        AttendanceRecord + opaque AttendanceCatalog
│   ├── search.h  sort.h  hash.h  dc_greedy.h  benchmark.h
├── src/            Source files (the real code)
│   ├── main.c  data_gen.c  search.c  sort.c  hash.c  dc_greedy.c  bench.c
├── tests/          test_record.c  test_search.c  test_sort.c  test_hash.c  test_dc_greedy.c  mem_audit.{h,c}
├── data/           attendance.txt
├── results/        sort_metrics.csv  search_breakeven.csv  hash_load.csv  dc_vs_greedy.csv
├── docs/           report.docx  report.md  ITE14_Attendance_Tracker_Defense.pptx
├── .gitignore
├── Makefile
└── README.md
```

The folder name must be lowercase `include`. Linux and macOS treat `Include` and `include` as different folders.

## Who owns what

| Module                               | Files                                          | Member                             |
| ------------------------------------ | ---------------------------------------------- | ---------------------------------- |
| Searching and decision logic         | `search.h`, `search.c`                         | Role A — Search Architect          |
| Sorting and instrumentation          | `sort.h`, `sort.c`                             | Role B — Sort & Measure Engineer   |
| Benchmarking                         | `benchmark.h`, `bench.c`                       | Role B coordinates, all contribute |
| Hash table                           | `hash.h`, `hash.c`                             | Role C — Hash & Integration Lead   |
| Record management, menu, integration | `record.h`, `data_gen.c`, `engine.h`, `main.c` | Role C — Hash & Integration Lead   |
| Consecutive-absence analysis         | `dc_greedy.h`, `dc_greedy.c`                   | Role D — D&C & Greedy Analyst      |

## Agreed interfaces

These are the core signatures declared in `include/` that `main.c` and `tests/` call:

```c
AttendanceCatalog *catalog_create(size_t initial_capacity);
void               catalog_destroy(AttendanceCatalog *cat);
int                catalog_add(AttendanceCatalog *cat, const AttendanceRecord *rec);
int                catalog_update(AttendanceCatalog *cat, int student_id, int date_yyyymmdd, const AttendanceRecord *new_data);
int                catalog_delete(AttendanceCatalog *cat, int student_id, int date_yyyymmdd);
int                catalog_load_file(AttendanceCatalog *cat, const char *path);
int                catalog_save_file(const AttendanceCatalog *cat, const char *path);

int            linear_search_id(const AttendanceRecord *arr, size_t n, int student_id, size_t *out_index, uint64_t *out_comparisons);
int            linear_search_name(const AttendanceRecord *arr, size_t n, const char *name, size_t *out_index, uint64_t *out_comparisons);
int            binary_search_id(const AttendanceRecord *arr, size_t n, int student_id, size_t *out_index, uint64_t *out_comparisons);
int            binary_search_id_recursive(const AttendanceRecord *arr, size_t n, int student_id, size_t *out_index, uint64_t *out_comparisons);
SearchStrategy decide_search_strategy(size_t n, int is_sorted, size_t expected_queries, double cost_of_sort);

typedef struct { uint64_t comparisons; uint64_t moves; uint64_t swaps; double elapsed_ms; } CmpCtx;
int insertion_sort(AttendanceRecord *arr, size_t n, CmpCtx *ctx);
int merge_sort_recursive(AttendanceRecord *arr, size_t n, CmpCtx *ctx);
int merge_sort_iterative(AttendanceRecord *arr, size_t n, CmpCtx *ctx);
int heap_sort(AttendanceRecord *arr, size_t n, CmpCtx *ctx);
int quick_sort(AttendanceRecord *arr, size_t n, CmpCtx *ctx);

HashTable *hash_create(size_t initial_capacity, bool auto_resize);
void       hash_destroy(HashTable *ht);
int        hash_insert(HashTable *ht, const AttendanceRecord *rec, uint64_t *out_probes);
int        hash_find(const HashTable *ht, int student_id, AttendanceRecord *out_rec, uint64_t *out_probes);
int        hash_delete(HashTable *ht, int student_id, uint64_t *out_probes);
void       hash_print_stats(const HashTable *ht);

AbsenceRunResult longest_absence_dc(const char *seq, size_t n);
AbsenceRunResult longest_absence_greedy(const char *seq, size_t n);
AbsenceRunResult longest_absence_bruteforce(const char *seq, size_t n);

int bench_run_all(const char *results_dir);
```

Sorting functions track comparisons, moves, swaps, and `clock()` time inside `CmpCtx`.
Search and hash functions report comparison and probe counts via their output pointers.

## Data file format

`data/attendance.txt` stores one attendance record per line:

```
# student_id|name|course_code|date_yyyymmdd|status
20260001|Aiden Alvarez|ITE14|20260112|P
```

Blank lines and lines starting with `#` are ignored. Status values are `P` (present), `A` (absent), or `L` (late).

## Rubric checklist (100 points)

| Criterion                                         | Outcome         |      Weight | Status   | Deliverables                                                            |
| ------------------------------------------------- | --------------- | ----------: | -------- | ----------------------------------------------------------------------- |
| 1. Searching and runtime decision framework       | CO2 (PO1, PO2)  |      20 pts | Complete | `search.c`, `test_search.c`, `search_breakeven.csv`                     |
| 2. Sorting implementations and instrumentation      | CO2 (PO2)       |      20 pts | Complete | `sort.c`, `test_sort.c`, `sort_metrics.csv`                             |
| 3. Hashing and load-factor evaluation             | CO2 (PO2)       |      15 pts | Complete | `hash.c`, `test_hash.c`, `hash_load.csv`                                |
| 4. Divide-and-conquer vs. greedy comparison       | CO2 (PO1, PO2)  |      15 pts | Complete | `dc_greedy.c`, `test_dc_greedy.c`, `dc_vs_greedy.csv`                   |
| 5. Asymptotic derivations and empirical alignment | CO3 (PO1)       |      20 pts | Complete | `docs/report.docx`, `docs/report.md`                                    |
| 6. Modular architecture, report, and defense      | CO2 / CO3 (PO3) |      10 pts | Partial  | `engine.h`, `docs/report.docx`, `ITE14_Attendance_Tracker_Defense.pptx` |
| **Total**                                         | CO2 75 / CO3 25 | **100 pts** | Partial  | Technical deliverables complete; fill in member names and reflections   |

Before submitting, add member names and reflections in this file, `docs/report.md` / `docs/report.docx`,
and Slide 1 of `docs/ITE14_Attendance_Tracker_Defense.pptx`.

## Team rules

1. Everyone uses the shared `AttendanceRecord` struct and opaque handles from `include/`.
2. Do not edit another member's `.c` or `.h` file without coordinating.
3. Test your module on its own before integration (`tests/test_<module>.c`).
4. Every public function must be declared in its module header under `include/`.
5. Work on your own branch. Do not push unfinished or untested code to `main`.
6. Tell the group when your module is ready for integration.
7. Binary search requires data sorted by `student_id`; raw unsorted arrays return `SEARCH_ERR_UNSORTED`.

### Git workflow

```sh
git checkout -b feature/search
git add src/search.c include/search.h
git commit -m "Add linear and binary search"
git push -u origin feature/search
```

Before you start work each day: `git checkout main`, then `git pull`.
