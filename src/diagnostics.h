#pragma once

#include <math.h>
#include <string.h>
#include <SDL3/SDL_gamepad.h>
#include "raylib.h"
#include "input.h"
#include "stick_trace.h"

#define REST_SAMPLES 30
#define REST_RADIUS 0.3f
#define REST_SPREAD 0.08f
#define DEADZONE_MARGIN 0.02f
#define DRIFT_WARN 0.1f

typedef struct {
  Vector2 samples[REST_SAMPLES];
  int count;
  int next;
  bool rested;
  Vector2 center;
  float max_radius;
} StickRest;

typedef struct {
  float trace[STICK_COUNT][STICK_TRACE_BINS];
  StickRest rest[STICK_COUNT];
} Diag;

static void diag_reset(Diag *d) {
  memset(d, 0, sizeof(*d));
}

static float stick_rest_drift(const StickRest *s) {
  return hypotf(s->center.x, s->center.y);
}

static float stick_rest_deadzone(const StickRest *s) {
  return ceilf((s->max_radius + DEADZONE_MARGIN) * 100) / 100;
}

static void stick_rest_add(StickRest *s, Vector2 pos) {
  s->samples[s->next] = pos;
  s->next = (s->next + 1) % REST_SAMPLES;
  if (s->count < REST_SAMPLES) s->count++;
  if (s->count < REST_SAMPLES) return;

  Vector2 lo = {INFINITY, INFINITY}, hi = {-INFINITY, -INFINITY}, sum = {0, 0};
  float radius = 0;
  for (int i = 0; i < REST_SAMPLES; i++) {
    Vector2 p = s->samples[i];
    lo = (Vector2){fminf(lo.x, p.x), fminf(lo.y, p.y)};
    hi = (Vector2){fmaxf(hi.x, p.x), fmaxf(hi.y, p.y)};
    sum = (Vector2){sum.x + p.x, sum.y + p.y};
    radius = fmaxf(radius, hypotf(p.x, p.y));
  }
  if (radius > REST_RADIUS || hi.x - lo.x > REST_SPREAD || hi.y - lo.y > REST_SPREAD) return;

  s->rested = true;
  s->center = (Vector2){sum.x / REST_SAMPLES, sum.y / REST_SAMPLES};
  s->max_radius = fmaxf(s->max_radius, radius);
}
