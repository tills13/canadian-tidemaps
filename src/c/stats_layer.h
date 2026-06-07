#pragma once

#include <pebble.h>

typedef struct StatsLayer StatsLayer;

StatsLayer *stats_layer_create(GRect frame);
void stats_layer_destroy(StatsLayer *sl);
Layer *stats_layer_get_layer(StatsLayer *sl);

void stats_layer_mark_dirty(StatsLayer *sl);
