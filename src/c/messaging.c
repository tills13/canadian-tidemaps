#include "messaging.h"
#include "storage.h"
#include "tide_data.h"

#include <string.h>

static MessagingSeriesReadyCb s_on_series_ready = NULL;
static MessagingStationUpdatedCb s_on_station_updated = NULL;

static uint32_t s_pending_base_ts = 0;
static uint32_t s_pending_step_s = 0;
static uint16_t s_pending_chunk_count = 0;
static bool s_transfer_active = false;

static void send_chunk_ack(uint32_t seq) {
  DictionaryIterator *iter;
  AppMessageResult r = app_message_outbox_begin(&iter);
  if (r != APP_MSG_OK) {
    APP_LOG(APP_LOG_LEVEL_WARNING, "outbox_begin for ack failed: %d", r);
    return;
  }
  dict_write_uint32(iter, MESSAGE_KEY_CHUNK_ACK, seq);
  app_message_outbox_send();
}

static void handle_series_start(Tuple *start_t, Tuple *base_t, Tuple *step_t) {
  uint16_t chunk_count = (uint16_t)start_t->value->uint32;
  uint32_t base_ts = base_t ? base_t->value->uint32 : 0;
  uint32_t step_s = step_t ? step_t->value->uint32 : 1800;
  uint16_t max_samples = chunk_count * 64;
  if (max_samples == 0 || max_samples > TIDE_MAX_SAMPLES) {
    APP_LOG(APP_LOG_LEVEL_ERROR, "rejecting series: %u samples", max_samples);
    s_transfer_active = false;
    return;
  }
  if (!tide_data_alloc(base_ts, step_s, max_samples)) {
    APP_LOG(APP_LOG_LEVEL_ERROR, "alloc failed for %u samples", max_samples);
    s_transfer_active = false;
    return;
  }
  s_pending_base_ts = base_ts;
  s_pending_step_s = step_s;
  s_pending_chunk_count = chunk_count;
  s_transfer_active = true;
  APP_LOG(APP_LOG_LEVEL_INFO, "series_start: %u chunks, base=%lu step=%lu",
          chunk_count, (unsigned long)base_ts, (unsigned long)step_s);
}

static void handle_chunk(Tuple *seq_t, Tuple *data_t) {
  if (!s_transfer_active) return;
  uint32_t seq = seq_t->value->uint32;
  if (!tide_data_write_chunk(seq, data_t->value->data, data_t->length)) {
    APP_LOG(APP_LOG_LEVEL_ERROR, "chunk %lu write failed", (unsigned long)seq);
    return;
  }
  send_chunk_ack(seq);
}

static void handle_series_end(void) {
  if (!s_transfer_active) return;
  s_transfer_active = false;
  storage_save_series();
  storage_set_series_fetch_ts((uint32_t)time(NULL));
  APP_LOG(APP_LOG_LEVEL_INFO, "series_end: %u samples persisted", tide_data_count());
  if (s_on_series_ready) s_on_series_ready();
}

static void handle_station(Tuple *id_t, Tuple *name_t) {
  const char *id = id_t->value->cstring;
  const char *name = (name_t && name_t->value->cstring[0]) ? name_t->value->cstring : id;
  storage_save_station(id, name);
  if (s_on_station_updated) s_on_station_updated(id, name);
}

static void inbox_received(DictionaryIterator *iter, void *context) {
  Tuple *station_id_t = dict_find(iter, MESSAGE_KEY_STATION_ID);
  Tuple *station_name_t = dict_find(iter, MESSAGE_KEY_STATION_NAME);
  if (station_id_t) {
    handle_station(station_id_t, station_name_t);
    return;
  }

  Tuple *start_t = dict_find(iter, MESSAGE_KEY_SERIES_START);
  if (start_t) {
    Tuple *base_t = dict_find(iter, MESSAGE_KEY_SERIES_BASE_TS);
    Tuple *step_t = dict_find(iter, MESSAGE_KEY_SERIES_STEP_S);
    handle_series_start(start_t, base_t, step_t);
    return;
  }

  Tuple *seq_t = dict_find(iter, MESSAGE_KEY_CHUNK_SEQ);
  Tuple *data_t = dict_find(iter, MESSAGE_KEY_CHUNK_DATA);
  if (seq_t && data_t) {
    handle_chunk(seq_t, data_t);
    return;
  }

  Tuple *end_t = dict_find(iter, MESSAGE_KEY_SERIES_END);
  if (end_t) {
    handle_series_end();
    return;
  }
}

static void inbox_dropped(AppMessageResult reason, void *context) {
  APP_LOG(APP_LOG_LEVEL_WARNING, "inbox dropped: %d", reason);
}

static void outbox_failed(DictionaryIterator *iter, AppMessageResult reason, void *context) {
  APP_LOG(APP_LOG_LEVEL_WARNING, "outbox failed: %d", reason);
}

void messaging_init(MessagingSeriesReadyCb on_series_ready,
                    MessagingStationUpdatedCb on_station_updated) {
  s_on_series_ready = on_series_ready;
  s_on_station_updated = on_station_updated;

  app_message_register_inbox_received(inbox_received);
  app_message_register_inbox_dropped(inbox_dropped);
  app_message_register_outbox_failed(outbox_failed);

  // why: inbox sized for a header msg or a CHUNK_DATA of 128 bytes + overhead.
  app_message_open(512, 128);
}

void messaging_deinit(void) {
  app_message_deregister_callbacks();
}

void messaging_request_tides(const char *station_id) {
  if (!station_id || !station_id[0]) return;
  DictionaryIterator *iter;
  AppMessageResult r = app_message_outbox_begin(&iter);
  if (r != APP_MSG_OK) {
    APP_LOG(APP_LOG_LEVEL_WARNING, "outbox_begin for fetch failed: %d", r);
    return;
  }
  dict_write_cstring(iter, MESSAGE_KEY_FETCH_TIDES, station_id);
  app_message_outbox_send();
}
