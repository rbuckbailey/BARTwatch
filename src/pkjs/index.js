// BARTwatch
// Dan Tsui (original), port by Buck Bailey and Gemini

var BART_API_KEY = 'MW9S-E7SL-26DU-VV8V';
var BASE_URL = 'https://api.bart.gov/api';
var FAV_STORAGE_KEY = 'bartwatch_favorites_v1';
var CLOCK_POSITION_STORAGE_KEY = 'bartwatch_clock_position_v1';
var CLOCK_STYLE_STORAGE_KEY = 'bartwatch_clock_style_v1';
var CLOCK_SIZE_STORAGE_KEY = 'bartwatch_clock_size_v1';
var CLOCK_DIGITAL_STORAGE_KEY = 'bartwatch_clock_digital_v1';
var CLOCK_ANALOG_STORAGE_KEY = 'bartwatch_clock_analog_v1';
var COLOR_BLIND_STORAGE_KEY = 'bartwatch_color_blind_v1';
var LABEL_SIZE_STORAGE_KEY = 'bartwatch_label_size_v1';
var COUNTDOWN_SIZE_STORAGE_KEY = 'bartwatch_countdown_size_v1';
var FOLLOW_VIBRATION_STORAGE_KEY = 'bartwatch_follow_vibration_v1';
var FOLLOW_ALERTS_STORAGE_KEY = 'bartwatch_follow_alerts_v1';
var FOLLOW_ALERT_VIBRATION_STORAGE_KEY = 'bartwatch_follow_alert_vibration_v1';
var RIDE_LIMIT_STORAGE_KEY = 'bartwatch_ride_limit_v1';
var ANNOUNCEMENTS_ENABLED_STORAGE_KEY = 'bartwatch_announcements_enabled_v1';
var DEFAULT_SECTION_STORAGE_KEY = 'bartwatch_default_section_v1';
var ANNOUNCEMENT_FONT_SIZE_STORAGE_KEY = 'bartwatch_announcement_font_size_v1';
var DARK_MODE_STORAGE_KEY = 'bartwatch_dark_mode_v1';

var currentStation = null;
var lastCoords = null;
var refreshTimer = null;
var latestItemsByDirection = {};
var tripDurationCache = {};
var stationScheduleCache = {};
var scheduleRequestId = 0;
var MAX_DETAIL_TRAINS = 8;
var STATION_SCHEDULE_CACHE_MILLIS = 6 * 60 * 60 * 1000;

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

function getClockPosition() {
  return localStorage.getItem(CLOCK_POSITION_STORAGE_KEY) === 'bottom' ? 'bottom' : 'top';
}

function getClockStyle() {
  return localStorage.getItem(CLOCK_STYLE_STORAGE_KEY) === 'analog' ? 'analog' : 'digital';
}

function getDigitalClockEnabled() {
  var setting = localStorage.getItem(CLOCK_DIGITAL_STORAGE_KEY);
  return setting === null ? getClockStyle() !== 'analog' : setting === 'on';
}

function getAnalogClockEnabled() {
  var setting = localStorage.getItem(CLOCK_ANALOG_STORAGE_KEY);
  return setting === null ? getClockStyle() === 'analog' : setting === 'on';
}

function getClockSize() {
  return localStorage.getItem(CLOCK_SIZE_STORAGE_KEY) === 'large' ? 'large' : 'normal';
}

function getColorBlindMode() {
  return localStorage.getItem(COLOR_BLIND_STORAGE_KEY) === 'on';
}

function getDarkMode() {
  return localStorage.getItem(DARK_MODE_STORAGE_KEY) === 'on';
}

function getLabelSize() {
  var size = localStorage.getItem(LABEL_SIZE_STORAGE_KEY);
  return size === 'small' || size === 'large' ? size : 'medium';
}

function getCountdownSize() {
  var size = localStorage.getItem(COUNTDOWN_SIZE_STORAGE_KEY);
  return size === 'small' || size === 'medium' ? size : 'large';
}

function getFollowVibrationInterval() {
  var interval = parseInt(localStorage.getItem(FOLLOW_VIBRATION_STORAGE_KEY), 10);
  return [1, 5, 10, 15, 30].indexOf(interval) !== -1 ? interval : 0;
}

function getFollowAlerts() {
  try {
    var raw = localStorage.getItem(FOLLOW_ALERTS_STORAGE_KEY);
    var parsed = raw ? JSON.parse(raw) : {};
    if (!parsed || typeof parsed !== 'object' || Array.isArray(parsed)) return {};

    var alerts = {};
    var validMinutes = [5, 10, 15, 20, 30, 45, 60];
    for (var i = 0; i < stationList.length; i++) {
      var abbr = stationList[i].abbr;
      var minutes = parseInt(parsed[abbr], 10);
      if (validMinutes.indexOf(minutes) !== -1) alerts[abbr] = minutes;
    }
    return alerts;
  } catch (e) {
    return {};
  }
}

function getFollowAlertMinutes(stationAbbr) {
  var alerts = getFollowAlerts();
  return alerts[stationAbbr] || 0;
}

function getFollowAlertVibrationEnabled() {
  return localStorage.getItem(FOLLOW_ALERT_VIBRATION_STORAGE_KEY) !== 'off';
}

function getRideLimit() {
  var limit = parseInt(localStorage.getItem(RIDE_LIMIT_STORAGE_KEY), 10);
  return limit >= 1 && limit <= 6 ? limit : 6;
}

function getAnnouncementsEnabled() {
  return localStorage.getItem(ANNOUNCEMENTS_ENABLED_STORAGE_KEY) !== 'off';
}

function getDefaultSection() {
  var section = localStorage.getItem(DEFAULT_SECTION_STORAGE_KEY);
  return ['station', 'announcements', 'favorites', 'northbound', 'southbound']
    .indexOf(section) !== -1 ? section : 'announcements';
}

function getDefaultSectionCode() {
  return {
    station: 0,
    announcements: 1,
    favorites: 2,
    northbound: 3,
    southbound: 4
  }[getDefaultSection()];
}

function getAnnouncementFontSize() {
  var size = localStorage.getItem(ANNOUNCEMENT_FONT_SIZE_STORAGE_KEY);
  return ['small', 'medium', 'large'].indexOf(size) !== -1 ? size : 'medium';
}

function getAnnouncementFontSizeCode() {
  return { small: 0, medium: 1, large: 2 }[getAnnouncementFontSize()];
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
function arrivalClockMinutes(minutesFromNow) {
  var d = new Date(Date.now() + minutesFromNow * 60000);
  return d.getHours() * 60 + d.getMinutes();
}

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

var BART_LINES = [
  { color: 0xffff33, name: 'Yellow' },
  { color: 0xed1c24, name: 'Red' },
  { color: 0xff9933, name: 'Orange' },
  { color: 0x00a94f, name: 'Green' },
  { color: 0x0099d8, name: 'Blue' },
  { color: 0xe4b429, name: 'Beige' }
];

function getLineName(color) {
  var nearest = null;
  var nearestDistance = Infinity;
  var red = (color >> 16) & 0xff;
  var green = (color >> 8) & 0xff;
  var blue = color & 0xff;

  for (var i = 0; i < BART_LINES.length; i++) {
    var line = BART_LINES[i];
    var distance = Math.pow(red - ((line.color >> 16) & 0xff), 2) +
      Math.pow(green - ((line.color >> 8) & 0xff), 2) +
      Math.pow(blue - (line.color & 0xff), 2);
    if (distance < nearestDistance) {
      nearest = line;
      nearestDistance = distance;
    }
  }
  return nearest && nearestDistance < 30000 ? nearest.name : 'BART';
}

function getTrainLines(estimates) {
  var colors = [];
  var names = [];
  estimates.forEach(function(estimate) {
    var color = parseInt((estimate.hexcolor || '#FFFFFF').replace('#', ''), 16);
    if (colors.indexOf(color) === -1 && colors.length < 6) {
      colors.push(color);
      names.push(getLineName(color));
    }
  });
  return { colors: colors, names: names };
}

function getEstimateMinutes(estimate) {
  if (estimate.minutes === 'Leaving') return 0;
  var minutes = parseInt(estimate.minutes, 10);
  return isNaN(minutes) ? Infinity : minutes;
}

function stationAbbrForHeadStation(headStation) {
  var aliases = {
    'berryessa': 'BERY',
    'berryessanorthsanjose': 'BERY',
    'oakairport': 'OAKL',
    'oaklandinternationalairport': 'OAKL',
    'pittsburgbaypoint': 'PITT',
    'sanfranciscointlairport': 'SFIA',
    'sanfranciscointernationalairport': 'SFIA',
    'sfoairport': 'SFIA',
    'warmspringssouthfremont': 'WARM'
  };
  var labels = String(headStation || '').split(/\s+\/\s+/);
  for (var labelIndex = labels.length - 1; labelIndex >= 0; labelIndex--) {
    var normalized = labels[labelIndex].toLowerCase().replace(/[^a-z0-9]/g, '');
    if (aliases[normalized]) return aliases[normalized];
    for (var i = 0; i < stationList.length; i++) {
      if (stationList[i].name.toLowerCase().replace(/[^a-z0-9]/g, '') === normalized) {
        return stationList[i].abbr;
      }
    }
  }
  return null;
}

function parseClockMinutes(value) {
  var match = String(value || '').match(/^\s*(\d{1,2}):(\d{2})(?::\d{2})?\s*(AM|PM)/i);
  if (!match) return null;
  var hour = parseInt(match[1], 10) % 12;
  if (match[3].toUpperCase() === 'PM') hour += 12;
  return hour * 60 + parseInt(match[2], 10);
}

function getScheduleNowMinutes(data) {
  var serverTime = data && data.root && parseClockMinutes(data.root.time);
  if (serverTime !== null && serverTime !== undefined) {
    var fetchedAt = data.bartFetchedAt || Date.now();
    return (serverTime + Math.floor((Date.now() - fetchedAt) / 60000)) % 1440;
  }
  var now = new Date();
  return now.getHours() * 60 + now.getMinutes();
}

function scheduleRowsForStation(data, nowMinutes) {
  var stationData = data && data.root && data.root.station;
  if (Array.isArray(stationData)) stationData = stationData[0];
  var items = stationData && stationData.item;
  if (!items) return [];
  if (!Array.isArray(items)) items = [items];

  return items.map(function(item) {
    if (!item) return null;
    var termAbbr = stationAbbrForHeadStation(item['@trainHeadStation']);
    var scheduledMinute = parseClockMinutes(item['@origTime']);
    if (!termAbbr || scheduledMinute === null) return null;
    var minutes = scheduledMinute - nowMinutes;
    if (minutes < -20 * 60) minutes += 24 * 60;
    if (minutes < -1) return null;
    return {
      termAbbr: termAbbr,
      minutes: Math.max(0, minutes),
      platform: item['@platform'] || '',
      hexcolor: '#888888'
    };
  }).filter(Boolean).sort(function(a, b) {
    return a.minutes - b.minutes;
  });
}

function nearestScheduleIndex(scheduled, matched, estimate) {
  var minutes = getEstimateMinutes(estimate);
  var nearest = -1;
  var nearestDifference = Infinity;
  for (var i = 0; i < scheduled.length; i++) {
    if (matched[i] || scheduled[i].canceled) continue;
    var difference = Math.abs(scheduled[i].scheduledMinute - minutes);
    if (difference < nearestDifference) {
      nearest = i;
      nearestDifference = difference;
    }
  }
  return nearest;
}

function mergeTrainEstimates(scheduled, realtime, rideLimit, fallbackColor) {
  var candidates = scheduled.map(function(estimate) {
    return {
      minutes: estimate.minutes,
      scheduledMinute: estimate.minutes,
      platform: estimate.platform,
      hexcolor: fallbackColor,
      canceled: false
    };
  });
  var matched = {};
  var realtimeOnly = [];

  realtime.slice().sort(function(a, b) {
    return getEstimateMinutes(a) - getEstimateMinutes(b);
  }).forEach(function(estimate) {
    if (estimate.cancelflag === '1') {
      var canceledIndex = nearestScheduleIndex(candidates, matched, estimate);
      if (canceledIndex >= 0) {
        matched[canceledIndex] = true;
        candidates[canceledIndex].canceled = true;
      }
      return;
    }
    if (estimate.dynamicflag === '1') {
      realtimeOnly.push(estimate);
      return;
    }

    var scheduleIndex = nearestScheduleIndex(candidates, matched, estimate);
    if (scheduleIndex < 0) {
      realtimeOnly.push(estimate);
      return;
    }
    matched[scheduleIndex] = true;
    candidates[scheduleIndex] = {
      minutes: getEstimateMinutes(estimate),
      scheduledMinute: candidates[scheduleIndex].scheduledMinute,
      platform: estimate.platform || candidates[scheduleIndex].platform,
      hexcolor: estimate.hexcolor || fallbackColor,
      canceled: false
    };
  });

  realtimeOnly = realtimeOnly.map(function(estimate) {
    return {
      minutes: getEstimateMinutes(estimate),
      platform: estimate.platform || '',
      hexcolor: estimate.hexcolor || fallbackColor,
      canceled: false
    };
  });

  return candidates.filter(function(estimate) {
    return !estimate.canceled;
  }).concat(realtimeOnly).sort(function(a, b) {
    return a.minutes - b.minutes;
  }).slice(0, rideLimit).map(function(estimate) {
    return {
      minutes: estimate.minutes,
      platform: estimate.platform || '',
      hexcolor: estimate.hexcolor || fallbackColor
    };
  });
}

function makeDepartureRow(station, termAbbr, estimates, direction, sourceOrder) {
  if (!estimates.length) return null;
  var hexColor = estimates[0].hexcolor || '#FFFFFF';
  var minNums = estimates.map(function(estimate) {
    return estimate.minutes;
  });
  var minsText = minNums.map(function(minutes) {
    return minutes <= 0 ? 'Now' : minutes + 'm';
  });
  var lines = getTrainLines(estimates);
  return {
    termAbbr: termAbbr,
    estimates: estimates.slice(0, MAX_DETAIL_TRAINS).map(function(estimate) {
      return {
        minutes: estimate.minutes,
        platform: estimate.platform || '',
        color: parseInt((estimate.hexcolor || hexColor).replace('#', ''), 16)
      };
    }),
    title: station.abbr + ' -> ' + termAbbr,
    subtitle: minsText.join(', '),
    shortDeps: minsText.slice(0, 2).join(', '),
    arrival: '',
    color: lines.colors.length ? lines.colors[0] : parseInt(hexColor.replace('#', ''), 16),
    lineColors: lines.colors,
    lineNames: lines.names,
    platform: estimates[0].platform || '',
    followingPlatform: estimates.length > 1 ? estimates[1].platform || '' : '',
    minNums: minNums,
    firstMin: isNaN(minNums[0]) ? 999 : minNums[0],
    sourceOrder: sourceOrder
  };
}

function getRouteStops(origAbbr, terminusAbbr, lineColor) {
  var corridorByLine = {
    Yellow: 4,
    Blue: 0,
    Green: 1,
    Red: 3,
    Orange: 2,
    Beige: 5
  };
  var preferred = corridorByLine[getLineName(lineColor)];
  var corridors = [];
  if (preferred !== undefined) corridors.push(CORRIDORS[preferred]);
  for (var i = 0; i < CORRIDORS.length; i++) {
    if (i !== preferred) corridors.push(CORRIDORS[i]);
  }

  for (var j = 0; j < corridors.length; j++) {
    var corridor = corridors[j];
    var originIndex = corridor.indexOf(origAbbr);
    var terminalIndex = corridor.indexOf(terminusAbbr);
    if (originIndex === -1 || terminalIndex === -1 || originIndex === terminalIndex) continue;

    var step = originIndex < terminalIndex ? 1 : -1;
    var stops = [];
    for (var index = originIndex + step;
         step > 0 ? index <= terminalIndex : index >= terminalIndex;
         index += step) {
      stops.push(corridor[index]);
    }
    return stops;
  }
  return [];
}

// --- Fetch Trip Duration (in minutes) from BART Schedule API ---
function fetchTripDuration(origAbbr, destAbbr, callback) {
  var cacheKey = origAbbr + ':' + destAbbr;
  if (Object.prototype.hasOwnProperty.call(tripDurationCache, cacheKey)) {
    callback(tripDurationCache[cacheKey]);
    return;
  }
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
          tripDurationCache[cacheKey] = tripTime;
          callback(tripTime);
          return;
        }
      } catch (e) {}
    }
    console.log('Trip duration unavailable for ' + origAbbr + ' -> ' + destAbbr);
    callback(null);
  };
  xhr.onerror = function() {
    console.log('Trip duration request failed for ' + origAbbr + ' -> ' + destAbbr);
    callback(null);
  };
  xhr.send();
}

function fetchStationSchedule(station, callback, force) {
  var cached = stationScheduleCache[station.abbr];
  if (!force && cached && Date.now() - cached.fetchedAt < STATION_SCHEDULE_CACHE_MILLIS) {
    callback(cached.data, null);
    return;
  }
  var url = BASE_URL + '/sched.aspx?cmd=stnsched&orig=' + station.abbr +
    '&key=' + BART_API_KEY + '&json=y';
  requestJson(url, function(data, error) {
    if (error) {
      callback(null, error);
      return;
    }
    if (!data.root || !data.root.station) {
      callback(null, 'Station schedule missing');
      return;
    }
    data.bartFetchedAt = Date.now();
    stationScheduleCache[station.abbr] = {
      data: data,
      fetchedAt: data.bartFetchedAt
    };
    callback(data, null);
  });
}

function requestJson(url, callback) {
  var xhr = new XMLHttpRequest();
  xhr.open('GET', url, true);
  xhr.onload = function() {
    if (xhr.status !== 200) {
      callback(null, 'HTTP ' + xhr.status);
      return;
    }
    var data;
    try {
      data = JSON.parse(xhr.responseText);
    } catch (error) {
      callback(null, 'Parse error: ' + error);
      return;
    }
    callback(data, null);
  };
  xhr.onerror = function() {
    callback(null, 'Network error');
  };
  xhr.send();
}

// --- Merge realtime ETDs with the station's full daily schedule ---
function buildSchedule(station, rideLimit, etdData, scheduleData) {
  var stationData = etdData && etdData.root && etdData.root.station;
  if (Array.isArray(stationData)) stationData = stationData[0];
  var scheduleRows = scheduleRowsForStation(
    scheduleData,
    getScheduleNowMinutes(etdData || scheduleData)
  );
  var allTrains = [];
  var north = [];
  var south = [];

  try {
    var etds = stationData && stationData.etd;
    if (etds && !Array.isArray(etds)) etds = [etds];
    (etds || []).forEach(function(train) {
      var termAbbr = train.abbreviation;
      var realtime = Array.isArray(train.estimate) ? train.estimate : [train.estimate];
      realtime = realtime.filter(Boolean).sort(function(a, b) {
        return getEstimateMinutes(a) - getEstimateMinutes(b);
      });
      var fallbackColor = realtime.length && realtime[0].hexcolor
        ? realtime[0].hexcolor : '#888888';
      var estimates = mergeTrainEstimates(
        scheduleRows.filter(function(row) { return row.termAbbr === termAbbr; }),
        realtime,
        rideLimit,
        fallbackColor
      );
      if (!estimates.length) return;
      var terminal = stationList.filter(function(item) {
        return item.abbr === termAbbr;
      })[0];
      var direction = realtime.length && realtime[0].direction
        ? realtime[0].direction.toLowerCase()
        : (terminal && terminal.lat > station.lat ? 'north' : 'south');
      var row = makeDepartureRow(station, termAbbr, estimates, direction, allTrains.length);
      allTrains.push(row);
      if (direction === 'north') north.push(row);
      else south.push(row);
    });

    var scheduleByTerminal = {};
    scheduleRows.forEach(function(row) {
      if (!scheduleByTerminal[row.termAbbr]) scheduleByTerminal[row.termAbbr] = [];
      scheduleByTerminal[row.termAbbr].push(row);
    });
    Object.keys(scheduleByTerminal).forEach(function(termAbbr) {
      if (allTrains.some(function(row) { return row.termAbbr === termAbbr; })) return;
      var terminal = stationList.filter(function(item) { return item.abbr === termAbbr; })[0];
      if (!terminal) return;
      var direction = terminal.lat > station.lat ? 'north' : 'south';
      var estimates = mergeTrainEstimates(
        scheduleByTerminal[termAbbr],
        [],
        rideLimit,
        '#888888'
      );
      var row = makeDepartureRow(station, termAbbr, estimates, direction, allTrains.length);
      if (!row) return;
      allTrains.push(row);
      if (direction === 'north') north.push(row);
      else south.push(row);
    });

    function compareDepartureRows(a, b) {
      return a.firstMin - b.firstMin || a.sourceOrder - b.sourceOrder;
    }
    north.sort(compareDepartureRows);
    south.sort(compareDepartureRows);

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
              destsSeen: [],
              arrivalLines: [],
              arrivalStops: []
            };
            entryByTerm[matchTrain.termAbbr] = existing;
            groupedEntries.push(existing);

          }
          if (existing.destsSeen.indexOf(fav.dest) === -1) {
            existing.destsSeen.push(fav.dest);
            if (existing.arrivalStops.length < 64) {
              existing.arrivalStops.push({
                station: fav.dest,
                tripMinutes: rideMins === null ? -1 : rideMins
              });
            }
            if (existing.arrivalLines.length < rideLimit) {
              existing.arrivalLines.push(arrStr);
            }
          }
        }
      }

      var pinnedRows = groupedEntries.map(function(entry) {
        return {
          // Keep the route and departures concise so destination arrival rows have room.
          title: '★ ' + entry.train.termAbbr + ' (' + entry.train.shortDeps + ')',
          subtitle: '',
          arrival: entry.arrivalLines.join('\n'),
          arrivalStops: entry.arrivalStops,
          estimates: entry.train.estimates,
          termAbbr: entry.train.termAbbr,
          color: entry.train.color,
          lineColors: entry.train.lineColors,
          lineNames: entry.train.lineNames,
          platform: entry.train.platform,
          followingPlatform: entry.train.followingPlatform,
          minNums: entry.train.minNums,
          firstMin: entry.train.firstMin,
          sourceOrder: entry.train.sourceOrder
        };
      });
      pinnedRows.sort(function(a, b) {
        return a.firstMin - b.firstMin || a.sourceOrder - b.sourceOrder;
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
  } catch (error) {
    console.log('Schedule projection error: ' + error);
    sendScheduleError('Parse error');
  }
}

function fetchSchedule(station, distanceLabel) {
  if (!station) return;
  currentStation = station;
  var rideLimit = getRideLimit();
  var requestId = ++scheduleRequestId;

  var headerSub = distanceLabel ? (station.abbr + ' • ' + distanceLabel) : station.abbr;
  queueMessage({
    CMD: 1,
    STATION_ABBR: headerSub,
    STATION_NAME: station.name,
    FOLLOW_ALERT_MINUTES: getFollowAlertMinutes(station.abbr)
  });

  var etdData = null;
  var scheduleData = null;
  var etdError = null;
  var scheduleError = null;
  var responses = 0;
  function finish() {
    responses++;
    if (responses < 2 || requestId !== scheduleRequestId) return;
    if (!etdData && !scheduleData) {
      sendScheduleError(etdError || scheduleError || 'Network error');
      return;
    }
    var etdDate = etdData && etdData.root && etdData.root.date;
    var scheduleDate = scheduleData && scheduleData.root && scheduleData.root.date;
    if (etdDate && scheduleDate && etdDate !== scheduleDate) {
      fetchStationSchedule(station, function(data, error) {
        if (requestId !== scheduleRequestId) return;
        scheduleData = data;
        scheduleError = error;
        if (scheduleError) console.log('Station schedule unavailable: ' + scheduleError);
        if (etdError) console.log('Realtime ETDs unavailable: ' + etdError);
        buildSchedule(station, rideLimit, etdData, scheduleData);
      }, true);
      return;
    }
    if (scheduleError) console.log('Station schedule unavailable: ' + scheduleError);
    if (etdError) console.log('Realtime ETDs unavailable: ' + etdError);
    buildSchedule(station, rideLimit, etdData, scheduleData);
  }

  var etdUrl = BASE_URL + '/etd.aspx?cmd=etd&orig=' + station.abbr +
    '&key=' + BART_API_KEY + '&json=y';
  requestJson(etdUrl, function(data, error) {
    etdData = data;
    etdError = error;
    finish();
  });
  fetchStationSchedule(station, function(data, error) {
    scheduleData = data;
    scheduleError = error;
    finish();
  });
}

function pushSection(dirIndex, items, allowEmpty) {
  latestItemsByDirection[dirIndex] = items;
  if (items.length === 0) {
    queueMessage({
      CMD: 2,
      DIR_INDEX: dirIndex,
      ITEM_INDEX: 0,
      ITEM_COUNT: allowEmpty ? 0 : 1,
      ITEM_TITLE: 'No Trains',
      ITEM_SUBTITLE: 'Check service hours',
      ITEM_ARRIVAL: '',
      ITEM_NEXT_MINUTES: -1,
      ITEM_FOLLOWING_MINUTES: -1,
      ITEM_LINE_NAMES: '',
      ITEM_LINE_COLORS: '',
      ITEM_PLATFORM: '',
      ITEM_FOLLOWING_PLATFORM: '',
      ITEM_TERM_ABBR: '',
      ITEM_TRAIN_DATA: '',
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
      ITEM_NEXT_MINUTES: items[i].minNums && items[i].minNums.length && !isNaN(items[i].minNums[0]) ? items[i].minNums[0] : -1,
      ITEM_FOLLOWING_MINUTES: items[i].minNums && items[i].minNums.length > 1 && !isNaN(items[i].minNums[1]) ? items[i].minNums[1] : -1,
      ITEM_LINE_NAMES: (items[i].lineNames || []).join(' / '),
      ITEM_LINE_COLORS: (items[i].lineColors || []).join(','),
      ITEM_PLATFORM: items[i].platform || '',
      ITEM_FOLLOWING_PLATFORM: items[i].followingPlatform || '',
      ITEM_TERM_ABBR: items[i].termAbbr || '',
      ITEM_TRAIN_DATA: (items[i].estimates || []).slice(0, MAX_DETAIL_TRAINS).map(function(estimate) {
        var minutes = isNaN(estimate.minutes) ? -1 : estimate.minutes;
        var platform = (estimate.platform || '').replace(/[;,]/g, '');
        return [minutes, platform, estimate.color || 0xffffff].join(',');
      }).join(';'),
      LINE_COLOR: items[i].color
    });
  }
}

function sendDetailArrivalData(requestId, stops, durations, nextEta, followingEta) {
  var records = stops.map(function(station, index) {
    var tripMinutes = durations[index];
    var nextTime = nextEta >= 0 && tripMinutes >= 0
      ? arrivalClockMinutes(nextEta + tripMinutes) : -1;
    var followingTime = followingEta >= 0 && tripMinutes >= 0
      ? arrivalClockMinutes(followingEta + tripMinutes) : -1;
    return station + ',' + nextTime + ',' + followingTime + ';';
  });
  var offset = 0;
  if (!records.length) {
    queueMessage({
      CMD: 5,
      REQUEST_ID: requestId,
      ARRIVAL_COUNT: 0,
      ARRIVAL_OFFSET: 0,
      ARRIVAL_DATA: ''
    });
    return;
  }
  while (offset < records.length) {
    var start = offset;
    var data = '';
    while (offset < records.length && data.length + records[offset].length <= 180) {
      data += records[offset++];
    }
    queueMessage({
      CMD: 5,
      REQUEST_ID: requestId,
      ARRIVAL_COUNT: records.length,
      ARRIVAL_OFFSET: start,
      ARRIVAL_DATA: data
    });
  }
}

function requestDetailArrivalData(dict) {
  var direction = dict.DIR_INDEX;
  var itemIndex = dict.ITEM_INDEX;
  var trainIndex = dict.TRAIN_INDEX;
  var requestId = dict.REQUEST_ID;
  var termAbbr = dict.ITEM_TERM_ABBR;
  var items = latestItemsByDirection[direction] || [];
  var item = items[itemIndex];
  if (!item || item.termAbbr !== termAbbr) {
    item = items.filter(function(candidate) {
      return candidate.termAbbr === termAbbr;
    })[0];
  }
  if (!item || !currentStation) {
    console.log('Train arrival request could not be matched to the current schedule.');
    sendDetailArrivalData(requestId, [], [], -1, -1);
    return;
  }

  var estimates = item.estimates || [];
  var targetMinute = parseInt(dict.TRAIN_TARGET_MINUTE, 10);
  if (!isNaN(targetMinute) && estimates.length) {
    var targetRemaining = targetMinute - Math.floor(Date.now() / 60000);
    var closestDifference = Infinity;
    for (var estimateIndex = 0; estimateIndex < estimates.length; estimateIndex++) {
      if (isNaN(estimates[estimateIndex].minutes)) continue;
      var difference = Math.abs(estimates[estimateIndex].minutes - targetRemaining);
      if (difference < closestDifference) {
        closestDifference = difference;
        trainIndex = estimateIndex;
      }
    }
  }
  var estimate = estimates[trainIndex];
  if (!estimate && trainIndex === 0 && item.minNums && item.minNums.length) {
    estimate = {
      minutes: item.minNums[0],
      color: item.lineColors && item.lineColors.length ? item.lineColors[0] : item.color
    };
  }
  if (!estimate) {
    console.log('Train arrival request referenced an unavailable estimate.');
    sendDetailArrivalData(requestId, [], [], -1, -1);
    return;
  }

  var nextEta = isNaN(estimate.minutes) ? -1 : estimate.minutes;
  var followingEta = estimates[trainIndex + 1] &&
    !isNaN(estimates[trainIndex + 1].minutes)
    ? estimates[trainIndex + 1].minutes : -1;
  var favoriteStops = item.arrivalStops || [];
  var stops = favoriteStops.length
    ? favoriteStops.map(function(stop) { return stop.station; })
    : getRouteStops(currentStation.abbr, item.termAbbr, estimate.color || item.color);

  if (favoriteStops.length) {
    sendDetailArrivalData(
      requestId,
      stops,
      favoriteStops.map(function(stop) { return stop.tripMinutes; }),
      nextEta,
      followingEta
    );
    return;
  }

  if (!stops.length) {
    sendDetailArrivalData(requestId, [], [], nextEta, followingEta);
    return;
  }

  var durations = new Array(stops.length);
  var nextStop = 0;
  var active = 0;
  var completed = 0;
  function fetchMoreDurations() {
    while (active < 4 && nextStop < stops.length) {
      (function(index) {
        active++;
        fetchTripDuration(currentStation.abbr, stops[index], function(minutes) {
          durations[index] = minutes === null ? -1 : minutes;
          active--;
          completed++;
          if (completed === stops.length) {
            sendDetailArrivalData(requestId, stops, durations, nextEta, followingEta);
          } else {
            fetchMoreDurations();
          }
        });
      })(nextStop++);
    }
  }
  fetchMoreDurations();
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

  var favoriteStations = {};
  getFavorites().forEach(function(favorite) {
    if (favorite.orig) favoriteStations[favorite.orig] = true;
    if (favorite.dest) favoriteStations[favorite.dest] = true;
  });
  var prioritizedStations = [];
  var otherStations = [];
  for (var stationIndex = 0; stationIndex < listToSend.length; stationIndex++) {
    var listedStation = listToSend[stationIndex];
    if (favoriteStations[listedStation.abbr]) {
      prioritizedStations.push(listedStation);
    } else {
      otherStations.push(listedStation);
    }
  }
  listToSend = prioritizedStations.concat(otherStations);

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
    'var clockPosition = ' + JSON.stringify(getClockPosition()) + ';',
    'var digitalClockEnabled = ' + JSON.stringify(getDigitalClockEnabled()) + ';',
    'var analogClockEnabled = ' + JSON.stringify(getAnalogClockEnabled()) + ';',
    'var clockSize = ' + JSON.stringify(getClockSize()) + ';',
    'var colorBlindMode = ' + JSON.stringify(getColorBlindMode()) + ';',
    'var darkMode = ' + JSON.stringify(getDarkMode()) + ';',
    'var labelSize = ' + JSON.stringify(getLabelSize()) + ';',
    'var countdownSize = ' + JSON.stringify(getCountdownSize()) + ';',
    'var followVibrationInterval = ' + JSON.stringify(getFollowVibrationInterval()) + ';',
    'var followAlerts = ' + JSON.stringify(getFollowAlerts()) + ';',
    'var followAlertVibrationEnabled = ' + JSON.stringify(getFollowAlertVibrationEnabled()) + ';',
    'var rideLimit = ' + JSON.stringify(getRideLimit()) + ';',
    'var announcementsEnabled = ' + JSON.stringify(getAnnouncementsEnabled()) + ';',
    'var defaultSection = ' + JSON.stringify(getDefaultSection()) + ';',
    'var announcementFontSize = ' + JSON.stringify(getAnnouncementFontSize()) + ';',
    'var defaultAlertStation = ' + JSON.stringify(currentStation ? currentStation.abbr : 'BAYF') + ';',
    'var origSel = document.getElementById("orig");',
    'var destSel = document.getElementById("dest");',
    'var clockSel = document.getElementById("clock-position");',
    'var digitalClockSel = document.getElementById("digital-clock");',
    'var analogClockSel = document.getElementById("analog-clock");',
    'var clockPositionCard = document.getElementById("clock-position-card");',
    'var clockSizeSel = document.getElementById("clock-size");',
    'var clockSizeCard = document.getElementById("clock-size-card");',
    'var colorBlindSel = document.getElementById("color-blind-mode");',
    'var darkModeSel = document.getElementById("dark-mode");',
    'var labelSizeSel = document.getElementById("label-size");',
    'var countdownSizeSel = document.getElementById("countdown-size");',
    'var followVibrationSel = document.getElementById("follow-vibration");',
    'var alertStationSel = document.getElementById("alert-station");',
    'var alertMinutesSel = document.getElementById("alert-minutes");',
    'var alertVibrationSel = document.getElementById("alert-vibration");',
    'var rideLimitSel = document.getElementById("ride-limit");',
    'var announcementsEnabledSel = document.getElementById("announcements-enabled");',
    'var defaultSectionSel = document.getElementById("default-section");',
    'var announcementFontSizeSel = document.getElementById("announcement-font-size");',
    'for (var i = 0; i < stations.length; i++) {',
    '  var s = stations[i];',
    '  var o1 = document.createElement("option"); o1.value = s.abbr; o1.text = s.name + " (" + s.abbr + ")"; origSel.add(o1);',
    '  var o2 = document.createElement("option"); o2.value = s.abbr; o2.text = s.name + " (" + s.abbr + ")"; destSel.add(o2);',
    '  var oa = document.createElement("option"); oa.value = s.abbr; oa.text = s.name + " (" + s.abbr + ")"; alertStationSel.add(oa);',
    '}',
    'origSel.value = "BAYF"; destSel.value = "CIVC";',
    'clockSel.value = clockPosition;',
    'digitalClockSel.value = digitalClockEnabled ? "on" : "off";',
    'analogClockSel.value = analogClockEnabled ? "on" : "off";',
    'clockSizeSel.value = clockSize;',
    'colorBlindSel.value = colorBlindMode ? "on" : "off";',
    'darkModeSel.value = darkMode ? "on" : "off";',
    'labelSizeSel.value = labelSize;',
    'countdownSizeSel.value = countdownSize;',
    'followVibrationSel.value = String(followVibrationInterval);',
    'alertStationSel.value = defaultAlertStation;',
    'alertMinutesSel.value = String(followAlerts[alertStationSel.value] || 0);',
    'alertVibrationSel.value = followAlertVibrationEnabled ? "on" : "off";',
    'rideLimitSel.value = String(rideLimit);',
    'announcementsEnabledSel.value = announcementsEnabled ? "on" : "off";',
    'defaultSectionSel.value = defaultSection;',
    'announcementFontSizeSel.value = announcementFontSize;',
    'alertStationSel.addEventListener("change", function() {',
    '  alertMinutesSel.value = String(followAlerts[alertStationSel.value] || 0);',
    '});',
    'function updateClockControls() {',
    '  var digital = digitalClockSel.value === "on";',
    '  clockPositionCard.style.display = digital ? "block" : "none";',
    '  clockSizeCard.style.display = digital ? "block" : "none";',
    '}',
    'digitalClockSel.addEventListener("change", updateClockControls);',
    'updateClockControls();',
    'renderFollowAlerts();',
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
    'function getStationName(abbr) {',
    '  for (var i = 0; i < stations.length; i++) { if (stations[i].abbr === abbr) return stations[i].name; }',
    '  return abbr;',
    '}',
    'function renderFollowAlerts() {',
    '  var el = document.getElementById("follow-alert-list");',
    '  var keys = Object.keys(followAlerts).sort();',
    '  if (!keys.length) { el.innerHTML = "<div class=\'empty\'>No station timer alerts configured.</div>"; return; }',
    '  el.innerHTML = "";',
    '  for (var i = 0; i < keys.length; i++) {',
    '    var abbr = keys[i], row = document.createElement("div");',
    '    row.className = "alert-item";',
    '    var label = document.createElement("span");',
    '    label.innerHTML = getStationName(abbr) + " (" + abbr + ")<br><small>" + followAlerts[abbr] + " minutes remaining</small>";',
    '    var remove = document.createElement("button");',
    '    remove.className = "del"; remove.innerHTML = "&times;";',
    '    remove.addEventListener("click", (function(station) { return function() { removeFollowAlert(station); }; })(abbr));',
    '    row.appendChild(label); row.appendChild(remove);',
    '    el.appendChild(row);',
    '  }',
    '}',
    'function saveFollowAlert() {',
    '  var station = alertStationSel.value;',
    '  var minutes = parseInt(alertMinutesSel.value, 10);',
    '  if (minutes > 0) followAlerts[station] = minutes;',
    '  else delete followAlerts[station];',
    '  renderFollowAlerts();',
    '}',
    'function removeFollowAlert(station) {',
    '  delete followAlerts[station];',
    '  if (alertStationSel.value === station) alertMinutesSel.value = "0";',
    '  renderFollowAlerts();',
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
    '  location.href = returnTo + encodeURIComponent(JSON.stringify({ favorites: favorites, clockPosition: clockSel.value, digitalClock: digitalClockSel.value, analogClock: analogClockSel.value, clockSize: clockSizeSel.value, colorBlindMode: colorBlindSel.value, darkMode: darkModeSel.value, labelSize: labelSizeSel.value, countdownSize: countdownSizeSel.value, followVibrationInterval: followVibrationSel.value, followAlerts: followAlerts, followAlertVibration: alertVibrationSel.value, rideLimit: rideLimitSel.value, announcementsEnabled: announcementsEnabledSel.value, defaultSection: defaultSectionSel.value, announcementFontSize: announcementFontSizeSel.value }));',
    '}',
    'render();'
  ].join('\n');

  var html = [
    '<!DOCTYPE html><html><head><meta charset="utf-8">',
    '<meta name="viewport" content="width=device-width, initial-scale=1">',
    '<title>BARTwatch Settings</title>',
    '<style>',
    'body{font-family:-apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,sans-serif;background:#121417;color:#f1f3f5;margin:0;padding:16px;}',
    'h1{font-size:20px;margin:0 0 4px;color:#38bdf8;}',
    'p.sub{font-size:13px;color:#94a3b8;margin:0 0 16px;}',
    'p.font-credit{font-size:12px;color:#94a3b8;margin:0 0 16px;}',
    'p.font-credit a{color:#38bdf8;}',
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
    '.alert-item{display:flex;align-items:center;justify-content:space-between;background:#121417;padding:10px;border-radius:8px;margin:6px 0;border:1px solid #2d333f;}',
    '.alert-item small{color:#94a3b8;}',
    '.alert-item button{background:#7f1d1d;color:#fecaca;padding:5px 10px;}',
    '.empty{text-align:center;color:#64748b;font-size:13px;padding:12px 0;}',
    '</style></head><body>',
    '<h1>BARTwatch</h1>',
    '<p class="sub">Prioritize trains serving your commute routes. Routes are matched in the exact order listed below.</p>',
    '<p class="font-credit">Countdown font: VCR OSD Mono by <a href="https://www.1001freefonts.com/vcr-osd-mono.font" target="_blank" rel="noopener noreferrer">mrmanet</a>.</p>',
    '<div class="card">',
    '<label>Origin Station</label><select id="orig"></select>',
    '<label>Destination Station</label><select id="dest"></select>',
    '<div class="btn-row">',
    '<button class="btn-add" onclick="addFav(false)">+ Add Favorite</button>',
    '<button class="btn-both" onclick="addFav(true)">+ Add Both Ways</button>',
    '</div>',
    '</div>',
    '<div class="card"><label for="digital-clock">Digital Clock</label>',
    '<select id="digital-clock"><option value="on">On</option><option value="off">Off</option></select>',
    '<label for="analog-clock">Analog Clock</label>',
    '<select id="analog-clock"><option value="off">Off</option><option value="on">On</option></select></div>',
    '<div class="card" id="clock-position-card"><label for="clock-position">Digital Clock Position</label>',
    '<select id="clock-position"><option value="top">Top</option><option value="bottom">Bottom</option></select></div>',
    '<div class="card" id="clock-size-card"><label for="clock-size">Digital Clock Font</label>',
    '<select id="clock-size"><option value="normal">Normal</option><option value="large">Larger</option></select></div>',
    '<div class="card"><label for="dark-mode">Dark mode</label>',
    '<select id="dark-mode"><option value="off">Off</option><option value="on">On</option></select>',
    '<p class="sub">Uses a dark background on the station, menu, and announcement screens.</p></div>',
    '<div class="card"><label for="color-blind-mode">Color-blind mode</label>',
    '<select id="color-blind-mode"><option value="off">Off</option><option value="on">On</option></select>',
    '<p class="sub">Shows train line names in the border.</p></div>',
    '<div class="card"><label for="label-size">Label font size</label>',
    '<select id="label-size"><option value="small">Small</option><option value="medium">Medium</option><option value="large">Large</option></select>',
    '<label for="countdown-size">Main countdown size</label>',
    '<select id="countdown-size"><option value="small">Small (32)</option><option value="medium">Medium (48)</option><option value="large">Large (63)</option></select></div>',
    '<div class="card"><label for="ride-limit">Maximum rides per line</label>',
    '<select id="ride-limit"><option value="1">1</option><option value="2">2</option><option value="3">3</option><option value="4">4</option><option value="5">5</option><option value="6">6</option></select>',
    '<p class="sub">Limits departures shown in the full-screen queue and Favorite Routes summary. Live ETDs are supplemented by the daily schedule.</p></div>',
    '<div class="card"><label for="announcements-enabled">BART announcements</label>',
    '<select id="announcements-enabled"><option value="on">On</option><option value="off">Off</option></select>',
    '<label for="default-section">Default selection</label>',
    '<select id="default-section"><option value="station">Station</option><option value="announcements">Announcements</option><option value="favorites">Favorites</option><option value="northbound">Northbound</option><option value="southbound">Southbound</option></select>',
    '<label for="announcement-font-size">Announcements font size</label>',
    '<select id="announcement-font-size"><option value="small">Small</option><option value="medium">Medium</option><option value="large">Large</option></select></div>',
    '<div class="card"><label for="follow-vibration">Followed-train vibration</label>',
    '<select id="follow-vibration"><option value="0">Off</option><option value="1">Every 1 minute</option><option value="5">Every 5 minutes</option><option value="10">Every 10 minutes</option><option value="15">Every 15 minutes</option><option value="30">Every 30 minutes</option></select>',
    '<p class="sub">Vibrates while a followed train is still approaching.</p></div>',
    '<div class="card"><label>Followed-train station timer alerts</label>',
    '<label for="alert-station">Departure station</label><select id="alert-station"></select>',
    '<label for="alert-minutes">Alert with this many minutes remaining</label>',
    '<select id="alert-minutes"><option value="0">Off</option><option value="5">5 minutes</option><option value="10">10 minutes</option><option value="15">15 minutes</option><option value="20">20 minutes</option><option value="30">30 minutes</option><option value="45">45 minutes</option><option value="60">60 minutes</option></select>',
    '<button class="btn-add" onclick="saveFollowAlert()">Save station alert</button>',
    '<label style="margin-top:12px" for="alert-vibration">Timer alert vibration</label>',
    '<select id="alert-vibration"><option value="on">On</option><option value="off">Off</option></select>',
    '<div id="follow-alert-list"></div>',
    '<p class="sub">Alerts apply once to a followed train. Whistle audio is unavailable on the supported Pebble watches.</p></div>',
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
    if (payload.clockPosition === 'top' || payload.clockPosition === 'bottom') {
      localStorage.setItem(CLOCK_POSITION_STORAGE_KEY, payload.clockPosition);
    }
    if (payload.digitalClock === 'on' || payload.digitalClock === 'off') {
      localStorage.setItem(CLOCK_DIGITAL_STORAGE_KEY, payload.digitalClock);
    }
    if (payload.analogClock === 'on' || payload.analogClock === 'off') {
      localStorage.setItem(CLOCK_ANALOG_STORAGE_KEY, payload.analogClock);
    }
    if (payload.clockSize === 'normal' || payload.clockSize === 'large') {
      localStorage.setItem(CLOCK_SIZE_STORAGE_KEY, payload.clockSize);
    }
    if (payload.colorBlindMode === 'on' || payload.colorBlindMode === 'off') {
      localStorage.setItem(COLOR_BLIND_STORAGE_KEY, payload.colorBlindMode);
    }
    if (payload.darkMode === 'on' || payload.darkMode === 'off') {
      localStorage.setItem(DARK_MODE_STORAGE_KEY, payload.darkMode);
    }
    if (payload.labelSize === 'small' || payload.labelSize === 'medium' ||
        payload.labelSize === 'large') {
      localStorage.setItem(LABEL_SIZE_STORAGE_KEY, payload.labelSize);
    }
    if (payload.countdownSize === 'small' || payload.countdownSize === 'medium' ||
        payload.countdownSize === 'large') {
      localStorage.setItem(COUNTDOWN_SIZE_STORAGE_KEY, payload.countdownSize);
    }
    if (['0', '1', '5', '10', '15', '30'].indexOf(payload.followVibrationInterval) !== -1) {
      localStorage.setItem(FOLLOW_VIBRATION_STORAGE_KEY, payload.followVibrationInterval);
    }
    if (payload.followAlerts && typeof payload.followAlerts === 'object' &&
        !Array.isArray(payload.followAlerts)) {
      var followAlerts = {};
      for (var stationIndex = 0; stationIndex < stationList.length; stationIndex++) {
        var stationAbbr = stationList[stationIndex].abbr;
        var alertMinutes = parseInt(payload.followAlerts[stationAbbr], 10);
        if ([5, 10, 15, 20, 30, 45, 60].indexOf(alertMinutes) !== -1) {
          followAlerts[stationAbbr] = alertMinutes;
        }
      }
      localStorage.setItem(FOLLOW_ALERTS_STORAGE_KEY, JSON.stringify(followAlerts));
    }
    if (payload.followAlertVibration === 'on' ||
        payload.followAlertVibration === 'off') {
      localStorage.setItem(FOLLOW_ALERT_VIBRATION_STORAGE_KEY,
                           payload.followAlertVibration);
    }
    var rideLimit = parseInt(payload.rideLimit, 10);
    if (rideLimit >= 1 && rideLimit <= 6) {
      localStorage.setItem(RIDE_LIMIT_STORAGE_KEY, String(rideLimit));
    }
    if (payload.announcementsEnabled === 'on' ||
        payload.announcementsEnabled === 'off') {
      localStorage.setItem(ANNOUNCEMENTS_ENABLED_STORAGE_KEY,
                           payload.announcementsEnabled);
    }
    if (['station', 'announcements', 'favorites', 'northbound', 'southbound']
        .indexOf(payload.defaultSection) !== -1) {
      localStorage.setItem(DEFAULT_SECTION_STORAGE_KEY, payload.defaultSection);
    }
    if (['small', 'medium', 'large'].indexOf(payload.announcementFontSize) !== -1) {
      localStorage.setItem(ANNOUNCEMENT_FONT_SIZE_STORAGE_KEY,
                           payload.announcementFontSize);
    }
    queueMessage({
      CMD: 4,
      CLOCK_POSITION: getClockPosition() === 'bottom' ? 1 : 0,
      CLOCK_DIGITAL: getDigitalClockEnabled() ? 1 : 0,
      CLOCK_ANALOG: getAnalogClockEnabled() ? 1 : 0,
      CLOCK_LARGE: getClockSize() === 'large' ? 1 : 0,
      COLOR_BLIND: getColorBlindMode() ? 1 : 0,
      DARK_MODE: getDarkMode() ? 1 : 0,
      LABEL_SIZE: getLabelSize() === 'small' ? 0 : getLabelSize() === 'large' ? 2 : 1,
      COUNTDOWN_SIZE: getCountdownSize() === 'small' ? 0
        : getCountdownSize() === 'medium' ? 1 : 2,
      FOLLOW_VIBRATION: getFollowVibrationInterval(),
      FOLLOW_ALERT_MINUTES: currentStation
        ? getFollowAlertMinutes(currentStation.abbr) : 0,
      FOLLOW_ALERT_VIBRATION: getFollowAlertVibrationEnabled() ? 1 : 0,
      ANNOUNCEMENTS_ENABLED: getAnnouncementsEnabled() ? 1 : 0,
      DEFAULT_SECTION: getDefaultSectionCode(),
      ANNOUNCEMENT_FONT_SIZE: getAnnouncementFontSizeCode()
    });
    fetchAnnouncements();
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

function apiText(value) {
  if (typeof value === 'string') return value;
  if (value && typeof value['#cdata-section'] === 'string') {
    return value['#cdata-section'];
  }
  return '';
}

function fetchAnnouncements() {
  if (!getAnnouncementsEnabled()) {
    queueMessage({
      CMD: 6,
      ANNOUNCEMENT_COUNT: 0,
      ANNOUNCEMENT_TYPE: '',
      ANNOUNCEMENT_SUMMARY: '',
      ANNOUNCEMENT_TEXT: ''
    });
    return;
  }
  var url = BASE_URL + '/bsa.aspx?cmd=bsa&key=' + BART_API_KEY + '&json=y';
  requestJson(url, function(data, error) {
    if (error) {
      console.log('BART announcements unavailable: ' + error);
      queueMessage({
        CMD: 6,
        ANNOUNCEMENT_COUNT: 0,
        ANNOUNCEMENT_TYPE: '',
        ANNOUNCEMENT_SUMMARY: '',
        ANNOUNCEMENT_TEXT: ''
      });
      return;
    }
    var advisories = data && data.root && data.root.bsa;
    if (!advisories) advisories = [];
    if (!Array.isArray(advisories)) advisories = [advisories];
    advisories = advisories.filter(function(advisory) {
      var text = apiText(advisory.sms_text) || apiText(advisory.description);
      return text && !/no advisories issued/i.test(text);
    }).sort(function(a, b) {
      return (String(b.type).toUpperCase() === 'EMERGENCY' ? 1 : 0)
        - (String(a.type).toUpperCase() === 'EMERGENCY' ? 1 : 0);
    });

    if (!advisories.length) {
      queueMessage({
        CMD: 6,
        ANNOUNCEMENT_COUNT: 0,
        ANNOUNCEMENT_TYPE: '',
        ANNOUNCEMENT_SUMMARY: '',
        ANNOUNCEMENT_TEXT: ''
      });
      return;
    }

    var first = advisories[0];
    var text = advisories.map(function(advisory) {
      var body = (apiText(advisory.description) || apiText(advisory.sms_text))
        .replace(/\s+/g, ' ').replace(/^\s+|\s+$/g, '');
      return String(advisory.type || 'SERVICE').toUpperCase() + ': ' + body;
    }).join('\n\n');
    var summary = (apiText(first.sms_text) || apiText(first.description))
      .replace(/\s+/g, ' ').replace(/^\s+|\s+$/g, '');
    queueMessage({
      CMD: 6,
      ANNOUNCEMENT_COUNT: advisories.length,
      ANNOUNCEMENT_TYPE: String(first.type || 'SERVICE').toUpperCase(),
      ANNOUNCEMENT_SUMMARY: summary.slice(0, 48),
      ANNOUNCEMENT_TEXT: text.slice(0, 850)
    });
  });
}

// --- Lifecycle & Watch Commands ---
Pebble.addEventListener('ready', function() {
  queueMessage({
    CMD: 4,
    CLOCK_POSITION: getClockPosition() === 'bottom' ? 1 : 0,
    CLOCK_DIGITAL: getDigitalClockEnabled() ? 1 : 0,
    CLOCK_ANALOG: getAnalogClockEnabled() ? 1 : 0,
    CLOCK_LARGE: getClockSize() === 'large' ? 1 : 0,
    COLOR_BLIND: getColorBlindMode() ? 1 : 0,
    DARK_MODE: getDarkMode() ? 1 : 0,
    LABEL_SIZE: getLabelSize() === 'small' ? 0 : getLabelSize() === 'large' ? 2 : 1,
    COUNTDOWN_SIZE: getCountdownSize() === 'small' ? 0
      : getCountdownSize() === 'medium' ? 1 : 2,
    FOLLOW_VIBRATION: getFollowVibrationInterval(),
    FOLLOW_ALERT_MINUTES: currentStation
      ? getFollowAlertMinutes(currentStation.abbr) : 0,
    FOLLOW_ALERT_VIBRATION: getFollowAlertVibrationEnabled() ? 1 : 0,
    ANNOUNCEMENTS_ENABLED: getAnnouncementsEnabled() ? 1 : 0,
    DEFAULT_SECTION: getDefaultSectionCode(),
    ANNOUNCEMENT_FONT_SIZE: getAnnouncementFontSizeCode()
  });
  fetchAnnouncements();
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
  if (dict.CMD === 13) {
    requestDetailArrivalData(dict);
  } else if (dict.CMD === 10) {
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