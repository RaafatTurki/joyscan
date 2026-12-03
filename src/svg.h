#pragma once

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "raylib.h"
#include "nanosvg.h"
#include "nanosvgrast.h"

typedef struct {
  NSVGshape *shape;
  NSVGpaint fill;
  NSVGpaint stroke;
  float *pts;
} SvgShape;

typedef struct {
  const char *name;
  NSVGimage *image;
  NSVGrasterizer *rast;
  int width;
  int height;
  unsigned char *pixels;
  SvgShape *shapes;
  int shape_count;
} SvgDoc;

static unsigned int svg_color(Color c) {
  return NSVG_RGB(c.r, c.g, c.b) | ((unsigned int)c.a << 24);
}

static SvgDoc svg_load(const char *name, char *data, int width) {
  SvgDoc doc = {.name = name, .width = width};
  doc.image = nsvgParse(data, "px", 96.0f);
  if (!doc.image || doc.image->width <= 0 || doc.image->height <= 0) TraceLog(LOG_FATAL, "JOYSCAN: Failed to parse %s", name);
  doc.height = (int)lroundf(width * doc.image->height / doc.image->width);
  doc.rast = nsvgCreateRasterizer();
  doc.pixels = calloc((size_t)doc.width * doc.height, 4);

  for (NSVGshape *s = doc.image->shapes; s; s = s->next) doc.shape_count++;
  doc.shapes = calloc(doc.shape_count, sizeof(SvgShape));

  SvgShape *shape = doc.shapes;
  for (NSVGshape *s = doc.image->shapes; s; s = s->next, shape++) {
    int count = 0;
    for (NSVGpath *p = s->paths; p; p = p->next) count += p->npts * 2;

    *shape = (SvgShape){.shape = s, .fill = s->fill, .stroke = s->stroke, .pts = malloc(sizeof(float) * count)};
    float *dst = shape->pts;
    for (NSVGpath *p = s->paths; p; dst += p->npts * 2, p = p->next) memcpy(dst, p->pts, sizeof(float) * p->npts * 2);
  }
  return doc;
}

static SvgShape *svg_find(SvgDoc *doc, const char *id) {
  for (int i = 0; i < doc->shape_count; i++) {
    if (strcmp(doc->shapes[i].shape->id, id) == 0) return &doc->shapes[i];
  }
  return NULL;
}

static SvgShape *svg_shape(SvgDoc *doc, const char *id) {
  SvgShape *s = svg_find(doc, id);
  if (s) return s;
  TraceLog(LOG_FATAL, "JOYSCAN: %s has no shape with id '%s'", doc->name, id);
  return NULL;
}

static float svg_radius(const SvgShape *s) {
  const float *b = s->shape->bounds;
  return fmaxf(b[2] - b[0], b[3] - b[1]) / 2;
}

static void svg_reset(SvgDoc *doc) {
  for (SvgShape *s = doc->shapes; s < doc->shapes + doc->shape_count; s++) {
    s->shape->fill = s->fill;
    s->shape->stroke = s->stroke;
  }
}

static void svg_commit(SvgDoc *doc) {
  for (SvgShape *s = doc->shapes; s < doc->shapes + doc->shape_count; s++) {
    s->fill = s->shape->fill;
    s->stroke = s->shape->stroke;
  }
}

static void svg_set_fill(SvgShape *s, Color color) {
  s->shape->fill.type = NSVG_PAINT_COLOR;
  s->shape->fill.color = svg_color(color);
}

static void svg_set_stroke(SvgShape *s, Color color) {
  s->shape->stroke.type = NSVG_PAINT_COLOR;
  s->shape->stroke.color = svg_color(color);
}

static void svg_hide(SvgShape *s) {
  s->shape->fill.type = NSVG_PAINT_NONE;
  s->shape->stroke.type = NSVG_PAINT_NONE;
}

static void svg_translate(SvgShape *s, float dx, float dy) {
  const float *src = s->pts;
  for (NSVGpath *p = s->shape->paths; p; p = p->next) {
    for (int i = 0; i < p->npts * 2; i += 2, src += 2) {
      p->pts[i] = src[0] + dx;
      p->pts[i + 1] = src[1] + dy;
    }
  }
}

static void svg_rasterize(SvgDoc *doc) {
  float scale = fminf((float)doc->width / doc->image->width, (float)doc->height / doc->image->height);
  nsvgRasterize(doc->rast, doc->image, 0, 0, scale, doc->pixels, doc->width, doc->height, doc->width * 4);
}

static void svg_unload(SvgDoc *doc) {
  for (int i = 0; i < doc->shape_count; i++) free(doc->shapes[i].pts);
  free(doc->shapes);
  nsvgDeleteRasterizer(doc->rast);
  nsvgDelete(doc->image);
  free(doc->pixels);
}
