// BART on Track
// Dan Tsui (original), port by Buck Bailey and Gemini

var BART_API_KEY = 'MW9S-E7SL-26DU-VV8V';
var BASE_URL = 'https://api.bart.gov/api';
var FAV_STORAGE_KEY = 'bart_on_track_favorites_v1';

var currentStation = null;
var lastCoords = null;
var refreshTimer = null;

var stationList = [
  { abbr: '12TH', name: '12th St. Oakland', lat: 37.803664, lon: -122.271604 },
  { abbr: '16TH', name: '16th St. Mission', lat: 37.765062, lon: -122.419694 },
  { abbr: '19TH', name: '19th St. Oakland', lat: 37.807870, lon: -122.269029 },
  { abbr: '24TH', name: '24th St. Mission', lat: 37.752254, lon: -122.418466 },
  { abbr: 'ANTC', name: 'Antioch', lat: 37.995388, lon: -121.780420 },
  { abbr: 'ASHB', name: 'Ashby', lat: 37.853024, lon: -122.269780 },
  { abbr: 'BALB', name: 'Balboa Park', lat: 37.721981, lon: -122.447414 },
  { abbr: 'BAYF', name: 'Bay Fair', lat: 37.697185, lon: -122.126871 },
  { abbr: 'BERY', name: 'Berryessa/North SJ', lat: 37.368473, lon: -121.874681 },
  { abbr: 'CAST', name: 'Castro Valley', lat: 37.690754, lon: -122.075567 },
  { abbr: 'CIVC', name: 'Civic Center/UN Plaza', lat: 37.779528, lon: -122.413756 },
  { abbr: 'COLS', name: 'Coliseum', lat: 37.754006, lon: -122.197273 },
  { abbr: 'COLM', name: 'Colma', lat: 37.684638, lon: -122.466233 },
  { abbr: 'CONC', name: 'Concord', lat: 37.973737, lon: -122.029095 },
  { abbr: 'DALY', name: 'Daly City', lat: 37.706121, lon: -122.469081 },
  { abbr: 'DBRK', name: 'Downtown Berkeley', lat: 37.869867, lon: -122.268045 },
  { abbr: 'DUBL', name: 'Dublin/Pleasanton', lat: 37.701695, lon: -121.900367 },
  { abbr: 'DELN', name: 'El Cerrito del Norte', lat: 37.925655, lon: -122.317269 },
  { abbr: 'PLZA', name: 'El Cerrito Plaza', lat: 37.903059, lon: -122.299272 },
  { abbr: 'EMBR', name: 'Embarcadero', lat: 37.792976, lon: -122.396742 },
  { abbr: 'FRMT', name: 'Fremont', lat: 37.557355, lon: -121.976400 },
  { abbr: 'FTVL', name: 'Fruitvale', lat: 37.774963, lon: -122.224274 },
  { abbr: 'GLEN', name: 'Glen Park', lat: 37.732921, lon: -122.434092 },
  { abbr: 'HAYW', name: 'Hayward', lat: 37.670399, lon: -122.087967 },
  { abbr: 'LAFY', name: 'Lafayette', lat: 37.893394, lon: -122.123801 },
  { abbr: 'LAKE', name: 'Lake Merritt', lat: 37.797484, lon: -122.265609 },
  { abbr: 'MCAR', name: 'MacArthur', lat: 37.828415, lon: -122.267227 },
  { abbr: 'MLBR', name: 'Millbrae', lat: 37.599787, lon: -122.386660 },
  { abbr: 'MLPT', name: 'Milpitas', lat: 37.410277, lon: -121.891081 },
  { abbr: 'MONT', name: 'Montgomery St.', lat: 37.789256, lon: -122.401407 },
  { abbr: 'NBRK', name: 'North Berkeley', lat: 37.874040, lon: -122.283451 },
  { abbr: 'NCON', name: 'North Concord', lat: 38.003275, lon: -122.024597 },
  { abbr: 'OAKL', name: 'Oakland Airport', lat: 37.712972, lon: -122.212440 },
  { abbr: 'ORIN', name: 'Orinda', lat: 37.878361, lon: -122.183791 },
  { abbr: 'PCTR', name: 'Pittsburg Center', lat: 38.016941, lon: -121.889457 },
  { abbr: 'PITT', name: 'Pittsburg/Bay Point', lat: 38.018914, lon: -121.945154 },
  { abbr: 'PHIL', name: 'Pleasant Hill', lat: 37.928403, lon: -122.056013 },
  { abbr: 'POWL', name: 'Powell St.', lat: 37.784991, lon: -122.406857 },
  { abbr: 'RICH', name: 'Richmond', lat: 37.936887, lon: -122.353165 },
  { abbr: 'ROCK', name: 'Rockridge', lat: 37.844601, lon: -122.251793 },
  { abbr: 'SBRN', name: 'San Bruno', lat: 37.637753, lon: -122.416038 },
  { abbr: 'SFIA', name: 'SFO Airport', lat: 37.616035, lon: -122.392612 },
  { abbr: 'SANL', name: 'San Leandro', lat: 37.722619, lon: -122.161311 },
  { abbr: 'SHAY', name: 'South Hayward', lat: 37.634800, lon: -122.057551 },
  { abbr: 'SSAN', name: 'South San Francisco', lat: 37.664174, lon: -122.444116 },
  { abbr: 'UCTY', name: 'Union City', lat: 37.591208, lon: -122.017867 },
  { abbr: 'WCRK', name: 'Walnut Creek', lat: 37.905628, lon: -122.067423 },
  { abbr: 'WARM', name: 'Warm Springs', lat: 37.502171, lon: -121.939313 },
  { abbr: 'WDUB', name: 'West Dublin/Pleasanton', lat: 37.699759, lon: -121.928099 },
  { abbr: 'WOAK', name: 'West Oakland', lat: 37.804675, lon: -122.294582 }
];

// --- BART Line Corridors (Ordered Terminal-to-Terminal) ---
var CORRIDORS = [
  ['DUBL', 'WDUB', 'CAST', 'BAYF', 'SANL', 'COLS', 'FTVL', 'LAKE', 'WOAK', 'EMBR', 'MONT', 'POWL', 'CIVC', '16TH', '24TH', 'GLEN', 'BALB', 'DALY'],
  ['BERY', 'MLPT', 'WARM', 'FRMT', 'UCTY', 'SHAY', 'HAYW', 'BAYF', 'SANL', 'COLS', 'FTVL', 'LAKE', 'WOAK', 'EMBR', 'MONT', 'POWL', 'CIVC', '16TH', '24TH', 'GLEN', 'BALB', 'DALY'],
  ['BERY', 'MLPT', 'WARM', 'FRMT', 'UCTY', 'SHAY', 'HAYW', 'BAYF', 'SANL', 'COLS', 'FTVL', 'LAKE', '12TH', '19TH', 'MCAR', 'ASHB', 'DBRK', 'NBRK', 'PLZA', 'DELN', 'RICH'],
  ['RICH', 'DELN', 'PLZA', 'NBRK', 'DBRK', 'ASHB', 'MCAR', '19TH', '12TH', 'WOAK', 'EMBR', 'MONT', 'POWL', 'CIVC', '16TH', '24TH', 'GLEN', 'BALB', 'DALY', 'COLM', 'SSAN', 'SBRN', 'SFIA', 'MLBR'],
  ['ANTC', 'PCTR', 'PITT', 'NCON', 'CONC', 'PHIL', 'WCRK', 'LAFY', 'ORIN', 'ROCK', 'MCAR', '19TH', '12TH', 'WOAK', 'EMBR', 'MONT', 'POWL', 'CIVC', '16TH', '24TH', 'GLEN', 'BALB', 'DALY', 'COLM', 'SSAN', 'SBRN', 'SFIA', 'MLBR'],
  ['COLS', 'OAKL']
];

function trainServesDestination(origAbbr, terminusAbbr, destAbbr) {
  if (terminusAbbr === destAbbr) return true;
  for (var i = 0; i < CORRIDORS.length; i++) {
    var line = CORRIDORS[i];
    var origIdx = line.indexOf(origAbbr);
    var destIdx = line.indexOf(destAbbr);
    var termIdx = line.indexOf(terminusAbbr);

    if (origIdx !== -1 && destIdx !== -1 && termIdx !== -1) {
      if (origIdx < destIdx && destIdx <= termIdx) return true;
      if (origIdx > destIdx && destIdx >= termIdx) return true;
    }
  }
  return false;
}

// --- Favorites Persistence ---
function getFavorites() {
  try {
    var raw = localStorage.getItem(FAV_STORAGE_KEY);
    if (raw) {
      var parsed = JSON.parse(raw);
      if (Array.isArray(parsed)) return parsed;
    }
  } catch (e) {}
  return [];
}

function saveFavorites(list) {
  localStorage.setItem(FAV_STORAGE_KEY, JSON.stringify(list));
}

// --- Haversine Distance ---
function getDistance(lat1, lon1, lat2, lon2) {
  var R = 3958.76;
  var dLat = (lat2 - lat1) * Math.PI / 180;
  var dLon = (lon2 - lon1) * Math.PI / 180;
  var a = Math.sin(dLat / 2) * Math.sin(dLat / 2) +
          Math.cos(lat1 * Math.PI / 180) * Math.cos(lat2 * Math.PI / 180) *
          Math.sin(dLon / 2) * Math.sin(dLon / 2);
  return R * (2 * Math.atan2(Math.sqrt(a), Math.sqrt(1 - a)));
}

// --- Serialized AppMessage Queue ---
var msgQueue = [];
var isSending = false;

function sendNextMessage() {
  if (msgQueue.length === 0) {
    isSending = false;
    return;
  }
  isSending = true;
  var msg = msgQueue[0];
  Pebble.sendAppMessage(msg,
    function() {
      msgQueue.shift();
      sendNextMessage();
    },
    function(e) {
      console.log('AppMessage NACK: ' + JSON.stringify(e));
      setTimeout(sendNextMessage, 250);
    }
  );
}

function queueMessage(dict) {
  msgQueue.push(dict);
  if (!isSending) {
    sendNextMessage();
  }
}

// --- Format Clock Arrival Time ---
function formatArrivalClock(minutesFromNow) {
  var d = new Date(Date.now() + minutesFromNow * 60000);
  var h = d.getHours();
  var m = d.getMinutes();
  var ampm = h >= 12 ? 'p' : 'a';
  h = h % 12;
  if (h === 0) h = 12;
  var mStr = m < 10 ? ('0' + m) : ('' + m);
  return h + ':' + mStr + ampm;
}

// --- Fetch Trip Duration (in minutes) from BART Schedule API ---
function fetchTripDuration(origAbbr, destAbbr, callback) {
  var url = BASE_URL + '/sched.aspx?cmd=depart&orig=' + origAbbr + '&dest=' + destAbbr + '&b=0&a=1&key=' + BART_API_KEY + '&json=y';
  var xhr = new XMLHttpRequest();
  xhr.open('GET', url, true);
  xhr.onload = function() {
    if (xhr.status === 200) {
      try {
        var data = JSON.parse(xhr.responseText);
        var trips = data.root.schedule.request.trip;
        var firstTrip = Array.isArray(trips) ? trips[0] : trips;
        var tripTime = parseInt(firstTrip['@tripTime'], 10);
        if (!isNaN(tripTime) && tripTime > 0) {
          callback(tripTime);
          return;
        }
      } catch (e) {}
    }
    callback(null);
  };
  xhr.onerror = function() { callback(null); };
  xhr.send();
}

// --- Fetch & Rank Real-Time Schedule ---
function fetchSchedule(station, distanceLabel) {
  if (!station) return;
  currentStation = station;

  var headerSub = distanceLabel ? (station.abbr + ' • ' + distanceLabel) : station.abbr;
  queueMessage({
    CMD: 1,
    STATION_ABBR: headerSub,
    STATION_NAME: station.name
  });

  var url = BASE_URL + '/etd.aspx?cmd=etd&orig=' + station.abbr + '&key=' + BART_API_KEY + '&json=y';
  var xhr = new XMLHttpRequest();
  xhr.open('GET', url, true);
  xhr.onload = function() {
    if (xhr.status !== 200) {
      sendScheduleError('HTTP ' + xhr.status);
      return;
    }
    try {
      var data = JSON.parse(xhr.responseText);
      var stnData = data.root.station[0];
      var allTrains = [];
      var north = [];
      var south = [];

      if (stnData && stnData.etd) {
        var etds = Array.isArray(stnData.etd) ? stnData.etd : [stnData.etd];
        etds.forEach(function(train) {
          var estimates = Array.isArray(train.estimate) ? train.estimate : [train.estimate];
          var dir = estimates[0].direction.toLowerCase();
          var hexColor = estimates[0].hexcolor || '#FFFFFF';
          var minNums = estimates.map(function(est) {
            return est.minutes === 'Leaving' ? 0 : parseInt(est.minutes, 10);
          });
          var minsText = estimates.map(function(est) {
            return est.minutes === 'Leaving' ? 'Now' : est.minutes + 'm';
          });

          var row = {
            termAbbr: train.abbreviation,
            title: station.abbr + ' -> ' + train.abbreviation,
            subtitle: minsText.join(', '),
            shortDeps: minsText.slice(0, 2).join(', '),
            arrival: '',
            color: parseInt(hexColor.replace('#', ''), 16),
            minNums: minNums,
            firstMin: isNaN(minNums[0]) ? 999 : minNums[0]
          };

          allTrains.push(row);
          if (dir === 'north') north.push(row);
          else south.push(row);
        });
      }

      pushSection(0, north, false);
      pushSection(1, south, false);

      var favs = getFavorites().filter(function(f) { return f.orig === station.abbr; });
      if (favs.length === 0) {
        pushSection(2, [], true);
        return;
      }

      var uniqueDests = [];
      for (var i = 0; i < favs.length; i++) {
        if (uniqueDests.indexOf(favs[i].dest) === -1) {
          uniqueDests.push(favs[i].dest);
        }
      }

      var durationsByDest = {};
      var pending = uniqueDests.length;

      function buildAndSendPinned() {
        var groupedEntries = [];
        var entryByTerm = {};

        for (var fIdx = 0; fIdx < favs.length; fIdx++) {
          var fav = favs[fIdx];
          var rideMins = durationsByDest[fav.dest];
          var matching = allTrains.filter(function(t) {
            return trainServesDestination(station.abbr, t.termAbbr, fav.dest);
          }).sort(function(a, b) {
            return a.firstMin - b.firstMin;
          });

          for (var mIdx = 0; mIdx < matching.length; mIdx++) {
            var matchTrain = matching[mIdx];
            var arrStr = '';
            if (rideMins) {
              var arrTimes = matchTrain.minNums.slice(0, 2).map(function(depMin) {
                return isNaN(depMin) ? '' : formatArrivalClock(depMin + rideMins);
              }).filter(function(s) { return s.length > 0; });
              arrStr = fav.dest + ': ' + arrTimes.join(', ') + ' (' + rideMins + 'm)';
            } else {
              arrStr = 'To ' + fav.dest;
            }

            var existing = entryByTerm[matchTrain.termAbbr];
            if (!existing) {
              existing = {
                train: matchTrain,
                destsSeen: [fav.dest],
                arrivalLines: [arrStr]
              };
              entryByTerm[matchTrain.termAbbr] = existing;
              groupedEntries.push(existing);
            } else if (existing.destsSeen.indexOf(fav.dest) === -1) {
              existing.destsSeen.push(fav.dest);
              if (existing.arrivalLines.length < 3) {
                existing.arrivalLines.push(arrStr);
              }
            }
          }
        }

        var pinnedRows = groupedEntries.map(function(entry) {
          return {
            // Squeeze Route + Departure countdowns onto Line 1 so Arrivals have 2-3 full rows below
            title: '★ ' + entry.train.termAbbr + ' (' + entry.train.shortDeps + ')',
            subtitle: '',
            arrival: entry.arrivalLines.join('\n'),
            color: entry.train.color
          };
        });

        pushSection(2, pinnedRows, true);
      }

      for (var dIdx = 0; dIdx < uniqueDests.length; dIdx++) {
        (function(destAbbr) {
          fetchTripDuration(station.abbr, destAbbr, function(tripMins) {
            durationsByDest[destAbbr] = tripMins;
            pending--;
            if (pending === 0) {
              buildAndSendPinned();
            }
          });
        })(uniqueDests[dIdx]);
      }
    } catch (e) {
      console.log('ETD parse error: ' + e);
      sendScheduleError('Parse error');
    }
  };
  xhr.onerror = function() {
    sendScheduleError('Network error');
  };
  xhr.send();
}

function pushSection(dirIndex, items, allowEmpty) {
  if (items.length === 0) {
    queueMessage({
      CMD: 2,
      DIR_INDEX: dirIndex,
      ITEM_INDEX: 0,
      ITEM_COUNT: allowEmpty ? 0 : 1,
      ITEM_TITLE: 'No Trains',
      ITEM_SUBTITLE: 'Check service hours',
      ITEM_ARRIVAL: '',
      LINE_COLOR: 0x888888
    });
    return;
  }

  var count = Math.min(items.length, 12);
  for (var i = 0; i < count; i++) {
    queueMessage({
      CMD: 2,
      DIR_INDEX: dirIndex,
      ITEM_INDEX: i,
      ITEM_COUNT: count,
      ITEM_TITLE: items[i].title,
      ITEM_SUBTITLE: items[i].subtitle,
      ITEM_ARRIVAL: items[i].arrival || '',
      LINE_COLOR: items[i].color
    });
  }
}

function sendScheduleError(reason) {
  pushSection(2, [], true);
  pushSection(0, [{ title: 'Unavailable', subtitle: reason, arrival: '', color: 0xFF0000 }], false);
  pushSection(1, [{ title: 'Unavailable', subtitle: reason, arrival: '', color: 0xFF0000 }], false);
}

function sendGpsSortedStationList() {
  var listToSend = stationList.map(function(s) {
    var dist = lastCoords ? getDistance(lastCoords.lat, lastCoords.lon, s.lat, s.lon) : null;
    return { abbr: s.abbr, name: s.name, dist: dist };
  });

  if (lastCoords) {
    listToSend.sort(function(a, b) { return a.dist - b.dist; });
  }

  var totalCount = listToSend.length + 1;
  queueMessage({
    CMD: 3,
    ITEM_INDEX: 0,
    ITEM_COUNT: totalCount,
    STATION_ABBR: 'GPS',
    STATION_NAME: 'Nearest Station (GPS)',
    ITEM_SUBTITLE: 'Auto-detect closest'
  });

  for (var i = 0; i < listToSend.length; i++) {
    var item = listToSend[i];
    var sub = item.dist !== null ? (item.abbr + ' • ' + item.dist.toFixed(1) + ' mi') : item.abbr;
    queueMessage({
      CMD: 3,
      ITEM_INDEX: i + 1,
      ITEM_COUNT: totalCount,
      STATION_ABBR: item.abbr,
      STATION_NAME: item.name,
      ITEM_SUBTITLE: sub
    });
  }
}

function locateNearestStation() {
  if (!navigator.geolocation) {
    fetchSchedule(stationList[7], 'No GPS API');
    return;
  }

  navigator.geolocation.getCurrentPosition(
    function(pos) {
      lastCoords = { lat: pos.coords.latitude, lon: pos.coords.longitude };
      var best = stationList[0];
      var shortest = 999999;
      for (var i = 0; i < stationList.length; i++) {
        var d = getDistance(lastCoords.lat, lastCoords.lon, stationList[i].lat, stationList[i].lon);
        if (d < shortest) {
          shortest = d;
          best = stationList[i];
        }
      }
      if (best) fetchSchedule(best, shortest.toFixed(1) + ' mi');
    },
    function(err) {
      var reason = 'GPS timeout';
      if (err.code === 1) reason = 'GPS denied in Pebble app';
      else if (err.code === 2) reason = 'GPS unavailable';
      var fallback = stationList.filter(function(s) { return s.abbr === 'BAYF'; })[0] || stationList[0];
      if (fallback) fetchSchedule(fallback, reason);
    },
    { enableHighAccuracy: false, maximumAge: 60000, timeout: 8000 }
  );
}

// --- Configuration Webview (Self-Contained HTML) ---
function buildConfigHtml() {
  var favsJson = JSON.stringify(getFavorites());
  var stnsJson = JSON.stringify(stationList.map(function(s) {
    return { abbr: s.abbr, name: s.name };
  }));

  var clientScript = [
    'var stations = ' + stnsJson + ';',
    'var favorites = ' + favsJson + ';',
    'var origSel = document.getElementById("orig");',
    'var destSel = document.getElementById("dest");',
    'for (var i = 0; i < stations.length; i++) {',
    '  var s = stations[i];',
    '  var o1 = document.createElement("option"); o1.value = s.abbr; o1.text = s.name + " (" + s.abbr + ")"; origSel.add(o1);',
    '  var o2 = document.createElement("option"); o2.value = s.abbr; o2.text = s.name + " (" + s.abbr + ")"; destSel.add(o2);',
    '}',
    'origSel.value = "BAYF"; destSel.value = "CIVC";',
    'function getStnName(abbr) {',
    '  for (var i = 0; i < stations.length; i++) { if (stations[i].abbr === abbr) return stations[i].name; }',
    '  return abbr;',
    '}',
    'function render() {',
    '  var el = document.getElementById("list");',
    '  if (!favorites.length) { el.innerHTML = "<div class=\'empty\'>No favorite routes yet. Add one above!</div>"; return; }',
    '  el.innerHTML = "";',
    '  for (var idx = 0; idx < favorites.length; idx++) {',
    '    var f = favorites[idx];',
    '    var row = document.createElement("div");',
    '    row.className = "fav-item";',
    '    row.innerHTML = "<div><div class=\'fav-text\'>" + (idx + 1) + ". " + f.orig + " &rarr; " + f.dest + "</div>" +',
    '      "<div class=\'fav-sub\'>" + getStnName(f.orig) + " to " + getStnName(f.dest) + "</div></div>" +',
    '      "<div class=\'controls\'>" +',
    '      "<button onclick=\'move(" + idx + ",-1)\'>&uarr;</button>" +',
    '      "<button onclick=\'move(" + idx + ",1)\'>&darr;</button>" +',
    '      "<button class=\'del\' onclick=\'del(" + idx + ")\'>&times;</button></div>";',
    '    el.appendChild(row);',
    '  }',
    '}',
    'function pushUnique(o, d) {',
    '  for (var i = 0; i < favorites.length; i++) {',
    '    if (favorites[i].orig === o && favorites[i].dest === d) return;',
    '  }',
    '  favorites.push({ orig: o, dest: d });',
    '}',
    'function addFav(bothWays) {',
    '  var o = origSel.value, d = destSel.value;',
    '  if (o === d) { alert("Origin and destination must be different."); return; }',
    '  pushUnique(o, d);',
    '  if (bothWays) { pushUnique(d, o); }',
    '  render();',
    '}',
    'function move(idx, dir) {',
    '  var target = idx + dir;',
    '  if (target < 0 || target >= favorites.length) return;',
    '  var tmp = favorites[idx]; favorites[idx] = favorites[target]; favorites[target] = tmp;',
    '  render();',
    '}',
    'function del(idx) { favorites.splice(idx, 1); render(); }',
    'function saveAndClose() {',
    '  var match = window.location.search.match(/[?&]return_to=([^&]+)/);',
    '  var returnTo = match ? decodeURIComponent(match[1]) : "pebblejs://close#";',
    '  location.href = returnTo + encodeURIComponent(JSON.stringify({ favorites: favorites }));',
    '}',
    'render();'
  ].join('\n');

  var html = [
    '<!DOCTYPE html><html><head><meta charset="utf-8">',
    '<meta name="viewport" content="width=device-width, initial-scale=1">',
    '<title>BART on Track Settings</title>',
    '<style>',
    'body{font-family:-apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,sans-serif;background:#121417;color:#f1f3f5;margin:0;padding:16px;}',
    'h1{font-size:20px;margin:0 0 4px;color:#38bdf8;}',
    'p.sub{font-size:13px;color:#94a3b8;margin:0 0 16px;}',
    '.card{background:#1e2229;border-radius:12px;padding:14px;margin-bottom:14px;border:1px solid #2d333f;}',
    'label{display:block;font-size:12px;color:#94a3b8;margin-bottom:4px;text-transform:uppercase;letter-spacing:0.5px;}',
    'select{width:100%;padding:10px;border-radius:8px;border:1px solid #3b4252;background:#121417;color:#fff;font-size:15px;margin-bottom:10px;}',
    'button{border:none;border-radius:8px;padding:10px 12px;font-size:14px;font-weight:600;cursor:pointer;}',
    '.btn-row{display:flex;gap:8px;}',
    '.btn-add{flex:1;background:#0284c7;color:#fff;}',
    '.btn-both{flex:1;background:#2563eb;color:#fff;}',
    '.btn-save{width:100%;background:#10b981;color:#06281e;font-size:16px;padding:13px;margin-top:6px;}',
    '.fav-item{display:flex;align-items:center;justify-content:space-between;background:#121417;padding:10px;border-radius:8px;margin-bottom:8px;border:1px solid #2d333f;}',
    '.fav-text{font-size:14px;font-weight:600;}',
    '.fav-sub{font-size:12px;color:#94a3b8;}',
    '.controls button{background:#2d333f;color:#e2e8f0;padding:6px 10px;margin-left:4px;font-size:13px;}',
    '.controls button.del{background:#7f1d1d;color:#fecaca;}',
    '.empty{text-align:center;color:#64748b;font-size:13px;padding:12px 0;}',
    '</style></head><body>',
    '<h1>BART on Track</h1>',
    '<p class="sub">Prioritize trains serving your commute routes. Routes are matched in the exact order listed below.</p>',
    '<div class="card">',
    '<label>Origin Station</label><select id="orig"></select>',
    '<label>Destination Station</label><select id="dest"></select>',
    '<div class="btn-row">',
    '<button class="btn-add" onclick="addFav(false)">+ Add Favorite</button>',
    '<button class="btn-both" onclick="addFav(true)">+ Add Both Ways</button>',
    '</div>',
    '</div>',
    '<div class="card"><label>Priority Order (Top = First)</label><div id="list"></div></div>',
    '<button class="btn-save" onclick="saveAndClose()">Save &amp; Apply to Watch</button>',
    '<script>',
    clientScript,
    '</scr' + 'ipt></body></html>'
  ].join('\n');

  return 'data:text/html;charset=utf-8,' + encodeURIComponent(html);
}

Pebble.addEventListener('showConfiguration', function() {
  Pebble.openURL(buildConfigHtml());
});

Pebble.addEventListener('webviewclosed', function(e) {
  if (!e || !e.response || e.response === 'CANCELLED') return;
  try {
    var payload = JSON.parse(decodeURIComponent(e.response));
    if (Array.isArray(payload.favorites)) {
      saveFavorites(payload.favorites);
      if (currentStation) {
        var distLabel = lastCoords
          ? getDistance(lastCoords.lat, lastCoords.lon, currentStation.lat, currentStation.lon).toFixed(1) + ' mi'
          : null;
        fetchSchedule(currentStation, distLabel);
      }
    }
  } catch (err) {
    console.log('Config parse error: ' + err);
  }
});

// --- Lifecycle & Watch Commands ---
Pebble.addEventListener('ready', function() {
  locateNearestStation();

  refreshTimer = setInterval(function() {
    if (currentStation) {
      var distLabel = lastCoords
        ? getDistance(lastCoords.lat, lastCoords.lon, currentStation.lat, currentStation.lon).toFixed(1) + ' mi'
        : null;
      fetchSchedule(currentStation, distLabel);
    }
  }, 60000);
});

Pebble.addEventListener('appmessage', function(e) {
  var dict = e.payload;
  if (dict.CMD === 10) {
    sendGpsSortedStationList();
    navigator.geolocation.getCurrentPosition(
      function(pos) {
        lastCoords = { lat: pos.coords.latitude, lon: pos.coords.longitude };
        sendGpsSortedStationList();
      },
      function() {},
      { enableHighAccuracy: false, maximumAge: 30000, timeout: 6000 }
    );
  } else if (dict.CMD === 11 && dict.STATION_ABBR) {
    if (dict.STATION_ABBR === 'GPS') {
      locateNearestStation();
    } else {
      var chosen = stationList.filter(function(s) { return s.abbr === dict.STATION_ABBR; })[0];
      if (chosen) {
        var distLabel = lastCoords
          ? getDistance(lastCoords.lat, lastCoords.lon, chosen.lat, chosen.lon).toFixed(1) + ' mi'
          : null;
        fetchSchedule(chosen, distLabel);
      }
    }
  } else if (dict.CMD === 12) {
    if (currentStation) {
      var dist = lastCoords
        ? getDistance(lastCoords.lat, lastCoords.lon, currentStation.lat, currentStation.lon).toFixed(1) + ' mi'
        : null;
      fetchSchedule(currentStation, dist);
    } else {
      locateNearestStation();
    }
  }
});