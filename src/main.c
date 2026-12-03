#include <stdio.h>
#include <string.h>

#include "raylib.h"

#define RAYGUI_IMPLEMENTATION
#include "raygui.h"
#undef RAYGUI_IMPLEMENTATION
#define NANOSVG_IMPLEMENTATION
#include "nanosvg.h"
#define NANOSVGRAST_IMPLEMENTATION
#include "nanosvgrast.h"

#include "controller.h"
#include "controls_panel.h"
#include "layout.h"
#include "pads.h"
#include "raw_panel.h"
#include "sensor_panel.h"
#include "status_bar.h"
#include "stick_panel.h"
#include "tab_strip.h"
#include "ui.h"

static bool debug_mode = false;
static bool raw_view = false;
static bool controls_open = true;

static const char *CREDITS[FOOTER_LINES] = {"raafat.turki@protonmail.com", "muhammedturki@protonmail.com"};

#define FOOTER_KEY_GAP 24
#define OSD_WIDTH 300
#define NO_CONTROLLER_TITLE_SIZE 30

static const struct {
  const char *key, *hint, *help;
} KEYS[] = {
  {"Up/Down", "switch controller", "Cycle between connected controllers"},
  {"1-8", "jump to controller", "Jump to controller N"},
  {"V", "raw view", "Toggle the raw view (every axis, button and hat, unmapped)"},
  {"C", "controls", "Show or hide the controls panel (lights, rumble, power off)"},
  {"R", "reset measurements", "Reset measurements: traces, drift, travel, chatter"},
  {"Q", "quit", "Quit"},
};

static void draw_footer(int w, int h) {
  float x = FOOTER_MARGIN;
  for (int i = 0; i < ARRAY_LEN(KEYS); i++) {
    const char *hint = TextFormat("%s: %s", KEYS[i].key, KEYS[i].hint);
    x = draw_text_run(hint, x, h - FOOTER_MARGIN - TEXT_SMALL, TEXT_SMALL, COLOR_MUTED, FOOTER_KEY_GAP);
  }
  for (int i = 0; i < FOOTER_LINES; i++) {
    float y = h - FOOTER_MARGIN - (FOOTER_LINES - i) * TEXT_SMALL;
    draw_text_right(CREDITS[i], w - FOOTER_MARGIN, y, TEXT_SMALL, COLOR_TEXT);
  }
}

static void open_window(int w, int h, const char *title, unsigned int flags, int fps) {
  SetConfigFlags(flags);
  InitWindow(w, h, title);
  SetTargetFPS(fps);
  SetExitKey(KEY_Q);
}

static void draw_debug_layout(const Layout *layout) {
  bool print = IsKeyPressed(KEY_P);
  for (int i = 0; i < BOX_COUNT; i++) {
    Rectangle r = layout->box[i];
    if (r.width <= 0) continue;
    DrawRectangleLinesEx(r, 2, RED);
    if (print) printf("%s: %.1f %.1f %.1f %.1f\n", BOX_NAMES[i], r.x, r.y, r.width, r.height);
  }
}

#define NO_CONTROLLER_TEXT_HEIGHT 100

static void draw_no_controller(int w, int h) {
  float max_height = h - FOOTER_HEIGHT - NO_CONTROLLER_TEXT_HEIGHT - 2 * LAYOUT_PADDING;
  Vector2 ctrl_size = controller_size(NULL);
  float ctrl_width = fminf(fminf(ctrl_size.x, w * 0.5f), max_height * ctrl_size.x / ctrl_size.y);
  float ctrl_height = ctrl_width * ctrl_size.y / ctrl_size.x;
  float top = (h - FOOTER_HEIGHT - ctrl_height - NO_CONTROLLER_TEXT_HEIGHT) / 2;
  if (ctrl_width > 0) controller_draw(NULL, NULL, NULL, NULL, (Rectangle){(w - ctrl_width) / 2, top, ctrl_width, ctrl_height}, 0.35f);

  Rectangle screen = {0, 0, (float)w, (float)h};
  float text_y = top + ctrl_height + 30;
  draw_text_centered("No controller detected", screen, text_y, NO_CONTROLLER_TITLE_SIZE, COLOR_TEXT);
  draw_text_centered("Connect one over USB or Bluetooth", screen, text_y + NO_CONTROLLER_TITLE_SIZE + 10, TEXT_LARGE, COLOR_MUTED);
}

static void draw_current_pad(Pads *pads, ControlsPanel *controls, int w, int h) {
  Pad *pad = &pads->pad[pads->current];
  LayoutPlan plan = layout_plan(w, h, pads, raw_view, controls_open);
  Layout layout = layout_compute(w, h, plan);

  if (plan.raw) {
    raw_panel_draw(pad, layout.box[BOX_RAW]);
  } else {
    if (plan.stick_scale > 0) {
      for (int i = 0; i < STICK_COUNT; i++) stick_panel_draw(pad, i, layout.box[BOX_STICK_LEFT + i]);
    }
    Rectangle ctrl_box = layout.box[BOX_CONTROLLER];
    CtrlLights lights = pad_lights(pad);
    controller_draw(pad->gamepad, pad->smooth, &pad->diag, &lights, ctrl_box, 1);
    controller_draw_chatter(&pad->diag, ctrl_box, ctrl_box.y + ctrl_box.height - TEXT_NORMAL);
    if (plan.extras) controller_draw_extras(pad->gamepad, &pad->diag, layout.box[BOX_EXTRAS]);
    sensor_panel_draw(pad->gamepad, layout.box[BOX_TOUCHPAD], layout.box[BOX_GYRO], layout.box[BOX_ACCEL]);
  }
  status_bar_draw(pad, layout.box[BOX_STATUS_BAR]);
  if (plan.controls_width > 0) controls_panel_draw(controls, pad, layout.box[BOX_CONTROLS]);
  if (plan.tab_strip_height > 0) tab_strip_draw(pads, layout.box[BOX_TAB_STRIP]);
  if (debug_mode) draw_debug_layout(&layout);
}

static void draw_app(Pads *pads, ControlsPanel *controls) {
  pads_handle_keys(pads);
  if (IsKeyPressed(KEY_V)) raw_view = !raw_view;
  if (IsKeyPressed(KEY_C)) controls_open = !controls_open;
  controls_update(controls, pads);

  int w = GetScreenWidth();
  int h = GetScreenHeight();
  ClearBackground(COLOR_BG);
  if (pads->current < 0) draw_no_controller(w, h);
  else draw_current_pad(pads, controls, w, h);
  draw_footer(w, h);
}

static void draw_osd(const Pads *pads) {
  ClearBackground(BLANK);
  if (pads->current < 0) return;
  const Pad *pad = &pads->pad[pads->current];
  CtrlLights lights = pad_lights(pad);
  Vector2 size = controller_size(pad->gamepad);
  float w = (float)GetScreenWidth(), h = w * size.y / size.x;
  controller_draw(pad->gamepad, pad->smooth, NULL, &lights, (Rectangle){0, GetScreenHeight() - h, w, h}, 1);
}

static void open_osd_window(void) {
  int w = OSD_WIDTH;
  int h = (int)ceilf(w * controller_max_aspect());
  open_window(w, h, "joyscan-osd",
              FLAG_WINDOW_UNDECORATED | FLAG_WINDOW_TRANSPARENT | FLAG_WINDOW_TOPMOST |
              FLAG_WINDOW_MOUSE_PASSTHROUGH | FLAG_WINDOW_ALWAYS_RUN,
              120);
  int monitor = GetCurrentMonitor();
  SetWindowPosition(GetMonitorWidth(monitor) - w, GetMonitorHeight(monitor) - h);
}

static int run(bool osd) {
  controller_init(osd ? BLANK : COLOR_BG);
  if (osd) open_osd_window();
  else open_window(1280, 800, "JoyScan", FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT, 60);
  ui_apply_theme();

  Pads pads;
  pads_init(&pads, !osd);
  ControlsPanel controls = {0};

  while (!WindowShouldClose()) {
    pads_update(&pads);
    BeginDrawing();
    if (osd) draw_osd(&pads);
    else draw_app(&pads, &controls);
    EndDrawing();
  }

  pads_deinit(&pads);
  controller_deinit();
  ui_unload_fonts();
  CloseWindow();
  return 0;
}

static void print_usage(FILE *out, const char *prog) {
  fprintf(out,
    "Usage: %s [options]\n"
    "\n"
    "Visualize controller buttons, sticks, triggers and sensors in real time.\n"
    "\n"
    "Options:\n"
    "  --osd       Show a small transparent, always-on-top, click-through overlay\n"
    "              of the controller in the bottom-right corner (for streaming)\n"
    "  --debug     Outline layout boxes (press P to print them) and enable DEBUG logs\n"
    "  -h, --help  Show this help and exit\n"
    "\n"
    "Keys:\n",
    prog);
  for (int i = 0; i < ARRAY_LEN(KEYS); i++) fprintf(out, "  %-11s %s\n", KEYS[i].key, KEYS[i].help);
}

int main(int argc, char *argv[]) {
  bool osd = false;
  for (int i = 1; i < argc; i++) {
    if (strcmp(argv[i], "--osd") == 0) osd = true;
    else if (strcmp(argv[i], "--debug") == 0) debug_mode = true;
    else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
      print_usage(stdout, argv[0]);
      return 0;
    } else {
      fprintf(stderr, "%s: unknown option '%s'\n\n", argv[0], argv[i]);
      print_usage(stderr, argv[0]);
      return 2;
    }
  }
  if (debug_mode) SetTraceLogLevel(LOG_DEBUG);
  return run(osd);
}
