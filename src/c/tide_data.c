#include "tide_data.h"

#include <math.h>
#include <string.h>

static int16_t *s_samples = NULL;
static uint16_t s_count = 0;
static uint16_t s_capacity = 0;
static uint32_t s_base_ts = 0;
static uint32_t s_step_s = 0;

void tide_data_init(void) {
  s_samples = NULL;
  s_count = 0;
  s_capacity = 0;
  s_base_ts = 0;
  s_step_s = 0;
}

void tide_data_deinit(void) {
  if (s_samples) {
    free(s_samples);
    s_samples = NULL;
  }
  s_count = 0;
  s_capacity = 0;
}

void tide_data_clear(void) {
  tide_data_deinit();
  s_base_ts = 0;
  s_step_s = 0;
}

bool tide_data_alloc(uint32_t base_ts, uint32_t step_s, uint16_t sample_count) {
  if (sample_count == 0 || sample_count > TIDE_MAX_SAMPLES) {
    return false;
  }
  if (step_s == 0) {
    return false;
  }
  if (s_samples) {
    free(s_samples);
    s_samples = NULL;
  }
  s_samples = (int16_t *)malloc((size_t)sample_count * sizeof(int16_t));
  if (!s_samples) {
    s_capacity = 0;
    s_count = 0;
    return false;
  }
  memset(s_samples, 0, (size_t)sample_count * sizeof(int16_t));
  s_capacity = sample_count;
  s_count = sample_count;
  s_base_ts = base_ts;
  s_step_s = step_s;
  return true;
}

bool tide_data_write_chunk(uint32_t seq, const uint8_t *bytes, uint16_t len) {
  if (!s_samples || !bytes) {
    return false;
  }
  // why: wire format is LE int16 pairs; 64 samples per chunk = 128 bytes max.
  uint32_t sample_offset = seq * 64;
  uint16_t samples_in_chunk = len / 2;
  if (sample_offset + samples_in_chunk > s_capacity) {
    return false;
  }
  for (uint16_t i = 0; i < samples_in_chunk; i++) {
    uint8_t lo = bytes[i * 2];
    uint8_t hi = bytes[i * 2 + 1];
    s_samples[sample_offset + i] = (int16_t)((uint16_t)lo | ((uint16_t)hi << 8));
  }
  return true;
}

bool tide_data_has_series(void) {
  return s_samples != NULL && s_count > 0 && s_step_s > 0;
}

uint32_t tide_data_base_ts(void) { return s_base_ts; }
uint32_t tide_data_step_s(void) { return s_step_s; }
uint16_t tide_data_count(void) { return s_count; }
const int16_t *tide_data_samples(void) { return s_samples; }

uint32_t tide_data_end_ts(void) {
  if (s_count == 0) return s_base_ts;
  return s_base_ts + (uint32_t)(s_count - 1) * s_step_s;
}

float tide_data_value_at(time_t ts) {
  if (!tide_data_has_series()) return NAN;
  if ((uint32_t)ts < s_base_ts) return NAN;
  uint32_t end_ts = tide_data_end_ts();
  if ((uint32_t)ts > end_ts) return NAN;

  uint32_t offset = (uint32_t)ts - s_base_ts;
  uint32_t idx = offset / s_step_s;
  if (idx >= (uint32_t)(s_count - 1)) {
    return (float)s_samples[s_count - 1] / 100.0f;
  }
  uint32_t rem = offset - idx * s_step_s;
  float frac = (float)rem / (float)s_step_s;
  float a = (float)s_samples[idx];
  float b = (float)s_samples[idx + 1];
  return (a + (b - a) * frac) / 100.0f;
}

bool tide_data_min_max_in_range(time_t from_ts, time_t to_ts, int16_t *out_min_cm, int16_t *out_max_cm) {
  if (!tide_data_has_series()) return false;
  if (from_ts >= to_ts) return false;

  int32_t lo_off = (int32_t)from_ts - (int32_t)s_base_ts;
  int32_t hi_off = (int32_t)to_ts - (int32_t)s_base_ts;
  int32_t i_lo = lo_off / (int32_t)s_step_s;
  int32_t i_hi = hi_off / (int32_t)s_step_s + 1;
  if (i_lo < 0) i_lo = 0;
  if (i_hi > (int32_t)s_count) i_hi = s_count;
  if (i_lo >= i_hi) return false;

  int16_t mn = s_samples[i_lo];
  int16_t mx = mn;
  for (int32_t i = i_lo + 1; i < i_hi; i++) {
    if (s_samples[i] < mn) mn = s_samples[i];
    if (s_samples[i] > mx) mx = s_samples[i];
  }
  if (out_min_cm) *out_min_cm = mn;
  if (out_max_cm) *out_max_cm = mx;
  return true;
}

static int32_t index_after(time_t after_ts) {
  if ((uint32_t)after_ts < s_base_ts) return 0;
  int32_t off = (int32_t)after_ts - (int32_t)s_base_ts;
  int32_t i = off / (int32_t)s_step_s + 1;
  if (i < 1) i = 1;
  return i;
}

static bool find_extremum(time_t after_ts, bool want_high, time_t *out_ts, float *out_value) {
  if (!tide_data_has_series() || s_count < 3) return false;
  int32_t start = index_after(after_ts);
  if (start < 1) start = 1;
  for (int32_t i = start; i < (int32_t)s_count - 1; i++) {
    int16_t a = s_samples[i - 1];
    int16_t b = s_samples[i];
    int16_t c = s_samples[i + 1];
    bool hit = want_high ? (b > a && b > c) : (b < a && b < c);
    if (hit) {
      if (out_ts) *out_ts = (time_t)(s_base_ts + (uint32_t)i * s_step_s);
      if (out_value) *out_value = (float)b / 100.0f;
      return true;
    }
  }
  return false;
}

bool tide_data_next_high(time_t after_ts, time_t *out_ts, float *out_value) {
  return find_extremum(after_ts, true, out_ts, out_value);
}

bool tide_data_next_low(time_t after_ts, time_t *out_ts, float *out_value) {
  return find_extremum(after_ts, false, out_ts, out_value);
}
