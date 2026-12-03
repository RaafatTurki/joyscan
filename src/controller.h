#pragma once

#include <math.h>
#include <stdio.h>
#include <string.h>
#include "raylib.h"
#include "diagnostics.h"
#include "input.h"
#include "sensor_panel.h"
#include "svg.h"
#include "ui.h"

#define CTRL_RASTER_WIDTH 550
#define CTRL_MIN_HEIGHT 230
#define CTRL_TOUCH_RADIUS 15
#define CTRL_TOUCH_FIT_PASSES 3

static char CTRL_GENERIC_SVG[] = {
#include "generic_svg.inc"
  0,
};

static char CTRL_DUALSENSE_SVG[] = {
#include "dualsense_svg.inc"
  0,
};

typedef enum {
  CTRL_GENERIC,
  CTRL_DUALSENSE,
  CTRL_DRAWING_COUNT,
} CtrlDrawingKind;

static const struct {
  const char *name;
  char *data;
} CTRL_SVGS[CTRL_DRAWING_COUNT] = {
  [CTRL_GENERIC] = {"generic.svg", CTRL_GENERIC_SVG},
  [CTRL_DUALSENSE] = {"dualsense.svg", CTRL_DUALSENSE_SVG},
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

static const char *CTRL_OPTIONAL_BUTTON_IDS[SDL_GAMEPAD_BUTTON_COUNT] = {
  [SDL_GAMEPAD_BUTTON_TOUCHPAD] = "Touchpad",
  [SDL_GAMEPAD_BUTTON_MISC1] = "Misc1",
  [SDL_GAMEPAD_BUTTON_LEFT_PADDLE1] = "LPaddle1",
  [SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1] = "RPaddle1",
  [SDL_GAMEPAD_BUTTON_LEFT_PADDLE2] = "LPaddle2",
  [SDL_GAMEPAD_BUTTON_RIGHT_PADDLE2] = "RPaddle2",
};

static bool ctrl_is_thumb(SDL_GamepadButton b) {
  return b == SDL_GAMEPAD_BUTTON_LEFT_STICK || b == SDL_GAMEPAD_BUTTON_RIGHT_STICK;
}

static const struct {
  const char *well, *body, *dot, *trigger;
} CTRL_STICK_IDS[STICK_COUNT] = {
  {"LStickOutline", "LeftStick", "LStickDot", "L2"},
  {"RStickOutline", "RightStick", "RStickDot", "R2"},
};

#define CTRL_TRIGGER_LEVELS 64
#define CTRL_SUBPIXELS 4

#define CTRL_PLAYER_LEDS 5

typedef struct {
  Color bar;
  unsigned player;
} CtrlLights;

typedef struct {
  bool press[SDL_GAMEPAD_BUTTON_COUNT];
  bool chatter[SDL_GAMEPAD_BUTTON_COUNT];
  int trigger_level[STICK_COUNT];
  int stick_subpx[STICK_COUNT][2];
  CtrlLights lights;
} CtrlFrame;

typedef struct {
  SvgDoc svg;
  Texture2D tex;
  SvgShape *buttons[SDL_GAMEPAD_BUTTON_COUNT];
  struct {
    SvgShape *body, *dot, *trigger;
    float slide;
  } sticks[STICK_COUNT];
  SvgShape *light_bar;
  SvgShape *player_leds[CTRL_PLAYER_LEDS];
  CtrlFrame shown;
  bool rasterized;
} CtrlDrawing;

static CtrlDrawing ctrl_drawings[CTRL_DRAWING_COUNT];

static CtrlDrawing *ctrl_drawing(SDL_Gamepad *g) {
  bool dualsense = g && SDL_GetRealGamepadType(g) == SDL_GAMEPAD_TYPE_PS5;
  return &ctrl_drawings[dualsense ? CTRL_DUALSENSE : CTRL_GENERIC];
}

static void style_pressable(SvgShape *s) {
  svg_hide(s);
  svg_set_stroke(s, COLOR_PRESS);
}

static void ctrl_load(CtrlDrawing *d, const char *name, char *data, Color bg) {
  d->svg = svg_load(name, data, CTRL_RASTER_WIDTH);

  for (int i = 0; i < d->svg.shape_count; i++) {
    NSVGshape *shape = d->svg.shapes[i].shape;
    if (shape->stroke.type != NSVG_PAINT_NONE) svg_set_stroke(&d->svg.shapes[i], COLOR_OUTLINE);
    if (strcmp(shape->id, "Outline") == 0) svg_set_fill(&d->svg.shapes[i], bg);
  }
  for (int i = 0; i < SDL_GAMEPAD_BUTTON_COUNT; i++) {
    if (CTRL_BUTTON_IDS[i]) d->buttons[i] = svg_shape(&d->svg, CTRL_BUTTON_IDS[i]);
    else if (CTRL_OPTIONAL_BUTTON_IDS[i]) d->buttons[i] = svg_find(&d->svg, CTRL_OPTIONAL_BUTTON_IDS[i]);
    if (d->buttons[i]) style_pressable(d->buttons[i]);
  }
  for (int i = 0; i < STICK_COUNT; i++) {
    d->sticks[i].body = svg_shape(&d->svg, CTRL_STICK_IDS[i].body);
    d->sticks[i].dot = svg_shape(&d->svg, CTRL_STICK_IDS[i].dot);
    d->sticks[i].trigger = svg_shape(&d->svg, CTRL_STICK_IDS[i].trigger);
    d->sticks[i].slide = svg_radius(svg_shape(&d->svg, CTRL_STICK_IDS[i].well)) - svg_radius(d->sticks[i].body);
    if (d->sticks[i].slide <= 0) TraceLog(LOG_FATAL, "JOYSCAN: %s: shape '%s' must be larger than '%s'", name, CTRL_STICK_IDS[i].well, CTRL_STICK_IDS[i].body);
    style_pressable(d->sticks[i].body);
    style_pressable(d->sticks[i].trigger);
    svg_hide(d->sticks[i].dot);
  }
  d->light_bar = svg_find(&d->svg, "LightBar");
  for (int i = 0; i < CTRL_PLAYER_LEDS; i++) {
    char id[16];
    snprintf(id, sizeof(id), "PlayerLED%d", i + 1);
    d->player_leds[i] = svg_find(&d->svg, id);
  }
  svg_commit(&d->svg);
}

static void controller_init(Color bg) {
  for (int i = 0; i < CTRL_DRAWING_COUNT; i++) ctrl_load(&ctrl_drawings[i], CTRL_SVGS[i].name, CTRL_SVGS[i].data, bg);
}

static Vector2 controller_size(SDL_Gamepad *g) {
  const CtrlDrawing *d = ctrl_drawing(g);
  return (Vector2){(float)d->svg.width, (float)d->svg.height};
}

static float controller_max_aspect(void) {
  float aspect = 0;
  for (int i = 0; i < CTRL_DRAWING_COUNT; i++) aspect = fmaxf(aspect, (float)ctrl_drawings[i].svg.height / ctrl_drawings[i].svg.width);
  return aspect;
}

static void ctrl_load_texture(CtrlDrawing *d) {
  Image img = {
    .data = d->svg.pixels,
    .width = d->svg.width,
    .height = d->svg.height,
    .mipmaps = 1,
    .format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8,
  };
  d->tex = LoadTextureFromImage(img);
  SetTextureFilter(d->tex, TEXTURE_FILTER_BILINEAR);
}

static void controller_deinit(void) {
  for (int i = 0; i < CTRL_DRAWING_COUNT; i++) {
    CtrlDrawing *d = &ctrl_drawings[i];
    if (IsTextureValid(d->tex)) UnloadTexture(d->tex);
    svg_unload(&d->svg);
  }
}

static void ctrl_rasterize(CtrlDrawing *d, const CtrlFrame *f) {
  svg_reset(&d->svg);

  for (int i = 0; i < SDL_GAMEPAD_BUTTON_COUNT; i++) {
    if (!d->buttons[i]) continue;
    if (f->press[i]) svg_set_fill(d->buttons[i], COLOR_PRESS);
    if (f->chatter[i]) svg_set_stroke(d->buttons[i], COLOR_WARN);
  }
  for (int i = 0; i < STICK_COUNT; i++) {
    SDL_GamepadButton thumb = STICKS[i].thumb;
    SvgShape *body = d->sticks[i].body, *dot = d->sticks[i].dot;
    float trigger = (float)f->trigger_level[i] / CTRL_TRIGGER_LEVELS;
    if (trigger > 0) svg_set_fill(d->sticks[i].trigger, Fade(COLOR_PRESS, trigger));
    float dx = (float)f->stick_subpx[i][0] / CTRL_SUBPIXELS;
    float dy = (float)f->stick_subpx[i][1] / CTRL_SUBPIXELS;
    svg_translate(body, dx, dy);
    svg_translate(dot, dx, dy);
    svg_set_fill(body, Fade(COLOR_PRESS, hypotf(dx, dy) / d->sticks[i].slide));
    if (f->chatter[thumb]) svg_set_stroke(body, COLOR_WARN);
    if (f->press[thumb]) {
      svg_set_fill(dot, COLOR_PRESS);
      svg_set_stroke(dot, COLOR_BG);
    }
  }

  Color bar = f->lights.bar;
  if (d->light_bar && (bar.r || bar.g || bar.b)) svg_set_fill(d->light_bar, bar);
  for (int i = 0; i < CTRL_PLAYER_LEDS; i++) {
    if (d->player_leds[i] && (f->lights.player & (1u << i))) svg_set_stroke(d->player_leds[i], COLOR_PRESS);
  }

  svg_rasterize(&d->svg);
  UpdateTexture(d->tex, d->svg.pixels);
}

static bool ctrl_touch_point(const SvgShape *pad, float u, float v, Vector2 *out) {
  const float *b = pad->shape->bounds;
  float inset = CTRL_TOUCH_RADIUS + pad->shape->strokeWidth / 2;
  Vector2 p = {0, b[1] + inset + v * (b[3] - b[1] - 2 * inset)};
  for (int pass = 0; pass < CTRL_TOUCH_FIT_PASSES; pass++) {
    float lo, hi;
    if (!svg_span(pad, false, p.y, &lo, &hi)) return false;
    p.x = lo + inset + u * (hi - lo - 2 * inset);
    if (!svg_span(pad, true, p.x, &lo, &hi)) return false;
    p.y = lo + inset + v * (hi - lo - 2 * inset);
  }
  *out = p;
  return true;
}

static void ctrl_draw_touches(const CtrlDrawing *d, SDL_Gamepad *g, Vector2 pos, float scale) {
  SvgShape *pad = d->buttons[SDL_GAMEPAD_BUTTON_TOUCHPAD];
  if (!pad || !gamepad_has_touchpad(g)) return;
  int touchpads = touchpads_shown(g);
  for (int t = 0; t < touchpads; t++) {
    for (int i = 0; i < SDL_GetNumGamepadTouchpadFingers(g, t); i++) {
      bool down = false;
      float x = 0, y = 0;
      SDL_GetGamepadTouchpadFinger(g, t, i, &down, &x, &y, NULL);
      Vector2 p;
      if (!down || !ctrl_touch_point(pad, (t + x) / touchpads, y, &p)) continue;
      char name[16];
      finger_name(name, sizeof(name), touchpads, t, i);
      draw_finger_dot(name, (Vector2){pos.x + p.x * scale, pos.y + p.y * scale}, CTRL_TOUCH_RADIUS * scale);
    }
  }
}

static void controller_draw(SDL_Gamepad *g, const Vector2 smooth[STICK_COUNT], const Diag *diag, const CtrlLights *lights, Rectangle area, float alpha) {
  CtrlDrawing *d = ctrl_drawing(g);
  CtrlFrame f;
  memset(&f, 0, sizeof(f));
  if (lights) f.lights = *lights;
  for (int i = 0; g && i < SDL_GAMEPAD_BUTTON_COUNT; i++) f.press[i] = SDL_GetGamepadButton(g, i);
  for (int i = 0; g && i < STICK_COUNT; i++) {
    f.trigger_level[i] = (int)lroundf(gamepad_trigger(g, &STICKS[i]) * CTRL_TRIGGER_LEVELS);
    f.stick_subpx[i][0] = (int)lroundf(smooth[i].x * d->sticks[i].slide * CTRL_SUBPIXELS);
    f.stick_subpx[i][1] = (int)lroundf(smooth[i].y * d->sticks[i].slide * CTRL_SUBPIXELS);
  }
  for (int i = 0; diag && i < SDL_GAMEPAD_BUTTON_COUNT; i++) f.chatter[i] = diag->buttons[i].chatter > 0;

  if (!IsTextureValid(d->tex)) ctrl_load_texture(d);
  if (!d->rasterized || memcmp(&f, &d->shown, sizeof(f)) != 0) {
    ctrl_rasterize(d, &f);
    memcpy(&d->shown, &f, sizeof(f));
    d->rasterized = true;
  }

  Vector2 pos = {roundf(area.x), roundf(area.y)};
  DrawTextureEx(d->tex, pos, 0, area.width / d->svg.width, Fade(WHITE, alpha));
  if (g) ctrl_draw_touches(d, g, pos, area.width / d->svg.image->width);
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
  return !ctrl_is_thumb(b) && !ctrl_drawing(g)->buttons[b] && SDL_GamepadHasButton(g, b);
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
