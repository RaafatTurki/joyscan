#pragma once

#include "raylib.h"
#include "controller.h"
#include "output_bar.h"
#include "pads.h"
#include "raw_panel.h"
#include "sensor_panel.h"
#include "stick_panel.h"
#include "status_bar.h"
#include "tab_strip.h"

#define LAYOUT_PADDING 30
#define STICK_PANEL_MIN_SCALE 0.6f
#define STICK_PANEL_MIN_CTRL_WIDTH 250

#define FOOTER_TEXT_SIZE 14
#define FOOTER_MARGIN 10
#define FOOTER_LINES 2
#define FOOTER_HEIGHT (FOOTER_MARGIN + FOOTER_LINES * FOOTER_TEXT_SIZE)

#define LAYOUT_BOXES(X) \
  X(TAB_STRIP) X(STATUS_BAR) X(OUTPUT_BAR) X(STICK_LEFT) X(STICK_RIGHT) X(CONTROLLER) X(EXTRAS) \
  X(TOUCHPAD) X(MOTION) X(RAW)

typedef enum {
#define X(name) BOX_##name,
  LAYOUT_BOXES(X)
#undef X
  BOX_COUNT
} Box;

static const char *BOX_NAMES[BOX_COUNT] = {
#define X(name) #name,
  LAYOUT_BOXES(X)
#undef X
};

typedef struct {
  float tab_strip_height;
  float output_bar_height;
  bool raw;
  float stick_scale;
  bool extras;
  bool touchpad;
  bool motion;
  float touchpad_width;
  float sensor_height;
  Vector2 ctrl_size;
} LayoutPlan;

typedef struct {
  Rectangle box[BOX_COUNT];
} Layout;

static LayoutPlan layout_plan(int w, int h, const Pads *ps, bool raw_view) {
  const Pad *pad = &ps->pad[ps->current];
  LayoutPlan plan = {
    .tab_strip_height = tab_strip_height(ps),
    .output_bar_height = output_bar_height(pad),
    .raw = raw_view || !pad->gamepad,
  };
  if (plan.raw) return plan;
  plan.ctrl_size = controller_size(pad->gamepad);

  float width = w - 2 * LAYOUT_PADDING;
  float height = h - plan.tab_strip_height - STATUS_BAR_HEIGHT - plan.output_bar_height - FOOTER_HEIGHT - 2 * LAYOUT_PADDING;

  SDL_Gamepad *g = pad->gamepad;
  plan.extras = controller_has_extras(g);
  if (plan.extras) height -= EXTRAS_HEIGHT + LAYOUT_PADDING;

  bool has_touchpad = gamepad_has_touchpad(g);
  bool has_motion = gamepad_has_motion(g);
  float motion_width = has_motion && MOTION_WIDTH <= width ? SENSOR_PANEL_GAP + MOTION_WIDTH : 0;
  Vector2 readout = has_touchpad ? touchpad_readout_size(g, width - motion_width) : (Vector2){0};
  float touchpad_width = readout.x;
  float sensor_height = fmaxf(SENSOR_PANEL_HEIGHT, readout.y);
  if (height - sensor_height - LAYOUT_PADDING >= CTRL_MIN_HEIGHT) {
    plan.motion = has_motion && MOTION_WIDTH <= width;
    plan.touchpad = has_touchpad && touchpad_width + (plan.motion ? SENSOR_PANEL_GAP + MOTION_WIDTH : 0) <= width;
    plan.touchpad_width = plan.touchpad ? touchpad_width : 0;
    plan.sensor_height = plan.touchpad ? sensor_height : SENSOR_PANEL_HEIGHT;
    if (plan.touchpad || plan.motion) height -= plan.sensor_height + LAYOUT_PADDING;
  }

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

static Rectangle cut_bottom(Rectangle *r, float height, float gap) {
  r->height -= height + gap;
  return (Rectangle){r->x, r->y + r->height + gap, r->width, height};
}

static Rectangle center_in(Rectangle r, float w, float h) {
  return (Rectangle){r.x + (r.width - w) / 2, r.y + (r.height - h) / 2, w, h};
}

static void layout_sensors(Layout *l, Rectangle row, LayoutPlan plan) {
  float touchpad_width = plan.touchpad_width;
  float motion_width = plan.motion ? MOTION_WIDTH : 0;
  float gap = plan.touchpad && plan.motion ? SENSOR_PANEL_GAP : 0;
  float x = row.x + (row.width - touchpad_width - gap - motion_width) / 2;

  if (plan.touchpad) l->box[BOX_TOUCHPAD] = (Rectangle){x, row.y, touchpad_width, row.height};
  if (plan.motion) l->box[BOX_MOTION] = (Rectangle){x + touchpad_width + gap, row.y, MOTION_WIDTH, row.height};
}

static Layout layout_compute(int w, int h, LayoutPlan plan) {
  Layout l = {0};
  Rectangle r = {0, 0, (float)w, (float)(h - FOOTER_HEIGHT)};
  l.box[BOX_TAB_STRIP] = cut_top(&r, plan.tab_strip_height);
  l.box[BOX_STATUS_BAR] = cut_top(&r, STATUS_BAR_HEIGHT);
  l.box[BOX_OUTPUT_BAR] = cut_top(&r, plan.output_bar_height);
  r = (Rectangle){r.x + LAYOUT_PADDING, r.y + LAYOUT_PADDING, r.width - 2 * LAYOUT_PADDING, r.height - 2 * LAYOUT_PADDING};

  if (plan.raw) {
    l.box[BOX_RAW] = center_in(r, fminf(r.width, RAW_MAX_WIDTH), r.height);
    return l;
  }
  if (plan.touchpad || plan.motion) layout_sensors(&l, cut_bottom(&r, plan.sensor_height, LAYOUT_PADDING), plan);
  if (plan.extras) l.box[BOX_EXTRAS] = cut_bottom(&r, EXTRAS_HEIGHT, LAYOUT_PADDING);

  float stick_width = STICK_PANEL_WIDTH * plan.stick_scale;
  float sticks_width = plan.stick_scale > 0 ? 2 * (stick_width + LAYOUT_PADDING) : 0;
  Vector2 ctrl_size = plan.ctrl_size;
  float ctrl_width = fminf(fminf(ctrl_size.x, r.width - sticks_width), r.height * ctrl_size.x / ctrl_size.y);
  ctrl_width = fmaxf(ctrl_width, 0);
  Rectangle controller = center_in(r, ctrl_width, ctrl_width * ctrl_size.y / ctrl_size.x);
  l.box[BOX_CONTROLLER] = controller;

  if (plan.stick_scale > 0) {
    Rectangle stick = center_in(r, stick_width, STICK_PANEL_HEIGHT * plan.stick_scale);
    stick.x = controller.x - LAYOUT_PADDING - stick_width;
    l.box[BOX_STICK_LEFT] = stick;
    stick.x = controller.x + controller.width + LAYOUT_PADDING;
    l.box[BOX_STICK_RIGHT] = stick;
  }
  return l;
}
