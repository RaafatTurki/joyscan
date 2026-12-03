#pragma once

#include "raylib.h"
#include "controller.h"
#include "controls_panel.h"
#include "pads.h"
#include "raw_panel.h"
#include "sensor_panel.h"
#include "stick_panel.h"
#include "status_bar.h"
#include "tab_strip.h"

#define LAYOUT_PADDING 30
#define STICK_PANEL_MIN_SCALE 0.6f
#define STICK_PANEL_MIN_CTRL_WIDTH 250
#define MOTION_SIDE_WIDTH 200

#define FOOTER_TEXT_SIZE 14
#define FOOTER_MARGIN 10
#define FOOTER_LINES 2
#define FOOTER_HEIGHT (FOOTER_MARGIN + FOOTER_LINES * FOOTER_TEXT_SIZE)

#define LAYOUT_BOXES(X) \
  X(TAB_STRIP) X(STATUS_BAR) X(CONTROLS) X(STICK_LEFT) X(STICK_RIGHT) X(CONTROLLER) X(EXTRAS) \
  X(TOUCHPAD) X(GYRO) X(ACCEL) X(RAW)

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
  float controls_width;
  bool raw;
  float stick_scale;
  bool extras;
  bool touchpad;
  bool motion;
  bool gyro;
  bool accel;
  bool side_sensors;
  float touchpad_width;
  float touchpad_height;
  float sensor_height;
  Vector2 ctrl_size;
} LayoutPlan;

static float side_column_width(float stick_scale, bool motion) {
  return fmaxf(STICK_PANEL_WIDTH * stick_scale, motion ? MOTION_SIDE_WIDTH : 0);
}

static float side_column_height(float stick_scale, bool motion) {
  return STICK_PANEL_HEIGHT * stick_scale + (motion ? LAYOUT_PADDING + MOTION_BLOCK_HEIGHT : 0);
}

typedef struct {
  Rectangle box[BOX_COUNT];
} Layout;

static LayoutPlan layout_plan(int w, int h, const Pads *ps, bool raw_view, bool controls) {
  const Pad *pad = &ps->pad[ps->current];
  LayoutPlan plan = {
    .tab_strip_height = tab_strip_height(ps),
    .controls_width = controls_panel_width(w, controls),
    .raw = raw_view || !pad->gamepad,
  };
  if (plan.raw) return plan;
  plan.ctrl_size = controller_size(pad->gamepad);

  float width = w - plan.controls_width - 2 * LAYOUT_PADDING;
  float height = h - plan.tab_strip_height - STATUS_BAR_HEIGHT - FOOTER_HEIGHT - 2 * LAYOUT_PADDING;

  SDL_Gamepad *g = pad->gamepad;
  plan.extras = controller_has_extras(g);
  bool has_touchpad = gamepad_has_touchpad(g);
  bool has_motion = gamepad_has_motion(g);
  float side_space = (width - STICK_PANEL_MIN_CTRL_WIDTH - 2 * LAYOUT_PADDING) / 2;
  float side_scale = fminf(1.0f, fminf((height - side_column_height(0, has_motion)) / STICK_PANEL_HEIGHT, side_space / STICK_PANEL_WIDTH));
  if (has_motion && side_space < MOTION_SIDE_WIDTH) side_scale = 0;
  if (side_scale >= STICK_PANEL_MIN_SCALE) {
    plan.side_sensors = true;
    plan.stick_scale = side_scale;
    plan.motion = has_motion;
    plan.gyro = has_motion && SDL_GamepadHasSensor(g, SDL_SENSOR_GYRO);
    plan.accel = has_motion && SDL_GamepadHasSensor(g, SDL_SENSOR_ACCEL);
    float center_width = width - 2 * (side_column_width(side_scale, has_motion) + LAYOUT_PADDING);
    float center_height = height - (plan.extras ? EXTRAS_HEIGHT + LAYOUT_PADDING : 0);
    Vector2 readout = has_touchpad ? touchpad_readout_size(g, center_width) : (Vector2){0};
    plan.touchpad = has_touchpad && readout.x <= center_width && center_height - readout.y - LAYOUT_PADDING >= CTRL_MIN_HEIGHT;
    plan.touchpad_width = readout.x;
    plan.touchpad_height = readout.y;
    return plan;
  }

  if (plan.extras) height -= EXTRAS_HEIGHT + LAYOUT_PADDING;
  float motion_width = has_motion && MOTION_WIDTH <= width ? SENSOR_PANEL_GAP + MOTION_WIDTH : 0;
  Vector2 readout = has_touchpad ? touchpad_readout_size(g, width - motion_width) : (Vector2){0};
  float touchpad_width = readout.x;
  float sensor_height = fmaxf(SENSOR_PANEL_HEIGHT, readout.y);
  if (height - sensor_height - LAYOUT_PADDING >= CTRL_MIN_HEIGHT) {
    plan.motion = has_motion && MOTION_WIDTH <= width;
    plan.gyro = plan.motion && SDL_GamepadHasSensor(g, SDL_SENSOR_GYRO);
    plan.accel = plan.motion && SDL_GamepadHasSensor(g, SDL_SENSOR_ACCEL);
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

static Rectangle cut_right(Rectangle *r, float width) {
  r->width -= width;
  return (Rectangle){r->x + r->width, r->y, width, r->height};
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
  Rectangle block = {x + touchpad_width + gap, row.y, MOTION_WIDTH, MOTION_BLOCK_HEIGHT};
  if (plan.gyro) {
    l->box[BOX_GYRO] = block;
    block.y += MOTION_BLOCK_HEIGHT + MOTION_BLOCK_GAP;
  }
  if (plan.accel) l->box[BOX_ACCEL] = block;
}

static Rectangle fit_controller(Rectangle area, Vector2 size) {
  float width = fmaxf(fminf(fminf(size.x, area.width), area.height * size.x / size.y), 0);
  return center_in(area, width, width * size.y / size.x);
}

static void layout_side_sensors(Layout *l, Rectangle r, LayoutPlan plan) {
  float column_width = side_column_width(plan.stick_scale, plan.motion);
  float column_height = side_column_height(plan.stick_scale, plan.motion);
  Rectangle center = {r.x + column_width + LAYOUT_PADDING, r.y, r.width - 2 * (column_width + LAYOUT_PADDING), r.height};
  float below = (plan.extras ? LAYOUT_PADDING + EXTRAS_HEIGHT : 0) + (plan.touchpad ? LAYOUT_PADDING + plan.touchpad_height : 0);
  Rectangle controller = fit_controller((Rectangle){center.x, center.y, center.width, center.height - below}, plan.ctrl_size);
  controller.y = r.y + (r.height - controller.height - below) / 2;
  l->box[BOX_CONTROLLER] = controller;

  float y = controller.y + controller.height;
  if (plan.extras) {
    l->box[BOX_EXTRAS] = (Rectangle){center.x, y + LAYOUT_PADDING, center.width, EXTRAS_HEIGHT};
    y += LAYOUT_PADDING + EXTRAS_HEIGHT;
  }
  if (plan.touchpad) l->box[BOX_TOUCHPAD] = (Rectangle){center.x + (center.width - plan.touchpad_width) / 2, y + LAYOUT_PADDING, plan.touchpad_width, plan.touchpad_height};

  float stick_width = STICK_PANEL_WIDTH * plan.stick_scale;
  float top = r.y + (r.height - column_height) / 2;
  float left = controller.x - LAYOUT_PADDING - column_width;
  float right = controller.x + controller.width + LAYOUT_PADDING;
  Rectangle stick = {0, top, stick_width, STICK_PANEL_HEIGHT * plan.stick_scale};
  stick.x = left + (column_width - stick_width) / 2;
  l->box[BOX_STICK_LEFT] = stick;
  stick.x = right + (column_width - stick_width) / 2;
  l->box[BOX_STICK_RIGHT] = stick;

  Rectangle block = {0, stick.y + stick.height + LAYOUT_PADDING, column_width, MOTION_BLOCK_HEIGHT};
  block.x = left;
  if (plan.gyro) l->box[BOX_GYRO] = block;
  block.x = right;
  if (plan.accel) l->box[BOX_ACCEL] = block;
}

static Layout layout_compute(int w, int h, LayoutPlan plan) {
  Layout l = {0};
  Rectangle r = {0, 0, (float)w, (float)(h - FOOTER_HEIGHT)};
  l.box[BOX_TAB_STRIP] = cut_top(&r, plan.tab_strip_height);
  l.box[BOX_STATUS_BAR] = cut_top(&r, STATUS_BAR_HEIGHT);
  l.box[BOX_CONTROLS] = cut_right(&r, plan.controls_width);
  r = (Rectangle){r.x + LAYOUT_PADDING, r.y + LAYOUT_PADDING, r.width - 2 * LAYOUT_PADDING, r.height - 2 * LAYOUT_PADDING};

  if (plan.raw) {
    l.box[BOX_RAW] = center_in(r, fminf(r.width, RAW_MAX_WIDTH), r.height);
    return l;
  }
  if (plan.side_sensors) {
    layout_side_sensors(&l, r, plan);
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
