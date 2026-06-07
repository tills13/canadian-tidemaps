#pragma once

#include <pebble.h>
#include <stdbool.h>
#include <stdint.h>

#define STORAGE_KEY_STATION_ID    0
#define STORAGE_KEY_STATION_NAME  1
#define STORAGE_KEY_SERIES_BASE   2
#define STORAGE_KEY_SERIES_STEP   3
#define STORAGE_KEY_SERIES_BYTES  4
#define STORAGE_KEY_SERIES_FETCH  5

#define STATION_ID_MAX_LEN   32
#define STATION_NAME_MAX_LEN 48

bool storage_load_station(char *id_out, size_t id_len, char *name_out, size_t name_len);
void storage_save_station(const char *id, const char *name);

bool storage_load_series(void);
void storage_save_series(void);

uint32_t storage_series_fetch_ts(void);
void storage_set_series_fetch_ts(uint32_t ts);
bool storage_series_is_fresh(uint32_t max_age_s);
