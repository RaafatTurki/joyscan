#pragma once

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_joystick.h>
#include <SDL3/SDL_properties.h>
#include "raylib.h"
#include "controller.h"
#include "outputs.h"
#include "pads.h"
#include "ui.h"

#define PANEL_WIDTH 330
#define PANEL_PADDING 20
#define PANEL_SECTION_GAP 34
#define PANEL_ROW_GAP 14
#define PANEL_LABEL_GAP 8
#define PANEL_TITLE_RULE_GAP 10
#define PANEL_SCROLL_STEP 40
#define PANEL_SCROLLBAR_WIDTH 3
#define PANEL_ERROR_SECONDS 5.0
#define BUTTON_HEIGHT 30
#define BUTTON_ROUNDNESS 0.35f
#define BUTTON_GAP 8
#define BUTTON_BORDER 1.5f
#define SWATCH_RADIUS 11
#define SWATCH_RING 4
#define SLIDER_TRACK_HEIGHT 6
#define SLIDER_HANDLE_RADIUS 7
#define SLIDER_HEIGHT 16
#define STRIP_HEIGHT 14
#define ROW_LABEL_WIDTH 124
#define ROW_VALUE_WIDTH 54
#define STRIP_HANDLE_WIDTH 4
#define HUE_SEGMENTS 6
#define PATTERN_COLUMNS 3
#define LOOP_BUTTON_WIDTH 76
#define PLAYER_DOT_RADIUS 3
#define PLAYER_DOT_OFF_RADIUS 1.5f
#define PLAYER_DOT_SPACING 7
#define PANEL_MIN_MAIN_WIDTH 560

static const Color LIGHT_SWATCHES[] = {
  {0, 0, 0, 255}, {255, 0, 0, 255}, {255, 140, 0, 255}, {0, 255, 0, 255},
  {0, 160, 255, 255}, {0, 0, 255, 255}, {200, 0, 255, 255}, {255, 255, 255, 255},
};

static const Color PS_PLAYER_COLORS[] = {
  {0, 0, 255, 255}, {255, 0, 0, 255}, {0, 255, 0, 255}, {255, 0, 255, 255},
  {255, 128, 0, 255}, {0, 255, 255, 255}, {255, 255, 255, 255},
};

static const unsigned PS5_PLAYER_LIGHTS[] = {0x04, 0x0A, 0x15, 0x1B, 0x1F, 0x11, 0x0E};

static const unsigned PLAYER_LED_PATTERNS[] = {0x00, 0x04, 0x0A, 0x15, 0x1B, 0x1F};

static const char *const PLAYER_LED_LEVEL_NAMES[] = {"Low", "Mid", "High"};
static const PlayerLedLevel PLAYER_LED_LEVELS[] = {PLAYER_LED_LOW, PLAYER_LED_MEDIUM, PLAYER_LED_HIGH};
static const float PLAYER_LED_DIM[PLAYER_LED_LEVEL_COUNT] = {[PLAYER_LED_HIGH] = 0, [PLAYER_LED_MEDIUM] = 0.2f, [PLAYER_LED_LOW] = 0.4f};
static const char *const PLAYER_LED_TRANSITIONS[] = {"Instant", "Fade"};

static const char *RUMBLE_MOTOR_NAMES[RUMBLE_MOTOR_COUNT] = {"Strong", "Weak", "Left trigger", "Right trigger"};

typedef enum {
  BUTTON_NORMAL,
  BUTTON_SELECTED,
  BUTTON_PRIMARY,
  BUTTON_DANGER,
  BUTTON_DISABLED,
} ButtonStyle;

typedef struct {
  Rectangle clip;
  const void *active;
  float scroll;
  float content_height;
  char error[160];
  double error_until;
} ControlsPanel;

static bool pad_cap(const Pad *pad, const char *property) {
  return SDL_GetBooleanProperty(SDL_GetJoystickProperties(pad->joy), property, false);
}

static bool pad_has_light(const Pad *pad) {
  return pad_cap(pad, SDL_PROP_JOYSTICK_CAP_RGB_LED_BOOLEAN) || pad_cap(pad, SDL_PROP_JOYSTICK_CAP_MONO_LED_BOOLEAN);
}

static bool pad_has_rumble(const Pad *pad) {
  return pad_cap(pad, SDL_PROP_JOYSTICK_CAP_RUMBLE_BOOLEAN) || pad_cap(pad, SDL_PROP_JOYSTICK_CAP_TRIGGER_RUMBLE_BOOLEAN);
}

static bool pad_has_player_leds(const Pad *pad) {
  return pad->gamepad && SDL_GetRealGamepadType(pad->gamepad) == SDL_GAMEPAD_TYPE_PS5 && pad_cap(pad, SDL_PROP_JOYSTICK_CAP_PLAYER_LED_BOOLEAN);
}

static CtrlLights pad_lights(const Pad *pad) {
  CtrlLights lights = {0};
  if (!pad->gamepad) return lights;
  SDL_GamepadType type = SDL_GetRealGamepadType(pad->gamepad);
  bool playstation = type == SDL_GAMEPAD_TYPE_PS4 || type == SDL_GAMEPAD_TYPE_PS5;
  int player = SDL_GetJoystickPlayerIndex(pad->joy);

  if (pad->out.light.set) lights.bar = pad->out.light.color;
  else if (playstation && pad_cap(pad, SDL_PROP_JOYSTICK_CAP_RGB_LED_BOOLEAN)) lights.bar = PS_PLAYER_COLORS[player < 0 ? 0 : player % ARRAY_LEN(PS_PLAYER_COLORS)];

  if (!pad_has_player_leds(pad)) return lights;
  const PlayerLeds *p = &pad->out.player_leds;
  if (p->level_set) lights.player_dim = PLAYER_LED_DIM[p->level];
  if (p->set) lights.player = p->mask;
  else if (player >= 0 && SDL_GetHintBoolean(SDL_HINT_JOYSTICK_HIDAPI_PS5_PLAYER_LED, true)) lights.player = PS5_PLAYER_LIGHTS[player % ARRAY_LEN(PS5_PLAYER_LIGHTS)];
  return lights;
}

static float controls_panel_width(int w, bool open) {
  return open && w - PANEL_WIDTH >= PANEL_MIN_MAIN_WIDTH ? PANEL_WIDTH : 0;
}

static void panel_error(ControlsPanel *cp, const char *what) {
  snprintf(cp->error, sizeof(cp->error), "%s: %s", what, SDL_GetError());
  cp->error_until = GetTime() + PANEL_ERROR_SECONDS;
}

static void controls_update(ControlsPanel *cp, Pads *ps) {
  double now = GetTime();
  for (int i = 0; i < ps->count; i++) {
    Pad *pad = &ps->pad[i];
    bool triggers = pad_cap(pad, SDL_PROP_JOYSTICK_CAP_TRIGGER_RUMBLE_BOOLEAN);
    if (!rumble_update(&pad->out.rumble, pad->joy, triggers, now)) panel_error(cp, "Rumble failed");
    if (!light_update(&pad->out.light, pad->joy, now)) panel_error(cp, "Light bar failed");
    if (!player_leds_update(&pad->out.player_leds, pad->joy)) panel_error(cp, "Player LEDs failed");
  }
  char address[BT_ADDRESS_SIZE];
  int code = 0;
  while (power_off_finished(address, &code)) {
    for (int i = 0; i < ps->count; i++) {
      if (strcmp(ps->pad[i].out.address, address) == 0) ps->pad[i].out.powering_off_until = 0;
    }
    if (code != 0) {
      snprintf(cp->error, sizeof(cp->error), "Power off failed: bluetoothctl exited with %d", code);
      cp->error_until = now + PANEL_ERROR_SECONDS;
    }
  }
}

static bool panel_hover(const ControlsPanel *cp, Rectangle r) {
  Vector2 m = GetMousePosition();
  return CheckCollisionPointRec(m, cp->clip) && CheckCollisionPointRec(m, r);
}

static bool panel_button(ControlsPanel *cp, Rectangle r, const char *label, ButtonStyle style, float progress) {
  bool enabled = style != BUTTON_DISABLED;
  bool hover = enabled && !cp->active && panel_hover(cp, r);
  Color border = style == BUTTON_DANGER ? COLOR_WARN : (style == BUTTON_SELECTED || style == BUTTON_PRIMARY || hover) ? COLOR_PRESS : COLOR_OUTLINE;
  Color text = style == BUTTON_SELECTED ? COLOR_BG : style == BUTTON_DANGER ? COLOR_WARN : enabled ? COLOR_TEXT : COLOR_OUTLINE;

  if (style == BUTTON_SELECTED) DrawRectangleRounded(r, BUTTON_ROUNDNESS, 8, COLOR_PRESS);
  else if (hover && IsMouseButtonDown(MOUSE_BUTTON_LEFT)) DrawRectangleRounded(r, BUTTON_ROUNDNESS, 8, COLOR_OUTLINE);
  if (progress > 0) DrawRectangleRounded((Rectangle){r.x, r.y, r.width * progress, r.height}, BUTTON_ROUNDNESS, 8, Fade(COLOR_PRESS, 0.2f));
  DrawRectangleRoundedLinesEx(r, BUTTON_ROUNDNESS, 8, BUTTON_BORDER, border);
  draw_text_centered(label, r, r.y + (r.height - TEXT_NORMAL) / 2.0f, TEXT_NORMAL, text);
  return hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

static bool panel_drag(ControlsPanel *cp, const void *id, Rectangle r, float *fraction) {
  Rectangle hit = {r.x - SLIDER_HANDLE_RADIUS, r.y - SLIDER_HANDLE_RADIUS, r.width + 2 * SLIDER_HANDLE_RADIUS, r.height + 2 * SLIDER_HANDLE_RADIUS};
  if (!cp->active && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && panel_hover(cp, hit)) cp->active = id;
  if (cp->active != id) return false;
  *fraction = fminf(fmaxf((GetMousePosition().x - r.x) / r.width, 0), 1);
  return true;
}

static bool panel_slider(ControlsPanel *cp, Rectangle r, float *value, float min, float max, float output, bool live) {
  float f = (*value - min) / (max - min);
  bool changed = panel_drag(cp, value, r, &f);
  if (changed) *value = min + f * (max - min);

  Rectangle track = {r.x, r.y + (r.height - SLIDER_TRACK_HEIGHT) / 2.0f, r.width, SLIDER_TRACK_HEIGHT};
  DrawRectangleRounded(track, 1, 8, COLOR_OUTLINE);
  DrawRectangleRounded((Rectangle){track.x, track.y, track.width * f, track.height}, 1, 8, COLOR_MUTED);
  if (live && output > 0) DrawRectangleRounded((Rectangle){track.x, track.y, track.width * output, track.height}, 1, 8, COLOR_PRESS);
  DrawCircleV((Vector2){r.x + r.width * f, r.y + r.height / 2}, SLIDER_HANDLE_RADIUS, COLOR_PRESS);
  return changed;
}

static void draw_strip_handle(Rectangle r, float fraction) {
  float x = r.x + r.width * fraction;
  Rectangle handle = {x - STRIP_HANDLE_WIDTH / 2.0f, r.y - 3, STRIP_HANDLE_WIDTH, r.height + 6};
  DrawRectangleRec(handle, COLOR_PRESS);
  DrawRectangleLinesEx((Rectangle){handle.x - 1, handle.y - 1, handle.width + 2, handle.height + 2}, 1, COLOR_BG);
}

static bool panel_hue_strip(ControlsPanel *cp, const void *id, Rectangle r, float *hue) {
  float f = *hue / 360;
  bool changed = panel_drag(cp, id, r, &f);
  if (changed) *hue = f * 360;
  for (int i = 0; i < HUE_SEGMENTS; i++) {
    int x0 = (int)(r.x + r.width * i / HUE_SEGMENTS), x1 = (int)(r.x + r.width * (i + 1) / HUE_SEGMENTS);
    DrawRectangleGradientH(x0, (int)r.y, x1 - x0, (int)r.height, ColorFromHSV(i * 60.0f, 1, 1), ColorFromHSV((i + 1) * 60.0f, 1, 1));
  }
  draw_strip_handle(r, f);
  return changed;
}

static bool panel_value_strip(ControlsPanel *cp, const void *id, Rectangle r, float *value, Color full) {
  bool changed = panel_drag(cp, id, r, value);
  DrawRectangleGradientH((int)r.x, (int)r.y, (int)r.width, (int)r.height, COLOR_BG, full);
  DrawRectangleLinesEx(r, 1, COLOR_OUTLINE);
  draw_strip_handle(r, *value);
  return changed;
}

static bool panel_swatch(ControlsPanel *cp, Vector2 c, Color color, bool selected) {
  Rectangle hit = {c.x - SWATCH_RADIUS, c.y - SWATCH_RADIUS, 2 * SWATCH_RADIUS, 2 * SWATCH_RADIUS};
  bool hover = !cp->active && panel_hover(cp, hit);
  if (selected || hover) DrawRing(c, SWATCH_RADIUS + SWATCH_RING - 1.5f, SWATCH_RADIUS + SWATCH_RING, 0, 360, 48, selected ? COLOR_PRESS : COLOR_MUTED);
  DrawCircleV(c, SWATCH_RADIUS, color);
  DrawRing(c, SWATCH_RADIUS - 1, SWATCH_RADIUS, 0, 360, 48, COLOR_OUTLINE);
  if (!color.r && !color.g && !color.b) {
    float d = SWATCH_RADIUS * 0.6f;
    DrawLineEx((Vector2){c.x - d, c.y + d}, (Vector2){c.x + d, c.y - d}, 1.5f, COLOR_MUTED);
  }
  return hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

static const char *word_end(const char *s) {
  while (*s && *s != ' ') s++;
  return s;
}

static float wrap_text(const char *text, float x, float y, float width, int size, Color color, bool draw) {
  char line[256];
  const char *start = text;
  while (*start == ' ') start++;
  while (*start) {
    const char *end = word_end(start);
    for (;;) {
      const char *next = end;
      while (*next == ' ') next++;
      if (!*next) break;
      snprintf(line, sizeof(line), "%.*s", (int)(word_end(next) - start), start);
      if (measure_text(line, size) > width) break;
      end = word_end(next);
    }
    snprintf(line, sizeof(line), "%.*s", (int)(end - start), start);
    if (draw) draw_text(line, x, y, size, color);
    y += size + 4;
    start = end;
    while (*start == ' ') start++;
  }
  return y;
}

static float draw_wrapped(const char *text, float x, float y, float width, int size, Color color) {
  return wrap_text(text, x, y, width, size, color, true);
}

static float panel_title(const char *title, Rectangle area, float y) {
  draw_text(title, area.x, y, TEXT_NORMAL, COLOR_MUTED);
  float rule_x = area.x + measure_text(title, TEXT_NORMAL) + PANEL_TITLE_RULE_GAP;
  DrawLineEx((Vector2){rule_x, y + TEXT_NORMAL / 2.0f}, (Vector2){area.x + area.width, y + TEXT_NORMAL / 2.0f}, 1, COLOR_OUTLINE);
  return y + TEXT_NORMAL + PANEL_ROW_GAP;
}

static float panel_label(const char *label, const char *value, Rectangle area, float y) {
  draw_text(label, area.x, y, TEXT_NORMAL, COLOR_TEXT);
  if (value) draw_text_right(value, area.x + area.width, y, TEXT_NORMAL, COLOR_MUTED);
  return y + TEXT_NORMAL + PANEL_LABEL_GAP;
}

static Rectangle panel_row_rect(Rectangle area, float y, float height, float inset) {
  float width = area.width - ROW_LABEL_WIDTH - ROW_VALUE_WIDTH - 2 * inset;
  return (Rectangle){area.x + ROW_LABEL_WIDTH + inset, y + (TEXT_NORMAL - height) / 2.0f, width, height};
}

static float panel_slider_row(ControlsPanel *cp, const char *label, const char *value, Rectangle area, float y, float *v, float min, float max, float output, bool live) {
  draw_text(label, area.x, y, TEXT_NORMAL, COLOR_TEXT);
  draw_text_right(value, area.x + area.width, y, TEXT_NORMAL, COLOR_MUTED);
  panel_slider(cp, panel_row_rect(area, y, SLIDER_HEIGHT, SLIDER_HANDLE_RADIUS), v, min, max, output, live);
  return y + TEXT_NORMAL + PANEL_ROW_GAP;
}

static float panel_light_bar(ControlsPanel *cp, Pad *pad, Rectangle area, float y) {
  LightBar *l = &pad->out.light;
  bool rgb = pad_cap(pad, SDL_PROP_JOYSTICK_CAP_RGB_LED_BOOLEAN);
  y = panel_title("Light bar", area, y);

  if (rgb) {
    float step = (area.width - 2 * SWATCH_RADIUS) / (ARRAY_LEN(LIGHT_SWATCHES) - 1);
    for (int i = 0; i < ARRAY_LEN(LIGHT_SWATCHES); i++) {
      Vector2 c = {area.x + SWATCH_RADIUS + i * step, y + SWATCH_RADIUS + SWATCH_RING};
      bool selected = l->set && ColorIsEqual(l->color, LIGHT_SWATCHES[i]);
      if (panel_swatch(cp, c, LIGHT_SWATCHES[i], selected)) light_set_color(l, LIGHT_SWATCHES[i]);
    }
    y += 2 * (SWATCH_RADIUS + SWATCH_RING) + PANEL_ROW_GAP;

    Vector3 hsv = l->hsv;
    char degrees[16];
    snprintf(degrees, sizeof(degrees), "%d", (int)lroundf(hsv.x));
    draw_text("Hue", area.x, y, TEXT_NORMAL, COLOR_TEXT);
    draw_text_right(degrees, area.x + area.width, y, TEXT_NORMAL, COLOR_MUTED);
    if (panel_hue_strip(cp, &l->hsv.x, panel_row_rect(area, y, STRIP_HEIGHT, 0), &hsv.x)) {
      if (hsv.y <= 0) hsv.y = 1;
      if (hsv.z <= 0) hsv.z = 1;
      light_set_hsv(l, hsv);
    }
    y += TEXT_NORMAL + PANEL_ROW_GAP;
  }

  Vector3 hsv = l->hsv;
  Color full = rgb ? ColorFromHSV(hsv.x, hsv.y, 1) : COLOR_PRESS;
  if (!rgb) hsv.y = 0;
  char percent[16];
  snprintf(percent, sizeof(percent), "%d%%", (int)lroundf(hsv.z * 100));
  draw_text("Brightness", area.x, y, TEXT_NORMAL, COLOR_TEXT);
  draw_text_right(percent, area.x + area.width, y, TEXT_NORMAL, COLOR_MUTED);
  if (panel_value_strip(cp, &l->hsv.z, panel_row_rect(area, y, STRIP_HEIGHT, 0), &hsv.z, full)) light_set_hsv(l, hsv);
  return y + TEXT_NORMAL;
}

static void draw_player_dots(Rectangle r, unsigned mask, Color lit) {
  float x = r.x + r.width / 2 - (PLAYER_LED_COUNT - 1) * PLAYER_DOT_SPACING / 2.0f;
  for (int i = 0; i < PLAYER_LED_COUNT; i++) {
    Vector2 c = {x + i * PLAYER_DOT_SPACING, r.y + r.height / 2};
    if (mask & (1u << i)) DrawCircleV(c, PLAYER_DOT_RADIUS, lit);
    else DrawCircleV(c, PLAYER_DOT_OFF_RADIUS, COLOR_OUTLINE);
  }
}

static int panel_segments(ControlsPanel *cp, Rectangle r, const char *const labels[], int count, int selected) {
  int clicked = -1;
  float cell = (r.width - (count - 1) * BUTTON_GAP) / count;
  for (int i = 0; i < count; i++) {
    Rectangle b = {r.x + i * (cell + BUTTON_GAP), r.y, cell, r.height};
    if (panel_button(cp, b, labels[i], i == selected ? BUTTON_SELECTED : BUTTON_NORMAL, 0)) clicked = i;
  }
  return clicked;
}

static Rectangle panel_control_row(const char *label, Rectangle area, float y) {
  draw_text(label, area.x, y + (BUTTON_HEIGHT - TEXT_NORMAL) / 2.0f, TEXT_NORMAL, COLOR_TEXT);
  return (Rectangle){area.x + ROW_LABEL_WIDTH, y, area.width - ROW_LABEL_WIDTH, BUTTON_HEIGHT};
}

static float panel_player_leds(ControlsPanel *cp, Pad *pad, Rectangle area, float y) {
  PlayerLeds *p = &pad->out.player_leds;
  unsigned lit = pad_lights(pad).player;
  y = panel_title("Player LEDs", area, y);

  int count = ARRAY_LEN(PLAYER_LED_PATTERNS);
  float cell = (area.width - (count - 1) * BUTTON_GAP) / count;
  for (int i = 0; i < count; i++) {
    Rectangle b = {area.x + i * (cell + BUTTON_GAP), y, cell, BUTTON_HEIGHT};
    bool selected = lit == PLAYER_LED_PATTERNS[i];
    if (panel_button(cp, b, "", selected ? BUTTON_SELECTED : BUTTON_NORMAL, 0)) player_leds_set(p, PLAYER_LED_PATTERNS[i]);
    draw_player_dots(b, PLAYER_LED_PATTERNS[i], selected ? COLOR_BG : COLOR_PRESS);
  }
  y += BUTTON_HEIGHT + PANEL_ROW_GAP;

  int level = -1;
  for (int i = 0; i < ARRAY_LEN(PLAYER_LED_LEVELS); i++) {
    if (p->level_set && p->level == PLAYER_LED_LEVELS[i]) level = i;
  }
  Rectangle row = panel_control_row("Brightness", area, y);
  int clicked = panel_segments(cp, row, PLAYER_LED_LEVEL_NAMES, ARRAY_LEN(PLAYER_LED_LEVEL_NAMES), level);
  if (clicked >= 0) player_leds_set_level(p, PLAYER_LED_LEVELS[clicked]);
  y += BUTTON_HEIGHT + PANEL_ROW_GAP;

  row = panel_control_row("Transition", area, y);
  clicked = panel_segments(cp, row, PLAYER_LED_TRANSITIONS, ARRAY_LEN(PLAYER_LED_TRANSITIONS), p->fade);
  if (clicked >= 0) player_leds_set_fade(p, clicked == 1);
  return y + BUTTON_HEIGHT;
}

static float panel_rumble(ControlsPanel *cp, Pad *pad, Rectangle area, float y, double now) {
  Rumble *r = &pad->out.rumble;
  bool motors = pad_cap(pad, SDL_PROP_JOYSTICK_CAP_RUMBLE_BOOLEAN);
  bool triggers = pad_cap(pad, SDL_PROP_JOYSTICK_CAP_TRIGGER_RUMBLE_BOOLEAN);
  y = panel_title("Rumble", area, y);

  for (int m = 0; m < RUMBLE_MOTOR_COUNT; m++) {
    bool trigger = m == RUMBLE_LEFT_TRIGGER || m == RUMBLE_RIGHT_TRIGGER;
    if (trigger ? !triggers : !motors) continue;
    char value[16];
    snprintf(value, sizeof(value), "%d%%", (int)lroundf(r->level[m] * 100));
    y = panel_slider_row(cp, RUMBLE_MOTOR_NAMES[m], value, area, y, &r->level[m], 0, 1, r->output[m], r->playing);
  }
  y += PANEL_ROW_GAP / 2.0f;

  y = panel_label("Pattern", NULL, area, y);
  float cell = (area.width - (PATTERN_COLUMNS - 1) * BUTTON_GAP) / PATTERN_COLUMNS;
  for (int p = 0; p < RUMBLE_PATTERN_COUNT; p++) {
    Rectangle b = {area.x + (p % PATTERN_COLUMNS) * (cell + BUTTON_GAP), y + (p / PATTERN_COLUMNS) * (BUTTON_HEIGHT + BUTTON_GAP), cell, BUTTON_HEIGHT};
    if (panel_button(cp, b, RUMBLE_PATTERN_NAMES[p], r->pattern == (RumblePattern)p ? BUTTON_SELECTED : BUTTON_NORMAL, 0)) r->pattern = p;
  }
  int rows = (RUMBLE_PATTERN_COUNT + PATTERN_COLUMNS - 1) / PATTERN_COLUMNS;
  y += rows * BUTTON_HEIGHT + (rows - 1) * BUTTON_GAP + PANEL_ROW_GAP;

  char duration[16];
  snprintf(duration, sizeof(duration), "%.1f s", r->duration);
  y = panel_slider_row(cp, r->pattern == RUMBLE_RAMP && r->loop ? "Ramp length" : "Duration", duration, area, y, &r->duration, RUMBLE_MIN_DURATION, RUMBLE_MAX_DURATION, 0, false);
  r->duration = roundf(r->duration * 10) / 10;

  Rectangle play = {area.x, y, area.width - LOOP_BUTTON_WIDTH - BUTTON_GAP, BUTTON_HEIGHT};
  Rectangle loop = {play.x + play.width + BUTTON_GAP, y, LOOP_BUTTON_WIDTH, BUTTON_HEIGHT};
  float progress = r->playing ? rumble_progress(r, now) : 0;
  if (panel_button(cp, play, r->playing ? "Stop" : "Play", BUTTON_PRIMARY, progress)) {
    if (r->playing) rumble_stop(r, pad->joy, triggers);
    else rumble_start(r, now);
  }
  if (panel_button(cp, loop, "Loop", r->loop ? BUTTON_SELECTED : BUTTON_NORMAL, 0)) r->loop = !r->loop;
  return y + BUTTON_HEIGHT;
}

static float panel_power(ControlsPanel *cp, Pad *pad, Rectangle area, float y, double now) {
  PadOutputs *o = &pad->out;
  y = panel_title("Power", area, y);
  bool wired = SDL_GetJoystickConnectionState(pad->joy) == SDL_JOYSTICK_CONNECTION_WIRED;
  bool available = !wired && o->address[0];
  bool confirming = now < o->power_confirm_until;
  bool busy = now < o->powering_off_until;

  const char *label = busy ? "Powering off..." : confirming ? "Click again to power off" : "Power off";
  ButtonStyle style = !available || busy ? BUTTON_DISABLED : confirming ? BUTTON_DANGER : BUTTON_NORMAL;
  if (panel_button(cp, (Rectangle){area.x, y, area.width, BUTTON_HEIGHT}, label, style, 0)) {
    if (!confirming) {
      o->power_confirm_until = now + POWER_CONFIRM_SECONDS;
    } else {
      o->power_confirm_until = 0;
      if (power_off_start(o->address)) o->powering_off_until = now + POWER_OFF_TIMEOUT;
      else panel_error(cp, "Power off failed");
    }
  }
  y += BUTTON_HEIGHT + PANEL_LABEL_GAP;

  const char *note = wired ? "Wired. Unplug it to turn it off." : !o->address[0] ? "No Bluetooth address found for it." : "Turns it off by disconnecting it.";
  return draw_wrapped(note, area.x, y, area.width, TEXT_SMALL, COLOR_MUTED);
}

static void controls_panel_draw(ControlsPanel *cp, Pad *pad, Rectangle bounds) {
  double now = GetTime();
  if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) cp->active = NULL;
  DrawLineEx((Vector2){bounds.x, bounds.y}, (Vector2){bounds.x, bounds.y + bounds.height}, 1, COLOR_OUTLINE);

  float inner = bounds.width - 2 * PANEL_PADDING;
  Rectangle view = bounds;
  if (now < cp->error_until) {
    float error_height = wrap_text(cp->error, 0, 0, inner, TEXT_SMALL, BLANK, false) + PANEL_PADDING;
    view.height -= error_height;
    draw_wrapped(cp->error, bounds.x + PANEL_PADDING, view.y + view.height, inner, TEXT_SMALL, COLOR_WARN);
  }
  cp->clip = view;

  if (CheckCollisionPointRec(GetMousePosition(), view)) cp->scroll -= GetMouseWheelMove() * PANEL_SCROLL_STEP;
  cp->scroll = fminf(fmaxf(cp->scroll, 0), fmaxf(cp->content_height - view.height, 0));

  Rectangle area = {bounds.x + PANEL_PADDING, 0, inner, 0};
  float top = view.y + PANEL_PADDING - cp->scroll;
  float y = top;
  BeginScissorMode((int)view.x, (int)view.y, (int)view.width, (int)view.height);
  if (pad_has_light(pad)) y = panel_light_bar(cp, pad, area, y) + PANEL_SECTION_GAP;
  if (pad_has_player_leds(pad)) y = panel_player_leds(cp, pad, area, y) + PANEL_SECTION_GAP;
  if (pad_has_rumble(pad)) y = panel_rumble(cp, pad, area, y, now) + PANEL_SECTION_GAP;
  y = panel_power(cp, pad, area, y, now);
  EndScissorMode();
  cp->content_height = y - top + 2 * PANEL_PADDING;

  if (cp->content_height > view.height) {
    float thumb = view.height * view.height / cp->content_height;
    float offset = (view.height - thumb) * cp->scroll / (cp->content_height - view.height);
    DrawRectangleRec((Rectangle){bounds.x + bounds.width - PANEL_SCROLLBAR_WIDTH - 2, view.y + offset, PANEL_SCROLLBAR_WIDTH, thumb}, COLOR_OUTLINE);
  }
}
