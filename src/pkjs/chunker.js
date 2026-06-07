// Downsample DFO predictions, encode as int16 cm, chunk, send sequentially.

var SAMPLES_PER_CHUNK = 64; // 64 samples * 2 bytes = 128 bytes per chunk

function clampInt16(n) {
  if (n > 32767) return 32767;
  if (n < -32768) return -32768;
  return n;
}

// why: AppMessage doesn't carry floats; we send tide_m * 100 as int16 LE bytes
//      and the watch divides by 100 to reconstruct metres.
function encodeChunk(samples, start, end) {
  var bytes = [];
  for (var i = start; i < end; i++) {
    var cm = clampInt16(Math.round(samples[i].value * 100));
    if (cm < 0) cm = cm + 0x10000; // two's complement for LE byte split
    bytes.push(cm & 0xff);
    bytes.push((cm >> 8) & 0xff);
  }
  return bytes;
}

function sendSeries(samples, done) {
  if (!samples || samples.length === 0) {
    done(new Error('no samples'));
    return;
  }

  // Downsample 15min -> 30min (keep every other sample).
  var ds = [];
  for (var i = 0; i < samples.length; i += 2) {
    ds.push(samples[i]);
  }

  var baseTs = Math.floor(Date.parse(ds[0].eventDate) / 1000);
  var stepS = 1800;
  var numChunks = Math.ceil(ds.length / SAMPLES_PER_CHUNK);

  // why: send header first, then chunks gated on ack, then SERIES_END.
  //      Sequential ack-gating prevents AppMessage outbox overflow on the watch.
  function sendHeader(cb) {
    var payload = {};
    payload['SERIES_START'] = numChunks;
    payload['SERIES_BASE_TS'] = baseTs;
    payload['SERIES_STEP_S'] = stepS;
    Pebble.sendAppMessage(payload,
      function () { cb(null); },
      function (_, err) {
        cb(new Error('header nack: ' + (err && err.error && err.error.message)));
      }
    );
  }

  function sendChunk(seq, cb) {
    var start = seq * SAMPLES_PER_CHUNK;
    var end = Math.min(start + SAMPLES_PER_CHUNK, ds.length);
    var bytes = encodeChunk(ds, start, end);
    var payload = {};
    payload['CHUNK_SEQ'] = seq;
    payload['CHUNK_DATA'] = bytes;
    Pebble.sendAppMessage(payload,
      function () { cb(null); },
      function (_, err) {
        cb(new Error('chunk ' + seq + ' nack: ' + (err && err.error && err.error.message)));
      }
    );
  }

  function sendEnd(cb) {
    Pebble.sendAppMessage({ 'SERIES_END': 1 },
      function () { cb(null); },
      function (_, err) {
        cb(new Error('end nack: ' + (err && err.error && err.error.message)));
      }
    );
  }

  function loop(seq) {
    if (seq >= numChunks) {
      sendEnd(function (err) { done(err || null); });
      return;
    }
    sendChunk(seq, function (err) {
      if (err) {
        console.log('chunker abort: ' + err.message);
        done(err);
        return;
      }
      loop(seq + 1);
    });
  }

  sendHeader(function (err) {
    if (err) {
      console.log('chunker header failed: ' + err.message);
      done(err);
      return;
    }
    loop(0);
  });
}

module.exports = {
  sendSeries: sendSeries
};
