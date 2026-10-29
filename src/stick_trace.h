#pragma once

#include <math.h>

#define STICK_TRACE_BINS 72
#define STICK_TRACE_MIN_RADIUS 0.5f
#define STICK_TRACE_MIN_FILL 0.75f
#define STICK_TRACE_TAU 6.28318530718f

static float stick_trace_bin_angle(int bin) {
  return (bin + 0.5f) / STICK_TRACE_BINS * STICK_TRACE_TAU;
}

static void stick_trace_add(float trace[STICK_TRACE_BINS], float x, float y) {
  float radius = hypotf(x, y);
  if (radius < STICK_TRACE_MIN_RADIUS) return;

  float angle = atan2f(y, x);
  if (angle < 0) angle += STICK_TRACE_TAU;
  int bin = (int)(angle / STICK_TRACE_TAU * STICK_TRACE_BINS) % STICK_TRACE_BINS;
  if (radius > trace[bin]) trace[bin] = radius;
}

static float stick_trace_circularity_error(const float trace[STICK_TRACE_BINS]) {
  int filled = 0;
  float error = 0;
  for (int i = 0; i < STICK_TRACE_BINS; i++) {
    if (trace[i] <= 0) continue;
    filled++;
    error += fabsf(trace[i] - 1);
  }
  if (filled < STICK_TRACE_BINS * STICK_TRACE_MIN_FILL) return -1;
  return error / filled;
}
