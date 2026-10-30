#pragma once

#include <math.h>
#include <SDL3/SDL_gamepad.h>
#include "raylib.h"

#define STICK_COUNT 2

typedef struct {
  const char *name;
  SDL_GamepadAxis axis_x;
  SDL_GamepadAxis axis_y;
  SDL_GamepadButton thumb;
  SDL_GamepadAxis trigger;
  const char *trigger_name;
} Stick;

static const Stick STICKS[STICK_COUNT] = {
  { "Left stick",  SDL_GAMEPAD_AXIS_LEFTX,  SDL_GAMEPAD_AXIS_LEFTY,  SDL_GAMEPAD_BUTTON_LEFT_STICK,  SDL_GAMEPAD_AXIS_LEFT_TRIGGER,  "L2" },
  { "Right stick", SDL_GAMEPAD_AXIS_RIGHTX, SDL_GAMEPAD_AXIS_RIGHTY, SDL_GAMEPAD_BUTTON_RIGHT_STICK, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, "R2" },
};

static float axis_fraction(Sint16 value) {
  return fmaxf(value / (float)SDL_JOYSTICK_AXIS_MAX, -1);
}

static Vector2 gamepad_stick(SDL_Gamepad *g, const Stick *s) {
  return (Vector2){axis_fraction(SDL_GetGamepadAxis(g, s->axis_x)), axis_fraction(SDL_GetGamepadAxis(g, s->axis_y))};
}

static float gamepad_trigger(SDL_Gamepad *g, const Stick *s) {
  return axis_fraction(SDL_GetGamepadAxis(g, s->trigger));
}
