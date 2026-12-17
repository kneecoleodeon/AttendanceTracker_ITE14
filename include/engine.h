#ifndef ENGINE_H
#define ENGINE_H

#include "record.h"
#include "search.h"
#include "sort.h"
#include "hash.h"
#include "dc_greedy.h"
#include "benchmark.h"

#define ATTENDANCE_FILE "data/attendance.txt"

#ifdef USE_MEM_AUDIT
#include "../tests/mem_audit.h"
#endif

#endif
