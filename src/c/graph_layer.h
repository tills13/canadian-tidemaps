#pragma once

#include <pebble.h>

typedef struct GraphLayer GraphLayer;

GraphLayer *graph_layer_create(GRect frame);
void graph_layer_destroy(GraphLayer *gl);
Layer *graph_layer_get_layer(GraphLayer *gl);

void graph_layer_set_window(GraphLayer *gl, time_t center_ts, uint32_t width_s);
void graph_layer_mark_dirty(GraphLayer *gl);
