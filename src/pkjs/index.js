// PebbleKit JS entry: AppMessage handlers, config flow, tide fetch orchestration.

var dfo = require('./dfo');
var chunker = require('./chunker');

var CONFIG_URL = 'https://tills13.github.io/canadian-tidemaps/config/';
var LS_STATION_ID = 'stationId';
var LS_STATION_NAME = 'stationName';

function getSavedStationId() {
  try { return localStorage.getItem(LS_STATION_ID); } catch (e) { return null; }
}

function getSavedStationName() {
  try { return localStorage.getItem(LS_STATION_NAME); } catch (e) { return null; }
}

function saveStation(id, name) {
  try {
    localStorage.setItem(LS_STATION_ID, id);
    localStorage.setItem(LS_STATION_NAME, name);
  } catch (e) {
    console.log('localStorage write failed: ' + e.message);
  }
}

function isoUtc(date) {
  return date.toISOString();
}

function fetchAndSendTides(stationId) {
  if (!stationId) {
    console.log('fetchAndSendTides: no stationId');
    return;
  }
  var now = Date.now();
  var from = isoUtc(new Date(now - 24 * 60 * 60 * 1000));
  var to = isoUtc(new Date(now + 24 * 60 * 60 * 1000));
  console.log('fetching predictions for ' + stationId + ' [' + from + ' -> ' + to + ']');
  dfo.fetchPredictions(stationId, from, to, function (err, samples) {
    if (err) {
      console.log('fetchPredictions error: ' + err.message);
      return;
    }
    if (!samples || samples.length === 0) {
      console.log('no samples returned for ' + stationId);
      return;
    }
    chunker.sendSeries(samples, function (sendErr) {
      if (sendErr) {
        console.log('sendSeries failed: ' + sendErr.message);
      } else {
        console.log('sendSeries complete (' + samples.length + ' raw samples)');
      }
    });
  });
}

Pebble.addEventListener('ready', function () {
  console.log('canadian-tidemaps pkjs ready');
  var stationId = getSavedStationId();
  if (stationId) {
    fetchAndSendTides(stationId);
  }
});

Pebble.addEventListener('showConfiguration', function () {
  var url = CONFIG_URL;
  var current = getSavedStationId();
  if (current) {
    url += '?current=' + encodeURIComponent(current);
  }
  Pebble.openURL(url);
});

Pebble.addEventListener('webviewclosed', function (e) {
  if (!e || !e.response) {
    console.log('webviewclosed: empty response');
    return;
  }
  var cfg;
  try {
    cfg = JSON.parse(decodeURIComponent(e.response));
  } catch (err) {
    console.log('webviewclosed: parse failed: ' + err.message);
    return;
  }
  if (!cfg || !cfg.stationId) {
    console.log('webviewclosed: missing stationId');
    return;
  }
  var name = cfg.stationName || cfg.stationId;
  saveStation(cfg.stationId, name);
  Pebble.sendAppMessage(
    { 'STATION_ID': cfg.stationId, 'STATION_NAME': name },
    function () {
      console.log('station push ack; starting tide fetch');
      fetchAndSendTides(cfg.stationId);
    },
    function (_, err) {
      console.log('station push nack: ' + (err && err.error && err.error.message));
    }
  );
});

Pebble.addEventListener('appmessage', function (e) {
  var dict = e && e.payload ? e.payload : {};
  if (Object.prototype.hasOwnProperty.call(dict, 'FETCH_TIDES')) {
    var stationId = dict['FETCH_TIDES'] || getSavedStationId();
    if (!stationId) {
      console.log('FETCH_TIDES but no stationId known');
      return;
    }
    fetchAndSendTides(stationId);
  }
});
