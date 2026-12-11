# BARTwatch

BARTwatch is a Pebble watchapp that shows live BART train arrivals and lets you
prioritize your favorite commute routes. It is written in C using the Pebble SDK.
Select a route in the departures list to open a full-screen view. Up and Down
browse the queued train estimates. On favorite routes, each train row puts its
departure countdown and available favorite-destination arrival times together;
up to three rows are shown at once. Select follows the highlighted train and
shows its arrival times at favorite destinations, or at upcoming route stops
when the route is not a favorite. Select on a highlighted favorite station
opens a station-only view with the full station name and each upcoming train's
departure countdown and estimated arrival time on the same row. The ride limit
controls how many upcoming departures to keep for each destination. Live ETDs
are matched to the station's daily schedule, which fills in later scheduled
trains beyond the limited realtime estimates. The station schedule is cached
for up to six hours; live estimates are refreshed each minute.
Stations used in favorite routes appear first in the station picker. Departure
lists are ordered by their earliest departure time.
The station overview initially focuses the first favorite route, or the first
line if there are no favorites; Up returns to the station selector. In the
full-screen view, the first Up, Down, or Select press reveals the selection
bar; subsequent Up or Down presses move it, and Select acts on it. The bar
follows the bezel's inner curve and clears after four seconds of inactivity.
Back returns from station arrivals to the train's station list, then the train
queue, then the station overview.
Select again returns to the train queue. If the followed train's ETA expires,
the watch automatically follows the next estimate, requesting an updated
schedule when the queue is exhausted. The followed train's countdown uses
`h:mm` when at least an hour remains, otherwise minutes; its platform is shown
when available. Arrival times are listed below the countdown.

The detail view also has independently configurable digital and analog clocks.
The digital clock can sit at the top or bottom of the bezel; the analog clock
uses hour and minute markers in the border rings. Detail labels can be set to
small, medium, or large, while shrinking as needed to fit the display. The main
countdown has 32, 48, and 63 pixel font options, and the digital clock can use a
larger font. Configuration offers periodic vibration while following a train,
plus one-time countdown alerts at a configurable threshold for each departure
station. The threshold alert's vibration can be disabled independently.
Thresholds are configurable per departure station (5, 10, 15, 20, 30, 45, or
60 minutes; off by default).
The maximum rides per line can be set from 1 to 6 (default 6); this limits both
the full-screen train queue and Favorite Routes summary rows. Lists remain
scrollable. Scheduled trains are shown when live ETDs are not available for
them. Active BART announcements can be disabled in configuration; when shown,
the overview shows a short summary and Select opens a bezel-fitted, scrollable
full-screen view. Its font size is configurable (14, 18, or 24; 18 by default).
The view has a yellow-and-black striped border whose width follows the digital
clock font setting. Configuration also sets the startup selection to Station,
Announcements, Favorites, Northbound, or Southbound (Announcements by default;
if none are active, it falls back to Favorites when configured, otherwise
Northbound).
Dark mode is optional and disabled by default; when enabled, the station
overview, station picker, and announcement screens use a black background with
light text and inverted highlights.
Color-blind mode is optional and disabled by default; when enabled, the train
line name appears in the border opposite the digital clock.
Supported Pebble watches have buttons but no touchscreen or speaker, so list
navigation uses the watch buttons and whistle audio is not available.

## Building & running

```sh
pebble build                          # build for all targetPlatforms
pebble install --emulator emery       # install on the emery emulator
pebble install --phone <ip>           # install to a paired phone
```

## Capturing screenshots

The Pebble CLI can install the app in each configured emulator, seed sample
service data, navigate the main screens, and save one screenshot per screen and
platform:

```sh
python3 scripts/capture_screenshots.py
```

Screenshots are written to `screenshots/generated/`. Use `--platform emery` to
capture one platform, `--output <directory>` to choose another destination,
or `--skip-build` to use the existing app bundle. The script requires the Pebble
CLI and its supported emulators; generated screens use fixture data rather than
live BART service data. Pebble app faults are appended to `screenshots/CRASH.LOG`;
the capture script also records when it observes the app restart after a fault.

## Target platforms

`targetPlatforms` in `package.json` controls which watches you build for. The
modern Pebble hardware is **emery** (Pebble Time 2), **gabbro** (Pebble Round
2), and **flint** (Pebble 2 Duo); the original Pebble platforms (aplite,
basalt, chalk, diorite) are included by default for backwards compatibility.

## Project layout

```
src/c/           C source for the watchapp
src/pkjs/        PebbleKit JS (phone-side) source, if any
worker_src/c/    Background worker source, if any
resources/       Images, fonts, and other bundled resources
package.json     Project metadata (UUID, platforms, resources, message keys)
wscript          Build rules — usually no need to edit
```

By default this project is configured as a watchapp. To make it a watchface,
set `pebble.watchapp.watchface` to `true` in `package.json`.

## Documentation

Full SDK docs, tutorials, and API reference: <https://developer.repebble.com>
