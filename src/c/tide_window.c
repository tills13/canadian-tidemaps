#include "tide_window.h"
#include "graph_layer.h"
#include "stats_layer.h"
#include "storage.h"
#include "tide_data.h"

#include <string.h>

static Window *s_window = NULL;
static Layer *s_header_layer = NULL;
static GraphLayer *s_graph = NULL;
static StatsLayer *s_stats = NULL;

static char s_station_name[STATION_NAME_MAX_LEN] = {0};
static uint32_t s_window_width_s = 86400;
static time_t s_center_ts = 0;

static GColor header_bg_color(void) {
#ifdef PBL_COLOR
  return GColorDukeBlue;
#else
  return GColorBlack;
#endif
}

static GColor header_fg_color(void) {
#ifdef PBL_COLOR
  return GColorWhite;
#else
  return GColorWhite;
#endif
}

static void header_update_proc(Layer *layer, GContext *ctx) {
  GRect bounds = layer_get_bounds(layer);
  graphics_context_set_fill_color(ctx, header_bg_color());
  graphics_fill_rect(ctx, bounds, 0, GCornerNone);
  graphics_context_set_text_color(ctx, header_fg_color());

  const char *name = s_station_name[0] ? s_station_name : "Tides";
  GFont name_font = fonts_get_system_font(FONT_KEY_GOTHIC_18_BOLD);

  int16_t right_w = 40;
  GRect name_rect = GRect(bounds.origin.x + 4, bounds.origin.y + 2,
                          bounds.size.w - right_w - 8, bounds.size.h - 4);
  graphics_draw_text(ctx, name, name_font, name_rect,
                     GTextOverflowModeTrailingEllipsis,
                     PBL_IF_ROUND_ELSE(GTextAlignmentCenter, GTextAlignmentLeft), NULL);

  const char *label = (s_window_width_s == 86400) ? "24h" : "48h";
  GRect label_rect = GRect(bounds.origin.x + bounds.size.w - right_w - 4,
                           bounds.origin.y + 2, right_w, bounds.size.h - 4);
  GFont label_font = fonts_get_system_font(FONT_KEY_GOTHIC_18);
  graphics_draw_text(ctx, label, label_font, label_rect,
                     GTextOverflowModeTrailingEllipsis, GTextAlignmentRight, NULL);
}

static void clamp_center(void) {
  if (!tide_data_has_series()) return;
  time_t lo = (time_t)tide_data_base_ts() + (time_t)(s_window_width_s / 2);
  time_t hi = (time_t)tide_data_end_ts() - (time_t)(s_window_width_s / 2);
  if (lo > hi) {
    // Window wider than series — center on the middle of the series.
    s_center_ts = (time_t)((tide_data_base_ts() + tide_data_end_ts()) / 2);
    return;
  }
  if (s_center_ts < lo) s_center_ts = lo;
  if (s_center_ts > hi) s_center_ts = hi;
}

static void apply_window(void) {
  clamp_center();
  if (s_graph) graph_layer_set_window(s_graph, s_center_ts, s_window_width_s);
  if (s_header_layer) layer_mark_dirty(s_header_layer);
  if (s_stats) stats_layer_mark_dirty(s_stats);
}

static void select_click(ClickRecognizerRef recognizer, void *context) {
  s_window_width_s = (s_window_width_s == 86400) ? 172800 : 86400;
  apply_window();
}

static void up_click(ClickRecognizerRef recognizer, void *context) {
  s_center_ts -= (time_t)(s_window_width_s / 4);
  apply_window();
}

static void down_click(ClickRecognizerRef recognizer, void *context) {
  s_center_ts += (time_t)(s_window_width_s / 4);
  apply_window();
}

static void click_config_provider(void *context) {
  window_single_click_subscribe(BUTTON_ID_SELECT, select_click);
  window_single_click_subscribe(BUTTON_ID_UP, up_click);
  window_single_click_subscribe(BUTTON_ID_DOWN, down_click);
}

static void window_load(Window *window) {
  Layer *root = window_get_root_layer(window);
  GRect bounds = layer_get_bounds(root);

  int16_t h = bounds.size.h;
  int16_t w = bounds.size.w;

  // why: header proportions scale to platform; emery 200x228 -> ~28/120/80.
  int16_t header_h = (int16_t)((h * 28) / 228);
  if (header_h < 22) header_h = 22;
  int16_t stats_h = (int16_t)((h * 80) / 228);
  if (stats_h < 56) stats_h = 56;
  int16_t graph_h = h - header_h - stats_h;
  if (graph_h < 40) {
    graph_h = 40;
    stats_h = h - header_h - graph_h;
  }

  s_header_layer = layer_create(GRect(0, 0, w, header_h));
  layer_set_update_proc(s_header_layer, header_update_proc);
  layer_add_child(root, s_header_layer);

  s_graph = graph_layer_create(GRect(0, header_h, w, graph_h));
  layer_add_child(root, graph_layer_get_layer(s_graph));

  s_stats = stats_layer_create(GRect(0, header_h + graph_h, w, stats_h));
  layer_add_child(root, stats_layer_get_layer(s_stats));

  s_center_ts = time(NULL);
  apply_window();
}

static void window_unload(Window *window) {
  if (s_header_layer) { layer_destroy(s_header_layer); s_header_layer = NULL; }
  if (s_graph) { graph_layer_destroy(s_graph); s_graph = NULL; }
  if (s_stats) { stats_layer_destroy(s_stats); s_stats = NULL; }
}

void tide_window_push(void) {
  if (s_window) return;
  s_window = window_create();
#ifdef PBL_COLOR
  window_set_background_color(s_window, GColorOxfordBlue);
#else
  window_set_background_color(s_window, GColorWhite);
#endif
  window_set_window_handlers(s_window, (WindowHandlers){
    .load = window_load,
    .unload = window_unload,
  });
  window_set_click_config_provider(s_window, click_config_provider);
  window_stack_push(s_window, true);
}

void tide_window_pop(void) {
  if (!s_window) return;
  window_stack_remove(s_window, false);
  window_destroy(s_window);
  s_window = NULL;
}

void tide_window_set_station(const char *name) {
  if (!name) {
    s_station_name[0] = '\0';
  } else {
    strncpy(s_station_name, name, sizeof(s_station_name) - 1);
    s_station_name[sizeof(s_station_name) - 1] = '\0';
  }
  if (s_header_layer) layer_mark_dirty(s_header_layer);
}

void tide_window_refresh(void) {
  apply_window();
}
