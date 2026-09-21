#pragma once

#include <math.h>
#include <stdio.h>
#include "raylib.h"
#include "raygui.h"

#define ARRAY_LEN(a) (int)(sizeof(a) / sizeof((a)[0]))

#define COLOR_BG (Color){0, 0, 0, 255}
#define COLOR_OUTLINE (Color){78, 89, 111, 255}
#define COLOR_PRESS (Color){255, 255, 255, 255}
#define COLOR_TEXT (Color){255, 255, 255, 255}
#define COLOR_MUTED (Color){150, 160, 180, 255}
#define COLOR_WARN (Color){235, 87, 87, 255}

#define TEXT_SIZE 20
#define BAR_ROW_TEXT_SIZE 16

static void ui_apply_theme(void) {
  GuiSetStyle(DEFAULT, BORDER_COLOR_NORMAL, ColorToInt(COLOR_OUTLINE));
  GuiSetStyle(DEFAULT, BASE_COLOR_NORMAL, ColorToInt(COLOR_BG));
  GuiSetStyle(DEFAULT, TEXT_COLOR_NORMAL, ColorToInt(COLOR_TEXT));
  GuiSetStyle(DEFAULT, BORDER_COLOR_FOCUSED, ColorToInt(COLOR_PRESS));
  GuiSetStyle(DEFAULT, BASE_COLOR_FOCUSED, ColorToInt(COLOR_OUTLINE));
  GuiSetStyle(DEFAULT, TEXT_COLOR_FOCUSED, ColorToInt(COLOR_TEXT));
  GuiSetStyle(DEFAULT, BORDER_COLOR_PRESSED, ColorToInt(COLOR_PRESS));
  GuiSetStyle(DEFAULT, BASE_COLOR_PRESSED, ColorToInt(COLOR_PRESS));
  GuiSetStyle(DEFAULT, TEXT_COLOR_PRESSED, ColorToInt(COLOR_BG));
  GuiSetStyle(DEFAULT, LINE_COLOR, ColorToInt(COLOR_OUTLINE));
  GuiSetStyle(DEFAULT, BACKGROUND_COLOR, ColorToInt(COLOR_BG));

  GuiSetStyle(DEFAULT, TEXT_SIZE, TEXT_SIZE);
  GuiEnableTooltip();
}

static void draw_text_centered(const char *text, Rectangle bounds, float y, int size, Color color) {
  int width = MeasureText(text, size);
  DrawText(text, (int)(bounds.x + (bounds.width - width) / 2.0f), (int)y, size, color);
}

static void draw_text_right(const char *text, float right, float y, int size, Color color) {
  DrawText(text, (int)(right - MeasureText(text, size)), (int)y, size, color);
}

static float draw_text_run(const char *text, float x, float y, int size, Color color, float gap) {
  DrawText(text, (int)x, (int)y, size, color);
  return x + MeasureText(text, size) + gap;
}

static void draw_bottom_border(Rectangle r) {
  DrawLineEx((Vector2){r.x, r.y + r.height}, (Vector2){r.x + r.width, r.y + r.height}, 1, COLOR_OUTLINE);
}

static void draw_bar_tick(Rectangle bar, float fraction) {
  float x = bar.x + bar.width * fminf(fmaxf(fraction, 0), 1);
  DrawLineEx((Vector2){x, bar.y - 4}, (Vector2){x, bar.y + bar.height + 4}, 2, COLOR_MUTED);
}

static void draw_label_value(const char *label, const char *fmt, float value, float left, float right, float y, int size) {
  char text[16];
  snprintf(text, sizeof(text), fmt, value);
  DrawText(label, (int)left, (int)y, size, COLOR_MUTED);
  draw_text_right(text, right, y, size, COLOR_TEXT);
}
