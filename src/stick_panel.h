#pragma once

#include <math.h>
#include <stdio.h>
#include "raylib.h"
#include "diagnostics.h"
#include "input.h"
#include "pads.h"
#include "stick_trace.h"
#include "ui.h"

#define STICK_PANEL_WIDTH 200
#define STICK_PANEL_HEIGHT 320
#define STICK_PLOT_SIZE 180
#define STICK_DOT_RADIUS 6
#define STICK_GAP 8
#define STICK_VALUE_TEXT_SIZE 18
#define STICK_SMALL_TEXT_SIZE 15
#define TRIGGER_BAR_HEIGHT 12

static Vector2 stick_trace_point(Vector2 center, float radius, const float *trace, int bin) {
  float angle = stick_trace_bin_angle(bin);
  return (Vector2){center.x + cosf(angle) * trace[bin] * radius, center.y + sinf(angle) * trace[bin] * radius};
}

static void draw_stick_plot(Rectangle plot, Vector2 pos, bool thumb_down, const float *trace, float deadzone, float scale) {
  Vector2 center = {plot.x + plot.width / 2, plot.y + plot.height / 2};
  float radius = plot.width / 2;

  DrawRectangleLinesEx(plot, 1, COLOR_OUTLINE);
  DrawLineV((Vector2){plot.x, center.y}, (Vector2){plot.x + plot.width, center.y}, Fade(COLOR_OUTLINE, 0.6f));
  DrawLineV((Vector2){center.x, plot.y}, (Vector2){center.x, plot.y + plot.height}, Fade(COLOR_OUTLINE, 0.6f));
  DrawCircleLinesV(center, radius, COLOR_OUTLINE);
  if (deadzone > 0) DrawCircleLinesV(center, deadzone * radius, COLOR_MUTED);

  for (int i = 0; i < STICK_TRACE_BINS; i++) {
    int next = (i + 1) % STICK_TRACE_BINS;
    if (trace[i] <= 0 || trace[next] <= 0) continue;
    DrawLineEx(stick_trace_point(center, radius, trace, i), stick_trace_point(center, radius, trace, next), 2, Fade(COLOR_PRESS, 0.5f));
  }

  Vector2 dot = {center.x + pos.x * radius, center.y + pos.y * radius};
  float dot_radius = STICK_DOT_RADIUS * scale;
  DrawLineEx(center, dot, 1, Fade(COLOR_PRESS, 0.4f));
  DrawCircleV(dot, dot_radius, thumb_down ? COLOR_PRESS : COLOR_BG);
  DrawCircleLinesV(dot, dot_radius, COLOR_PRESS);
}

static void draw_trigger_meter(const char *name, float value, const AxisRange *travel, Rectangle row, int size, float scale) {
  float label_width = (float)measure_text(name, size) + STICK_GAP * scale;
  float value_width = (float)measure_text("0.000", size) + STICK_GAP * scale;

  draw_label_value(name, "%.3f", value, row.x, row.x + row.width, row.y, size);

  float bar_height = TRIGGER_BAR_HEIGHT * scale;
  Rectangle bar = {row.x + label_width, row.y + (size - bar_height) / 2, row.width - label_width - value_width, bar_height};
  DrawRectangleRec((Rectangle){bar.x, bar.y, bar.width * value, bar.height}, COLOR_PRESS);
  DrawRectangleLinesEx(bar, 1, COLOR_OUTLINE);
  if (axis_range_seen(travel)) {
    draw_bar_tick(bar, travel->min);
    draw_bar_tick(bar, travel->max);
  }
}

static float draw_note(const char *text, Rectangle bounds, float y, int size, Color color, float gap) {
  draw_text_centered(text, bounds, y, size, color);
  return y + size + gap;
}

static void stick_panel_draw(const Pad *pad, int stick, Rectangle bounds) {
  SDL_Gamepad *g = pad->gamepad;
  const Stick *s = &STICKS[stick];
  const float *trace = pad->diag.trace[stick];
  const StickRest *rest = &pad->diag.rest[stick];
  const AxisRange *travel = &pad->diag.axes[s->trigger];
  float scale = bounds.width / STICK_PANEL_WIDTH;
  int title_size = BAR_ROW_TEXT_SIZE;
  int value_size = text_size(STICK_VALUE_TEXT_SIZE * scale);
  int small_size = text_size(STICK_SMALL_TEXT_SIZE * scale);
  float gap = STICK_GAP * scale;
  Vector2 pos = gamepad_stick(g, s);

  float plot_size = STICK_PLOT_SIZE * scale;
  float plot_x = bounds.x + (bounds.width - plot_size) / 2;
  char info[48];

  float y = bounds.y;
  Rectangle trigger_row = {plot_x, y, plot_size, (float)value_size};
  draw_trigger_meter(s->trigger_name, gamepad_trigger(g, s), travel, trigger_row, value_size, scale);
  y += value_size + gap / 2;

  if (axis_range_seen(travel)) snprintf(info, sizeof(info), "travel %.3f - %.3f", travel->min, travel->max);
  else snprintf(info, sizeof(info), "pull to measure travel");
  y = draw_note(info, bounds, y, small_size, COLOR_MUTED, gap * 1.5f);

  draw_text_centered(s->name, bounds, y, title_size, COLOR_MUTED);
  y += title_size + gap;

  Rectangle plot = {plot_x, y, plot_size, plot_size};
  float deadzone = rest->rested ? stick_rest_deadzone(rest) : 0;
  draw_stick_plot(plot, pos, SDL_GetGamepadButton(g, s->thumb), trace, deadzone, scale);
  y += plot_size + gap;

  float mid = plot.x + plot.width / 2;
  draw_label_pair("X", "%+.3f", pos.x, (plot.x + mid) / 2, y, value_size);
  draw_label_pair("Y", "%+.3f", pos.y, (mid + plot.x + plot.width) / 2, y, value_size);
  y += value_size + gap / 2;

  float error = stick_trace_circularity_error(trace);
  if (error < 0) snprintf(info, sizeof(info), "rotate stick to trace range");
  else snprintf(info, sizeof(info), "circularity error %.1f%%", error * 100);
  y = draw_note(info, bounds, y, small_size, COLOR_MUTED, gap / 2);

  Color drift_color = COLOR_MUTED;
  if (!rest->rested) {
    snprintf(info, sizeof(info), "let go to measure drift");
  } else {
    float drift = stick_rest_drift(rest);
    snprintf(info, sizeof(info), "drift %.3f  deadzone %.2f", drift, deadzone);
    if (drift > DRIFT_WARN) drift_color = COLOR_WARN;
  }
  draw_note(info, bounds, y, small_size, drift_color, 0);
}
