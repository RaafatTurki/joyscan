#pragma once

#include <math.h>
#include <string.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_joystick.h>
#include "raylib.h"
#include "diagnostics.h"
#include "input.h"
#include "outputs.h"

#define MAX_PADS 8
#define STICK_SMOOTH_SECONDS 0.024f
#define TRIGGER_ACTIVITY_THRESHOLD 0.5f

typedef struct {
  SDL_JoystickID id;
  SDL_Joystick *joy;
  SDL_Gamepad *gamepad;
  Vector2 smooth[STICK_COUNT];
  Diag diag;
  double last_activity;
  PadOutputs out;
} Pad;

typedef struct {
  Pad pad[MAX_PADS];
  int count;
  int current;
  bool follow;
  bool full;
} Pads;

static void pads_init(Pads *ps, bool full) {
  memset(ps, 0, sizeof(*ps));
  ps->current = -1;
  ps->full = full;
  SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
  SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
  if (!SDL_Init(SDL_INIT_GAMEPAD)) TraceLog(LOG_FATAL, "JOYSCAN: SDL_Init failed: %s", SDL_GetError());
}

static const char *pad_name(const Pad *pad) {
  const char *name = SDL_GetJoystickName(pad->joy);
  return name ? name : "Unknown controller";
}

static void pad_close(Pad *pad) {
  if (pad->gamepad) SDL_CloseGamepad(pad->gamepad);
  else SDL_CloseJoystick(pad->joy);
}

static void pads_deinit(Pads *ps) {
  for (int i = 0; i < ps->count; i++) pad_close(&ps->pad[i]);
  SDL_Quit();
}

static Pad *pads_find(Pads *ps, SDL_JoystickID id) {
  for (int i = 0; i < ps->count; i++) {
    if (ps->pad[i].id == id) return &ps->pad[i];
  }
  return NULL;
}

static void pad_open_gamepad(Pad *pad, bool sensors) {
  SDL_Gamepad *gamepad = SDL_OpenGamepad(pad->id);
  if (!gamepad) {
    TraceLog(LOG_WARNING, "JOYSCAN: Failed to open controller %u as a gamepad: %s", pad->id, SDL_GetError());
    return;
  }
  if (pad->joy) SDL_CloseJoystick(pad->joy);
  pad->gamepad = gamepad;
  pad->joy = SDL_GetGamepadJoystick(gamepad);
  if (sensors) {
    SDL_SetGamepadSensorEnabled(gamepad, SDL_SENSOR_GYRO, true);
    SDL_SetGamepadSensorEnabled(gamepad, SDL_SENSOR_ACCEL, true);
  }
}

static void pads_connect(Pads *ps, SDL_JoystickID id) {
  if (pads_find(ps, id) || (!ps->full && !SDL_IsGamepad(id))) return;
  if (ps->count == MAX_PADS) {
    TraceLog(LOG_WARNING, "JOYSCAN: Ignoring controller %u, %d are connected already", id, MAX_PADS);
    return;
  }
  Pad *pad = &ps->pad[ps->count];
  memset(pad, 0, sizeof(*pad));
  pad->id = id;
  pad->last_activity = -INFINITY;
  diag_reset(&pad->diag);
  if (SDL_IsGamepad(id)) pad_open_gamepad(pad, ps->full);
  if (!pad->joy) pad->joy = SDL_OpenJoystick(id);
  if (!pad->joy) {
    TraceLog(LOG_WARNING, "JOYSCAN: Failed to open controller %u: %s", id, SDL_GetError());
    return;
  }
  outputs_init(&pad->out, pad->joy);
  ps->current = ps->count++;
  TraceLog(LOG_INFO, "JOYSCAN: Connected controller %u: %s%s", id, pad_name(pad), pad->gamepad ? "" : " (no gamepad mapping)");
}

static void pads_connect_waiting(Pads *ps) {
  int count = 0;
  SDL_JoystickID *ids = SDL_GetJoysticks(&count);
  for (int i = 0; i < count && ps->count < MAX_PADS; i++) pads_connect(ps, ids[i]);
  SDL_free(ids);
}

static void pads_gamepad_added(Pads *ps, SDL_JoystickID id) {
  Pad *pad = pads_find(ps, id);
  if (pad && !pad->gamepad) pad_open_gamepad(pad, ps->full);
  else if (!pad && !ps->full) pads_connect(ps, id);
}

static void pads_disconnect(Pads *ps, SDL_JoystickID id) {
  int i = 0;
  while (i < ps->count && ps->pad[i].id != id) i++;
  if (i == ps->count) return;

  pad_close(&ps->pad[i]);
  memmove(&ps->pad[i], &ps->pad[i + 1], (ps->count - i - 1) * sizeof(Pad));
  ps->count--;

  if (ps->current == i) ps->current = ps->count > 0 ? 0 : -1;
  else if (ps->current > i) ps->current--;
  TraceLog(LOG_INFO, "JOYSCAN: Disconnected controller %u", id);
  pads_connect_waiting(ps);
}

static bool pad_has_activity(const Pad *pad) {
  for (int i = 0; i < SDL_GetNumJoystickButtons(pad->joy); i++) {
    if (SDL_GetJoystickButton(pad->joy, i)) return true;
  }
  for (int i = 0; i < SDL_GetNumJoystickHats(pad->joy); i++) {
    if (SDL_GetJoystickHat(pad->joy, i) != SDL_HAT_CENTERED) return true;
  }
  for (int i = 0; pad->gamepad && i < STICK_COUNT; i++) {
    if (gamepad_trigger(pad->gamepad, &STICKS[i]) > TRIGGER_ACTIVITY_THRESHOLD) return true;
  }
  return false;
}

static bool event_is_press(const SDL_Event *e) {
  return e->type == SDL_EVENT_JOYSTICK_BUTTON_DOWN || (e->type == SDL_EVENT_JOYSTICK_HAT_MOTION && e->jhat.value != SDL_HAT_CENTERED);
}

static void pad_update(Pad *pad, float dt, double now) {
  rate_update(&pad->diag.rate, now);
  if (!pad->gamepad) return;
  float ease = 1 - expf(-dt / STICK_SMOOTH_SECONDS);
  for (int i = 0; i < STICK_COUNT; i++) {
    Vector2 raw = gamepad_stick(pad->gamepad, &STICKS[i]);
    pad->smooth[i].x += (raw.x - pad->smooth[i].x) * ease;
    pad->smooth[i].y += (raw.y - pad->smooth[i].y) * ease;
    pad->diag.stick[i] = raw;
    stick_rest_add(&pad->diag.rest[i], raw);
  }
  diag_trace_sticks(&pad->diag);
}

static bool pad_active_since(const Pad *pad, double t) {
  return pad->last_activity >= t;
}

static void pads_update(Pads *ps) {
  double now = GetTime();
  SDL_Event event;
  while (SDL_PollEvent(&event)) {
    if (event.type == SDL_EVENT_JOYSTICK_ADDED) pads_connect(ps, event.jdevice.which);
    else if (event.type == SDL_EVENT_JOYSTICK_REMOVED) pads_disconnect(ps, event.jdevice.which);
    else if (event.type == SDL_EVENT_GAMEPAD_ADDED) pads_gamepad_added(ps, event.gdevice.which);
    else {
      Pad *pad = pads_find(ps, event_joystick(&event));
      if (!pad) continue;
      diag_handle_event(&pad->diag, &event);
      if (event_is_press(&event)) pad->last_activity = now;
    }
  }

  for (int i = 0; i < ps->count; i++) {
    pad_update(&ps->pad[i], GetFrameTime(), now);
    if (pad_has_activity(&ps->pad[i])) ps->pad[i].last_activity = now;
  }

  if (!ps->follow || ps->current < 0 || pad_active_since(&ps->pad[ps->current], now)) return;
  for (int i = 0; i < ps->count; i++) {
    if (pad_active_since(&ps->pad[i], now)) ps->current = i;
  }
}

static void pads_handle_keys(Pads *ps) {
  if (ps->current < 0) return;
  if (IsKeyPressed(KEY_DOWN)) ps->current = (ps->current + 1) % ps->count;
  if (IsKeyPressed(KEY_UP)) ps->current = (ps->current + ps->count - 1) % ps->count;
  for (int n = 0; n < ps->count; n++) {
    if (IsKeyPressed(KEY_ONE + n)) ps->current = n;
  }
  if (IsKeyPressed(KEY_R)) diag_reset(&ps->pad[ps->current].diag);
}
