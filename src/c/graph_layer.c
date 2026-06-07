#include "graph_layer.h"
#include "tide_data.h"

#include <math.h>

struct GraphLayer {
  Layer *layer;
  time_t center_ts;
  uint32_t width_s;
};

static GColor graph_bg_color(void) {
#ifdef PBL_COLOR
  return GColorOxfordBlue;
#else
  return GColorWhite;
#endif
}

static GColor graph_curve_color(void) {
#ifdef PBL_COLOR
  return GColorVividCerulean;
#else
  return GColorBlack;
#endif
}

static GColor graph_now_color(void) {
#ifdef PBL_COLOR
  return GColorWhite;
#else
  return GColorBlack;
#endif
}

static void draw_placeholder(GContext *ctx, GRect bounds) {
  graphics_context_set_text_color(ctx, graph_curve_color());
  const char *msg = "no tide data";
  graphics_draw_text(ctx, msg,
                     fonts_get_system_font(FONT_KEY_GOTHIC_18),
                     bounds, GTextOverflowModeWordWrap, GTextAlignmentCenter, NULL);
}

static int16_t project_x(time_t ts, time_t window_start, uint32_t width_s, int16_t graph_w) {
  if (width_s == 0) return 0;
  int64_t off = (int64_t)ts - (int64_t)window_start;
  int64_t px = (off * graph_w) / (int64_t)width_s;
  return (int16_t)px;
}

static int16_t project_y(int16_t cm, int16_t min_cm, int16_t max_cm, int16_t graph_h) {
  int32_t span = max_cm - min_cm;
  if (span <= 0) return graph_h / 2;
  int32_t off = (int32_t)cm - (int32_t)min_cm;
  // why: invert so larger values draw nearer the top.
  int32_t y = graph_h - (off * graph_h) / span;
  if (y < 0) y = 0;
  if (y > graph_h) y = graph_h;
  return (int16_t)y;
}

static void draw_dashed_now_line(GContext *ctx, int16_t x, int16_t height) {
  // why: PebbleOS has no native dashed-line; loop short segments with gaps.
  graphics_context_set_stroke_color(ctx, graph_now_color());
  graphics_context_set_stroke_width(ctx, 1);
  int16_t y = 0;
  while (y < height) {
    int16_t y2 = y + 4;
    if (y2 > height) y2 = height;
    graphics_draw_line(ctx, GPoint(x, y), GPoint(x, y2));
    y += 7;
  }
}

static void update_proc(Layer *layer, GContext *ctx) {
  GraphLayer *gl = *(GraphLayer **)layer_get_data(layer);
  GRect bounds = layer_get_bounds(layer);

  graphics_context_set_fill_color(ctx, graph_bg_color());
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);

  if (!tide_data_has_series()) {
    draw_placeholder(ctx, bounds);
    return;
  }

  int16_t graph_w = bounds.size.w;
  int16_t graph_h = bounds.size.h;
  if (graph_w <= 4 || graph_h <= 4) return;

  uint32_t width_s = gl->width_s;
  if (width_s == 0) width_s = 86400;
  time_t window_start = gl->center_ts - (time_t)(width_s / 2);
  time_t window_end = gl->center_ts + (time_t)(width_s / 2);

  int16_t min_cm, max_cm;
  if (!tide_data_min_max_in_range(window_start, window_end, &min_cm, &max_cm)) {
    draw_placeholder(ctx, bounds);
    return;
  }
  // 10% padding top/bottom.
  int32_t span = max_cm - min_cm;
  if (span < 50) span = 50;
  int16_t pad = (int16_t)(span / 10);
  min_cm -= pad;
  max_cm += pad;

  uint32_t base_ts = tide_data_base_ts();
  uint32_t step_s = tide_data_step_s();
  uint16_t count = tide_data_count();
  const int16_t *samples = tide_data_samples();

  int32_t i_lo = ((int32_t)window_start - (int32_t)base_ts) / (int32_t)step_s - 1;
  int32_t i_hi = ((int32_t)window_end - (int32_t)base_ts) / (int32_t)step_s + 2;
  if (i_lo < 0) i_lo = 0;
  if (i_hi > (int32_t)count) i_hi = count;

  graphics_context_set_stroke_color(ctx, graph_curve_color());
  graphics_context_set_stroke_width(ctx, 2);

  bool have_prev = false;
  GPoint prev = GPoint(0, 0);
  for (int32_t i = i_lo; i < i_hi; i++) {
    time_t ts = (time_t)(base_ts + (uint32_t)i * step_s);
    int16_t x = project_x(ts, window_start, width_s, graph_w);
    int16_t y = project_y(samples[i], min_cm, max_cm, graph_h);
    GPoint p = GPoint(bounds.origin.x + x, bounds.origin.y + y);
    if (have_prev) {
      graphics_draw_line(ctx, prev, p);
    }
    prev = p;
    have_prev = true;
  }

  time_t now = time(NULL);
  if (now >= window_start && now <= window_end) {
    int16_t nx = project_x(now, window_start, width_s, graph_w) + bounds.origin.x;
    draw_dashed_now_line(ctx, nx, bounds.size.h);
  }
}

GraphLayer *graph_layer_create(GRect frame) {
  GraphLayer *gl = (GraphLayer *)malloc(sizeof(GraphLayer));
  if (!gl) return NULL;
  gl->center_ts = time(NULL);
  gl->width_s = 86400;
  gl->layer = layer_create_with_data(frame, sizeof(GraphLayer *));
  *(GraphLayer **)layer_get_data(gl->layer) = gl;
  layer_set_update_proc(gl->layer, update_proc);
  return gl;
}

void graph_layer_destroy(GraphLayer *gl) {
  if (!gl) return;
  if (gl->layer) layer_destroy(gl->layer);
  free(gl);
}

Layer *graph_layer_get_layer(GraphLayer *gl) {
  return gl ? gl->layer : NULL;
}

void graph_layer_set_window(GraphLayer *gl, time_t center_ts, uint32_t width_s) {
  if (!gl) return;
  gl->center_ts = center_ts;
  gl->width_s = width_s;
  layer_mark_dirty(gl->layer);
}

void graph_layer_mark_dirty(GraphLayer *gl) {
  if (gl && gl->layer) layer_mark_dirty(gl->layer);
}
