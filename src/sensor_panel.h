#pragma once

#include <stdio.h>
#include <SDL3/SDL_gamepad.h>
#include "raylib.h"
#include "ui.h"

#define SENSOR_PANEL_HEIGHT 190
#define SENSOR_PANEL_GAP 48

#define TOUCHPAD_ASPECT (1920.0f / 1080.0f)
#define TOUCHPAD_MAX_WIDTH 260
#define TOUCHPAD_ROUNDNESS 0.25f
#define TOUCHPAD_DOT_RADIUS 9
#define TOUCHPADS_SHOWN 2
#define TOUCHPAD_GAP 12
#define TOUCHPAD_LABEL_LINES 2
#define TOUCHPAD_LABEL_HEIGHT 36
#define TOUCHPAD_LABEL_TEXT_SIZE 14

#define MOTION_WIDTH 340
#define MOTION_BLOCK_GAP 12
#define MOTION_LABEL_WIDTH 24
#define GYRO_RANGE 500.0f
#define ACCEL_RANGE 2.0f

static bool gamepad_has_touchpad(SDL_Gamepad *g) {
  return g && SDL_GetNumGamepadTouchpads(g) > 0;
}

static bool gamepad_has_motion(SDL_Gamepad *g) {
  return g && (SDL_GamepadHasSensor(g, SDL_SENSOR_GYRO) || SDL_GamepadHasSensor(g, SDL_SENSOR_ACCEL));
}

static void draw_touchpad(SDL_Gamepad *g, Rectangle box, Rectangle labels) {
  int touchpads = SDL_min(SDL_GetNumGamepadTouchpads(g), TOUCHPADS_SHOWN);
  bool clicked = SDL_GetGamepadButton(g, SDL_GAMEPAD_BUTTON_TOUCHPAD);
  float width = (box.width - (touchpads - 1) * TOUCHPAD_GAP) / touchpads;
  int line = 0;

  for (int t = 0; t < touchpads; t++) {
    Rectangle pad = {box.x + t * (width + TOUCHPAD_GAP), box.y, width, box.height};
    DrawRectangleRounded(pad, TOUCHPAD_ROUNDNESS, 12, COLOR_BG);
    DrawRectangleRoundedLinesEx(pad, TOUCHPAD_ROUNDNESS, 12, 2, clicked ? COLOR_PRESS : COLOR_OUTLINE);

    int fingers = SDL_GetNumGamepadTouchpadFingers(g, t);
    for (int i = 0; i < fingers; i++) {
      bool down = false;
      float x, y;
      SDL_GetGamepadTouchpadFinger(g, t, i, &down, &x, &y, NULL);
      if (down) {
        Vector2 dot = {pad.x + x * pad.width, pad.y + y * pad.height};
        DrawCircleV(dot, TOUCHPAD_DOT_RADIUS, COLOR_PRESS);
        DrawCircleLinesV(dot, TOUCHPAD_DOT_RADIUS, COLOR_OUTLINE);
      }
      if (line == TOUCHPAD_LABEL_LINES) continue;

      char name[16];
      if (touchpads > 1) snprintf(name, sizeof(name), "%c%d", t == 0 ? 'L' : 'R', i + 1);
      else snprintf(name, sizeof(name), "P%d", i + 1);
      char text[64];
      if (down) snprintf(text, sizeof(text), "%s  x:%.2f y:%.2f", name, x, y);
      else snprintf(text, sizeof(text), "%s  --", name);
      draw_text_centered(text, labels, labels.y + line * (TOUCHPAD_LABEL_TEXT_SIZE + 2), TOUCHPAD_LABEL_TEXT_SIZE, COLOR_TEXT);
      line++;
    }
  }
}

static float draw_sensor_block(SDL_Gamepad *g, SDL_SensorType type, const char *title, float scale, float range, const char *fmt, Rectangle bounds, float y) {
  static const char *AXES[] = {"X", "Y", "Z"};
  float v[3];
  if (!SDL_GamepadHasSensor(g, type) || !SDL_GetGamepadSensorData(g, type, v, 3)) return y;

  DrawText(title, (int)bounds.x, (int)y, BAR_ROW_TEXT_SIZE, COLOR_MUTED);
  y += BAR_ROW_HEIGHT;
  for (int i = 0; i < 3; i++) y = draw_bar_row(AXES[i], v[i] * scale, range, fmt, bounds, y, MOTION_LABEL_WIDTH);
  return y + MOTION_BLOCK_GAP;
}

static void sensor_panel_draw(SDL_Gamepad *g, Rectangle touchpad, Rectangle touchpad_labels, Rectangle motion) {
  if (touchpad.width > 0) draw_touchpad(g, touchpad, touchpad_labels);
  if (motion.width > 0) {
    float y = draw_sensor_block(g, SDL_SENSOR_GYRO, "Gyro (deg/s)", RAD2DEG, GYRO_RANGE, "%+.1f", motion, motion.y);
    draw_sensor_block(g, SDL_SENSOR_ACCEL, "Accel (g)", 1 / SDL_STANDARD_GRAVITY, ACCEL_RANGE, "%+.3f", motion, y);
  }
}
