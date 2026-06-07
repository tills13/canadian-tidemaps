#pragma once

#include <pebble.h>

void tide_window_push(void);
void tide_window_pop(void);

void tide_window_set_station(const char *name);
void tide_window_refresh(void);
