#include "storage.h"
#include "tide_data.h"

#include <string.h>

bool storage_load_station(char *id_out, size_t id_len, char *name_out, size_t name_len) {
  if (!persist_exists(STORAGE_KEY_STATION_ID)) {
    if (id_out && id_len > 0) id_out[0] = '\0';
    if (name_out && name_len > 0) name_out[0] = '\0';
    return false;
  }
  if (id_out && id_len > 0) {
    persist_read_string(STORAGE_KEY_STATION_ID, id_out, id_len);
  }
  if (name_out && name_len > 0) {
    if (persist_exists(STORAGE_KEY_STATION_NAME)) {
      persist_read_string(STORAGE_KEY_STATION_NAME, name_out, name_len);
    } else {
      name_out[0] = '\0';
    }
  }
  return true;
}

void storage_save_station(const char *id, const char *name) {
  if (id) persist_write_string(STORAGE_KEY_STATION_ID, id);
  if (name) persist_write_string(STORAGE_KEY_STATION_NAME, name);
}

bool storage_load_series(void) {
  if (!persist_exists(STORAGE_KEY_SERIES_BASE) ||
      !persist_exists(STORAGE_KEY_SERIES_STEP) ||
      !persist_exists(STORAGE_KEY_SERIES_BYTES)) {
    return false;
  }
  uint32_t base_ts = (uint32_t)persist_read_int(STORAGE_KEY_SERIES_BASE);
  uint32_t step_s = (uint32_t)persist_read_int(STORAGE_KEY_SERIES_STEP);
  if (step_s == 0) return false;

  int size = persist_get_size(STORAGE_KEY_SERIES_BYTES);
  if (size <= 0) return false;
  uint16_t sample_count = (uint16_t)(size / (int)sizeof(int16_t));
  if (sample_count == 0 || sample_count > TIDE_MAX_SAMPLES) return false;

  if (!tide_data_alloc(base_ts, step_s, sample_count)) return false;

  int16_t *samples = (int16_t *)tide_data_samples();
  int read = persist_read_data(STORAGE_KEY_SERIES_BYTES, samples, (size_t)size);
  if (read <= 0) {
    tide_data_clear();
    return false;
  }
  return true;
}

void storage_save_series(void) {
  if (!tide_data_has_series()) return;
  persist_write_int(STORAGE_KEY_SERIES_BASE, (int)tide_data_base_ts());
  persist_write_int(STORAGE_KEY_SERIES_STEP, (int)tide_data_step_s());
  const int16_t *samples = tide_data_samples();
  size_t bytes = (size_t)tide_data_count() * sizeof(int16_t);
  persist_write_data(STORAGE_KEY_SERIES_BYTES, samples, bytes);
}

uint32_t storage_series_fetch_ts(void) {
  if (!persist_exists(STORAGE_KEY_SERIES_FETCH)) return 0;
  return (uint32_t)persist_read_int(STORAGE_KEY_SERIES_FETCH);
}

void storage_set_series_fetch_ts(uint32_t ts) {
  persist_write_int(STORAGE_KEY_SERIES_FETCH, (int)ts);
}

bool storage_series_is_fresh(uint32_t max_age_s) {
  uint32_t fetched = storage_series_fetch_ts();
  if (fetched == 0) return false;
  uint32_t now = (uint32_t)time(NULL);
  if (now < fetched) return false;
  return (now - fetched) <= max_age_s;
}
