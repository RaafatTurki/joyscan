#pragma once

#include <stdio.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_joystick.h>
#include "raylib.h"
#include "pads.h"
#include "ui.h"

#define STATUS_BAR_HEIGHT 44
#define STATUS_PADDING 12
#define STATUS_SEGMENT_GAP 28
#define BATTERY_ICON_WIDTH 30
#define BATTERY_ICON_HEIGHT 14
#define BATTERY_LOW_PERCENT 20

static const char *connection_name(SDL_JoystickConnectionState state) {
  switch (state) {
    case SDL_JOYSTICK_CONNECTION_WIRED: return "Wired";
    case SDL_JOYSTICK_CONNECTION_WIRELESS: return "Wireless";
    default: return NULL;
  }
}

static const char *power_state_name(SDL_PowerState state) {
  switch (state) {
    case SDL_POWERSTATE_ON_BATTERY: return "Discharging";
    case SDL_POWERSTATE_CHARGING: return "Charging";
    case SDL_POWERSTATE_CHARGED: return "Full";
    default: return NULL;
  }
}

static float draw_battery(SDL_PowerState state, int percent, float x, float center_y, int text_size) {
  bool low = state == SDL_POWERSTATE_ON_BATTERY && percent >= 0 && percent <= BATTERY_LOW_PERCENT;
  Color color = low ? COLOR_WARN : COLOR_TEXT;

  Rectangle body = {x, center_y - BATTERY_ICON_HEIGHT / 2.0f, BATTERY_ICON_WIDTH, BATTERY_ICON_HEIGHT};
  DrawRectangleLinesEx(body, 1, color);
  DrawRectangleRec((Rectangle){body.x + body.width, body.y + 4, 3, body.height - 8}, color);
  if (percent >= 0) {
    DrawRectangleRec((Rectangle){body.x + 2, body.y + 2, (body.width - 4) * percent / 100.0f, body.height - 4}, color);
  }

  char text[64];
  if (percent >= 0) snprintf(text, sizeof(text), "%d%%  %s", percent, power_state_name(state));
  else snprintf(text, sizeof(text), "%s", power_state_name(state));
  return draw_text_run(text, body.x + body.width + STATUS_PADDING, center_y - text_size / 2.0f, text_size, color, STATUS_SEGMENT_GAP);
}

static void status_bar_draw(const Pad *pad, Rectangle bounds) {
  int text_size = BODY_TEXT_SIZE;
  float center_y = bounds.y + bounds.height / 2;
  float text_y = center_y - text_size / 2.0f;

  float x = draw_text_run(SDL_GetJoystickName(pad->joy), bounds.x + STATUS_PADDING, text_y, text_size, COLOR_TEXT, STATUS_SEGMENT_GAP);
  const char *connection = connection_name(SDL_GetJoystickConnectionState(pad->joy));
  if (connection) x = draw_text_run(connection, x, text_y, text_size, COLOR_MUTED, STATUS_SEGMENT_GAP);
  if (pad->diag.rate.hz > 0) {
    char rate[16];
    snprintf(rate, sizeof(rate), "%.0f Hz", pad->diag.rate.hz);
    x = draw_text_run(rate, x, text_y, text_size, COLOR_MUTED, STATUS_SEGMENT_GAP);
  }
  int percent;
  SDL_PowerState power = SDL_GetJoystickPowerInfo(pad->joy, &percent);
  if (power_state_name(power)) x = draw_battery(power, percent, x, center_y, text_size);

  char ids[64];
  const char *layout = pad->gamepad ? SDL_GetGamepadStringForType(SDL_GetGamepadType(pad->gamepad)) : NULL;
  snprintf(ids, sizeof(ids), "%04x:%04x  %s%s", SDL_GetJoystickVendor(pad->joy), SDL_GetJoystickProduct(pad->joy),
           layout ? layout : "no mapping", layout ? " layout" : "");
  float right = bounds.x + bounds.width - STATUS_PADDING;
  if (right - MeasureText(ids, text_size) >= x) draw_text_right(ids, right, text_y, text_size, COLOR_MUTED);

  draw_bottom_border(bounds);
}
