#include "raylib.h"

#include "input.h"
#include "pads.h"
#include "ui.h"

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

static void draw_no_controller(int w, int h) {
  Rectangle screen = {0, 0, (float)w, (float)h};
  float text_y = (h - FOOTER_HEIGHT) / 2.0f - 35;
  draw_text_centered("No controller detected", screen, text_y, 30, COLOR_TEXT);
  draw_text_centered("Connect one over USB or Bluetooth", screen, text_y + 40, 20, COLOR_MUTED);
}

static void draw_current_pad(const Pads *pads, int w, int h) {
  const Pad *pad = &pads->pad[pads->current];
  Rectangle screen = {0, 0, (float)w, (float)h};
  float y = (h - FOOTER_HEIGHT) / 2.0f - 60;
  draw_text_centered(SDL_GetJoystickName(pad->joy), screen, y, 30, COLOR_TEXT);
  for (int i = 0; i < STICK_COUNT; i++) {
    const Stick *s = &STICKS[i];
    Vector2 pos = gamepad_stick(pad->gamepad, s);
    const char *text = TextFormat("%s  %+.3f %+.3f    %s %.3f", s->name, pos.x, pos.y, s->trigger_name, gamepad_trigger(pad->gamepad, s));
    draw_text_centered(text, screen, y + 50 + i * 30, TEXT_SIZE, COLOR_MUTED);
  }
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

  Pads pads;
  pads_init(&pads);

  while (!WindowShouldClose()) {
    pads_update(&pads);
    BeginDrawing();
    draw_app(&pads);
    EndDrawing();
  }

  pads_deinit(&pads);
  CloseWindow();
  return 0;
}

int main(void) {
  return run();
}
