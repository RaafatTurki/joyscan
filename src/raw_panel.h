#pragma once

#include <stdio.h>
#include <SDL3/SDL_joystick.h>
#include "raylib.h"
#include "diagnostics.h"
#include "input.h"
#include "pads.h"
#include "ui.h"

#define RAW_MAX_WIDTH 1080
#define RAW_SECTION_GAP 24
#define RAW_COLUMN_GAP 40
#define RAW_AXIS_WIDTH 320
#define RAW_AXIS_LABEL_WIDTH 40
#define RAW_CELL_SIZE 40
#define RAW_CELL_GAP 8
#define RAW_HAT_SIZE 54
#define RAW_SCROLL_STEP 60
#define RAW_SCROLLBAR_GAP 8
#define RAW_SCROLLBAR_WIDTH 4

static float raw_scroll;

static float draw_raw_title(const char *title, int count, Rectangle bounds, float y) {
  char text[32];
  snprintf(text, sizeof(text), "%s (%d)", title, count);
  DrawText(text, (int)bounds.x, (int)y, BAR_ROW_TEXT_SIZE, COLOR_MUTED);
  return y + BAR_ROW_HEIGHT + RAW_CELL_GAP;
}

static Rectangle raw_grid_cell(Rectangle bounds, float y, int i, float size, float gap) {
  int per_row = SDL_max((int)((bounds.width + gap) / (size + gap)), 1);
  return (Rectangle){bounds.x + (i % per_row) * (size + gap), y + (i / per_row) * (size + gap), size, size};
}

static const ButtonLog *raw_button_log(const Diag *d, int button) {
  return button < RAW_BUTTONS_MAX ? &d->raw_buttons[button] : NULL;
}

static float draw_raw_axes(SDL_Joystick *j, const Diag *d, int count, Rectangle bounds, float y) {
  y = draw_raw_title("Axes", count, bounds, y);
  int columns = SDL_clamp((int)((bounds.width + RAW_COLUMN_GAP) / (RAW_AXIS_WIDTH + RAW_COLUMN_GAP)), 1, count);
  int rows = (count + columns - 1) / columns;
  for (int i = 0; i < count; i++) {
    char label[12];
    snprintf(label, sizeof(label), "%d", i);
    Rectangle column = {bounds.x + (i / rows) * (RAW_AXIS_WIDTH + RAW_COLUMN_GAP), 0, RAW_AXIS_WIDTH, 0};
    float row_y = y + (i % rows) * BAR_ROW_HEIGHT;
    draw_bar_row(label, axis_fraction(SDL_GetJoystickAxis(j, i)), 1, "%+.3f", column, row_y, RAW_AXIS_LABEL_WIDTH);
    if (i < RAW_AXES_MAX && axis_range_seen(&d->raw_axes[i])) {
      Rectangle bar = bar_row_bar(column, row_y, RAW_AXIS_LABEL_WIDTH);
      draw_bar_tick(bar, (d->raw_axes[i].min + 1) / 2);
      draw_bar_tick(bar, (d->raw_axes[i].max + 1) / 2);
    }
  }
  return y + rows * BAR_ROW_HEIGHT + RAW_SECTION_GAP;
}

static float draw_raw_buttons(SDL_Joystick *j, const Diag *d, int count, Rectangle bounds, float y) {
  y = draw_raw_title("Buttons", count, bounds, y);
  Rectangle cell = {0};
  for (int i = 0; i < count; i++) {
    cell = raw_grid_cell(bounds, y, i, RAW_CELL_SIZE, RAW_CELL_GAP);
    bool down = SDL_GetJoystickButton(j, i);
    const ButtonLog *log = raw_button_log(d, i);
    bool chatter = log && log->chatter > 0;
    if (down) DrawRectangleRec(cell, COLOR_PRESS);
    DrawRectangleLinesEx(cell, chatter ? 2 : 1, chatter ? COLOR_WARN : COLOR_OUTLINE);

    char label[12];
    snprintf(label, sizeof(label), "%d", i);
    draw_text_centered(label, cell, cell.y + (RAW_CELL_SIZE - BAR_ROW_TEXT_SIZE) / 2.0f, BAR_ROW_TEXT_SIZE, down ? COLOR_BG : COLOR_TEXT);
  }
  return cell.y + cell.height + RAW_SECTION_GAP;
}

static float draw_raw_hats(SDL_Joystick *j, int count, Rectangle bounds, float y) {
  static const Uint8 DIRECTIONS[] = {SDL_HAT_UP, SDL_HAT_RIGHT, SDL_HAT_DOWN, SDL_HAT_LEFT};
  static const Vector2 ARMS[] = {{1, 0}, {2, 1}, {1, 2}, {0, 1}};

  y = draw_raw_title("Hats", count, bounds, y);
  float third = RAW_HAT_SIZE / 3.0f;
  Rectangle cell = {0};
  for (int i = 0; i < count; i++) {
    cell = raw_grid_cell(bounds, y, i, RAW_HAT_SIZE, RAW_COLUMN_GAP);
    Uint8 hat = SDL_GetJoystickHat(j, i);
    for (int d = 0; d < ARRAY_LEN(DIRECTIONS); d++) {
      Rectangle arm = {cell.x + ARMS[d].x * third, cell.y + ARMS[d].y * third, third, third};
      if (hat & DIRECTIONS[d]) DrawRectangleRec(arm, COLOR_PRESS);
      DrawRectangleLinesEx(arm, 1, COLOR_OUTLINE);
    }
  }
  return cell.y + cell.height + RAW_SECTION_GAP;
}

static void draw_raw_scrollbar(Rectangle bounds, float scroll, float overflow) {
  float height = bounds.height * bounds.height / (bounds.height + overflow);
  float y = bounds.y + (bounds.height - height) * scroll / overflow;
  DrawRectangleRec((Rectangle){bounds.x + bounds.width + RAW_SCROLLBAR_GAP, y, RAW_SCROLLBAR_WIDTH, height}, COLOR_OUTLINE);
}

static void raw_panel_draw(const Pad *pad, Rectangle bounds) {
  SDL_Joystick *j = pad->joy;
  int axes = SDL_GetNumJoystickAxes(j);
  int buttons = SDL_GetNumJoystickButtons(j);
  int hats = SDL_GetNumJoystickHats(j);

  BeginScissorMode((int)bounds.x, (int)bounds.y, (int)bounds.width, (int)bounds.height);
  float top = bounds.y - raw_scroll;
  float y = top;
  if (axes > 0) y = draw_raw_axes(j, &pad->diag, axes, bounds, y);
  if (buttons > 0) y = draw_raw_buttons(j, &pad->diag, buttons, bounds, y);
  if (hats > 0) y = draw_raw_hats(j, hats, bounds, y);
  if (axes <= 0 && buttons <= 0 && hats <= 0) DrawText("The device reports no inputs", (int)bounds.x, (int)y, BAR_ROW_TEXT_SIZE, COLOR_MUTED);
  EndScissorMode();

  float overflow = fmaxf(y - RAW_SECTION_GAP - top - bounds.height, 0);
  raw_scroll = SDL_clamp(raw_scroll - GetMouseWheelMove() * RAW_SCROLL_STEP, 0, overflow);
  if (overflow > 0) draw_raw_scrollbar(bounds, raw_scroll, overflow);
}
