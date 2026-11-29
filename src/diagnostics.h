#pragma once

#include <math.h>
#include <string.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gamepad.h>
#include "raylib.h"
#include "input.h"
#include "stick_trace.h"

#define RAW_AXES_MAX 32
#define RAW_BUTTONS_MAX 64
#define CHATTER_NS 40000000
#define RATE_WINDOW_SECONDS 1.0
#define REST_SAMPLES 30
#define REST_RADIUS 0.3f
#define REST_SPREAD 0.08f
#define DEADZONE_MARGIN 0.02f
#define DRIFT_WARN 0.1f

typedef struct {
  float min, max;
} AxisRange;

typedef struct {
  Uint64 last_down;
  int chatter;
} ButtonLog;

typedef struct {
  Vector2 samples[REST_SAMPLES];
  int count;
  int next;
  bool rested;
  Vector2 center;
  float max_radius;
} StickRest;

typedef struct {
  Uint64 last_timestamp;
  int reports;
  double window_start;
  float hz;
} RateMeter;

typedef struct {
  Vector2 stick[STICK_COUNT];
  Uint64 stick_report;
  float trace[STICK_COUNT][STICK_TRACE_BINS];
  StickRest rest[STICK_COUNT];
  AxisRange axes[SDL_GAMEPAD_AXIS_COUNT];
  AxisRange raw_axes[RAW_AXES_MAX];
  ButtonLog buttons[SDL_GAMEPAD_BUTTON_COUNT];
  ButtonLog raw_buttons[RAW_BUTTONS_MAX];
  RateMeter rate;
} Diag;

static void diag_reset(Diag *d) {
  Diag fresh = {0};
  memcpy(fresh.stick, d->stick, sizeof(fresh.stick));
  for (int i = 0; i < SDL_GAMEPAD_AXIS_COUNT; i++) fresh.axes[i] = (AxisRange){INFINITY, -INFINITY};
  for (int i = 0; i < RAW_AXES_MAX; i++) fresh.raw_axes[i] = (AxisRange){INFINITY, -INFINITY};
  fresh.rate.window_start = GetTime();
  *d = fresh;
}

static bool axis_range_seen(const AxisRange *r) {
  return r->min <= r->max;
}

static void axis_range_add(AxisRange *r, Sint16 value) {
  float v = axis_fraction(value);
  r->min = fminf(r->min, v);
  r->max = fmaxf(r->max, v);
}

static void button_log_press(ButtonLog *b, Uint64 timestamp) {
  if (b->last_down && timestamp - b->last_down < CHATTER_NS) b->chatter++;
  b->last_down = timestamp;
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

static void rate_count(RateMeter *r, Uint64 timestamp) {
  if (timestamp == r->last_timestamp) return;
  r->last_timestamp = timestamp;
  r->reports++;
}

static void rate_update(RateMeter *r, double now) {
  double elapsed = now - r->window_start;
  if (elapsed < RATE_WINDOW_SECONDS) return;
  r->hz = (float)(r->reports / elapsed);
  r->reports = 0;
  r->window_start = now;
}

static void diag_trace_sticks(Diag *d) {
  for (int i = 0; i < STICK_COUNT; i++) stick_trace_add(d->trace[i], d->stick[i].x, d->stick[i].y);
}

static void diag_stick_axis(Diag *d, SDL_GamepadAxis axis, Sint16 value, Uint64 report) {
  if (report != d->stick_report) diag_trace_sticks(d);
  d->stick_report = report;
  for (int i = 0; i < STICK_COUNT; i++) {
    if (axis == STICKS[i].axis_x) d->stick[i].x = axis_fraction(value);
    if (axis == STICKS[i].axis_y) d->stick[i].y = axis_fraction(value);
  }
}

static SDL_JoystickID event_joystick(const SDL_Event *e) {
  switch (e->type) {
    case SDL_EVENT_JOYSTICK_AXIS_MOTION: return e->jaxis.which;
    case SDL_EVENT_JOYSTICK_BALL_MOTION: return e->jball.which;
    case SDL_EVENT_JOYSTICK_HAT_MOTION: return e->jhat.which;
    case SDL_EVENT_JOYSTICK_BUTTON_DOWN:
    case SDL_EVENT_JOYSTICK_BUTTON_UP: return e->jbutton.which;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION: return e->gaxis.which;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    case SDL_EVENT_GAMEPAD_BUTTON_UP: return e->gbutton.which;
    case SDL_EVENT_GAMEPAD_TOUCHPAD_DOWN:
    case SDL_EVENT_GAMEPAD_TOUCHPAD_MOTION:
    case SDL_EVENT_GAMEPAD_TOUCHPAD_UP: return e->gtouchpad.which;
    case SDL_EVENT_GAMEPAD_SENSOR_UPDATE: return e->gsensor.which;
    default: return 0;
  }
}

static void diag_handle_event(Diag *d, const SDL_Event *e) {
  rate_count(&d->rate, e->common.timestamp);
  switch (e->type) {
    case SDL_EVENT_JOYSTICK_AXIS_MOTION:
      if (e->jaxis.axis < RAW_AXES_MAX) axis_range_add(&d->raw_axes[e->jaxis.axis], e->jaxis.value);
      break;
    case SDL_EVENT_JOYSTICK_BUTTON_DOWN:
      if (e->jbutton.button < RAW_BUTTONS_MAX) button_log_press(&d->raw_buttons[e->jbutton.button], e->common.timestamp);
      break;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
      if (e->gaxis.axis < SDL_GAMEPAD_AXIS_COUNT) axis_range_add(&d->axes[e->gaxis.axis], e->gaxis.value);
      diag_stick_axis(d, e->gaxis.axis, e->gaxis.value, e->common.timestamp);
      break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
      if (e->gbutton.button < SDL_GAMEPAD_BUTTON_COUNT) button_log_press(&d->buttons[e->gbutton.button], e->common.timestamp);
      break;
  }
}
