#pragma once

#include <string.h>
#include "input.h"
#include "stick_trace.h"

typedef struct {
  float trace[STICK_COUNT][STICK_TRACE_BINS];
} Diag;

static void diag_reset(Diag *d) {
  memset(d, 0, sizeof(*d));
}
