#include "raylib.h"

#define NANOSVG_IMPLEMENTATION
#include "nanosvg.h"
#define NANOSVGRAST_IMPLEMENTATION
#include "nanosvgrast.h"

#include "controller.h"
#include "pads.h"
#include "ui.h"

#define LAYOUT_PADDING 30
#define FOOTER_TEXT_SIZE 10
#define FOOTER_MARGIN 10
#define FOOTER_LINES 2
#define FOOTER_HEIGHT (FOOTER_MARGIN + FOOTER_LINES * FOOTER_TEXT_SIZE)

static const char *CREDITS[FOOTER_LINES] = {"raafat.turki@protonmail.com", "muhammedturki@protonmail.com"};

#define FOOTER_KEY_GAP 24

static const char *HINTS[] = {
  "Up/Down: switch controller",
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

#define NO_CONTROLLER_TEXT_HEIGHT 100

static void draw_no_controller(int w, int h) {
  float max_height = h - FOOTER_HEIGHT - NO_CONTROLLER_TEXT_HEIGHT - 2 * LAYOUT_PADDING;
  float ctrl_width = fminf(fminf(CTRL_SVG_WIDTH, w * 0.5f), max_height * CTRL_SVG_WIDTH / CTRL_SVG_HEIGHT);
  float ctrl_height = ctrl_width * CTRL_SVG_HEIGHT / CTRL_SVG_WIDTH;
  float top = (h - FOOTER_HEIGHT - ctrl_height - NO_CONTROLLER_TEXT_HEIGHT) / 2;
  if (ctrl_width > 0) controller_draw(NULL, NULL, (Rectangle){(w - ctrl_width) / 2, top, ctrl_width, ctrl_height}, 0.35f);

  Rectangle screen = {0, 0, (float)w, (float)h};
  float text_y = top + ctrl_height + 30;
  draw_text_centered("No controller detected", screen, text_y, 30, COLOR_TEXT);
  draw_text_centered("Connect one over USB or Bluetooth", screen, text_y + 40, 20, COLOR_MUTED);
}

static void draw_current_pad(Pads *pads, int w, int h) {
  Pad *pad = &pads->pad[pads->current];
  float max_width = w - 2 * LAYOUT_PADDING;
  float max_height = h - FOOTER_HEIGHT - 2 * LAYOUT_PADDING;
  float ctrl_width = fmaxf(fminf(fminf(CTRL_SVG_WIDTH, max_width), max_height * CTRL_SVG_WIDTH / CTRL_SVG_HEIGHT), 0);
  float ctrl_height = ctrl_width * CTRL_SVG_HEIGHT / CTRL_SVG_WIDTH;
  Rectangle area = {(w - ctrl_width) / 2, (h - FOOTER_HEIGHT - ctrl_height) / 2, ctrl_width, ctrl_height};
  controller_draw(pad->gamepad, pad->smooth, area, 1);
}

static void draw_app(Pads *pads) {
  pads_handle_keys(pads);

  int w = GetScreenWidth();
  int h = GetScreenHeight();
  ClearBackground(COLOR_BG);
  if (pads->current < 0) draw_no_controller(w, h);
  else draw_current_pad(pads, w, h);
  draw_footer(w, h);
}

static int run(void) {
  SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT);
  InitWindow(1280, 800, "JoyScan");
  SetTargetFPS(60);
  SetExitKey(KEY_Q);
  controller_init();

  Pads pads;
  pads_init(&pads);

  while (!WindowShouldClose()) {
    pads_update(&pads);
    BeginDrawing();
    draw_app(&pads);
    EndDrawing();
  }

  pads_deinit(&pads);
  controller_deinit();
  CloseWindow();
  return 0;
}

int main(void) {
  return run();
}
