#define _GNU_SOURCE
#include <dlfcn.h>
#include <time.h>
time_t time(time_t *t) {
  time_t fake = 1797336000; /* 2026-12-15 12:00 UTC, a Tuesday */
  if (t) *t = fake;
  return fake;
}
