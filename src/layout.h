#pragma once

#include "raylib.h"
#include "controller.h"
#include "output_bar.h"
#include "pads.h"
#include "stick_panel.h"
#include "status_bar.h"
#include "tab_strip.h"

#define LAYOUT_PADDING 30
#define STICK_PANEL_MIN_SCALE 0.6f
#define STICK_PANEL_MIN_CTRL_WIDTH 250

#define FOOTER_TEXT_SIZE 10
#define FOOTER_MARGIN 10
#define FOOTER_LINES 2
#define FOOTER_HEIGHT (FOOTER_MARGIN + FOOTER_LINES * FOOTER_TEXT_SIZE)

#define LAYOUT_BOXES(X) \
  X(TAB_STRIP) X(STATUS_BAR) X(OUTPUT_BAR) X(STICK_LEFT) X(STICK_RIGHT) X(CONTROLLER)

typedef enum {
#define X(name) BOX_##name,
  LAYOUT_BOXES(X)
#undef X
  BOX_COUNT
} Box;

typedef struct {
  float tab_strip_height;
  float output_bar_height;
  float stick_scale;
} LayoutPlan;

typedef struct {
  Rectangle box[BOX_COUNT];
} Layout;

static LayoutPlan layout_plan(int w, int h, const Pads *ps) {
  const Pad *pad = &ps->pad[ps->current];
  LayoutPlan plan = {
    .tab_strip_height = tab_strip_height(ps),
    .output_bar_height = output_bar_height(pad),
  };

  float width = w - 2 * LAYOUT_PADDING;
  float height = h - plan.tab_strip_height - STATUS_BAR_HEIGHT - plan.output_bar_height - FOOTER_HEIGHT - 2 * LAYOUT_PADDING;

  float by_width = (width - STICK_PANEL_MIN_CTRL_WIDTH - 2 * LAYOUT_PADDING) / (2 * STICK_PANEL_WIDTH);
  float scale = fminf(1.0f, fminf(height / STICK_PANEL_HEIGHT, by_width));
  plan.stick_scale = scale < STICK_PANEL_MIN_SCALE ? 0 : scale;
  return plan;
}

static Rectangle cut_top(Rectangle *r, float height) {
  Rectangle top = {r->x, r->y, r->width, height};
  r->y += height;
  r->height -= height;
  return top;
}

static Rectangle center_in(Rectangle r, float w, float h) {
  return (Rectangle){r.x + (r.width - w) / 2, r.y + (r.height - h) / 2, w, h};
}

static Layout layout_compute(int w, int h, LayoutPlan plan) {
  Layout l = {0};
  Rectangle r = {0, 0, (float)w, (float)(h - FOOTER_HEIGHT)};
  l.box[BOX_TAB_STRIP] = cut_top(&r, plan.tab_strip_height);
  l.box[BOX_STATUS_BAR] = cut_top(&r, STATUS_BAR_HEIGHT);
  l.box[BOX_OUTPUT_BAR] = cut_top(&r, plan.output_bar_height);
  r = (Rectangle){r.x + LAYOUT_PADDING, r.y + LAYOUT_PADDING, r.width - 2 * LAYOUT_PADDING, r.height - 2 * LAYOUT_PADDING};

  float stick_width = STICK_PANEL_WIDTH * plan.stick_scale;
  float sticks_width = plan.stick_scale > 0 ? 2 * (stick_width + LAYOUT_PADDING) : 0;
  float ctrl_width = fminf(fminf(CTRL_SVG_WIDTH, r.width - sticks_width), r.height * CTRL_SVG_WIDTH / CTRL_SVG_HEIGHT);
  ctrl_width = fmaxf(ctrl_width, 0);
  Rectangle ctrl = center_in(r, ctrl_width, ctrl_width * CTRL_SVG_HEIGHT / CTRL_SVG_WIDTH);
  l.box[BOX_CONTROLLER] = ctrl;

  if (plan.stick_scale > 0) {
    Rectangle stick = center_in(r, stick_width, STICK_PANEL_HEIGHT * plan.stick_scale);
    stick.x = ctrl.x - LAYOUT_PADDING - stick_width;
    l.box[BOX_STICK_LEFT] = stick;
    stick.x = ctrl.x + ctrl.width + LAYOUT_PADDING;
    l.box[BOX_STICK_RIGHT] = stick;
  }
  return l;
}
