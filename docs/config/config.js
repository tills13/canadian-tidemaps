(function () {
  'use strict';

  var API_URL = 'https://api-iwls.dfo-mpo.gc.ca/api/v1/stations';
  var CACHE_KEY = 'dfo_stations_v1';
  var CACHE_TS_KEY = 'dfo_stations_v1_ts';
  var CACHE_TTL_MS = 7 * 24 * 60 * 60 * 1000;

  var els = {
    status: document.getElementById('status'),
    list: document.getElementById('list'),
    search: document.getElementById('search'),
    save: document.getElementById('save'),
    cancel: document.getElementById('cancel')
  };

  var state = {
    stations: [],
    groups: [],
    currentId: getCurrentParam(),
    selectedId: null,
    selectedName: null
  };

  function getCurrentParam() {
    try {
      var params = new URLSearchParams(window.location.search);
      return params.get('current');
    } catch (e) {
      return null;
    }
  }

  // why: the Pebble phone app passes `return_to=pebblejs://close#`; the SDK
  // emulator passes `return_to=http://localhost:<port>/close?`. Allowlist the
  // two known shapes — an attacker-controlled `?return_to=javascript:...` URL
  // would otherwise fire arbitrary JS in this origin when Save is clicked.
  var DEFAULT_RETURN_TO = 'pebblejs://close#';
  function getReturnTo() {
    try {
      var v = new URLSearchParams(window.location.search).get('return_to');
      if (!v) return DEFAULT_RETURN_TO;
      if (v === 'pebblejs://close#') return v;
      if (/^http:\/\/localhost(:\d+)?\/close\?$/.test(v)) return v;
      return DEFAULT_RETURN_TO;
    } catch (e) {
      return DEFAULT_RETURN_TO;
    }
  }

  function readCache() {
    try {
      var ts = parseInt(localStorage.getItem(CACHE_TS_KEY), 10);
      if (!ts || isNaN(ts)) return null;
      if (Date.now() - ts > CACHE_TTL_MS) return null;
      var raw = localStorage.getItem(CACHE_KEY);
      if (!raw) return null;
      var parsed = JSON.parse(raw);
      if (!Array.isArray(parsed)) return null;
      return parsed;
    } catch (e) {
      return null;
    }
  }

  function writeCache(stations) {
    try {
      localStorage.setItem(CACHE_KEY, JSON.stringify(stations));
      localStorage.setItem(CACHE_TS_KEY, String(Date.now()));
    } catch (e) {
      // Quota / private mode — non-fatal.
    }
  }

  function showStatus(msg, isError) {
    els.status.hidden = false;
    els.list.hidden = true;
    els.status.textContent = '';
    els.status.className = 'status' + (isError ? ' error' : '');
    var text = document.createElement('div');
    text.textContent = msg;
    els.status.appendChild(text);
    if (isError) {
      var retry = document.createElement('button');
      retry.type = 'button';
      retry.className = 'btn btn-secondary retry';
      retry.textContent = 'Retry';
      retry.addEventListener('click', function () {
        loadStations(true);
      });
      els.status.appendChild(retry);
    }
  }

  function hideStatus() {
    els.status.hidden = true;
    els.list.hidden = false;
  }

  function hasWlp(station) {
    var ts = station && station.timeSeries;
    if (!Array.isArray(ts)) return false;
    for (var i = 0; i < ts.length; i++) {
      if (ts[i] && ts[i].code === 'wlp') return true;
    }
    return false;
  }

  function buildGroups(stations) {
    var byRegion = Object.create(null);
    for (var i = 0; i < stations.length; i++) {
      var s = stations[i];
      var region = (s.chsRegionCode && String(s.chsRegionCode).trim()) || 'Other';
      if (!byRegion[region]) byRegion[region] = [];
      byRegion[region].push(s);
    }
    var regions = Object.keys(byRegion).sort(function (a, b) {
      if (a === 'Other') return 1;
      if (b === 'Other') return -1;
      return a.localeCompare(b);
    });
    return regions.map(function (region) {
      var items = byRegion[region].slice().sort(function (a, b) {
        return String(a.officialName || '').localeCompare(String(b.officialName || ''));
      });
      return { region: region, items: items };
    });
  }

  function renderList(query) {
    var q = (query || '').trim().toLowerCase();
    els.list.textContent = '';
    var anyVisible = false;
    var selectedEl = null;

    for (var g = 0; g < state.groups.length; g++) {
      var group = state.groups[g];
      var matched = q
        ? group.items.filter(function (s) {
            return String(s.officialName || '').toLowerCase().indexOf(q) !== -1;
          })
        : group.items;
      if (matched.length === 0) continue;
      anyVisible = true;

      var groupEl = document.createElement('section');
      groupEl.className = 'group';

      var header = document.createElement('div');
      header.className = 'group-header';
      header.textContent = group.region;
      groupEl.appendChild(header);

      for (var i = 0; i < matched.length; i++) {
        var s = matched[i];
        var row = document.createElement('div');
        row.className = 'row';
        row.setAttribute('role', 'button');
        row.setAttribute('tabindex', '0');
        row.dataset.id = s.id;
        row.dataset.name = s.officialName || '';

        var name = document.createElement('span');
        name.className = 'row-name';
        name.textContent = s.officialName || '(unnamed)';
        row.appendChild(name);

        var badge = document.createElement('span');
        badge.className = 'row-badge';
        badge.textContent = group.region;
        row.appendChild(badge);

        if (state.selectedId === s.id || (!state.selectedId && state.currentId === s.id)) {
          row.classList.add('selected');
          selectedEl = row;
          state.selectedId = s.id;
          state.selectedName = s.officialName || '';
        }

        groupEl.appendChild(row);
      }

      els.list.appendChild(groupEl);
    }

    if (!anyVisible) {
      var empty = document.createElement('div');
      empty.className = 'empty';
      empty.textContent = q ? 'No stations match "' + query + '".' : 'No stations available.';
      els.list.appendChild(empty);
    }

    updateSaveButton();
    return selectedEl;
  }

  function updateSaveButton() {
    els.save.disabled = !state.selectedId;
  }

  function onListClick(e) {
    var row = e.target.closest && e.target.closest('.row');
    if (!row || !els.list.contains(row)) return;
    selectRow(row);
  }

  function onListKey(e) {
    if (e.key !== 'Enter' && e.key !== ' ') return;
    var row = e.target.closest && e.target.closest('.row');
    if (!row || !els.list.contains(row)) return;
    e.preventDefault();
    selectRow(row);
  }

  function selectRow(row) {
    var prev = els.list.querySelector('.row.selected');
    if (prev && prev !== row) prev.classList.remove('selected');
    row.classList.add('selected');
    state.selectedId = row.dataset.id;
    state.selectedName = row.dataset.name;
    updateSaveButton();
  }

  function onSave() {
    if (!state.selectedId) return;
    var payload = {
      stationId: state.selectedId,
      stationName: state.selectedName || state.selectedId
    };
    window.location = getReturnTo() + encodeURIComponent(JSON.stringify(payload));
  }

  function onCancel() {
    window.location = getReturnTo();
  }

  function onSearchInput() {
    renderList(els.search.value);
  }

  function setStations(stations) {
    state.stations = stations.filter(hasWlp);
    state.groups = buildGroups(state.stations);
    hideStatus();
    var selectedEl = renderList('');
    if (selectedEl && typeof selectedEl.scrollIntoView === 'function') {
      // Defer to next frame so layout is stable.
      requestAnimationFrame(function () {
        try {
          selectedEl.scrollIntoView({ block: 'center' });
        } catch (e) {
          selectedEl.scrollIntoView();
        }
      });
    }
  }

  function loadStations(force) {
    if (!force) {
      var cached = readCache();
      if (cached) {
        setStations(cached);
        return;
      }
    }

    showStatus('Loading stations...', false);

    fetch(API_URL, { method: 'GET', headers: { 'Accept': 'application/json' } })
      .then(function (res) {
        if (!res.ok) throw new Error('HTTP ' + res.status);
        return res.json();
      })
      .then(function (data) {
        if (!Array.isArray(data)) throw new Error('Unexpected response shape');
        writeCache(data);
        setStations(data);
      })
      .catch(function (err) {
        var msg = 'Could not load stations';
        if (err && err.message) msg += ': ' + err.message;
        showStatus(msg + '.', true);
      });
  }

  els.list.addEventListener('click', onListClick);
  els.list.addEventListener('keydown', onListKey);
  els.save.addEventListener('click', onSave);
  els.cancel.addEventListener('click', onCancel);
  els.search.addEventListener('input', onSearchInput);

  loadStations(false);
})();
