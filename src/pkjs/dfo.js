// DFO IWLS API client. Plain XHR; no fetch in PebbleKit JS sandbox.

var BASE_URL = 'https://api-iwls.dfo-mpo.gc.ca/api/v1';

function getJSON(url, callback) {
  var xhr = new XMLHttpRequest();
  xhr.open('GET', url, true);
  xhr.timeout = 30000;
  xhr.onload = function () {
    if (xhr.status >= 200 && xhr.status < 300) {
      try {
        var parsed = JSON.parse(xhr.responseText);
        callback(null, parsed);
      } catch (e) {
        callback(new Error('parse error: ' + e.message));
      }
    } else {
      callback(new Error('HTTP ' + xhr.status + ' ' + url));
    }
  };
  xhr.onerror = function () {
    callback(new Error('network error: ' + url));
  };
  xhr.ontimeout = function () {
    callback(new Error('timeout: ' + url));
  };
  xhr.send();
}

function fetchStations(callback) {
  getJSON(BASE_URL + '/stations', callback);
}

function fetchPredictions(stationId, fromIso, toIso, callback) {
  var url = BASE_URL + '/stations/' + encodeURIComponent(stationId) +
    '/data?time-series-code=wlp' +
    '&from=' + encodeURIComponent(fromIso) +
    '&to=' + encodeURIComponent(toIso);
  getJSON(url, callback);
}

module.exports = {
  fetchStations: fetchStations,
  fetchPredictions: fetchPredictions
};
