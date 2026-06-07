#include "stats_layer.h"
#include "tide_data.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

struct StatsLayer {
  Layer *layer;
};

static GColor stats_bg_color(void) {
#ifdef PBL_COLOR
  return GColorBlack;
#else
  return GColorWhite;
#endif
}

static GColor stats_fg_color(void) {
#ifdef PBL_COLOR
  return GColorWhite;
#else
  return GColorBlack;
#endif
}

static void format_value(char *out, size_t cap, float v) {
  if (isnan(v)) {
    snprintf(out, cap, "--");
    return;
  }
  int whole = (int)v;
  int frac = (int)((v - (float)whole) * 10.0f);
  if (frac < 0) frac = -frac;
  snprintf(out, cap, "%d.%d m", whole, frac);
}

static void format_time(char *out, size_t cap, time_t ts) {
  struct tm *t = localtime(&ts);
  strftime(out, cap, "%H:%M", t);
}

static void draw_row(GContext *ctx, GRect row, const char *label, const char *value, const char *time_str) {
  GFont label_font = fonts_get_system_font(FONT_KEY_GOTHIC_14);
  GFont value_font = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);
  GFont time_font = fonts_get_system_font(FONT_KEY_GOTHIC_18);

  graphics_context_set_text_color(ctx, stats_fg_color());

  GRect label_rect = GRect(row.origin.x + 4, row.origin.y, 44, row.size.h);
  graphics_draw_text(ctx, label, label_font, label_rect,
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  GRect value_rect = GRect(row.origin.x + 48, row.origin.y - 2, 80, row.size.h);
  graphics_draw_text(ctx, value, value_font, value_rect,
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentLeft, NULL);

  if (time_str && time_str[0]) {
    int16_t right_w = 56;
    GRect time_rect = GRect(row.origin.x + row.size.w - right_w - 4,
                            row.origin.y - 2, right_w, row.size.h);
    graphics_draw_text(ctx, time_str, time_font, time_rect,
                       GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);
  }
}

static void update_proc(Layer *layer, GContext *ctx) {
  GRect bounds = layer_get_bounds(layer);
  graphics_context_set_fill_color(ctx, stats_bg_color());
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);

  int16_t row_h = bounds.size.h / 3;
  GRect r_now = GRect(bounds.origin.x, bounds.origin.y, bounds.size.w, row_h);
  GRect r_hi = GRect(bounds.origin.x, bounds.origin.y + row_h, bounds.size.w, row_h);
  GRect r_lo = GRect(bounds.origin.x, bounds.origin.y + 2 * row_h, bounds.size.w, row_h);

  if (!tide_data_has_series()) {
    graphics_context_set_text_color(ctx, stats_fg_color());
    graphics_draw_text(ctx, "no data",
                       fonts_get_system_font(FONT_KEY_GOTHIC_18),
                       bounds, GTextOverflowModeWordWrap, GTextAlignmentCenter, NULL);
    return;
  }

  time_t now = time(NULL);
  char now_val[16];
  format_value(now_val, sizeof(now_val), tide_data_value_at(now));
  draw_row(ctx, r_now, "NOW", now_val, "");

  time_t hi_ts;
  float hi_v;
  if (tide_data_next_high(now, &hi_ts, &hi_v)) {
    char hi_val[16];
    char hi_t[8];
    format_value(hi_val, sizeof(hi_val), hi_v);
    format_time(hi_t, sizeof(hi_t), hi_ts);
    draw_row(ctx, r_hi, "HIGH", hi_val, hi_t);
  } else {
    draw_row(ctx, r_hi, "HIGH", "--", "");
  }

  time_t lo_ts;
  float lo_v;
  if (tide_data_next_low(now, &lo_ts, &lo_v)) {
    char lo_val[16];
    char lo_t[8];
    format_value(lo_val, sizeof(lo_val), lo_v);
    format_time(lo_t, sizeof(lo_t), lo_ts);
    draw_row(ctx, r_lo, "LOW", lo_val, lo_t);
  } else {
    draw_row(ctx, r_lo, "LOW", "--", "");
  }
}

StatsLayer *stats_layer_create(GRect frame) {
  StatsLayer *sl = (StatsLayer *)malloc(sizeof(StatsLayer));
  if (!sl) return NULL;
  sl->layer = layer_create(frame);
  layer_set_update_proc(sl->layer, update_proc);
  return sl;
}

void stats_layer_destroy(StatsLayer *sl) {
  if (!sl) return;
  if (sl->layer) layer_destroy(sl->layer);
  free(sl);
}

Layer *stats_layer_get_layer(StatsLayer *sl) {
  return sl ? sl->layer : NULL;
}

void stats_layer_mark_dirty(StatsLayer *sl) {
  if (sl && sl->layer) layer_mark_dirty(sl->layer);
}
