#pragma once

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_joystick.h>
#include <SDL3/SDL_process.h>
#include <SDL3/SDL_properties.h>
#include "raylib.h"

#define RUMBLE_REFRESH_MS 250
#define RUMBLE_STEPS 64
#define RUMBLE_MIN_DURATION 0.2f
#define RUMBLE_MAX_DURATION 5.0f
#define RUMBLE_PULSE_PERIOD 0.24f
#define RUMBLE_WAVE_PERIOD 1.0f
#define RUMBLE_HEARTBEAT_PERIOD 1.0f
#define RUMBLE_BEAT_LENGTH 0.1f
#define RUMBLE_ALTERNATE_PERIOD 0.5f
#define LIGHT_SEND_INTERVAL 0.05
#define POWER_CONFIRM_SECONDS 3.0
#define POWER_OFF_TIMEOUT 10.0
#define POWER_OFFS_MAX 8
#define BT_ADDRESS_SIZE 18
#define BUS_BLUETOOTH 5
#define PLAYER_LED_COUNT 5
#define DS5_EFFECT_SIZE 47
#define DS5_VALID_FLAG1 1
#define DS5_VALID_FLAG2 38
#define DS5_LED_BRIGHTNESS 42
#define DS5_PLAYER_LEDS 43
#define DS5_PLAYER_LEDS_ENABLE 0x10
#define DS5_LED_BRIGHTNESS_ENABLE 0x01
#define DS5_PLAYER_LEDS_INSTANT 0x20

typedef enum {
  RUMBLE_CONSTANT,
  RUMBLE_PULSE,
  RUMBLE_WAVE,
  RUMBLE_RAMP,
  RUMBLE_HEARTBEAT,
  RUMBLE_ALTERNATE,
  RUMBLE_PATTERN_COUNT,
} RumblePattern;

static const char *RUMBLE_PATTERN_NAMES[RUMBLE_PATTERN_COUNT] = {"Constant", "Pulse", "Wave", "Ramp", "Heartbeat", "Alternate"};

typedef enum {
  RUMBLE_STRONG,
  RUMBLE_WEAK,
  RUMBLE_LEFT_TRIGGER,
  RUMBLE_RIGHT_TRIGGER,
  RUMBLE_MOTOR_COUNT,
} RumbleMotor;

typedef struct {
  float level[RUMBLE_MOTOR_COUNT];
  float output[RUMBLE_MOTOR_COUNT];
  RumblePattern pattern;
  float duration;
  bool loop;
  bool playing;
  double started;
} Rumble;

typedef struct {
  bool set;
  Vector3 hsv;
  Color color;
  bool dirty;
  double last_sent;
} LightBar;

typedef enum {
  PLAYER_LED_HIGH,
  PLAYER_LED_MEDIUM,
  PLAYER_LED_LOW,
  PLAYER_LED_LEVEL_COUNT,
} PlayerLedLevel;

typedef struct {
  bool set;
  unsigned mask;
  bool level_set;
  PlayerLedLevel level;
  bool fade;
  bool dirty;
  int player;
} PlayerLeds;

typedef struct {
  Rumble rumble;
  LightBar light;
  PlayerLeds player_leds;
  char address[BT_ADDRESS_SIZE];
  double power_confirm_until;
  double powering_off_until;
} PadOutputs;

static bool bt_address_valid(const char *s) {
  if (strlen(s) != BT_ADDRESS_SIZE - 1) return false;
  for (int i = 0; i < BT_ADDRESS_SIZE - 1; i++) {
    if (i % 3 == 2 ? s[i] != ':' : !isxdigit((unsigned char)s[i])) return false;
  }
  return true;
}

static bool uevent_bt_address(const char *uevent, char out[BT_ADDRESS_SIZE]) {
  size_t size = 0;
  char *data = SDL_LoadFile(uevent, &size);
  if (!data) return false;
  long bus = -1;
  out[0] = 0;
  for (char *line = strtok(data, "\n"); line; line = strtok(NULL, "\n")) {
    if (strncmp(line, "HID_ID=", 7) == 0) bus = strtol(line + 7, NULL, 16);
    else if (strncmp(line, "PRODUCT=", 8) == 0) bus = strtol(line + 8, NULL, 16);
    else if (strncmp(line, "HID_UNIQ=", 9) == 0) snprintf(out, BT_ADDRESS_SIZE, "%s", line + 9);
    else if (strncmp(line, "UNIQ=\"", 6) == 0) snprintf(out, BT_ADDRESS_SIZE, "%.*s", BT_ADDRESS_SIZE - 1, line + 6);
  }
  SDL_free(data);
  return bus == BUS_BLUETOOTH && bt_address_valid(out);
}

static bool joystick_bt_address(SDL_Joystick *joy, char out[BT_ADDRESS_SIZE]) {
  const char *path = SDL_GetJoystickPath(joy);
  char uevent[128];
  out[0] = 0;
  if (!path) return false;
  if (strncmp(path, "/dev/hidraw", 11) == 0) snprintf(uevent, sizeof(uevent), "/sys/class/hidraw/%s/device/uevent", path + 5);
  else if (strncmp(path, "/dev/input/event", 16) == 0) snprintf(uevent, sizeof(uevent), "/sys/class/input/%s/device/uevent", path + 11);
  else return false;
  if (uevent_bt_address(uevent, out)) return true;
  out[0] = 0;
  return false;
}

static void outputs_init(PadOutputs *o, SDL_Joystick *joy) {
  memset(o, 0, sizeof(*o));
  o->rumble = (Rumble){.level = {0.75f, 0.75f, 0.5f, 0.5f}, .duration = 1.0f};
  o->light.hsv = (Vector3){240, 1, 1};
  o->player_leds.player = SDL_GetJoystickPlayerIndex(joy);
  joystick_bt_address(joy, o->address);
}

static float rumble_envelope(const Rumble *r, RumbleMotor m, float t) {
  bool second = m == RUMBLE_WEAK || m == RUMBLE_RIGHT_TRIGGER;
  float beat = fmodf(t, RUMBLE_HEARTBEAT_PERIOD);
  switch (r->pattern) {
    case RUMBLE_PULSE: return fmodf(t, RUMBLE_PULSE_PERIOD) < RUMBLE_PULSE_PERIOD / 2;
    case RUMBLE_WAVE: return 0.5f - 0.5f * cosf(2 * PI * t / RUMBLE_WAVE_PERIOD);
    case RUMBLE_RAMP: return fminf(fmodf(t, r->duration) / r->duration, 1);
    case RUMBLE_HEARTBEAT: return beat < RUMBLE_BEAT_LENGTH || (beat >= 2 * RUMBLE_BEAT_LENGTH && beat < 3 * RUMBLE_BEAT_LENGTH);
    case RUMBLE_ALTERNATE: return (fmodf(t, RUMBLE_ALTERNATE_PERIOD) < RUMBLE_ALTERNATE_PERIOD / 2) != second;
    default: return 1;
  }
}

static Uint16 rumble_u16(float level) {
  return (Uint16)lroundf(fminf(fmaxf(level, 0), 1) * 0xFFFF);
}

static bool rumble_send(SDL_Joystick *joy, const float out[RUMBLE_MOTOR_COUNT], bool triggers, Uint32 ms) {
  bool ok = SDL_RumbleJoystick(joy, rumble_u16(out[RUMBLE_STRONG]), rumble_u16(out[RUMBLE_WEAK]), ms);
  if (triggers) ok = SDL_RumbleJoystickTriggers(joy, rumble_u16(out[RUMBLE_LEFT_TRIGGER]), rumble_u16(out[RUMBLE_RIGHT_TRIGGER]), ms) && ok;
  return ok;
}

static void rumble_stop(Rumble *r, SDL_Joystick *joy, bool triggers) {
  if (!r->playing) return;
  r->playing = false;
  memset(r->output, 0, sizeof(r->output));
  rumble_send(joy, r->output, triggers, 0);
}

static void rumble_start(Rumble *r, double now) {
  r->playing = true;
  r->started = now;
}

static float rumble_progress(const Rumble *r, double now) {
  return r->loop ? 1 : fminf((float)(now - r->started) / r->duration, 1);
}

static bool rumble_update(Rumble *r, SDL_Joystick *joy, bool triggers, double now) {
  if (!r->playing) return true;
  float t = (float)(now - r->started);
  if (!r->loop && t >= r->duration) {
    rumble_stop(r, joy, triggers);
    return true;
  }
  for (int m = 0; m < RUMBLE_MOTOR_COUNT; m++) {
    r->output[m] = roundf(r->level[m] * rumble_envelope(r, m, t) * RUMBLE_STEPS) / RUMBLE_STEPS;
  }
  if (rumble_send(joy, r->output, triggers, RUMBLE_REFRESH_MS)) return true;
  r->playing = false;
  memset(r->output, 0, sizeof(r->output));
  return false;
}

static void light_set_hsv(LightBar *l, Vector3 hsv) {
  l->hsv = hsv;
  l->color = ColorFromHSV(hsv.x, hsv.y, hsv.z);
  l->set = true;
  l->dirty = true;
}

static void light_set_color(LightBar *l, Color c) {
  Vector3 hsv = ColorToHSV(c);
  if (hsv.z <= 0) hsv = (Vector3){l->hsv.x, l->hsv.y, 0};
  else if (hsv.y <= 0) hsv.x = l->hsv.x;
  light_set_hsv(l, hsv);
}

static bool light_update(LightBar *l, SDL_Joystick *joy, double now) {
  if (!l->dirty || now - l->last_sent < LIGHT_SEND_INTERVAL) return true;
  l->dirty = false;
  l->last_sent = now;
  return SDL_SetJoystickLED(joy, l->color.r, l->color.g, l->color.b);
}

static void player_leds_set(PlayerLeds *p, unsigned mask) {
  p->mask = mask & ((1u << PLAYER_LED_COUNT) - 1);
  p->set = true;
  p->dirty = true;
}

static void player_leds_set_level(PlayerLeds *p, PlayerLedLevel level) {
  p->level = level;
  p->level_set = true;
  p->dirty = true;
}

static void player_leds_set_fade(PlayerLeds *p, bool fade) {
  p->fade = fade;
  p->dirty = p->set;
}

static bool player_leds_update(PlayerLeds *p, SDL_Joystick *joy) {
  int player = SDL_GetJoystickPlayerIndex(joy);
  if (player != p->player && p->set) p->dirty = true;
  p->player = player;
  if (!p->dirty) return true;
  p->dirty = false;

  Uint8 effect[DS5_EFFECT_SIZE] = {0};
  if (p->set) {
    effect[DS5_VALID_FLAG1] = DS5_PLAYER_LEDS_ENABLE;
    effect[DS5_PLAYER_LEDS] = (Uint8)(p->mask | (p->fade ? 0 : DS5_PLAYER_LEDS_INSTANT));
  }
  if (p->level_set) {
    effect[DS5_VALID_FLAG2] = DS5_LED_BRIGHTNESS_ENABLE;
    effect[DS5_LED_BRIGHTNESS] = (Uint8)p->level;
  }
  return SDL_SendJoystickEffect(joy, effect, sizeof(effect));
}

typedef struct {
  SDL_Process *process;
  char address[BT_ADDRESS_SIZE];
} PowerOff;

static PowerOff power_offs[POWER_OFFS_MAX];

static bool power_off_start(const char *address) {
  PowerOff *slot = power_offs;
  while (slot < power_offs + POWER_OFFS_MAX && slot->process) slot++;
  if (slot == power_offs + POWER_OFFS_MAX) return SDL_SetError("Too many power-offs in progress");

  const char *args[] = {"bluetoothctl", "disconnect", address, NULL};
  SDL_PropertiesID props = SDL_CreateProperties();
  SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void *)args);
  SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDIN_NUMBER, SDL_PROCESS_STDIO_NULL);
  SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_NULL);
  SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDERR_NUMBER, SDL_PROCESS_STDIO_NULL);
  slot->process = SDL_CreateProcessWithProperties(props);
  SDL_DestroyProperties(props);
  snprintf(slot->address, sizeof(slot->address), "%s", address);
  return slot->process != NULL;
}

static bool power_off_finished(char address[BT_ADDRESS_SIZE], int *code) {
  for (PowerOff *p = power_offs; p < power_offs + POWER_OFFS_MAX; p++) {
    if (!p->process || !SDL_WaitProcess(p->process, false, code)) continue;
    SDL_DestroyProcess(p->process);
    p->process = NULL;
    memcpy(address, p->address, BT_ADDRESS_SIZE);
    return true;
  }
  return false;
}
