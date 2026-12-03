#pragma once

#include <stdio.h>
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_joystick.h>
#include <SDL3/SDL_properties.h>
#include "raylib.h"
#include "raygui.h"
#include "controller.h"
#include "pads.h"
#include "ui.h"

#define OUTPUT_BAR_HEIGHT 44
#define OUTPUT_PADDING 12
#define OUTPUT_GROUP_GAP 32
#define OUTPUT_BUTTON_WIDTH 100
#define OUTPUT_BUTTON_HEIGHT 30
#define LED_SWATCH_SIZE 22
#define RUMBLE_MS 600
#define OUTPUT_ERROR_SECONDS 3.0

static const Color LED_COLORS[] = {
  {0, 0, 0, 255}, {255, 0, 0, 255}, {255, 140, 0, 255}, {0, 255, 0, 255},
  {0, 160, 255, 255}, {0, 0, 255, 255}, {200, 0, 255, 255}, {255, 255, 255, 255},
};

static const Color PS_PLAYER_COLORS[] = {
  {0, 0, 255, 255}, {255, 0, 0, 255}, {0, 255, 0, 255}, {255, 0, 255, 255},
  {255, 128, 0, 255}, {0, 255, 255, 255}, {255, 255, 255, 255},
};

static const unsigned PS5_PLAYER_LIGHTS[] = {0x04, 0x0A, 0x15, 0x1B, 0x1F, 0x11, 0x0E};

typedef struct {
  char error[128];
  double error_until;
} OutputBar;

static bool pad_cap(const Pad *pad, const char *property) {
  return SDL_GetBooleanProperty(SDL_GetJoystickProperties(pad->joy), property, false);
}

static bool pad_has_led(const Pad *pad) {
  return pad_cap(pad, SDL_PROP_JOYSTICK_CAP_RGB_LED_BOOLEAN) || pad_cap(pad, SDL_PROP_JOYSTICK_CAP_MONO_LED_BOOLEAN);
}

static CtrlLights pad_lights(const Pad *pad) {
  CtrlLights lights = {0};
  if (!pad->gamepad) return lights;
  SDL_GamepadType type = SDL_GetRealGamepadType(pad->gamepad);
  bool playstation = type == SDL_GAMEPAD_TYPE_PS4 || type == SDL_GAMEPAD_TYPE_PS5;
  int player = SDL_GetJoystickPlayerIndex(pad->joy);

  if (pad->led >= 0) lights.bar = LED_COLORS[pad->led];
  else if (playstation && pad_cap(pad, SDL_PROP_JOYSTICK_CAP_RGB_LED_BOOLEAN)) lights.bar = PS_PLAYER_COLORS[player < 0 ? 0 : player % ARRAY_LEN(PS_PLAYER_COLORS)];

  bool player_leds = type == SDL_GAMEPAD_TYPE_PS5 && pad_cap(pad, SDL_PROP_JOYSTICK_CAP_PLAYER_LED_BOOLEAN);
  if (player_leds && player >= 0 && SDL_GetHintBoolean(SDL_HINT_JOYSTICK_HIDAPI_PS5_PLAYER_LED, true)) {
    lights.player = PS5_PLAYER_LIGHTS[player % ARRAY_LEN(PS5_PLAYER_LIGHTS)];
  }
  return lights;
}

static float output_bar_height(const Pad *pad) {
  bool any = pad_cap(pad, SDL_PROP_JOYSTICK_CAP_RUMBLE_BOOLEAN) || pad_cap(pad, SDL_PROP_JOYSTICK_CAP_TRIGGER_RUMBLE_BOOLEAN) || pad_has_led(pad);
  return any ? OUTPUT_BAR_HEIGHT : 0;
}

static int draw_button_pair(const char *label, const char *a, const char *b, float *x, float center_y, int size) {
  *x = draw_text_run(label, *x, center_y - size / 2.0f, size, COLOR_MUTED, OUTPUT_PADDING);
  Rectangle first = {*x, center_y - OUTPUT_BUTTON_HEIGHT / 2.0f, OUTPUT_BUTTON_WIDTH, OUTPUT_BUTTON_HEIGHT};
  Rectangle second = {first.x + OUTPUT_BUTTON_WIDTH + OUTPUT_PADDING / 2.0f, first.y, OUTPUT_BUTTON_WIDTH, OUTPUT_BUTTON_HEIGHT};
  *x = second.x + OUTPUT_BUTTON_WIDTH + OUTPUT_GROUP_GAP;
  if (GuiButton(first, a)) return 0;
  if (GuiButton(second, b)) return 1;
  return -1;
}

static int draw_led_swatches(const Pad *pad, float x, float center_y, int size) {
  x = draw_text_run("LED", x, center_y - size / 2.0f, size, COLOR_MUTED, OUTPUT_PADDING);
  int clicked = -1;
  for (int i = 0; i < ARRAY_LEN(LED_COLORS); i++) {
    Rectangle swatch = {x + i * (LED_SWATCH_SIZE + OUTPUT_PADDING / 2.0f), center_y - LED_SWATCH_SIZE / 2.0f, LED_SWATCH_SIZE, LED_SWATCH_SIZE};
    DrawRectangleRec(swatch, LED_COLORS[i]);
    DrawRectangleLinesEx(swatch, i == pad->led ? 2 : 1, i == pad->led ? COLOR_PRESS : COLOR_OUTLINE);
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(GetMousePosition(), swatch)) clicked = i;
  }
  return clicked;
}

static void output_bar_draw(OutputBar *ob, Pad *pad, Rectangle bounds) {
  int size = BODY_TEXT_SIZE;
  float center_y = bounds.y + bounds.height / 2;
  float x = bounds.x + OUTPUT_PADDING;
  bool ok = true;

  if (pad_cap(pad, SDL_PROP_JOYSTICK_CAP_RUMBLE_BOOLEAN)) {
    int motor = draw_button_pair("Rumble", "Low", "High", &x, center_y, size);
    if (motor >= 0) ok = SDL_RumbleJoystick(pad->joy, motor == 0 ? 0xFFFF : 0, motor == 1 ? 0xFFFF : 0, RUMBLE_MS);
  }
  if (pad_cap(pad, SDL_PROP_JOYSTICK_CAP_TRIGGER_RUMBLE_BOOLEAN)) {
    int trigger = draw_button_pair("Triggers", "Left", "Right", &x, center_y, size);
    if (trigger >= 0) ok = SDL_RumbleJoystickTriggers(pad->joy, trigger == 0 ? 0xFFFF : 0, trigger == 1 ? 0xFFFF : 0, RUMBLE_MS);
  }
  if (pad_has_led(pad)) {
    int color = draw_led_swatches(pad, x, center_y, size);
    if (color >= 0) {
      Color c = LED_COLORS[color];
      ok = SDL_SetJoystickLED(pad->joy, c.r, c.g, c.b);
      if (ok) pad->led = color;
    }
  }

  if (!ok) {
    snprintf(ob->error, sizeof(ob->error), "%s", SDL_GetError());
    ob->error_until = GetTime() + OUTPUT_ERROR_SECONDS;
  }
  if (GetTime() < ob->error_until) {
    draw_text_right(ob->error, bounds.x + bounds.width - OUTPUT_PADDING, center_y - size / 2.0f, size, COLOR_WARN);
  }
  draw_bottom_border(bounds);
}
