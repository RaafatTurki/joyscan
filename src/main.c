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
#include "layout.h"
#include "output_bar.h"
#include "pads.h"
#include "raw_panel.h"
#include "sensor_panel.h"
#include "status_bar.h"
#include "stick_panel.h"
#include "tab_strip.h"
#include "ui.h"

static bool raw_view = false;

static const char *CREDITS[FOOTER_LINES] = {"raafat.turki@protonmail.com", "muhammedturki@protonmail.com"};

#define FOOTER_KEY_GAP 24
#define OSD_WIDTH 300

static const char *HINTS[] = {
  "Up/Down: switch controller",
  "1-8: jump to controller",
  "V: raw view",
  "R: reset measurements",
  "Q: quit",
};

static void draw_footer(int w, int h) {
  float x = FOOTER_MARGIN;
  for (int i = 0; i < ARRAY_LEN(HINTS); i++) {
    x = draw_text_run(HINTS[i], x, h - FOOTER_MARGIN - FOOTER_TEXT_SIZE, FOOTER_TEXT_SIZE, COLOR_MUTED, FOOTER_KEY_GAP);
  }
  for (int i = 0; i < FOOTER_LINES; i++) {
    float y = h - FOOTER_MARGIN - (FOOTER_LINES - i) * FOOTER_TEXT_SIZE;
    draw_text_right(CREDITS[i], w - FOOTER_MARGIN, y, FOOTER_TEXT_SIZE, COLOR_TEXT);
  }
}

static void open_window(int w, int h, const char *title, unsigned int flags, int fps) {
  SetConfigFlags(flags);
  InitWindow(w, h, title);
  SetTargetFPS(fps);
  SetExitKey(KEY_Q);
}

#define NO_CONTROLLER_TEXT_HEIGHT 100

static void draw_no_controller(int w, int h) {
  float max_height = h - FOOTER_HEIGHT - NO_CONTROLLER_TEXT_HEIGHT - 2 * LAYOUT_PADDING;
  float ctrl_width = fminf(fminf(CTRL_SVG_WIDTH, w * 0.5f), max_height * CTRL_SVG_WIDTH / CTRL_SVG_HEIGHT);
  float ctrl_height = ctrl_width * CTRL_SVG_HEIGHT / CTRL_SVG_WIDTH;
  float top = (h - FOOTER_HEIGHT - ctrl_height - NO_CONTROLLER_TEXT_HEIGHT) / 2;
  if (ctrl_width > 0) controller_draw(NULL, NULL, NULL, (Rectangle){(w - ctrl_width) / 2, top, ctrl_width, ctrl_height}, 0.35f);

  Rectangle screen = {0, 0, (float)w, (float)h};
  float text_y = top + ctrl_height + 30;
  draw_text_centered("No controller detected", screen, text_y, 30, COLOR_TEXT);
  draw_text_centered("Connect one over USB or Bluetooth", screen, text_y + 40, 20, COLOR_MUTED);
}

static void draw_current_pad(Pads *pads, OutputBar *output_bar, int w, int h) {
  Pad *pad = &pads->pad[pads->current];
  LayoutPlan plan = layout_plan(w, h, pads, raw_view);
  Layout layout = layout_compute(w, h, plan);

  if (plan.raw) {
    raw_panel_draw(pad, layout.box[BOX_RAW]);
  } else {
    if (plan.stick_scale > 0) {
      for (int i = 0; i < STICK_COUNT; i++) stick_panel_draw(pad, i, layout.box[BOX_STICK_LEFT + i]);
    }
    Rectangle ctrl_box = layout.box[BOX_CONTROLLER];
    controller_draw(pad->gamepad, pad->smooth, &pad->diag, ctrl_box, 1);
    controller_draw_chatter(&pad->diag, ctrl_box, ctrl_box.y + ctrl_box.height - BAR_ROW_TEXT_SIZE);
    if (plan.extras) controller_draw_extras(pad->gamepad, &pad->diag, layout.box[BOX_EXTRAS]);
    sensor_panel_draw(pad->gamepad, layout.box[BOX_TOUCHPAD], layout.box[BOX_TOUCHPAD_LABELS], layout.box[BOX_MOTION]);
  }
  status_bar_draw(pad, layout.box[BOX_STATUS_BAR]);
  if (plan.output_bar_height > 0) output_bar_draw(output_bar, pad, layout.box[BOX_OUTPUT_BAR]);
  if (plan.tab_strip_height > 0) tab_strip_draw(pads, layout.box[BOX_TAB_STRIP]);
}

static void draw_app(Pads *pads, OutputBar *output_bar) {
  pads_handle_keys(pads);
  if (IsKeyPressed(KEY_V)) raw_view = !raw_view;

  int w = GetScreenWidth();
  int h = GetScreenHeight();
  ClearBackground(COLOR_BG);
  if (pads->current < 0) draw_no_controller(w, h);
  else draw_current_pad(pads, output_bar, w, h);
  draw_footer(w, h);
}

static void draw_osd(const Pads *pads) {
  ClearBackground(BLANK);
  if (pads->current < 0) return;
  const Pad *pad = &pads->pad[pads->current];
  controller_draw(pad->gamepad, pad->smooth, NULL, (Rectangle){0, 0, (float)GetScreenWidth(), (float)GetScreenHeight()}, 1);
}

static void open_osd_window(void) {
  int w = OSD_WIDTH;
  int h = (int)(w * ((float)CTRL_SVG_HEIGHT / CTRL_SVG_WIDTH));
  open_window(w, h, "joyscan-osd",
              FLAG_WINDOW_UNDECORATED | FLAG_WINDOW_TRANSPARENT | FLAG_WINDOW_TOPMOST |
              FLAG_WINDOW_MOUSE_PASSTHROUGH | FLAG_WINDOW_ALWAYS_RUN,
              120);
  int monitor = GetCurrentMonitor();
  SetWindowPosition(GetMonitorWidth(monitor) - w, GetMonitorHeight(monitor) - h);
}

static int run(bool osd) {
  if (osd) open_osd_window();
  else open_window(1280, 800, "JoyScan", FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT, 60);
  ui_apply_theme();
  controller_init(osd ? BLANK : COLOR_BG);

  Pads pads;
  pads_init(&pads, !osd);
  OutputBar output_bar = {0};

  while (!WindowShouldClose()) {
    pads_update(&pads);
    BeginDrawing();
    if (osd) draw_osd(&pads);
    else draw_app(&pads, &output_bar);
    EndDrawing();
  }

  pads_deinit(&pads);
  controller_deinit();
  CloseWindow();
  return 0;
}

int main(int argc, char *argv[]) {
  bool osd = argc > 1 && strcmp(argv[1], "--osd") == 0;
  return run(osd);
}
