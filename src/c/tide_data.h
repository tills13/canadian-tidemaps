#pragma once

#include <pebble.h>
#include <stdbool.h>
#include <stdint.h>

#define TIDE_MAX_SAMPLES 256

void tide_data_init(void);
void tide_data_deinit(void);

bool tide_data_alloc(uint32_t base_ts, uint32_t step_s, uint16_t sample_count);
void tide_data_clear(void);
bool tide_data_write_chunk(uint32_t seq, const uint8_t *bytes, uint16_t len);

bool tide_data_has_series(void);
uint32_t tide_data_base_ts(void);
uint32_t tide_data_step_s(void);
uint16_t tide_data_count(void);
const int16_t *tide_data_samples(void);

uint32_t tide_data_end_ts(void);

// why: returns NAN if ts outside cached range so callers can short-circuit display.
float tide_data_value_at(time_t ts);

bool tide_data_min_max_in_range(time_t from_ts, time_t to_ts, int16_t *out_min_cm, int16_t *out_max_cm);

bool tide_data_next_high(time_t after_ts, time_t *out_ts, float *out_value);
bool tide_data_next_low(time_t after_ts, time_t *out_ts, float *out_value);
