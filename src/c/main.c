#include <pebble.h>
#include <string.h>

#include "messaging.h"
#include "storage.h"
#include "tide_data.h"
#include "tide_window.h"

#define SERIES_FRESH_S (48 * 60 * 60)

static char s_station_id[STATION_ID_MAX_LEN] = {0};
static char s_station_name[STATION_NAME_MAX_LEN] = {0};

static void on_series_ready(void) {
  tide_window_refresh();
}

static void on_station_updated(const char *id, const char *name) {
  if (id) {
    strncpy(s_station_id, id, sizeof(s_station_id) - 1);
    s_station_id[sizeof(s_station_id) - 1] = '\0';
  }
  if (name) {
    strncpy(s_station_name, name, sizeof(s_station_name) - 1);
    s_station_name[sizeof(s_station_name) - 1] = '\0';
  }
  tide_window_set_station(s_station_name);
  // Don't request — pkjs will fetch on its own after the config push.
}

static void init(void) {
  tide_data_init();
  bool has_station = storage_load_station(s_station_id, sizeof(s_station_id),
                                          s_station_name, sizeof(s_station_name));
  if (storage_load_series()) {
    if (!storage_series_is_fresh(SERIES_FRESH_S)) {
      // why: stale cache still renders on launch; pkjs fetch will overwrite it.
      APP_LOG(APP_LOG_LEVEL_INFO, "cached series is stale, will refetch");
    }
  }

  messaging_init(on_series_ready, on_station_updated);
  tide_window_push();
  tide_window_set_station(has_station ? s_station_name : "");

  if (has_station) {
    messaging_request_tides(s_station_id);
  }
}

static void deinit(void) {
  tide_window_pop();
  messaging_deinit();
  tide_data_deinit();
}

int main(void) {
  init();
  app_event_loop();
  deinit();
}
