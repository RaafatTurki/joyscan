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

static void tab_strip_draw(Pads *ps, Rectangle bounds) {
  float tab_y = bounds.y + (bounds.height - TAB_HEIGHT) / 2.0f;
  float tabs_width = bounds.width - TAB_GAP * (ps->count + 1);
  float max_tab_width = fminf(TAB_MAX_WIDTH, tabs_width / ps->count);
  int max_text_width = (int)max_tab_width - TAB_TEXT_PADDING;

  float x = bounds.x + TAB_GAP;
  for (int i = 0; i < ps->count; i++) {
    char full[128];
    char buf[128];
    snprintf(full, sizeof(full), "%d %s", i + 1, SDL_GetJoystickName(ps->pad[i].joy));
    const char *label = fit_text(full, max_text_width, buf, sizeof(buf));

    float width = GuiGetTextWidth(label) + TAB_TEXT_PADDING;
    Rectangle tab = {x, tab_y, width, TAB_HEIGHT};

    bool selected = i == ps->current;
    GuiSetTooltip(label != full ? full : NULL);
    GuiToggle(tab, label, &selected);
    GuiSetTooltip(NULL);
    if (selected) ps->current = i;
    x += width + TAB_GAP;
  }

  draw_bottom_border(bounds);
}
