#pragma once

#include <stdio.h>
#include <string.h>
#include <SDL3/SDL_joystick.h>
#include "raylib.h"
#include "raygui.h"
#include "pads.h"
#include "ui.h"

#define TAB_STRIP_HEIGHT 44
#define TAB_HEIGHT 32
#define TAB_GAP 6
#define TAB_MAX_WIDTH 420
#define TAB_TEXT_PADDING 16
#define TAB_DOT_SPACE 18
#define TAB_DOT_RADIUS 4
#define FOLLOW_TOGGLE_WIDTH 110
#define ACTIVITY_FADE_SECONDS 0.8

static float tab_strip_height(const Pads *ps) {
  return ps->count > 1 ? TAB_STRIP_HEIGHT : 0;
}

static const char *fit_text(const char *text, int max_width, char *buf, int size) {
  if (GuiGetTextWidth(text) <= max_width) return text;
  for (int len = (int)strlen(text) - 1; len > 0; len--) {
    snprintf(buf, size, "%.*s...", len, text);
    if (GuiGetTextWidth(buf) <= max_width) return buf;
  }
  return "...";
}

static void draw_activity_dot(Rectangle tab, double since_activity) {
  float alpha = 1.0f - (float)(since_activity / ACTIVITY_FADE_SECONDS);
  if (alpha <= 0) return;
  Vector2 center = {tab.x + tab.width - TAB_DOT_SPACE / 2.0f, tab.y + tab.height / 2.0f};
  DrawCircleV(center, TAB_DOT_RADIUS, Fade(COLOR_PRESS, alpha));
}

static void tab_strip_draw(Pads *ps, Rectangle bounds) {
  float tab_y = bounds.y + (bounds.height - TAB_HEIGHT) / 2.0f;

  Rectangle follow_bounds = {bounds.x + bounds.width - TAB_GAP - FOLLOW_TOGGLE_WIDTH, tab_y, FOLLOW_TOGGLE_WIDTH, TAB_HEIGHT};
  GuiToggle(follow_bounds, "Follow", &ps->follow);

  float tabs_width = follow_bounds.x - bounds.x - TAB_GAP * (ps->count + 1);
  float max_tab_width = fmaxf(fminf(TAB_MAX_WIDTH, tabs_width / ps->count), 0);
  int max_text_width = (int)max_tab_width - 2 * TAB_DOT_SPACE - TAB_TEXT_PADDING;

  float x = bounds.x + TAB_GAP;
  for (int i = 0; i < ps->count; i++) {
    char full[128];
    char buf[128];
    snprintf(full, sizeof(full), "%d %s", i + 1, SDL_GetJoystickName(ps->pad[i].joy));
    const char *label = fit_text(full, max_text_width, buf, sizeof(buf));

    float width = fminf(GuiGetTextWidth(label) + 2 * TAB_DOT_SPACE + TAB_TEXT_PADDING, max_tab_width);
    Rectangle tab = {x, tab_y, width, TAB_HEIGHT};

    bool selected = i == ps->current;
    GuiSetTooltip(label != full ? full : NULL);
    GuiToggle(tab, label, &selected);
    GuiSetTooltip(NULL);
    if (selected) ps->current = i;

    if (i != ps->current) draw_activity_dot(tab, GetTime() - ps->pad[i].last_activity);
    x += width + TAB_GAP;
  }

  draw_bottom_border(bounds);
}
