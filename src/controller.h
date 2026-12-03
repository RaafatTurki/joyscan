#pragma once

#include <math.h>
#include <stdio.h>
#include <string.h>
#include "raylib.h"
#include "diagnostics.h"
#include "input.h"
#include "svg.h"
#include "ui.h"

#define CTRL_SVG_WIDTH 550
#define CTRL_SVG_HEIGHT 503
#define CTRL_MIN_HEIGHT 230
#define CTRL_STICK_SLIDE 9.5f

static char CTRL_SVG_DATA[] = {
#include "controller_svg.inc"
  0,
};

static const char *CTRL_BUTTON_IDS[SDL_GAMEPAD_BUTTON_COUNT] = {
  [SDL_GAMEPAD_BUTTON_SOUTH] = "BBottom",
  [SDL_GAMEPAD_BUTTON_EAST] = "BRight",
  [SDL_GAMEPAD_BUTTON_WEST] = "BLeft",
  [SDL_GAMEPAD_BUTTON_NORTH] = "BTop",
  [SDL_GAMEPAD_BUTTON_BACK] = "LMeta",
  [SDL_GAMEPAD_BUTTON_GUIDE] = "Home",
  [SDL_GAMEPAD_BUTTON_START] = "RMeta",
  [SDL_GAMEPAD_BUTTON_LEFT_SHOULDER] = "L1",
  [SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER] = "R1",
  [SDL_GAMEPAD_BUTTON_DPAD_UP] = "DUp",
  [SDL_GAMEPAD_BUTTON_DPAD_DOWN] = "DDown",
  [SDL_GAMEPAD_BUTTON_DPAD_LEFT] = "DLeft",
  [SDL_GAMEPAD_BUTTON_DPAD_RIGHT] = "DRight",
};

static bool ctrl_is_thumb(SDL_GamepadButton b) {
  return b == SDL_GAMEPAD_BUTTON_LEFT_STICK || b == SDL_GAMEPAD_BUTTON_RIGHT_STICK;
}

static const struct {
  const char *body, *dot, *trigger;
} CTRL_STICK_IDS[STICK_COUNT] = {
  {"LeftStick", "LStickDot", "L2"},
  {"RightStick", "RStickDot", "R2"},
};

#define CTRL_TRIGGER_LEVELS 64
#define CTRL_SUBPIXELS 4

typedef struct {
  bool press[SDL_GAMEPAD_BUTTON_COUNT];
  bool chatter[SDL_GAMEPAD_BUTTON_COUNT];
  int trigger_level[STICK_COUNT];
  int stick_subpx[STICK_COUNT][2];
} CtrlFrame;

static struct {
  SvgDoc svg;
  Texture2D tex;
  SvgShape *buttons[SDL_GAMEPAD_BUTTON_COUNT];
  struct {
    SvgShape *body, *dot, *trigger;
  } sticks[STICK_COUNT];
  CtrlFrame shown;
  bool rasterized;
} ctrl;

static void style_pressable(SvgShape *s) {
  svg_hide(s);
  svg_set_stroke(s, COLOR_PRESS);
  s->shape->strokeWidth = 3.0f;
}

static void controller_init(Color bg) {
  ctrl.svg = svg_load(CTRL_SVG_DATA, CTRL_SVG_WIDTH, CTRL_SVG_HEIGHT);

  for (int i = 0; i < ctrl.svg.shape_count; i++) {
    NSVGshape *shape = ctrl.svg.shapes[i].shape;
    if (shape->stroke.type != NSVG_PAINT_NONE) svg_set_stroke(&ctrl.svg.shapes[i], COLOR_OUTLINE);
    if (strcmp(shape->id, "Outline") == 0) svg_set_fill(&ctrl.svg.shapes[i], bg);
  }
  for (int i = 0; i < SDL_GAMEPAD_BUTTON_COUNT; i++) {
    const char *id = CTRL_BUTTON_IDS[i];
    if (!id) continue;
    ctrl.buttons[i] = svg_shape(&ctrl.svg, id);
    style_pressable(ctrl.buttons[i]);
  }
  for (int i = 0; i < STICK_COUNT; i++) {
    ctrl.sticks[i].body = svg_shape(&ctrl.svg, CTRL_STICK_IDS[i].body);
    ctrl.sticks[i].dot = svg_shape(&ctrl.svg, CTRL_STICK_IDS[i].dot);
    ctrl.sticks[i].trigger = svg_shape(&ctrl.svg, CTRL_STICK_IDS[i].trigger);
    style_pressable(ctrl.sticks[i].body);
    style_pressable(ctrl.sticks[i].trigger);
    svg_hide(ctrl.sticks[i].dot);
  }
  svg_commit(&ctrl.svg);

  Image img = {
    .data = ctrl.svg.pixels,
    .width = ctrl.svg.width,
    .height = ctrl.svg.height,
    .mipmaps = 1,
    .format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8,
  };
  ctrl.tex = LoadTextureFromImage(img);
  SetTextureFilter(ctrl.tex, TEXTURE_FILTER_BILINEAR);
}

static void controller_deinit(void) {
  svg_unload(&ctrl.svg);
  UnloadTexture(ctrl.tex);
}

static void controller_rasterize(const CtrlFrame *f) {
  svg_reset(&ctrl.svg);

  for (int i = 0; i < SDL_GAMEPAD_BUTTON_COUNT; i++) {
    if (!ctrl.buttons[i]) continue;
    if (f->press[i]) svg_set_fill(ctrl.buttons[i], COLOR_PRESS);
    if (f->chatter[i]) svg_set_stroke(ctrl.buttons[i], COLOR_WARN);
  }
  for (int i = 0; i < STICK_COUNT; i++) {
    SDL_GamepadButton thumb = STICKS[i].thumb;
    SvgShape *body = ctrl.sticks[i].body, *dot = ctrl.sticks[i].dot;
    float trigger = (float)f->trigger_level[i] / CTRL_TRIGGER_LEVELS;
    if (trigger > 0) svg_set_fill(ctrl.sticks[i].trigger, Fade(COLOR_PRESS, trigger));
    float dx = (float)f->stick_subpx[i][0] / CTRL_SUBPIXELS;
    float dy = (float)f->stick_subpx[i][1] / CTRL_SUBPIXELS;
    svg_translate(body, dx, dy);
    svg_translate(dot, dx, dy);
    svg_set_fill(body, Fade(COLOR_PRESS, hypotf(dx, dy) / CTRL_STICK_SLIDE));
    if (f->chatter[thumb]) svg_set_stroke(body, COLOR_WARN);
    if (f->press[thumb]) {
      svg_set_fill(dot, COLOR_PRESS);
      svg_set_stroke(dot, COLOR_BG);
    }
  }

  svg_rasterize(&ctrl.svg);
  UpdateTexture(ctrl.tex, ctrl.svg.pixels);
}

static void controller_draw(SDL_Gamepad *g, const Vector2 smooth[STICK_COUNT], const Diag *diag, Rectangle area, float alpha) {
  CtrlFrame f;
  memset(&f, 0, sizeof(f));
  for (int i = 0; g && i < SDL_GAMEPAD_BUTTON_COUNT; i++) f.press[i] = SDL_GetGamepadButton(g, i);
  for (int i = 0; g && i < STICK_COUNT; i++) {
    f.trigger_level[i] = (int)lroundf(gamepad_trigger(g, &STICKS[i]) * CTRL_TRIGGER_LEVELS);
    f.stick_subpx[i][0] = (int)lroundf(smooth[i].x * CTRL_STICK_SLIDE * CTRL_SUBPIXELS);
    f.stick_subpx[i][1] = (int)lroundf(smooth[i].y * CTRL_STICK_SLIDE * CTRL_SUBPIXELS);
  }
  for (int i = 0; diag && i < SDL_GAMEPAD_BUTTON_COUNT; i++) f.chatter[i] = diag->buttons[i].chatter > 0;

  if (!ctrl.rasterized || memcmp(&f, &ctrl.shown, sizeof(f)) != 0) {
    controller_rasterize(&f);
    memcpy(&ctrl.shown, &f, sizeof(f));
    ctrl.rasterized = true;
  }

  Vector2 pos = {roundf(area.x), roundf(area.y)};
  DrawTextureEx(ctrl.tex, pos, 0, area.width / CTRL_SVG_WIDTH, Fade(WHITE, alpha));
}

static void controller_draw_chatter(const Diag *diag, Rectangle area, float y) {
  char text[256] = "Chatter:";
  int len = (int)strlen(text);
  bool any = false;
  for (int i = 0; i < SDL_GAMEPAD_BUTTON_COUNT && len < (int)sizeof(text); i++) {
    if (diag->buttons[i].chatter == 0) continue;
    len += snprintf(text + len, sizeof(text) - len, " %s x%d", SDL_GetGamepadStringForButton((SDL_GamepadButton)i), diag->buttons[i].chatter);
    any = true;
  }
  if (any) draw_text_centered(text, area, y, BAR_ROW_TEXT_SIZE, COLOR_WARN);
}

#define EXTRAS_HEIGHT 28
#define EXTRAS_GAP 8
#define EXTRAS_TEXT_SIZE 16
#define EXTRAS_CHIP_PADDING 12
#define EXTRAS_LABEL "Extra buttons"
#define EXTRAS_LABEL_GAP 14

static const char *EXTRA_NAMES[SDL_GAMEPAD_BUTTON_COUNT] = {
  [SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1] = "R paddle 1",
  [SDL_GAMEPAD_BUTTON_LEFT_PADDLE1] = "L paddle 1",
  [SDL_GAMEPAD_BUTTON_RIGHT_PADDLE2] = "R paddle 2",
  [SDL_GAMEPAD_BUTTON_LEFT_PADDLE2] = "L paddle 2",
  [SDL_GAMEPAD_BUTTON_TOUCHPAD] = "Touchpad",
  [SDL_GAMEPAD_BUTTON_MISC1] = "Misc 1",
  [SDL_GAMEPAD_BUTTON_MISC2] = "Misc 2",
  [SDL_GAMEPAD_BUTTON_MISC3] = "Misc 3",
  [SDL_GAMEPAD_BUTTON_MISC4] = "Misc 4",
  [SDL_GAMEPAD_BUTTON_MISC5] = "Misc 5",
  [SDL_GAMEPAD_BUTTON_MISC6] = "Misc 6",
};

static bool controller_is_extra(SDL_Gamepad *g, SDL_GamepadButton b) {
  return !ctrl_is_thumb(b) && !ctrl.buttons[b] && SDL_GamepadHasButton(g, b);
}

static bool controller_has_extras(SDL_Gamepad *g) {
  for (int i = 0; g && i < SDL_GAMEPAD_BUTTON_COUNT; i++) {
    if (controller_is_extra(g, i)) return true;
  }
  return false;
}

static const char *extra_name(SDL_GamepadButton b) {
  return EXTRA_NAMES[b] ? EXTRA_NAMES[b] : SDL_GetGamepadStringForButton(b);
}

static float extra_chip_width(SDL_GamepadButton b) {
  return measure_text(extra_name(b), EXTRAS_TEXT_SIZE) + 2 * EXTRAS_CHIP_PADDING;
}

static void controller_draw_extras(SDL_Gamepad *g, const Diag *diag, Rectangle row) {
  float width = measure_text(EXTRAS_LABEL, BAR_ROW_TEXT_SIZE) + EXTRAS_LABEL_GAP - EXTRAS_GAP;
  for (int i = 0; i < SDL_GAMEPAD_BUTTON_COUNT; i++) {
    if (controller_is_extra(g, i)) width += extra_chip_width(i) + EXTRAS_GAP;
  }

  float x = row.x + (row.width - width) / 2;
  x = draw_text_run(EXTRAS_LABEL, x, row.y + (EXTRAS_HEIGHT - BAR_ROW_TEXT_SIZE) / 2.0f, BAR_ROW_TEXT_SIZE, COLOR_MUTED, EXTRAS_LABEL_GAP);
  for (int i = 0; i < SDL_GAMEPAD_BUTTON_COUNT; i++) {
    if (!controller_is_extra(g, i)) continue;
    Rectangle chip = {x, row.y, extra_chip_width(i), EXTRAS_HEIGHT};
    bool down = SDL_GetGamepadButton(g, i);
    bool chatter = diag->buttons[i].chatter > 0;
    if (down) DrawRectangleRounded(chip, 0.5f, 8, COLOR_PRESS);
    DrawRectangleRoundedLinesEx(chip, 0.5f, 8, 2, chatter ? COLOR_WARN : COLOR_PRESS);
    draw_text_centered(extra_name(i), chip, chip.y + (EXTRAS_HEIGHT - EXTRAS_TEXT_SIZE) / 2.0f, EXTRAS_TEXT_SIZE, down ? COLOR_BG : COLOR_TEXT);
    x += chip.width + EXTRAS_GAP;
  }
}
