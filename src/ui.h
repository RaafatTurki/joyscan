#pragma once

#include <math.h>
#include <stdio.h>
#include "raylib.h"
#include "raygui.h"

#define ARRAY_LEN(a) (int)(sizeof(a) / sizeof((a)[0]))

#define COLOR_BG (Color){0, 0, 0, 255}
#define COLOR_OUTLINE (Color){78, 89, 111, 255}
#define COLOR_PRESS (Color){255, 255, 255, 255}
#define COLOR_TEXT (Color){255, 255, 255, 255}
#define COLOR_MUTED (Color){150, 160, 180, 255}
#define COLOR_WARN (Color){235, 87, 87, 255}

#define BODY_TEXT_SIZE 22
#define BAR_ROW_TEXT_SIZE 17
#define BAR_ROW_HEIGHT 22
#define BAR_HEIGHT 10
#define BAR_VALUE_WIDTH 64
#define FONT_CACHE_SIZE 64
#define FONT_GLYPH_PADDING 4
#define FONT_GAMMA 1.6f
#define MIN_TEXT_SIZE 12

static unsigned char FONT_DATA[] = {
#include "font_ttf.inc"
};

static Font font_cache[FONT_CACHE_SIZE];

static int text_size(float size) {
  int px = (int)roundf(size);
  return px < MIN_TEXT_SIZE ? MIN_TEXT_SIZE : px;
}

static Font load_font(int px) {
  unsigned char gamma[256];
  for (int i = 0; i < 256; i++) gamma[i] = (unsigned char)roundf(255 * powf(i / 255.0f, 1 / FONT_GAMMA));

  Font font = {.baseSize = px, .glyphPadding = FONT_GLYPH_PADDING};
  font.glyphs = LoadFontData(FONT_DATA, sizeof(FONT_DATA), px, NULL, 0, FONT_DEFAULT, &font.glyphCount);
  for (int i = 0; i < font.glyphCount; i++) {
    Image *img = &font.glyphs[i].image;
    unsigned char *data = img->data;
    for (int j = 0; j < img->width * img->height; j++) data[j] = gamma[data[j]];
  }
  Image atlas = GenImageFontAtlas(font.glyphs, &font.recs, font.glyphCount, px, FONT_GLYPH_PADDING, 0);
  font.texture = LoadTextureFromImage(atlas);
  UnloadImage(atlas);
  SetTextureFilter(font.texture, TEXTURE_FILTER_BILINEAR);
  return font;
}

static Font ui_font(int px) {
  int i = px < 1 ? 1 : px >= FONT_CACHE_SIZE ? FONT_CACHE_SIZE - 1 : px;
  if (font_cache[i].texture.id == 0) font_cache[i] = load_font(i);
  return font_cache[i];
}

static void ui_unload_fonts(void) {
  for (int i = 0; i < FONT_CACHE_SIZE; i++) {
    if (font_cache[i].texture.id != 0) UnloadFont(font_cache[i]);
    font_cache[i] = (Font){0};
  }
}

static int measure_text(const char *text, int size) {
  int px = text_size(size);
  return (int)ceilf(MeasureTextEx(ui_font(px), text, (float)px, 0).x);
}

static void draw_text(const char *text, float x, float y, int size, Color color) {
  int px = text_size(size);
  DrawTextEx(ui_font(px), text, (Vector2){roundf(x), roundf(y - (px - size) / 2.0f)}, (float)px, 0, color);
}

static void ui_apply_theme(void) {
  GuiSetStyle(DEFAULT, BORDER_COLOR_NORMAL, ColorToInt(COLOR_OUTLINE));
  GuiSetStyle(DEFAULT, BASE_COLOR_NORMAL, ColorToInt(COLOR_BG));
  GuiSetStyle(DEFAULT, TEXT_COLOR_NORMAL, ColorToInt(COLOR_TEXT));
  GuiSetStyle(DEFAULT, BORDER_COLOR_FOCUSED, ColorToInt(COLOR_PRESS));
  GuiSetStyle(DEFAULT, BASE_COLOR_FOCUSED, ColorToInt(COLOR_OUTLINE));
  GuiSetStyle(DEFAULT, TEXT_COLOR_FOCUSED, ColorToInt(COLOR_TEXT));
  GuiSetStyle(DEFAULT, BORDER_COLOR_PRESSED, ColorToInt(COLOR_PRESS));
  GuiSetStyle(DEFAULT, BASE_COLOR_PRESSED, ColorToInt(COLOR_PRESS));
  GuiSetStyle(DEFAULT, TEXT_COLOR_PRESSED, ColorToInt(COLOR_BG));
  GuiSetStyle(DEFAULT, LINE_COLOR, ColorToInt(COLOR_OUTLINE));
  GuiSetStyle(DEFAULT, BACKGROUND_COLOR, ColorToInt(COLOR_BG));

  GuiSetFont(ui_font(BODY_TEXT_SIZE));
  GuiSetStyle(DEFAULT, TEXT_SIZE, BODY_TEXT_SIZE);
  GuiSetStyle(DEFAULT, TEXT_SPACING, 0);
  GuiEnableTooltip();
}

static void draw_text_centered(const char *text, Rectangle bounds, float y, int size, Color color) {
  draw_text(text, bounds.x + (bounds.width - measure_text(text, size)) / 2.0f, y, size, color);
}

static void draw_text_right(const char *text, float right, float y, int size, Color color) {
  draw_text(text, right - measure_text(text, size), y, size, color);
}

static float draw_text_run(const char *text, float x, float y, int size, Color color, float gap) {
  draw_text(text, x, y, size, color);
  return x + measure_text(text, size) + gap;
}

static void draw_bottom_border(Rectangle r) {
  DrawLineEx((Vector2){r.x, r.y + r.height}, (Vector2){r.x + r.width, r.y + r.height}, 1, COLOR_OUTLINE);
}

static void draw_center_bar(Rectangle bar, float value, float range) {
  float fraction = fmaxf(-1, fminf(1, value / range));
  float mid = bar.x + bar.width / 2;
  float fill = bar.width / 2 * fabsf(fraction);
  DrawRectangleRec((Rectangle){fraction < 0 ? mid - fill : mid, bar.y, fill, bar.height}, COLOR_PRESS);
  DrawRectangleLinesEx(bar, 1, COLOR_OUTLINE);
  DrawLineV((Vector2){mid, bar.y - 2}, (Vector2){mid, bar.y + bar.height + 2}, COLOR_MUTED);
}

static void draw_bar_tick(Rectangle bar, float fraction) {
  float x = bar.x + bar.width * fminf(fmaxf(fraction, 0), 1);
  DrawLineEx((Vector2){x, bar.y - 4}, (Vector2){x, bar.y + bar.height + 4}, 2, COLOR_MUTED);
}

static Rectangle bar_row_bar(Rectangle bounds, float y, float label_width) {
  return (Rectangle){
    bounds.x + label_width,
    y + (BAR_ROW_TEXT_SIZE - BAR_HEIGHT) / 2.0f,
    bounds.width - label_width - BAR_VALUE_WIDTH,
    BAR_HEIGHT,
  };
}

static void draw_label_value(const char *label, const char *fmt, float value, float left, float right, float y, int size) {
  char text[16];
  snprintf(text, sizeof(text), fmt, value);
  draw_text(label, left, y, size, COLOR_MUTED);
  draw_text_right(text, right, y, size, COLOR_TEXT);
}

static void draw_label_pair(const char *label, const char *fmt, float value, float center_x, float y, int size) {
  char text[16];
  snprintf(text, sizeof(text), fmt, 0.0f);
  float label_width = measure_text(label, size) + size / 3.0f;
  float value_width = measure_text(text, size);
  float x = center_x - (label_width + value_width) / 2;
  snprintf(text, sizeof(text), fmt, value);
  draw_text(label, x, y, size, COLOR_MUTED);
  draw_text_right(text, x + label_width + value_width, y, size, COLOR_TEXT);
}

static float draw_bar_row(const char *label, float value, float range, const char *fmt, Rectangle bounds, float y, float label_width) {
  draw_label_value(label, fmt, value, bounds.x, bounds.x + bounds.width, y, BAR_ROW_TEXT_SIZE);
  draw_center_bar(bar_row_bar(bounds, y, label_width), value, range);
  return y + BAR_ROW_HEIGHT;
}
