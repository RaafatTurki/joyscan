#pragma once

#include "raylib.h"
#include "input.h"
#include "pads.h"
#include "ui.h"

#define STICK_PANEL_WIDTH 200
#define STICK_PANEL_HEIGHT 330
#define STICK_PLOT_SIZE 180
#define STICK_DOT_RADIUS 6
#define STICK_GAP 8
#define TRIGGER_BAR_HEIGHT 12

static void draw_stick_plot(Rectangle plot, Vector2 pos, bool thumb_down, float scale) {
  Vector2 center = {plot.x + plot.width / 2, plot.y + plot.height / 2};
  float radius = plot.width / 2;

  DrawRectangleLinesEx(plot, 1, COLOR_OUTLINE);
  DrawLineV((Vector2){plot.x, center.y}, (Vector2){plot.x + plot.width, center.y}, Fade(COLOR_OUTLINE, 0.6f));
  DrawLineV((Vector2){center.x, plot.y}, (Vector2){center.x, plot.y + plot.height}, Fade(COLOR_OUTLINE, 0.6f));
  DrawCircleLinesV(center, radius, COLOR_OUTLINE);

  Vector2 dot = {center.x + pos.x * radius, center.y + pos.y * radius};
  float dot_radius = STICK_DOT_RADIUS * scale;
  DrawLineEx(center, dot, 1, Fade(COLOR_PRESS, 0.4f));
  DrawCircleV(dot, dot_radius, thumb_down ? COLOR_PRESS : COLOR_BG);
  DrawCircleLinesV(dot, dot_radius, COLOR_PRESS);
}

static void draw_trigger_meter(const char *name, float value, Rectangle row, int size, float scale) {
  float label_width = (float)MeasureText(name, size) + STICK_GAP * scale;
  float value_width = (float)MeasureText("0.000", size) + STICK_GAP * scale;

  draw_label_value(name, "%.3f", value, row.x, row.x + row.width, row.y, size);

  float bar_height = TRIGGER_BAR_HEIGHT * scale;
  Rectangle bar = {row.x + label_width, row.y + (size - bar_height) / 2, row.width - label_width - value_width, bar_height};
  DrawRectangleRec((Rectangle){bar.x, bar.y, bar.width * value, bar.height}, COLOR_PRESS);
  DrawRectangleLinesEx(bar, 1, COLOR_OUTLINE);
}

static void stick_panel_draw(const Pad *pad, int stick, Rectangle bounds) {
  SDL_Gamepad *g = pad->gamepad;
  const Stick *s = &STICKS[stick];
  float scale = bounds.width / STICK_PANEL_WIDTH;
  int text_size = (int)(TEXT_SIZE * scale);
  float gap = STICK_GAP * scale;
  Vector2 pos = gamepad_stick(g, s);

  float y = bounds.y;
  draw_text_centered(s->name, bounds, y, text_size, COLOR_TEXT);
  y += text_size + gap;

  float plot_size = STICK_PLOT_SIZE * scale;
  Rectangle plot = {bounds.x + (bounds.width - plot_size) / 2, y, plot_size, plot_size};
  draw_stick_plot(plot, pos, SDL_GetGamepadButton(g, s->thumb), scale);
  y += plot_size + gap;

  float mid = plot.x + plot.width / 2;
  draw_label_value("X", "%+.3f", pos.x, plot.x, mid - gap, y, text_size);
  draw_label_value("Y", "%+.3f", pos.y, mid + gap, plot.x + plot.width, y, text_size);
  y += text_size + gap * 1.5f;

  Rectangle trigger_row = {plot.x, y, plot.width, (float)text_size};
  draw_trigger_meter(s->trigger_name, gamepad_trigger(g, s), trigger_row, text_size, scale);
}
