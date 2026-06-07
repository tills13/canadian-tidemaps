#pragma once

#include <pebble.h>
#include <stdbool.h>

typedef void (*MessagingSeriesReadyCb)(void);
typedef void (*MessagingStationUpdatedCb)(const char *id, const char *name);

void messaging_init(MessagingSeriesReadyCb on_series_ready,
                    MessagingStationUpdatedCb on_station_updated);
void messaging_deinit(void);

void messaging_request_tides(const char *station_id);
