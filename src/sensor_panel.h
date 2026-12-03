#pragma once

#include <math.h>
#include <stdio.h>
#include <SDL3/SDL_gamepad.h>
#include "raylib.h"
#include "ui.h"

#define SENSOR_PANEL_HEIGHT 200
#define SENSOR_PANEL_GAP 48

#define TOUCHPADS_SHOWN 2

#define TOUCHPAD_LABEL "Touchpad"
#define TOUCHPAD_LABEL_GAP 16
#define FINGER_NAME_WIDTH 30
#define FINGER_LABEL_GAP 6
#define FINGER_PAIR_GAP 16
#define FINGER_COLUMN_GAP 24
#define FINGER_DOT_RING 2
#define FINGER_DOT_TEXT_SCALE 1.1f

#define MOTION_WIDTH 340
#define MOTION_BLOCK_GAP 12
#define MOTION_BLOCK_HEIGHT (4 * BAR_ROW_HEIGHT)
#define MOTION_LABEL_WIDTH 24
#define MOTION_VALUE_GAP 10
#define GYRO_RANGE 500.0f
#define ACCEL_RANGE 2.0f

static bool gamepad_has_touchpad(SDL_Gamepad *g) {
  return g && SDL_GetNumGamepadTouchpads(g) > 0;
}

static bool gamepad_has_motion(SDL_Gamepad *g) {
  return g && (SDL_GamepadHasSensor(g, SDL_SENSOR_GYRO) || SDL_GamepadHasSensor(g, SDL_SENSOR_ACCEL));
}

static int touchpads_shown(SDL_Gamepad *g) {
  return SDL_min(SDL_GetNumGamepadTouchpads(g), TOUCHPADS_SHOWN);
}

static int touchpad_fingers(SDL_Gamepad *g) {
  int fingers = 0;
  for (int t = 0; t < touchpads_shown(g); t++) fingers += SDL_GetNumGamepadTouchpadFingers(g, t);
  return fingers;
}

static float finger_row_width(void) {
  float pair = measure_text("x", BAR_ROW_TEXT_SIZE) + FINGER_LABEL_GAP + measure_text("0.00", BAR_ROW_TEXT_SIZE);
  return FINGER_NAME_WIDTH + 2 * pair + FINGER_PAIR_GAP;
}

static float touchpad_label_width(void) {
  return measure_text(TOUCHPAD_LABEL, BAR_ROW_TEXT_SIZE) + TOUCHPAD_LABEL_GAP;
}

static int fingers_per_line(SDL_Gamepad *g, float max_width) {
  int fit = (int)floorf((max_width - touchpad_label_width() + FINGER_COLUMN_GAP) / (finger_row_width() + FINGER_COLUMN_GAP) + 0.001f);
  return SDL_clamp(fit, 1, SDL_max(touchpad_fingers(g), 1));
}

static Vector2 touchpad_readout_size(SDL_Gamepad *g, float max_width) {
  int per_line = fingers_per_line(g, max_width);
  int lines = SDL_max(1, (touchpad_fingers(g) + per_line - 1) / per_line);
  float width = touchpad_label_width() + per_line * finger_row_width() + (per_line - 1) * FINGER_COLUMN_GAP;
  return (Vector2){width, lines * BAR_ROW_HEIGHT};
}

static void finger_name(char *name, size_t size, int touchpads, int t, int i) {
  if (touchpads > 1) snprintf(name, size, "%c%d", t == 0 ? 'L' : 'R', i + 1);
  else snprintf(name, size, "%d", i + 1);
}

static void draw_finger_row(const char *name, bool down, float x, float y, float fx, float fy) {
  int size = BAR_ROW_TEXT_SIZE;
  draw_text(name, x, y, size, down ? COLOR_TEXT : COLOR_MUTED);
  x += FINGER_NAME_WIDTH;
  if (!down) {
    draw_text("--", x, y, size, COLOR_MUTED);
    return;
  }
  char text[16];
  snprintf(text, sizeof(text), "%.2f", fx);
  x = draw_text_run("x", x, y, size, COLOR_MUTED, FINGER_LABEL_GAP);
  x = draw_text_run(text, x, y, size, COLOR_TEXT, FINGER_PAIR_GAP);
  snprintf(text, sizeof(text), "%.2f", fy);
  x = draw_text_run("y", x, y, size, COLOR_MUTED, FINGER_LABEL_GAP);
  draw_text(text, x, y, size, COLOR_TEXT);
}

static void draw_finger_dot(const char *name, Vector2 dot, float radius) {
  DrawCircleV(dot, radius, COLOR_BG);
  DrawCircleV(dot, radius - FINGER_DOT_RING, COLOR_PRESS);
  int size = (int)roundf(radius * FINGER_DOT_TEXT_SCALE);
  Rectangle area = {dot.x - radius, dot.y, 2 * radius, 0};
  draw_text_centered(name, area, dot.y - size / 2.0f, size, COLOR_BG);
}

static void draw_touchpad(SDL_Gamepad *g, Rectangle box) {
  int touchpads = touchpads_shown(g);
  int per_line = fingers_per_line(g, box.width);
  float left = box.x + touchpad_label_width();
  int k = 0;
  draw_text(TOUCHPAD_LABEL, box.x, box.y, BAR_ROW_TEXT_SIZE, COLOR_MUTED);

  for (int t = 0; t < touchpads; t++) {
    for (int i = 0; i < SDL_GetNumGamepadTouchpadFingers(g, t); i++, k++) {
      bool down = false;
      float x = 0, y = 0;
      SDL_GetGamepadTouchpadFinger(g, t, i, &down, &x, &y, NULL);
      char name[16];
      finger_name(name, sizeof(name), touchpads, t, i);
      float row_x = left + (k % per_line) * (finger_row_width() + FINGER_COLUMN_GAP);
      draw_finger_row(name, down, row_x, box.y + (k / per_line) * BAR_ROW_HEIGHT, x, y);
    }
  }
}

static float draw_motion_row(const char *label, float value, float range, const char *fmt, Rectangle bounds, float y) {
  char text[16];
  snprintf(text, sizeof(text), fmt, value);
  Rectangle bar = {bounds.x + BAR_VALUE_WIDTH, y + (BAR_ROW_TEXT_SIZE - BAR_HEIGHT) / 2.0f, bounds.width - BAR_VALUE_WIDTH - MOTION_LABEL_WIDTH, BAR_HEIGHT};
  draw_text_right(text, bar.x - MOTION_VALUE_GAP, y, BAR_ROW_TEXT_SIZE, COLOR_TEXT);
  draw_center_bar(bar, value, range);
  draw_text_right(label, bounds.x + bounds.width, y, BAR_ROW_TEXT_SIZE, COLOR_MUTED);
  return y + BAR_ROW_HEIGHT;
}

static float draw_sensor_block(SDL_Gamepad *g, SDL_SensorType type, const char *title, float scale, float range, const char *fmt, Rectangle bounds, float y) {
  static const char *AXES[] = {"X", "Y", "Z"};
  float v[3];
  if (!SDL_GamepadHasSensor(g, type) || !SDL_GetGamepadSensorData(g, type, v, 3)) return y;

  draw_text(title, bounds.x, y, BAR_ROW_TEXT_SIZE, COLOR_MUTED);
  y += BAR_ROW_HEIGHT;
  for (int i = 0; i < 3; i++) y = draw_motion_row(AXES[i], v[i] * scale, range, fmt, bounds, y);
  return y + MOTION_BLOCK_GAP;
}

static void sensor_panel_draw(SDL_Gamepad *g, Rectangle touchpad, Rectangle gyro, Rectangle accel) {
  if (touchpad.width > 0) draw_touchpad(g, touchpad);
  if (gyro.width > 0) draw_sensor_block(g, SDL_SENSOR_GYRO, "Gyro (deg/s)", RAD2DEG, GYRO_RANGE, "%+.1f", gyro, gyro.y);
  if (accel.width > 0) draw_sensor_block(g, SDL_SENSOR_ACCEL, "Accel (g)", 1 / SDL_STANDARD_GRAVITY, ACCEL_RANGE, "%+.3f", accel, accel.y);
}
