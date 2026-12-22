// =============================================================================
//  MeteoPlaneRadar
//  The configuration page, as one PROGMEM string.
//
//  One file, no CDN, no build step: the device has to be configurable on a
//  network with no internet at all, so markup, style and script all ship inside
//  the firmware.
//
//  Tabs keep the controls usable on a phone. Settings are saved individually
//  when each control changes.
//
//  Project: MeteoPlaneRadar - live aircraft radar on a round touchscreen
//  Author:  Petr / chiptron.cz   (vyvoj / development: chiptron.cz)
//  Web:     https://chiptron.cz
// =============================================================================
#pragma once
#include <Arduino.h>

static const char PAGE_HTML[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="color-scheme" content="dark">
<title>MeteoPlaneRadar</title>
<style>
:root{--bg:#12161c;--card:#1b212b;--line:#2b3441;--fg:#e8edf4;--mut:#93a1b3;--acc:#37c0e8;--ok:#3fbf7f;--warn:#e8a33d;--err:#e05561}
*{box-sizing:border-box}
body{margin:0;background:var(--bg);color:var(--fg);font:15px/1.5 system-ui,-apple-system,Segoe UI,Roboto,sans-serif;-webkit-text-size-adjust:100%}
header{padding:12px 16px;display:flex;align-items:baseline;gap:10px;flex-wrap:wrap}
h1{font-size:18px;margin:0}
.ver{color:var(--mut);font-size:13px}
nav.tabs{display:flex;gap:6px;overflow-x:auto;padding:0 12px 10px;border-bottom:1px solid var(--line);
 position:sticky;top:0;background:var(--bg);z-index:5;scrollbar-width:none}
nav.tabs::-webkit-scrollbar{display:none}
nav.tabs button{background:transparent;color:var(--mut);border:1px solid var(--line);border-radius:999px;
 padding:8px 15px;white-space:nowrap;font-weight:500;font-size:14px;cursor:pointer}
nav.tabs button.on{background:var(--acc);color:#08202a;border-color:var(--acc);font-weight:600}
.wrap{max-width:820px;margin:0 auto;padding:16px 16px 96px}
.card{background:var(--card);border:1px solid var(--line);border-radius:10px;padding:14px;margin-bottom:14px}
.card h2{font-size:15px;margin:0 0 10px;color:var(--acc)}
.row{display:flex;align-items:center;gap:10px;margin:8px 0;flex-wrap:wrap}
.row label{flex:1 1 200px;min-width:150px}
input[type=text],input[type=password],input[type=number],input[type=url],select{background:#0e1218;color:var(--fg);
 border:1px solid var(--line);border-radius:6px;padding:8px 9px;min-width:110px;font-size:15px}
input[type=time]{background:#0e1218;color:var(--fg);border:1px solid var(--line);border-radius:6px;
 padding:7px 8px;font-size:15px;color-scheme:dark}
.tpair{display:flex;align-items:center;gap:8px}
input[type=color]{background:#0e1218;border:1px solid var(--line);border-radius:6px;height:38px;width:60px;padding:2px}
input[type=range]{flex:1 1 160px}
input[type=checkbox]{width:20px;height:20px;accent-color:var(--acc)}
button{background:var(--acc);color:#08202a;border:0;border-radius:7px;padding:10px 14px;font-weight:600;
 cursor:pointer;font-size:15px}
button.sec{background:#39434f;color:var(--fg)}
button.danger{background:var(--err);color:#fff}
button:disabled{cursor:default}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(150px,1fr));gap:8px}
.chk{display:flex;align-items:center;gap:8px}
.hint{color:var(--mut);font-size:13px;margin:8px 0 0}
/* 0.8.6: a hint is one sentence; the rest folds away under "More". */
.hint details{display:inline}
.hint details[open]{display:block;margin-top:3px}
.hint summary{display:inline;cursor:pointer;color:var(--acc);list-style:none;margin-left:4px}
.hint summary::-webkit-details-marker{display:none}
.card h3{font-size:14px;margin:16px 0 4px;color:var(--fg)}
/* Three altitude boundaries side by side. The general min-width on number
   inputs would push this grid past the edge of a phone, hence the override. */
.abgrid{display:grid;grid-template-columns:repeat(3,minmax(0,1fr));gap:8px;margin:8px 0}
.abgrid label{display:flex;flex-direction:column;gap:4px;font-size:13px;color:var(--mut);min-width:0}
.abgrid input[type=number]{width:100%;min-width:0;flex:none}
input[type=file]{max-width:100%}
#iconLegend .chk{flex-wrap:nowrap}
#iconLegend .chk .plane-symbol{flex:0 0 42px;height:42px;background-image:url('/aircraft-icons.png');background-repeat:no-repeat}
.row.crow{flex-wrap:nowrap}
.row.crow label{flex:1 1 auto;min-width:0}
#iconLegend .chk span{flex:1 1 0;min-width:0}
.airline-gallery summary{cursor:pointer;color:var(--acc);padding:4px 0}
.airline-gallery input{width:min(100%,320px);margin-top:8px}
.airline-badges{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,190px),1fr));
 gap:8px;list-style:none;padding:0;margin:10px 0 0}
.airline-badge{display:grid;justify-items:center;align-content:start;gap:3px;text-align:center;
 border:1px solid var(--line);border-radius:8px;padding:8px;overflow-wrap:anywhere}
.airline-badge[hidden]{display:none}
.airline-symbol{width:var(--badge-width);height:var(--badge-height);background-image:var(--badge-image);
 background-size:var(--badge-size);background-repeat:no-repeat;image-rendering:pixelated}
.airline-codes{color:var(--mut);font-size:12px}
.bar{position:fixed;left:0;right:0;bottom:0;background:var(--bg);border-top:1px solid var(--line);
 padding:12px 16px calc(12px + env(safe-area-inset-bottom));display:flex;gap:12px;align-items:center;z-index:6}
/* Messages float above everything, the restart bar included. */
#msg{position:fixed;left:50%;transform:translateX(-50%);bottom:calc(16px + env(safe-area-inset-bottom));
 z-index:7;font-size:14px;background:#0e1218;border:1px solid var(--line);border-radius:999px;padding:7px 14px;
 max-width:calc(100% - 32px);text-align:center}
#msg:empty{display:none}
body.hasbar #msg{bottom:calc(76px + env(safe-area-inset-bottom))}
body.hasbar .wrap{padding-bottom:80px}
#rsBar{border-top:2px solid var(--warn)}
#rsBar span{flex:1 1 auto;font-size:14px;color:var(--warn)}
.ok{color:var(--ok)}.err{color:var(--err)}.warn{color:var(--warn)}
table{width:100%;border-collapse:collapse;font-size:14px}
td{padding:5px 0;border-bottom:1px solid var(--line)}
td:first-child{color:var(--mut);width:50%}
.hide{display:none}
#scrBtns button{padding:8px 12px;font-size:14px}
.preview-card{display:flex;flex-direction:column;align-items:center;gap:14px;padding:24px 16px 18px}
.preview-screen{position:relative;display:grid;place-items:center;width:min(100%,390px);aspect-ratio:1;
 border:2px solid var(--line);border-radius:50%;overflow:hidden;background:#05080c;color:var(--fg);padding:0}
.preview-screen:hover,.preview-screen.running{border-color:var(--acc)}
.preview-screen:focus-visible{outline:2px solid var(--acc);outline-offset:4px}
.preview-screen canvas{position:absolute;inset:0;display:block;width:100%;height:100%;opacity:.35}
.preview-screen.running canvas{opacity:1}
.preview-screen span{position:relative;padding:6px 12px;border-radius:20px;background:#12161c}
.preview-screen.running span{display:none}
.preview-options{display:flex;align-items:center;gap:10px;justify-content:center;flex-wrap:wrap}
.preview-options select{min-width:76px}
.preview-state{min-height:1.5em;margin:0;text-align:center;color:var(--mut);font-size:13px}
@media (max-width:520px){
  .row label{flex:1 1 100%}
  .row input[type=text],.row input[type=password],.row input[type=number],.row select{flex:1 1 100%}
}
</style></head><body>
<header>
  <h1>MeteoPlaneRadar</h1><span class="ver" id="ver"></span>
  <span style="flex:1"></span>
</header>

<nav class="tabs" id="tabs">
  <button data-tab="tPreview" class="on" data-copy="tabPreview">Preview</button>
  <button data-tab="tCtl"    data-copy="tabCtl">Control</button>
  <button data-tab="tLoc"    data-copy="tabLoc">Location</button>
  <button data-tab="tScr"    data-copy="tabScr">Screens</button>
  <button data-tab="tLook"   data-copy="tabLook">Display</button>
  <button data-tab="tClock"  data-copy="tabClock">Clock</button>
  <button data-tab="tPlanes" data-copy="tabPlanes">Aircraft</button>
  <button data-tab="tMeteo"  data-copy="tabMeteo">Weather radar</button>
  <button data-tab="tSys"    data-copy="tabSys">System</button>
</nav>

<div class="wrap">

<section id="tPreview" class="tab">
  <div class="card preview-card">
    <button type="button" class="preview-screen" id="previewScreen" aria-label="Start preview">
      <canvas id="previewFrame" width="240" height="240" aria-hidden="true"></canvas>
      <span data-copy="previewStart">Start preview</span>
    </button>
    <div class="preview-options">
      <label for="previewInterval" data-copy="previewInterval">Refresh interval</label>
      <select id="previewInterval">
        <option value="1" selected>1 s</option>
        <option value="2">2 s</option>
        <option value="3">3 s</option>
        <option value="5">5 s</option>
        <option value="10">10 s</option>
      </select>
      <label for="previewRes" data-copy="previewRes">Resolution</label>
      <select id="previewRes">
        <option value="1">480 × 480</option>
        <option value="2" selected>240 × 240</option>
        <option value="4">120 × 120</option>
      </select>
      <button class="sec" id="previewSave" data-copy="previewSave">Save PNG</button>
    </div>
    <p id="previewStatus" class="preview-state" role="status"></p>
  </div>
</section>

<!-- ================= CONTROL ================= -->
<section id="tCtl" class="tab hide">
  <div class="card hide" id="cardWifi">
    <h2 data-copy="wifi">WiFi</h2>
    <p class="hint" id="wifiNow"></p>
    <div class="row"><label data-copy="network">Network</label>
      <select id="ssid" style="flex:2 1 220px"></select>
      <button class="sec" onclick="scan()" data-copy="scan">Scan</button></div>
    <div class="row"><label data-copy="password">Password</label><input type="password" id="wpass" style="flex:2 1 220px"></div>
    <p class="hint" id="wifiHintTxt"></p>
    <button onclick="saveWifi()" data-copy="connect">Connect</button>

    <div id="wifiSlots">
      <h2 style="margin-top:18px" data-copy="wifiSaved">Saved networks</h2>
      <p class="hint" data-copy="wifiSavedHint">The device remembers up to three networks. They can be typed in even when out of range - set up the office network while still at home. When the link drops, after a minute the device tries the other saved networks, strongest first. An empty password field keeps the stored password. Saving does not disconnect the device.</p>
      <datalist id="ssidList"></datalist>
      <div class="row"><label>1.</label><input type="text" id="ws0" list="ssidList" maxlength="32" style="flex:2 1 160px"><input type="password" id="wp0" maxlength="64" style="flex:2 1 140px"></div>
      <div class="row"><label>2.</label><input type="text" id="ws1" list="ssidList" maxlength="32" style="flex:2 1 160px"><input type="password" id="wp1" maxlength="64" style="flex:2 1 140px"></div>
      <div class="row"><label>3.</label><input type="text" id="ws2" list="ssidList" maxlength="32" style="flex:2 1 160px"><input type="password" id="wp2" maxlength="64" style="flex:2 1 140px"></div>
      <button class="sec" onclick="saveWifiList()" data-copy="wifiSaveList">Save networks</button>
    </div>
  </div>

  <div class="card" id="cardRemote">
    <h2 data-copy="remote">Remote control</h2>
    <div class="row" id="scrBtns"></div>
    <div class="row">
      <button class="sec" onclick="stepScreen(-1)">&#8592;</button>
      <button class="sec" onclick="stepScreen(1)">&#8594;</button>
      <span style="flex:1"></span>
      <span data-copy="rangeLbl">Range</span>
      <button class="sec" id="rMinus" onclick="stepRange(-1)">&minus;</button>
      <b id="rangeNow" style="min-width:80px;text-align:center">&ndash;</b>
      <button class="sec" id="rPlus" onclick="stepRange(1)">+</button>
    </div>
    <p class="hint" data-copy="remoteHint">The range only applies to the Aircraft and Weather screens. Using this pauses the automatic cycling.</p>
  </div>

  <div class="card">
    <h2 data-copy="statusHdr">Device status</h2>
    <table id="statusTab"></table>
  </div>
</section>

<!-- ================= LOCATION ================= -->
<section id="tLoc" class="tab hide">
  <div class="card">
    <h2 data-copy="location">Location</h2>
    <div class="row"><label data-copy="findCity">Find a town</label>
      <input type="text" id="q" style="flex:2 1 200px" placeholder="Praha">
      <button class="sec" onclick="geo()" data-copy="search">Search</button></div>
    <div class="row hide" id="geoRow"><label data-copy="found">Found</label>
      <select id="geoSel" style="flex:2 1 240px" onchange="pickCity()"></select></div>
    <div class="row"><label data-copy="lat">Latitude</label><input type="number" step="0.0001" id="lat"></div>
    <div class="row"><label data-copy="lon">Longitude</label><input type="number" step="0.0001" id="lon"></div>
    <p class="hint" data-copy="restartHint"></p>
  </div>
</section>

<!-- ================= SCREENS ================= -->
<section id="tScr" class="tab hide">
  <div class="card">
    <h2 data-copy="screens">Screens</h2>
    <div class="grid">
      <label class="chk"><input type="checkbox" id="sClock"><span data-copy="scrClock">Clock</span></label>
      <label class="chk"><input type="checkbox" id="sPlanes"><span data-copy="scrPlanes">Aircraft</span></label>
      <label class="chk"><input type="checkbox" id="sIss"><span data-copy="scrIss">ISS</span></label>
      <label class="chk"><input type="checkbox" id="sMeteo"><span data-copy="scrMeteo">Weather radar</span></label>
      <label class="chk"><input type="checkbox" id="sForecast"><span data-copy="scrForecast">Forecast</span></label>
    </div>
    <p class="hint" data-copy="scrHint"></p>
    <p class="hint" data-copy="restartHint"></p>
    <div class="row"><label data-copy="autoRotate">Auto cycling (seconds, 0 = off)</label>
      <input type="number" id="autoRotate" min="0" max="3600" step="5"></div>
    <p class="hint" data-copy="rotHint">Cycling is paused by a swipe, a long press or a switch from the browser - for three times the interval, then it resumes on its own. A plain tap does not stop it; an open aircraft detail holds it. It does not run on the Settings screen.</p>
    <div class="row"><label data-copy="dotsHide">Screen dots at the top</label>
      <select id="dotsHide">
        <option value="0" data-copy="dotsAlways">always shown</option>
        <option value="3" data-copy="dots3">hide after 3 s</option>
        <option value="5" data-copy="dots5">hide after 5 s</option>
        <option value="10" data-copy="dots10">hide after 10 s</option>
      </select></div>
    <p class="hint" data-copy="dotsHint"></p>
  </div>
</section>

<!-- ================= DISPLAY ================= -->
<section id="tLook" class="tab hide">
  <div class="card">
    <h2 data-copy="brightness">Brightness</h2>
    <div class="row"><label data-copy="briDay">Day brightness</label><input type="range" id="briDay" min="10" max="100"><span id="briDayV"></span></div>
    <div class="row"><label data-copy="briNight">Night brightness</label><input type="range" id="briNight" min="5" max="100"><span id="briNightV"></span></div>
    <div class="row"><label data-copy="nightMode">Night brightness</label>
      <select id="nightMode">
        <option value="0" data-copy="nmManual">by hand (tap the clock)</option>
        <option value="1" data-copy="nmSun">with the sun</option>
        <option value="2" data-copy="nmClock">by the clock</option>
      </select></div>
    <div id="nmSunRow" class="row"><label data-copy="nightOffset">Offset from sunrise/sunset (min)</label><input type="number" id="nightOffset" min="-120" max="120"></div>
    <div id="nmClockRow" class="row"><label data-copy="nightWindow">Night from – to</label>
      <span class="tpair"><input type="time" id="nightFrom"> – <input type="time" id="nightTo"></span></div>
    <p class="hint" data-copy="nightHint"></p>
  </div>

  <div class="card">
    <h2 data-copy="darkHdr">Display off at night</h2>
    <div class="row"><label class="chk"><input type="checkbox" id="darkOn"><span data-copy="darkOn">Switch the display off at night</span></label></div>
    <div class="dep" data-dep="darkOn">
      <div class="row"><label data-copy="darkWindow">Off from – to</label>
        <span class="tpair"><input type="time" id="darkFrom"> – <input type="time" id="darkTo"></span></div>
      <div class="row"><label class="chk"><input type="checkbox" id="darkAlerts"><span data-copy="darkAlerts">Aircraft alerts light the display</span></label></div>
    </div>
    <p class="hint" data-copy="darkHint"></p>
  </div>

  <div class="card">
    <h2 data-copy="fontHdr">Typeface</h2>
    <div class="row"><label data-copy="clockFont">Typeface (all screens)</label>
      <select id="clockFont">
        <option value="1">Inter</option>
        <option value="2">Poppins</option>
        <option value="3" data-copy="fontThin">Inter thin</option>
        <option value="0" data-copy="fontPixel">pixel (original)</option>
      </select></div>
  </div>
</section>

<!-- ================= CLOCK ================= -->
<section id="tClock" class="tab hide">
  <div class="card">
    <h2 data-copy="clockHdr">Clock</h2>
    <div class="row"><label data-copy="secStyle">Seconds ring</label>
      <select id="secStyle">
        <option value="0" data-copy="secOff">off</option>
        <option value="1" data-copy="secDots">dots</option>
        <option value="2" data-copy="secLine">line</option>
        <option value="3" data-copy="secComet">comet</option>
      </select></div>
    <div class="row"><label data-copy="clockColor">Clock colour</label><input type="color" id="clockColor"></div>
    <div class="row"><label data-copy="secColor">Seconds colour</label><input type="color" id="secColor"></div>
    <div class="row"><label data-copy="clockLayout">Clock layout</label>
      <select id="clockLayout">
        <option value="0" data-copy="clA">basic</option>
        <option value="1" data-copy="clC">with the Sun and the Moon</option>
        <option value="2" data-copy="clD">with the next hours</option>
      </select></div>
    <p class="hint" data-copy="clockLayoutHint"></p>
  </div>
</section>

<!-- ================= AIRCRAFT ================= -->
<section id="tPlanes" class="tab hide">
  <div class="card">
    <h2>Aircraft source</h2>
    <div class="row"><label for="planeSource">Default source</label>
      <select id="planeSource">
        <option value="0">adsb.fi</option>
        <option value="1">tar1090</option>
      </select>
    </div>
    <div class="row"><label for="tar1090Url">tar1090 endpoint</label>
      <input type="url" id="tar1090Url" maxlength="255" spellcheck="false"
             placeholder="http://192.168.1.10/tar1090/data/aircraft.json">
    </div>
    <p class="hint">Enter the full aircraft.json URL. Swipe up or down on the aircraft radar to switch sources until the device restarts.</p>
    <div class="row"><label for="planePollSec">Radar update interval (seconds)</label>
      <input type="number" id="planePollSec" min="0" max="30" step="1" required aria-describedby="planePollHint">
    </div>
    <p class="hint" id="planePollHint">0 uses the radar range (5, 10 or 15 seconds). A fixed interval applies to both sources while the radar is visible.</p>
  </div>
  <div class="card">
    <h2 data-copy="planes">Aircraft</h2>
    <div class="row"><label data-copy="altMin">Minimum altitude</label><input type="number" id="altMin" min="0" max="60000"></div>
    <div class="row"><label data-copy="altMax">Maximum altitude</label><input type="number" id="altMax" min="0" max="60000"></div>
    <div class="row"><label class="chk"><input type="checkbox" id="onlyCallsign"><span data-copy="onlyCs">Only aircraft with a callsign</span></label></div>
    <div class="row"><label class="chk"><input type="checkbox" id="squawkAlert"><span data-copy="sqAlert">Alert on emergency squawks (7500/7600/7700)</span></label></div>
    <div class="row"><label data-copy="watch">Watched callsign or ICAO</label><input type="text" id="watch" maxlength="9" placeholder="CSA1234"></div>
    <p class="hint" data-copy="planesHint">Filters affect drawing only. They never hide an emergency squawk or a watched aircraft.</p>
  </div>

  <div class="card">
    <h2 data-copy="planesView">Radar view</h2>
    <div class="row"><label for="planeTrailMin">Aircraft trail (minutes)</label>
      <input type="number" id="planeTrailMin" min="0" max="15" step="1" required aria-describedby="planeTrailHint">
    </div>
    <p class="hint" id="planeTrailHint">Set to 0 to turn trails off. Trails build from positions received by the device.</p>
    <div class="row"><label data-copy="topBearing">Window faces (top of the radar)</label>
      <select id="topBearing">
        <option value="0" data-copy="dir0">north (N)</option>
        <option value="45" data-copy="dir45">north-east (NE)</option>
        <option value="90" data-copy="dir90">east (E)</option>
        <option value="135" data-copy="dir135">south-east (SE)</option>
        <option value="180" data-copy="dir180">south (S)</option>
        <option value="225" data-copy="dir225">south-west (SW)</option>
        <option value="270" data-copy="dir270">west (W)</option>
        <option value="315" data-copy="dir315">north-west (NW)</option>
      </select></div>
    <div class="row"><label class="chk"><input type="checkbox" id="metric"><span data-copy="metric">Metric units (m, km/h)</span></label></div>
    <p class="hint" data-copy="planesViewHint"></p>
    <div class="row"><label class="chk"><input type="checkbox" id="showRoute"><span data-copy="showRoute">Show the route (from – to) in the aircraft detail</span></label></div>
    <p class="hint" data-copy="showRouteHint"></p>
    <div class="row"><label class="chk"><input type="checkbox" id="planeLegend"><span data-copy="planeLegend">Show the altitude legend on the radar</span></label></div>
    <p class="hint" data-copy="planeLegendHint"></p>
    <div class="row"><label class="chk"><input type="checkbox" id="planeAirlineName"><span data-copy="planeAirlineName">Airline name in aircraft details</span></label></div>
  </div>

  <div class="card">
    <h2 data-copy="planeMapLayers">Map layers</h2>
    <div class="row"><label class="chk"><input type="checkbox" id="planeLakes"><span data-copy="planeLakes">Lake outlines</span></label></div>
    <div class="row"><label class="chk"><input type="checkbox" id="planeAirports"><span data-copy="planeAirports">Airports</span></label></div>
    <div class="dep" data-dep="planeAirports">
      <div class="row"><label for="airportCodeFormat" data-copy="airportCodeFormat">Airport codes</label>
        <select id="airportCodeFormat">
          <option value="icao">ICAO</option>
          <option value="iata">IATA</option>
        </select></div>
      <p class="hint" data-copy="airportCodeHint"></p>
    </div>
    <div class="row"><label class="chk"><input type="checkbox" id="planeCityNames"><span data-copy="planeCityNames">City names</span></label></div>
    <div class="row"><label class="chk"><input type="checkbox" id="planeAirlineLogos"><span data-copy="planeAirlineLogos">Airline logos</span></label></div>
    <details class="airline-gallery" id="airlineGallery">
      <summary>Browse airline badges</summary>
      <input id="airlineFilter" type="text" class="hide" aria-label="Filter by airline or ICAO code"
        placeholder="Filter by airline or ICAO code">
      <p class="hint" id="airlineGalleryStatus" role="status" hidden></p>
      <ul class="airline-badges" id="airlineBadges"></ul>
    </details>
  </div>

  <div class="card">
    <h2 data-copy="altHdr">Colours by altitude</h2>
    <div class="abgrid">
      <label><span data-copy="altB1">1. hranice</span><input type="number" id="ab0" min="100" max="20000" step="100"></label>
      <label><span data-copy="altB2">2. hranice</span><input type="number" id="ab1" min="100" max="20000" step="100"></label>
      <label><span data-copy="altB3">3. hranice</span><input type="number" id="ab2" min="100" max="20000" step="100"></label>
    </div>
    <div class="row crow"><label id="al0"></label><input type="color" id="ac0"></div>
    <div class="row crow"><label id="al1"></label><input type="color" id="ac1"></div>
    <div class="row crow"><label id="al2"></label><input type="color" id="ac2"></div>
    <div class="row crow"><label id="al3"></label><input type="color" id="ac3"></div>
    <div class="row"><button class="sec" onclick="altDefaults()" data-copy="altDef">Default colours and boundaries</button></div>
    <p class="hint" data-copy="altHint"></p>
  </div>

  <div class="card">
    <h2 data-copy="winHdr">Window view</h2>
    <div class="row"><label class="chk"><input type="checkbox" id="windowOn"><span data-copy="winOn">Use the window view</span></label></div>
    <div class="dep" data-dep="windowOn">
      <div class="row"><label data-copy="winW">Width of the view (°)</label><input type="number" id="windowWidth" min="10" max="300" step="5"></div>
      <div class="row"><label data-copy="winKm">Visibility (km)</label><input type="number" id="windowKm" min="1" max="100" step="1"></div>
    </div>
    <p class="hint" data-copy="winHint"></p>
  </div>

  <div class="card">
    <h2 data-copy="paHdr">Aircraft nearby</h2>
    <div class="row"><label class="chk"><input type="checkbox" id="planeAlert"><span data-copy="planeAlert">Show the aircraft only when one is near (or in the window view)</span></label></div>
    <div class="dep" data-dep="planeAlert">
      <div class="row"><label data-copy="paKm">Within (km)</label><input type="number" id="planeAlertKm" min="1" max="50" step="1"></div>
      <div class="row"><label data-copy="paSec">Show for (seconds)</label><input type="number" id="planeAlertSec" min="5" max="300" step="5"></div>
      <div class="row"><label data-copy="paMode">What to show</label>
        <select id="planeAlertMode">
          <option value="0" data-copy="paMode0">The aircraft detail at once</option>
          <option value="1" data-copy="paMode1">The radar first, then the detail</option>
          <option value="2" data-copy="paMode2">Only the radar with the aircraft marked</option>
        </select></div>
      <p class="hint" data-copy="paModeHint"></p>
    </div>
    <p class="hint" data-copy="paHint"></p>
  </div>

  <div class="card">
    <h2 data-copy="iconHdr">Aircraft icons</h2>
    <p class="hint" data-copy="iconIntro"></p>
    <div class="row"><label data-copy="iconScale">Icon size</label><input type="range" id="iconScale" min="50" max="200" step="10"><span id="iconScaleV"></span></div>
    <p class="hint" data-copy="iconScaleHint"></p>
    <div id="iconLegend" style="display:grid;grid-template-columns:repeat(auto-fill,minmax(230px,1fr));gap:6px 14px;margin-top:10px"></div>
    <p class="hint" data-copy="iconCredit"></p>
  </div>
</section>

<!-- ================= WEATHER RADAR ================= -->
<section id="tMeteo" class="tab hide">
  <div class="card">
    <h2 data-copy="radar">Weather radar</h2>
    <div class="row"><label data-copy="radarSrc">Data source</label>
      <select id="radarSrc">
        <option value="0" data-copy="srcChmu">CHMU (sharper, Czechia only)</option>
        <option value="2" data-copy="srcChmuM">CHMU masked (only rain reaching the ground)</option>
        <option value="1" data-copy="srcRv">RainViewer (Europe and beyond)</option>
      </select></div>
    <p class="hint" data-copy="srcDiff"></p>
    <p class="hint" data-copy="radarHint">Outside Czechia CHMU has no data and the screen stays blank — use RainViewer.</p>
    <p class="hint" data-copy="restartHint"></p>
    <div class="row"><label class="chk"><input type="checkbox" id="meteoLegend"><span data-copy="mtLegend">Show the legend (dBZ / mm/h)</span></label></div>
    <p class="hint" data-copy="mtLegendHint">The legend takes up the left edge of the map. If you know the scale, hide it and see more ground.</p>

    <h3 data-copy="stormHdr">Weather radar only for storms</h3>
    <div class="row"><label class="chk"><input type="checkbox" id="stormOnly"><span data-copy="stormOnly">Weather radar in the cycling only when rain/a storm is coming</span></label></div>
    <div class="dep" data-dep="stormOnly">
      <div class="row"><label data-copy="stormDbz">Echo at least (dBZ)</label><input type="number" id="stormDbz" min="4" max="60" step="1"></div>
      <div class="row"><label data-copy="stormKm">Within (km)</label><input type="number" id="stormKm" min="5" max="250" step="5"></div>
    </div>
    <p class="hint" data-copy="stormHint"></p>
  </div>
</section>

<!-- ================= SYSTEM ================= -->
<section id="tSys" class="tab hide">
  <div class="card">
    <h2 data-copy="system">System</h2>
    <div class="row"><label data-copy="adminPass">Admin password</label>
      <input type="password" id="adminPass" placeholder="•••" autocomplete="current-password"></div>
    <p class="hint" id="pwState"></p>
    <p class="hint" data-copy="passHint"></p>
    <div class="row" style="margin-top:12px">
      <button class="sec" onclick="location='/update'" data-copy="fwUpdate">Firmware update</button>
      <button class="sec" onclick="location.href='/api/export'" data-copy="export">Export settings</button>
      <button class="sec" onclick="document.getElementById('imp').click()" data-copy="import">Import</button>
      <input type="file" id="imp" class="hide" accept="application/json" onchange="importCfg(this)">
      <button class="sec" onclick="doReboot()" data-copy="reboot">Reboot</button>
      <button class="danger" onclick="doReset()" data-copy="factory">Factory reset</button>
    </div>
  </div>

  <div class="card">
    <h2 data-copy="pwChangeHdr">Change the admin password</h2>
    <div class="row"><label data-copy="pwCur">Current password</label>
      <input type="password" id="pwCur" placeholder="•••" autocomplete="current-password"></div>
    <div class="row"><label data-copy="newPass">New password</label>
      <input type="password" id="newPass" autocomplete="new-password"></div>
    <div class="row"><label data-copy="newPass2">New password again</label>
      <input type="password" id="newPass2" autocomplete="new-password"></div>
    <div class="row"><button class="sec" onclick="changePw()" data-copy="pwChange">Change password</button></div>
    <p class="hint" data-copy="pwChangeHint"></p>
    <p class="hint" data-copy="passNote"></p>
  </div>

  <div class="card">

    <!-- Data source credits for services used by the firmware. -->
    <h2 data-copy="srcTitle">Data sources</h2>
    <p class="hint" data-copy="srcIntro">The data comes from the services below. Several of them require their source to be credited, which is why they are listed here. The full terms are in LICENSE.txt.</p>
    <p class="hint">
      <a href="https://adsb.fi" target="_blank" rel="noopener">adsb.fi</a> ·
      <a href="https://adsb.lol" target="_blank" rel="noopener">adsb.lol</a>, <a href="https://www.adsbdb.com" target="_blank" rel="noopener">adsbdb</a> ·
      <a href="https://opendata.chmi.cz" target="_blank" rel="noopener">CHMI</a> ·
      <a href="https://www.rainviewer.com" target="_blank" rel="noopener">RainViewer</a> ·
      <a href="https://open-meteo.com" target="_blank" rel="noopener">Open-Meteo</a> ·
      <a href="https://www.geonames.org" target="_blank" rel="noopener">GeoNames</a> (CC BY 4.0) ·
      <a href="https://www.nasa.gov/spot-the-station/" target="_blank" rel="noopener">NASA Spot the Station</a> ·
      <a href="https://www.naturalearthdata.com" target="_blank" rel="noopener">Natural Earth</a> ·
      <a href="https://ourairports.com/data/" target="_blank" rel="noopener">OurAirports</a> ·
      <a href="http://ip-api.com" target="_blank" rel="noopener">ip-api.com</a> ·
      <span data-copy="srcIcons">aircraft silhouettes from</span> <a href="https://github.com/wiedehopf/tar1090/blob/5d59b1ba2c5e30eb23f1161940367b7767f10ad5/html/markers.js" target="_blank" rel="noopener">tar1090</a>
    </p>
  </div>
</section>

</div>

<div class="bar hide" id="rsBar"><span id="rsTxt"></span><button onclick="restartNow()" data-copy="rsNow">Restart now</button></div>
<div id="msg"></div>

<script>
const COPY={tabCtl:"Control",tabLoc:"Location",tabScr:"Screens",tabLook:"Display",tabClock:"Clock",tabMeteo:"Weather radar",fontHdr:"Typeface",tabPlanes:"Aircraft",
  tabPreview:"Preview",previewStart:"Start preview",previewStop:"Stop preview",previewInterval:"Refresh interval",
  previewRes:"Resolution",previewSave:"Save PNG",previewSaved:"Screenshot saved",
  previewLoading:"Loading preview…",previewLive:"Live preview. Click the display to stop.",
  previewOff:"The display is off.",previewRetry:"Preview unavailable. Retrying…",
  tabSys:"System",
  timezone:"Time zone",
  wifi:"WiFi",network:"Network",password:"Password",scan:"Scan",connect:"Connect",
  wifiHint:"After saving the device connects and the access point disappears.",
  wifiHintSta:"Changing the network drops this page. If the connection fails, the device brings up its own MeteoPlaneRadar network and you enter it again.",
  wifiNow:"Connected to",autoSaved:"Saved",
  restartHint:"A change is saved straight away, but it takes effect only after a restart of the device. A bar with a Restart now button appears at the bottom; if you do not use it, the device restarts by itself 2 minutes after the last such change, so there is time to change several things at once.",
  rsTxt:"Changes take effect after a restart. The device restarts by itself in {t}.",rsNow:"Restart now",rsGoing:"Restarting, the page will reload in a moment…",
  remote:"Remote control",rangeLbl:"Range",statusHdr:"Device status",
  remoteHint:"The range only applies to the Aircraft and Weather screens. Using this pauses the automatic cycling.",
  location:"Location",findCity:"Find a town",search:"Search",found:"Found",lat:"Latitude",lon:"Longitude",
  screens:"Screens",
  scrClock:"Clock",scrPlanes:"Aircraft",scrMeteo:"Weather radar",scrForecast:"Forecast",scrIss:"ISS",board:"Board",
  scrHint:"Disabled screens are skipped and their tab on this page is hidden. The Aircraft and Weather radar tabs stay visible while the aircraft nearby alert or storm-only radar is enabled. The Settings screen on the display is always reachable.",
  autoRotate:"Auto cycling (seconds, 0 = off)",
  dotsHide:"Screen dots at the top",dotsAlways:"always shown",dots3:"hide after 3 s",dots5:"hide after 5 s",dots10:"hide after 10 s",
  dotsHint:"The dots show which screen you are on. They appear after a switch or a touch and go away after the chosen time. They always stay on the Settings screen, are not shown with an aircraft alert, and at night the auto cycling does not bring them up - only a touch, a long press or a switch from the browser does.",
  rotHint:"Cycling is paused by a swipe, a long press or a switch from the browser - for three times the interval, then it resumes on its own. A plain tap does not stop it; an open aircraft detail holds it. It does not run on the Settings screen.",
  radar:"Weather radar",radarSrc:"Data source",srcChmu:"CHMU (sharper, Czechia only)",
  srcRv:"RainViewer (Europe and beyond)",mtLegend:"Show the legend (dBZ / mm/h)",
  mtLegendHint:"The legend takes up the left edge of the map. If you know the scale, hide it and see more ground.",
  radarHint:"Outside Czechia CHMU has no data and the screen stays blank — use RainViewer.",
  brightness:"Brightness",clockHdr:"Clock",briDay:"Day brightness",briNight:"Night brightness",
  nightAuto:"Switch automatically with the sun",
  nightMode:"Night brightness",nmManual:"by hand (tap the clock)",nmSun:"with the sun",nmClock:"by the clock",
  nightWindow:"Night from – to",
  nightHint:"With the sun, night follows sunset and sunrise where the device is; the offset makes it longer or shorter. By the clock, night is the chosen window every day, and it may cross midnight (22:00 – 6:00).",
  darkHdr:"Display off at night",darkOn:"Switch the display off at night",darkWindow:"Off from – to",
  darkAlerts:"Aircraft alerts light the display",
  darkHint:"In the chosen window the display goes fully dark, but the device keeps running and downloading. A touch lights it for 30 seconds; the first touch only lights it and switches nothing. When enabled, a nearby aircraft alert also lights the display.",
  clockLayout:"Clock layout",clA:"basic",clC:"with the Sun and the Moon",clD:"with the next hours",
  clockLayoutHint:"Basic: date, time, weather and wind spread over the display. With the Sun and the Moon: today's high and low in the weather row, and at the bottom the rise and set times of the Sun and the Moon; the Moon's icon shows its phase. With the next hours: the weather in 2, 4 and 6 hours at the bottom. In the last two the wind is in the weather row, and is left out when it does not fit - rain comes first. The Sun and the Moon are for the location in the settings; the Moon is worked out on the device.",
  nightOffset:"Offset from sunrise/sunset (min)",
  secStyle:"Seconds ring",secOff:"off",secDots:"dots",secLine:"line",secComet:"comet",clockColor:"Clock colour",
  secColor:"Seconds colour",metric:"Metric units (m, km/h)",topBearing:"Window faces (top of the radar)",
  planes:"Aircraft",altMin:"Lowest altitude ({u})",altMax:"Highest altitude ({u})",
  onlyCs:"Only aircraft with a callsign",sqAlert:"Alert on emergency squawks (7500/7600/7700)",
  watch:"Watched callsign or ICAO",
  planesHint:"Filters affect drawing only. They never hide an emergency squawk or a watched aircraft.",
  planesView:"Radar view",
  planeMapLayers:"Map layers",planeLakes:"Lake outlines",planeAirports:"Airports",planeCityNames:"City names",
  planeAirlineLogos:"Airline logos",planeAirlineName:"Airline name in aircraft details",
  airportCodeFormat:"Airport codes",airportCodeHint:"Airports without an IATA code display their ICAO code.",
  showRoute:"Show the route (from – to) in the aircraft detail",
  showRouteHint:"The route is looked up by callsign in public databases (adsb.lol and adsbdb; when one is down the device switches to the other) and is sometimes wrong. Airlines use the same callsign on different legs and the database does not always keep up. Switched off, the route is neither shown nor looked up.",
  planeLegend:"Show the altitude legend on the radar",
  planeLegendHint:"The colour bar with the band boundaries under the aircraft count. If you know the colours by heart, hide it and see more map.",
  planesViewHint:"The radar is turned so that the direction you look out of the window is at the top. The window view below uses the same direction. The - and + buttons on the Settings screen change it too. The weather radar deliberately does not turn; a rain map is read with north up. Units apply to the aircraft detail.",
  pwNone:"No password is set yet - update, import and reset are open.",pwSet:"A password is set.",
  passNote:"Note: the default is no password, which leaves update, import and reset open to anyone on the network. The password is stored in the clear because the update page uses HTTP Basic, where a digest cannot be used - so it protects against the household, not against an attacker. A forgotten password can only be cleared by holding BOOT at startup (~3 s), which also erases WiFi and every other setting.",
  srcTitle:"Data sources",
  srcIntro:"The data comes from the services below. Several of them require their source to be credited, which is why they are listed here. The full terms are in LICENSE.txt.",
  system:"System",adminPass:"Admin password",newPass:"New password",
  passHint:"Only needed when a password is set. Firmware updates, settings import and the factory reset ask for it; saving the settings does not, and never changes it.",
  fwUpdate:"Firmware update",export:"Export settings",import:"Import",reboot:"Reboot",factory:"Factory reset",
  settings:"Settings",saved:"Saved",failed:"Failed",searching:"Searching…",
  nothing:"Nothing found",disabled:"That screen is switched off",
  confirmReset:"Really erase all settings including WiFi?",wifiSaved:"Saved networks",
  wifiSavedHint:"The device remembers up to three networks. They can be typed in even when out of range - set up the office network while still at home. When the link drops, after a minute the device tries the other saved networks, strongest first. An empty password field keeps the stored password. Saving does not disconnect the device.",
  wifiSaveList:"Save networks",passStored:"password stored",passNone:"password",ssidPh:"network name",
  stormHdr:"Weather radar only for storms",
  stormOnly:"Weather radar in the cycling only when rain/a storm is coming",stormDbz:"Echo at least (dBZ)",
  stormKm:"Within (km)",
  stormHint:"The weather radar joins the cycling only when rain is coming. Every 5 minutes the newest CHMU radar frame is checked; when an echo at least this strong lies within this distance, the weather radar joins the cycling, and after two clear frames it drops out again. Works even with the Weather radar screen switched off above. Roughly: 20 dBZ light rain, 40 dBZ heavy rain, above 50 dBZ a storm with possible hail. The data is CHMU's, so Czechia and a little beyond. Needs automatic cycling on.",
  paHdr:"Aircraft nearby",planeAlert:"Show the aircraft only when one is near (or in the window view)",
  paKm:"Within (km)",paSec:"Show for (seconds)",
  paMode:"What to show",paMode0:"The aircraft detail at once",paMode1:"The radar first, then the detail",paMode2:"Only the radar with the aircraft marked",paModeHint:"On the radar the aircraft gets a cyan ring and the line under the clock says how far away it is. With the radar first, it is shown for about a quarter of the time set (at least 5 s, at most 15 s) and the detail gets the rest.",
  paHint:"When an aircraft comes close, the device switches to it for a moment. The Aircraft screen then never comes up in the cycling by itself: as soon as an aircraft comes this close, the device switches to it, shows that aircraft (the radar, its detail, or one after the other) and after the set time goes back to where it was. Each aircraft is shown once (per 15 minutes). Works without automatic cycling too. The window view (above) takes priority - an aircraft you can see from the window is shown even if it is further away than another one behind the house. Touching the screen during the alert ends it and stays on the aircraft.",
  srcChmuM:"CHMU masked (only rain reaching the ground)",
  srcDiff:"CHMU shows everything the radars see at full colour - including rain that evaporates before it reaches the ground and the anvils of distant storms. CHMU masked is the same picture, but at full colour only where measurements at 2 km say the rain actually reaches the ground; the rest is paler. For 'will it rain here?' masked is more accurate, for watching storms the full one is better.",
  clockFont:"Typeface (all screens)",fontThin:"Inter thin",fontPixel:"pixel (original)",
  altHdr:"Colours by altitude",altBelow:"below {a}",altB1:"Boundary 1 ({u})",altB2:"Boundary 2 ({u})",
  altB3:"Boundary 3 ({u})",altDef:"Default colours and boundaries",
  altHint:"Three boundaries split the altitudes into four bands, each with its own colour. The default is red below 2 km, orange 2-6 km, yellow 6-10 km and blue above 10 km. The boundaries must ascend. The boundaries and the legend on the display are in metres or in feet, following the Metric units option above.",
  altBad:"The boundaries must ascend",winHdr:"Window view",winOn:"Use the window view",
  dir0:"north (N)",dir45:"north-east (NE)",dir90:"east (E)",dir135:"south-east (SE)",dir180:"south (S)",
  dir225:"south-west (SW)",dir270:"west (W)",dir315:"north-west (NW)",winW:"Width of the view (°)",
  winKm:"Visibility (km)",
  winHint:"The slice of sky you see from the window. Which way the window faces is set above in Radar view; here only how wide an angle of sky you see from it (spread evenly around that direction - 90° on a north-east window covers north to east) and how far you can still make out an aircraft. It is drawn as thin lines on the aircraft radar. An aircraft in the view takes priority for the alert over a nearer one you cannot see.",
  stormSt:"Storm",planeWatchSt:"Aircraft nearby",srcIcons:"aircraft silhouettes from",
  iconHdr:"Aircraft icons",
  iconIntro:"The icon's shape follows the aircraft type and its size the weight. The type comes from the type code (A20N, B738, EC35...), or from the category the transponder sends when the type is unknown. The colour shows the altitude (see Colours by altitude above).",
  iconScale:"Icon size",iconScaleHint:"Size of the aircraft icons on the radar and in the detail, as a percentage of the default. The selection, watched and alert rings follow the icon size.",
  iconCredit:"Silhouettes adapted from tar1090. C-130 artwork by Peter Lowden.",
  icA319:"Airbus A318 / A319",icA320:"Airbus A320",icA321:"Airbus A321",
  icB737:"Boeing 737 short variants",icB738:"Boeing 737-800 / MAX 8",icB739:"Boeing 737-900 / MAX 9 / MAX 10",
  icA330:"Airbus A330 family",icA350:"Airbus A350 family",icA380:"Airbus A380",
  icNarrow:"other narrow-body jets",icWide:"other widebody jets",icQuad:"other four-engine jets",
  icRegional:"regional jets - CRJ, Embraer E-Jet, Fokker 100",
  icBizjet:"business jets - Citation, Learjet, Falcon, Gulfstream",
  icTwinprop:"turboprops - ATR, Dash 8, King Air, L 410",
  icLight:"light aircraft - Cessna, Piper, Zlin, ultralights",
  icMiltrans:"military transport - C-130, C-160, A400M",
  icFreighter:"heavy freighters - An-124, C-17, C-5, Il-76",icFighter:"fighters and jet trainers",
  icGlider:"gliders and motor gliders",icTilt:"tiltrotors - V-22, AW609",icHeli:"helicopters",
  icBalloon:"balloons and airships",icDrone:"drones",icGeneric:"type not identified",
  icNoTrack:"direction of flight unknown",more:"More",less:"Less",pwChangeHdr:"Change the admin password",
  pwCur:"Current password",newPass2:"New password again",pwChange:"Change password",
  pwChangeHint:"Fill in the current password only if one is already set. An empty new password switches the protection off.",
  pwMismatch:"The new passwords do not match",
  pwOffConfirm:"An empty password switches off the protection of update, import and reset. Continue?",
  pwWrong:"Wrong admin password",pwChanged:"Password changed",pwRemoved:"Password protection is off",
  altAbove:"above {a}",
  routeSt:"Flight route"};
let CFG={}, TAB="tPreview";
const $=id=>document.getElementById(id);

function applyCopy(){
 document.querySelectorAll("[data-copy]").forEach(e=>{const t=COPY[e.dataset.copy];if(!t)return;
  if(e.classList.contains("hint"))hint(e,t);else e.textContent=t.replace("{u}",MET()?"m":"ft");});
 renderPreviewStatus();pwState();status();if(CFG.wifi)wifiSlots();iconLegend();altLabels();}

// A hint shows its first sentence; the rest is folded under "More", which
// reads "Less" while it is open (0.9.0). Splitting
// here rather than in the copy table keeps every hint in one piece.
function hint(el,t){
 const m=t.match(/^(.+?[.!?])\s+(?=[A-Z0-9"(])/);
 el.textContent="";
 if(!m){el.textContent=t;return;}
 el.appendChild(document.createTextNode(m[1]));
 const d=document.createElement("details"),sm=document.createElement("summary");
 sm.textContent=COPY.more;d.appendChild(sm);d.appendChild(document.createTextNode(" "+t.slice(m[0].length)));
 d.addEventListener("toggle",()=>{sm.textContent=d.open?COPY.less:COPY.more;});
 el.appendChild(d);
}

// Settings that only matter with a feature switched on are hidden while it is off.
// 0.9.2: times as "HH:MM" on the page, minutes of the day in the firmware.
function tMin(v){const m=/^(\d{1,2}):(\d{2})/.exec(v||"");return m?(+m[1]*60+ +m[2])%1440:0;}
function tStr(n){n=((+n||0)%1440+1440)%1440;return String(Math.floor(n/60)).padStart(2,"0")+":"+String(n%60).padStart(2,"0");}
// Night by: 0 by hand, 1 the sun, 2 the clock = nightAuto + nightSrc.
function nmVal(){return !CFG.nightAuto?0:(CFG.nightSrc===1?2:1);}
function nightModeUi(){const v=$("nightMode").value;$("nmSunRow").classList.toggle("hide",v!=="1");$("nmClockRow").classList.toggle("hide",v!=="2");}
$("nightMode").addEventListener("change",()=>{const v=$("nightMode").value;nightModeUi();
 CFG.nightAuto=v!=="0";autoSave("nightAuto",CFG.nightAuto);
 if(v!=="0"){CFG.nightSrc=v==="2"?1:0;autoSave("nightSrc",CFG.nightSrc);}});
function deps(){document.querySelectorAll(".dep").forEach(d=>{d.classList.toggle("hide",!$(d.dataset.dep).checked);});}
document.querySelectorAll(".dep").forEach(d=>$(d.dataset.dep).addEventListener("change",deps));

// Tabs. 0.9.8: no Save button on any of them - see autoSave() and rsBar().
function showTab(id){
 if(id!=="tPreview")stopPreview();
 TAB=id;tabVis();
 document.querySelectorAll("section.tab").forEach(s=>s.classList.toggle("hide",s.id!=id));
 document.querySelectorAll("#tabs button").forEach(b=>b.classList.toggle("on",b.dataset.tab==id));
 window.scrollTo(0,0);
}
document.querySelectorAll("#tabs button").forEach(b=>b.onclick=()=>showTab(b.dataset.tab));

let previewSession=null,previewStatus="";
function renderPreviewStatus(){
 const screen=$("previewScreen");
 screen.classList.toggle("running",previewSession!==null);
 screen.setAttribute("aria-label",COPY[previewSession?"previewStop":"previewStart"]);
 $("previewStatus").textContent=previewStatus?COPY[previewStatus]:"";
}
function setPreviewStatus(status){
 if(previewStatus===status)return;
 previewStatus=status;
 renderPreviewStatus();
}
function stopPreview(){
 if(!previewSession)return;
 const session=previewSession;
 previewSession=null;
 clearTimeout(session.timer);
 session.request?.abort();
 setPreviewStatus("");
}
function schedulePreview(session){
 const delay=Math.max(0,Number($("previewInterval").value)*1000-(performance.now()-session.started));
 session.timer=setTimeout(()=>{
  session.timer=0;
  fetchPreview(session);
 },delay);
}
function paintPreview(ctx,bytes){
 const {width,height}=ctx.canvas;
 if(bytes.length!==width*height*2)throw new Error("Invalid preview frame");
 const image=ctx.createImageData(width,height);
 for(let i=0,j=0;i<bytes.length;i+=2,j+=4){
  const pixel=bytes[i]|(bytes[i+1]<<8);
  const red=pixel>>11,green=(pixel>>5)&63,blue=pixel&31;
  image.data[j]=(red<<3)|(red>>2);
  image.data[j+1]=(green<<2)|(green>>4);
  image.data[j+2]=(blue<<3)|(blue>>2);
  image.data[j+3]=255;
 }
 ctx.putImageData(image,0,0);
}
async function fetchPreview(session){
 if(session!==previewSession)return;
 session.started=performance.now();
 const request=new AbortController();
 session.request=request;
 const timeout=setTimeout(()=>request.abort(),6000);
 try{
  const response=await fetch("/api/preview?f="+Number($("previewRes").value),{signal:request.signal,cache:"no-store"});
  if(!response.ok)throw new Error("Preview unavailable");
  const off=response.status===204;
  const bytes=off?null:new Uint8Array(await response.arrayBuffer());
  if(session!==previewSession)return;
  const ctx=$("previewFrame").getContext("2d");
  if(off)ctx.clearRect(0,0,ctx.canvas.width,ctx.canvas.height);
  else paintPreview(ctx,bytes);
  setPreviewStatus(off?"previewOff":"previewLive");
 }catch(e){if(session===previewSession)setPreviewStatus("previewRetry");}
 finally{
  clearTimeout(timeout);
  session.request=null;
  if(session===previewSession)schedulePreview(session);
 }
}
function startPreview(){
 if(previewSession)return;
 previewSession={timer:0,request:null};
 setPreviewStatus("previewLoading");
 fetchPreview(previewSession);
}
$("previewScreen").addEventListener("click",()=>{
 if(previewSession){stopPreview();return;}
 if(TAB!=="tPreview"||document.hidden)return;
 startPreview();
});
const previewInterval=$("previewInterval");
try{
 const saved=localStorage.getItem("mprPreviewInterval");
 if([...previewInterval.options].some(option=>option.value===saved))previewInterval.value=saved;
}catch(e){}
previewInterval.addEventListener("change",()=>{
 try{localStorage.setItem("mprPreviewInterval",previewInterval.value);}catch(e){}
 if(previewSession?.timer){clearTimeout(previewSession.timer);schedulePreview(previewSession);}
});
const previewRes=$("previewRes");
try{
 const saved=localStorage.getItem("mprPreviewRes");
 if([...previewRes.options].some(option=>option.value===saved))previewRes.value=saved;
}catch(e){}
function applyPreviewRes(){
 const cv=$("previewFrame");
 cv.width=480/Number(previewRes.value);cv.height=cv.width;
}
applyPreviewRes();
previewRes.addEventListener("change",()=>{
 try{localStorage.setItem("mprPreviewRes",previewRes.value);}catch(e){}
 applyPreviewRes();
 if(previewSession){
  if(previewSession.timer)clearTimeout(previewSession.timer);
  schedulePreview(previewSession);
 }
});
$("previewSave").addEventListener("click",async()=>{
 // Take the preview slot for ourselves: stop the live session first so its
 // periodic fetch cannot race this request, and resume it afterwards.
 const resume=previewSession!==null;
 stopPreview();
 try{
  const response=await fetch("/api/preview?f="+Number($("previewRes").value),{cache:"no-store"});
  if(response.status===204){msg(COPY.previewOff,"warn");return;}
  if(!response.ok)throw new Error("Preview unavailable");
  const bytes=new Uint8Array(await response.arrayBuffer());
  const cv=$("previewFrame");
  cv.width=480/Number(previewRes.value);cv.height=cv.width;
  paintPreview(cv.getContext("2d"),bytes);
  const blob=await new Promise(res=>cv.toBlob(res,"image/png"));
  if(!blob)throw new Error("Screenshot failed");
  const a=document.createElement("a");
  a.href=URL.createObjectURL(blob);
  a.download="meteoplaneradar-"+cv.width+"x"+cv.height+".png";
  a.click();
  setTimeout(()=>URL.revokeObjectURL(a.href),1000);
  msg(COPY.previewSaved,"ok");
 }catch(e){msg(COPY.failed,"err");}
 finally{if(resume)startPreview();}
});
document.addEventListener("visibilitychange",()=>{if(document.hidden)stopPreview();});
window.addEventListener("pagehide",stopPreview);

// Keep the aircraft and weather radar tabs reachable while their alert or
// storm-only mode is on. The active tab stays visible until you leave it.
const isOn=id=>$(id).checked;
const TAB_VIS={
 tClock:()=>isOn("sClock"),
 tPlanes:()=>isOn("sPlanes")||isOn("planeAlert"),
 tMeteo:()=>isOn("sMeteo")||isOn("stormOnly")};
function tabVis(){
 for(const id in TAB_VIS){
  const b=document.querySelector('#tabs button[data-tab="'+id+'"]');
  b.classList.toggle("hide",!TAB_VIS[id]()&&TAB!=id);
 }
}
["sClock","sPlanes","sMeteo","planeAlert","stormOnly"]
 .forEach(id=>$(id).addEventListener("change",tabVis));

// One timer: an older message's timeout must not wipe a newer message early.
let msgT=0;
function msg(t,c){$("msg").textContent=t;$("msg").className=c||"";clearTimeout(msgT);msgT=setTimeout(()=>{$("msg").textContent=""},4000);}
function rgb565ToHex(v){const r=(v>>11&31)*255/31|0,g=(v>>5&63)*255/63|0,b=(v&31)*255/31|0;
 return "#"+[r,g,b].map(x=>x.toString(16).padStart(2,"0")).join("");}
function hexToRgb565(h){const r=parseInt(h.substr(1,2),16),g=parseInt(h.substr(3,2),16),b=parseInt(h.substr(5,2),16);
 return ((r>>3)<<11)|((g>>2)<<5)|(b>>3);}

const SCR=[[0,"scrClock"],[1,"scrPlanes"],[5,"scrIss"],[2,"scrMeteo"],[3,"scrForecast"],[4,"settings"]];
function drawScrBtns(cur,enabled){
 $("scrBtns").innerHTML=SCR.map(([i,k])=>{
  const on=enabled?enabled[i]:true;
  const cls=(i==cur)?"":"sec";
  const dis=on?"":" disabled style='opacity:.4'";
  return "<button class='"+cls+"'"+dis+" onclick='goScreen("+i+")'>"+COPY[k]+"</button>";
 }).join(" ");
}
// POST JSON. A 403 from a protected action means the admin password did not
// match - said in words rather than as a bare "Failed".
async function api(u,b){
 const r=await fetch(u,{method:"POST",headers:{"Content-Type":"application/json"},body:JSON.stringify(b||{})});
 if(r.status==403)msg(COPY.pwWrong,"err");
 return r;
}
async function post(u,b){try{const r=await api(u,b);
 if(r.status==409)msg(COPY.disabled,"warn");else if(!r.ok&&r.status!=403)msg(COPY.failed,"err");
 await status();}catch(e){msg(COPY.failed,"err")}}
function goScreen(i){post("/api/screen",{index:i});}
function stepScreen(d){post("/api/screen",{step:d});}
function stepRange(d){post("/api/range",{step:d});}

// --- Automatic saving -------------------------------------------------------
// The API applies only the keys it actually receives, so a single field can be
// sent on its own without disturbing anything else.
//
// 0.9.8: every field, including the three that need a restart (the location,
// the set of screens, the radar source). The device holds those back and says
// so in its answer; the page then shows the restart bar. Nothing restarts
// mid-keystroke: fields are sent on "change", and the device waits 2 minutes
// after the last such change before restarting by itself.
let saveTimer = {};
function autoSave(key, val){const o={};o[key]=val;autoSaveObj(key,o);}
function autoSaveObj(key, o){
 clearTimeout(saveTimer[key]);
 saveTimer[key] = setTimeout(async () => {
  try{
   const r = await fetch("/api/config",{method:"POST",headers:{"Content-Type":"application/json"},body:JSON.stringify(o)});
   msg(r.ok ? COPY.autoSaved : COPY.failed, r.ok ? "ok" : "err");
   if(r.ok){try{rsBar(await r.json());}catch(e){}}
  }catch(e){ msg(COPY.failed,"err"); }
 }, 350);
}

// The restart bar (0.9.8). Shown on every tab while the device holds changes
// that need a restart, with the device's own countdown; "Restart now" writes
// them and restarts at once.
let RS_LEFT=0,RS_GOING=false;
function rsDraw(){
 const on=RS_GOING||RS_LEFT>0;
 $("rsBar").classList.toggle("hide",!on);document.body.classList.toggle("hasbar",on);
 $("rsBar").querySelector("button").classList.toggle("hide",RS_GOING);
 if(RS_GOING){$("rsTxt").textContent=COPY.rsGoing;return;}
 if(on)$("rsTxt").textContent=COPY.rsTxt.replace("{t}",Math.floor(RS_LEFT/60)+":"+String(RS_LEFT%60).padStart(2,"0"));
}
function rsBar(j){if(!j||j.restartIn===undefined||RS_GOING)return;RS_LEFT=+j.restartIn||0;rsDraw();}
setInterval(()=>{if(RS_GOING)return;if(RS_LEFT>0){RS_LEFT--;if(RS_LEFT==0)rsWait();else rsDraw();}},1000);
// The device is going down: wait for it to answer again, then reload.
function rsWait(){
 RS_GOING=true;rsDraw();
 const t0=Date.now();
 const poll=async()=>{try{const r=await fetch("/api/status",{cache:"no-store"});if(r.ok&&Date.now()-t0>4000){location.reload();return;}}catch(e){}
  setTimeout(poll,1500);};
 setTimeout(poll,3000);
}
async function restartNow(){try{await fetch("/api/reboot",{method:"POST"});}catch(e){}rsWait();}

// The location goes as a pair; the screens as one set.
function saveLoc(){const la=parseFloat($("lat").value),lo=parseFloat($("lon").value);
 if(isNaN(la)||isNaN(lo))return;autoSaveObj("loc",{lat:la,lon:lo});}
["lat","lon"].forEach(id=>$(id).addEventListener("change",saveLoc));
const SCR_IDS={clock:"sClock",planes:"sPlanes",meteo:"sMeteo",forecast:"sForecast",iss:"sIss"};
function saveScreens(){const o={};for(const k in SCR_IDS)o[k]=$(SCR_IDS[k]).checked;autoSaveObj("screens",{screens:o});}
Object.values(SCR_IDS).forEach(id=>$(id).addEventListener("change",saveScreens));

// [id, event, JSON key, how to read the value]
const AUTO = [
 ["metric","change","metric",e=>e.checked],
 ["topBearing","change","topBearing",e=>+e.value],
 ["briDay","input","briDay",e=>+e.value],
 ["briNight","input","briNight",e=>+e.value],
 ["nightFrom","change","nightFrom",e=>tMin(e.value)],
 ["nightTo","change","nightTo",e=>tMin(e.value)],
 ["darkOn","change","darkOn",e=>e.checked],
 ["darkFrom","change","darkFrom",e=>tMin(e.value)],
 ["darkTo","change","darkTo",e=>tMin(e.value)],
 ["darkAlerts","change","darkAlerts",e=>e.checked],
 ["clockLayout","change","clockLayout",e=>+e.value],
 ["nightOffset","change","nightOffset",e=>+e.value],
 ["secStyle","change","secStyle",e=>+e.value],
 ["clockColor","change","clockColor",e=>hexToRgb565(e.value)],
 ["secColor","change","secColor",e=>hexToRgb565(e.value)],
 ["altMin","change","altMin",e=>fOut(+e.value)],
 ["altMax","change","altMax",e=>fOut(+e.value)],
 ["onlyCallsign","change","onlyCallsign",e=>e.checked],
 ["squawkAlert","change","squawkAlert",e=>e.checked],
 ["meteoLegend","change","meteoLegend",e=>e.checked],
 ["radarSrc","change","radarSrc",e=>+e.value],
 ["showRoute","change","showRoute",e=>e.checked],
 ["planeLegend","change","planeLegend",e=>e.checked],
 ["planeLakes","change","planeLakes",e=>e.checked],
 ["planeAirports","change","planeAirports",e=>e.checked],
 ["planeCityNames","change","planeCityNames",e=>e.checked],
 ["planeAirlineLogos","change","planeAirlineLogos",e=>e.checked],
 ["planeAirlineName","change","planeAirlineName",e=>e.checked],
 ["airportCodeFormat","change","airportCodeFormat",e=>e.value],
 ["watch","change","watch",e=>e.value],
 ["autoRotate","change","autoRotate",e=>+e.value],
 ["dotsHide","change","dotsHide",e=>+e.value],
 ["clockFont","change","clockFont",e=>+e.value],
 ["stormOnly","change","stormOnly",e=>e.checked],
 ["stormDbz","change","stormDbz",e=>+e.value],
 ["stormKm","change","stormKm",e=>+e.value],
 ["planeSource","change","planeSource",e=>+e.value],
 ["tar1090Url","change","tar1090Url",e=>e.value.trim()],
 ["planeAlert","change","planeAlert",e=>e.checked],
 ["planeAlertKm","change","planeAlertKm",e=>+e.value],
 ["planeAlertSec","change","planeAlertSec",e=>+e.value],
 ["planeAlertMode","change","planeAlertMode",e=>+e.value],
 ["windowOn","change","windowOn",e=>e.checked],
 ["windowWidth","change","windowWidth",e=>+e.value],
 ["windowKm","change","windowKm",e=>+e.value],
 ["iconScale","input","planeIconScale",e=>+e.value],
];
// The altitude levels and the colours each go as one set - applied one value
// at a time, the levels would pass through an out-of-order state and be refused.
["ab0","ab1","ab2"].forEach(id=>{$(id).addEventListener("change",()=>altSave("bands"));$(id).addEventListener("input",altLabels);});
["ac0","ac1","ac2","ac3"].forEach(id=>$(id).addEventListener("change",()=>altSave("colors")));
// 0.8.7: altitudes follow the units option. The firmware keeps the colour
// boundaries in metres and the filter in feet; the page shows both in metres
// with "Metric units" on and in feet with it off, and converts on the way in
// and out. Feet are rounded to 100 ft and metres to 100 m (filter) or 1 m
// (boundaries), so a value typed in either unit reads back the same.
function MET(){return $("metric").checked;}
const bandIn=m=>MET()?m:Math.round(m/0.3048/100)*100;          // stored m -> field
const bandOut=v=>MET()?Math.round(v):Math.round(v*0.3048);     // field -> stored m
const fIn=ft=>MET()?Math.round(ft*0.3048/100)*100:ft;          // stored ft -> field
const fOut=v=>Math.min(60000,Math.max(0,MET()?Math.round(v/0.3048):Math.round(v)));
let BANDS_M=[2000,6000,10000],FILT_FT=[0,60000];
function unitFields(){
 BANDS_M.forEach((m,i)=>{const e=$("ab"+i);e.value=bandIn(m);e.step=MET()?100:500;e.max=MET()?20000:65000;});
 ["altMin","altMax"].forEach((id,i)=>{const e=$(id);e.value=fIn(FILT_FT[i]);e.step=MET()?100:500;e.max=MET()?18300:60000;});
 document.querySelectorAll("[data-copy=altB1],[data-copy=altB2],[data-copy=altB3],[data-copy=altMin],[data-copy=altMax]")
  .forEach(e=>e.textContent=COPY[e.dataset.copy].replace("{u}",MET()?"m":"ft"));
 altLabels();
}
$("metric").addEventListener("change",unitFields);
["altMin","altMax"].forEach((id,i)=>$(id).addEventListener("change",e=>{FILT_FT[i]=fOut(+e.target.value);}));
// A field still showing what was loaded keeps the exact stored metres - so
// changing one boundary in feet does not nudge the other two by rounding.
function altBands(){return[0,1,2].map(i=>{const v=+$("ab"+i).value;return v===bandIn(BANDS_M[i])?BANDS_M[i]:bandOut(v);});}
function altColors(){return[0,1,2,3].map(i=>hexToRgb565($("ac"+i).value));}
function altOk(b){return b[0]>0&&b[0]<b[1]&&b[1]<b[2];}
// The colour rows say which altitudes they cover, from the boundaries above:
// "below 2 km", "2-6 km", ... "above 10 km".
function km(v){return (Math.round(v/100)/10).toString();}
// Feet to the nearest 100, grouped by thousands: 6 600 (cs, sk), 6,600 (en).
function ftx(m){return (Math.round(m/0.3048/100)*100).toLocaleString("en-US");}
function altLabels(){
 const b=altBands(),T=COPY,f=MET()?km:ftx,u=MET()?" km":" ft";
 const lab=[T.altBelow.replace("{a}",f(b[0])+u),f(b[0])+"–"+f(b[1])+u,
            f(b[1])+"–"+f(b[2])+u,T.altAbove.replace("{a}",f(b[2])+u)];
 lab.forEach((t,i)=>{if($("al"+i))$("al"+i).textContent=t;});
}
function altSave(what){
 if(what=="bands"){const b=altBands();if(!altOk(b)){msg(COPY.altBad,"warn");return;}BANDS_M=b;autoSave("altBands",b);}
 else autoSave("altColors",altColors());
}
function altDefaults(){
 BANDS_M=[2000,6000,10000];BANDS_M.forEach((v,i)=>$("ab"+i).value=bandIn(v));
 [0xF800,0xFC00,0xFFE0,0x001F].forEach((v,i)=>$("ac"+i).value=rgb565ToHex(v));
 autoSave("altBands",BANDS_M);autoSave("altColors",altColors());altLabels();
}
let wired=false;   // load() runs again after an import - wire only once
function wireAutoSave(){
 if(wired)return;wired=true;
 AUTO.forEach(([id,ev,key,get])=>{
  const el=$(id); if(!el) return;
  el.addEventListener(ev,()=>autoSave(key,get(el)));
 });
 ["planeTrailMin","planePollSec"].forEach(id=>{
  const field=$(id);
  field.addEventListener("change",()=>{
   if(field.reportValidity())autoSave(id,field.valueAsNumber);
  });
 });
}

async function load(){
 const r=await fetch("/api/config");CFG=await r.json();
 applyCopy();
 $("ver").textContent="v"+CFG.version;
 // The WiFi card is shown in BOTH modes. Hiding it once connected meant that
 // swapping a router forced you back to the touchscreen, or to a factory reset.
 $("cardWifi").classList.remove("hide");
 if(CFG.apMode){
  $("cardRemote").classList.add("hide");scan();
  if(!wired&&TAB==="tPreview"&&!previewSession)showTab("tCtl");
 }
 $("wifiHintTxt").textContent=CFG.apMode?COPY.wifiHint:COPY.wifiHintSta;
 $("lat").value=CFG.lat.toFixed(4);$("lon").value=CFG.lon.toFixed(4);
 $("sClock").checked=CFG.screens.clock;$("sPlanes").checked=CFG.screens.planes;
 $("sMeteo").checked=CFG.screens.meteo;$("sForecast").checked=CFG.screens.forecast;
 $("sIss").checked=CFG.screens.iss;
 $("autoRotate").value=CFG.autoRotate;$("dotsHide").value=String(CFG.dotsHide||0);$("radarSrc").value=CFG.radarSrc;
 $("meteoLegend").checked=CFG.meteoLegend;$("showRoute").checked=CFG.showRoute!==false;
 $("planeLegend").checked=CFG.planeLegend!==false;
 $("planeLakes").checked=CFG.planeLakes!==false;
 $("planeAirports").checked=CFG.planeAirports!==false;
 $("planeCityNames").checked=CFG.planeCityNames!==false;
 $("planeAirlineLogos").checked=CFG.planeAirlineLogos!==false;
 $("planeAirlineName").checked=CFG.planeAirlineName!==false;
 $("airportCodeFormat").value=CFG.airportCodeFormat==="iata"?"iata":"icao";
 $("briDay").value=CFG.briDay;$("briNight").value=CFG.briNight;
 $("nightMode").value=String(nmVal());$("nightOffset").value=CFG.nightOffset;
 $("nightFrom").value=tStr(CFG.nightFrom??1320);$("nightTo").value=tStr(CFG.nightTo??360);
 $("darkOn").checked=!!CFG.darkOn;$("darkFrom").value=tStr(CFG.darkFrom??1380);$("darkTo").value=tStr(CFG.darkTo??360);
 $("darkAlerts").checked=CFG.darkAlerts!==false;$("clockLayout").value=String(CFG.clockLayout||0);nightModeUi();
 $("secStyle").value=CFG.secStyle;$("metric").checked=CFG.metric;
 // Eight directions; anything between them snaps to the nearest one.
 $("topBearing").value=String((Math.round((CFG.topBearing||0)/45)%8)*45);
 $("clockColor").value=rgb565ToHex(CFG.clockColor);$("secColor").value=rgb565ToHex(CFG.secColor);
 FILT_FT=[CFG.altMin,CFG.altMax];
 pwState();
 $("onlyCallsign").checked=CFG.onlyCallsign;$("squawkAlert").checked=CFG.squawkAlert;$("watch").value=CFG.watch||"";
 $("clockFont").value=(CFG.clockFont!=null)?CFG.clockFont:1;
 BANDS_M=(CFG.altBands||[2000,6000,10000]).slice();
 (CFG.altColors||[0xF800,0xFC00,0xFFE0,0x001F]).forEach((v,i)=>$("ac"+i).value=rgb565ToHex(v));
 $("stormOnly").checked=!!CFG.stormOnly;$("stormDbz").value=CFG.stormDbz||20;$("stormKm").value=CFG.stormKm||50;
 $("planeSource").value=CFG.planeSource||0;$("tar1090Url").value=CFG.tar1090Url||"";
 $("planePollSec").value=CFG.planePollSec??0;
 $("planeTrailMin").value=CFG.planeTrailMin??0;
 $("planeAlert").checked=!!CFG.planeAlert;$("planeAlertKm").value=CFG.planeAlertKm||5;$("planeAlertSec").value=CFG.planeAlertSec||15;$("planeAlertMode").value=CFG.planeAlertMode||0;
 $("windowOn").checked=!!CFG.windowOn;
 $("windowWidth").value=CFG.windowWidth||90;$("windowKm").value=CFG.windowKm||15;
 $("iconScale").value=CFG.planeIconScale||100;iconScaleLbl();
 wifiSlots();
 if(CFG.apMode)$("wifiSlots").classList.add("hide");
 unitFields();deps();bri();wireAutoSave();status();tabVis();rsBar(CFG);
}
// Says whether a password is actually set - more use than a static sentence,
// and it is the first thing to check when /update stops asking for one.
function pwState(){
 if(!$("pwState"))return;
 const on=!!CFG.hasPassword;
 $("pwState").textContent=on?COPY.pwSet:COPY.pwNone;
 $("pwState").className="hint "+(on?"ok":"warn");
}
function bri(){$("briDayV").textContent=$("briDay").value+"%";$("briNightV").textContent=$("briNight").value+"%";}
$("briDay").addEventListener("input",bri);$("briNight").addEventListener("input",bri);
function iconScaleLbl(){$("iconScaleV").textContent=$("iconScale").value+"%";}
$("iconScale").addEventListener("input",iconScaleLbl);

async function status(){
 try{const s=await(await fetch("/api/status")).json();
 drawScrBtns(s.screen,s.enabled);
 rsBar(s);
 if(!CFG.apMode&&$("wifiNow")) $("wifiNow").textContent=COPY.wifiNow+" "+s.ssid+".";
 const hasR=(s.range&&s.range.length>0);
 $("rangeNow").textContent=hasR?s.range:"–";
 $("rMinus").disabled=!hasR;$("rPlus").disabled=!hasR;
 $("rMinus").style.opacity=$("rPlus").style.opacity=hasR?"1":".4";
 const rows=[["IP",s.ip],["WiFi",s.ssid+" ("+s.rssi+" dBm)"],["Uptime",s.uptime],
  ["Heap",s.heap+" B"],["PSRAM",s.psram+" B"],["Restart",s.resetReason],
  ["ADS-B",s.adsb],["Radar",s.radar],[COPY.scrForecast,s.forecast],
  [COPY.stormSt,s.storm],[COPY.planeWatchSt,s.planeWatch],[COPY.routeSt,s.route],
  ["ISS position",s.issPosition],["ISS docking",s.issDocking],
  [COPY.timezone,s.timezone],
  ["Firmware","v"+s.version],[COPY.board,s.board]];
 $("statusTab").innerHTML=rows.map(r=>"<tr><td>"+r[0]+"</td><td>"+r[1]+"</td></tr>").join("");}catch(e){}
}
setInterval(status,10000);

// The admin password has its own endpoint and its own button: it is never
// sent with Save, so a typo in the field that unlocks a reset cannot end up
// as the new password.
async function changePw(){
 const n=$("newPass").value,n2=$("newPass2").value;
 if(n!==n2){msg(COPY.pwMismatch,"warn");return;}
 if(!n&&!confirm(COPY.pwOffConfirm))return;
 try{const r=await api("/api/password",{password:$("pwCur").value,newPassword:n});
  if(r.ok){const j=await r.json();CFG.hasPassword=!!j.hasPassword;pwState();
   ["pwCur","newPass","newPass2"].forEach(i=>$(i).value="");
   msg(j.hasPassword?COPY.pwChanged:COPY.pwRemoved,"ok");}
  else if(r.status!=403)msg(COPY.failed,"err");
 }catch(e){msg(COPY.failed,"err")}
}
async function scan(){
 const s=$("ssid");s.innerHTML="<option>…</option>";
 try{const l=await(await fetch("/api/scan")).json();
 s.innerHTML=l.map(n=>"<option value='"+n.ssid+"'>"+n.ssid+" ("+n.rssi+")</option>").join("");
 $("ssidList").innerHTML=l.map(n=>"<option value='"+n.ssid+"'>").join("");}catch(e){s.innerHTML=""}
}
// The three remembered networks. Passwords never come back from the device,
// so an empty field means "keep what is stored" and the placeholder says
// whether there is anything stored.
function wifiSlots(){
 (CFG.wifi||[]).forEach((w,i)=>{if(!$("ws"+i))return;$("ws"+i).value=w.ssid||"";$("wp"+i).value="";
  $("ws"+i).placeholder=COPY.ssidPh;$("wp"+i).placeholder=w.hasPass?COPY.passStored:COPY.passNone;});
}
async function saveWifiList(){
 const nets=[0,1,2].map(i=>({ssid:$("ws"+i).value.trim(),pass:$("wp"+i).value}));
 try{const r=await fetch("/api/wifilist",{method:"POST",headers:{"Content-Type":"application/json"},body:JSON.stringify({nets})});
 msg(r.ok?COPY.saved:COPY.failed,r.ok?"ok":"err");
 if(r.ok){const c=await(await fetch("/api/config")).json();CFG.wifi=c.wifi;wifiSlots();}}catch(e){msg(COPY.failed,"err")}
}
// Use the rows of the legend sprite in the same order as PlaneIconKind.
const ICONS=["icGeneric","icLight","icTwinprop","icBizjet","icRegional","icNarrow","icWide","icQuad",
 "icMiltrans","icFreighter","icFighter","icHeli","icTilt","icGlider","icBalloon","icDrone",
 "icA319","icA320","icA321","icB737","icB738","icB739","icA330","icA350","icA380","icNoTrack"];
function iconLegend(){
 $("iconLegend").innerHTML=ICONS.map((key,i)=>"<div class='chk' style='gap:10px'>"+
  "<span aria-hidden='true' class='plane-symbol' style='background-position:0 "+(-42*i)+"px'></span>"+
  "<span>"+COPY[key]+"</span></div>").join("");
}
const airlineGallery=$("airlineGallery"),airlineFilter=$("airlineFilter"),airlineBadges=$("airlineBadges");
const airlineGalleryStatus=$("airlineGalleryStatus");
let airlineGalleryLoading=false;
function setAirlineGalleryStatus(message){
 airlineGalleryStatus.textContent=message;
 airlineGalleryStatus.hidden=!message;
}
airlineFilter.addEventListener("input",()=>{
 const query=airlineFilter.value.trim().toLowerCase();
 let found=false;
 for(const item of airlineBadges.children){
  item.hidden=!item.textContent.toLowerCase().includes(query);
  if(!item.hidden)found=true;
 }
 setAirlineGalleryStatus(found?"":"No airlines match your search.");
});
airlineGallery.addEventListener("toggle",async ()=>{
 if(!airlineGallery.open||airlineGalleryLoading||airlineBadges.childElementCount)return;
 airlineGalleryLoading=true;
 setAirlineGalleryStatus("Loading airline badges…");
 try{
  const response=await fetch("/api/airline-badges");
  if(!response.ok)throw new Error("Airline badges unavailable");
  const gallery=await response.json();
  const scale=2;
  const style=airlineBadges.style;
  style.setProperty("--badge-image",'url("'+gallery.image+'")');
  style.setProperty("--badge-size",gallery.width*scale+"px "+gallery.height*scale+"px");
  style.setProperty("--badge-width",gallery.cellWidth*scale+"px");
  style.setProperty("--badge-height",gallery.cellHeight*scale+"px");
  const items=document.createDocumentFragment();
  for(const entry of gallery.entries){
   const item=document.createElement("li"),badge=document.createElement("span");
   const name=document.createElement("span"),codes=document.createElement("span");
   item.className="airline-badge";
   badge.className="airline-symbol";
   badge.setAttribute("aria-hidden","true");
   badge.style.backgroundPosition=(-entry.x*scale)+"px "+(-entry.y*scale)+"px";
   name.textContent=entry.name;
   codes.className="airline-codes";
   codes.textContent=entry.codes;
   item.append(badge,name,codes);
   items.append(item);
  }
  airlineBadges.append(items);
  airlineFilter.classList.remove("hide");
  setAirlineGalleryStatus("");
 }catch(e){setAirlineGalleryStatus("Couldn’t load the badges. Reopen the gallery to retry.");}
 finally{airlineGalleryLoading=false;}
});
async function saveWifi(){
 const r=await fetch("/api/wifi",{method:"POST",headers:{"Content-Type":"application/json"},
  body:JSON.stringify({ssid:$("ssid").value,pass:$("wpass").value})});
 msg(r.ok?COPY.saved:COPY.failed,r.ok?"ok":"err");
}
async function geo(){
 const q=$("q").value.trim();if(!q)return;msg(COPY.searching);
 $("geoRow").classList.add("hide");$("geoSel").innerHTML="";
 try{const l=await(await fetch("/api/geocode?q="+encodeURIComponent(q))).json();
 if(!l.length){$("geoRow").classList.add("hide");$("geoSel").innerHTML="";msg(COPY.nothing,"warn");return;}
 $("geoRow").classList.remove("hide");
 $("geoSel").innerHTML=l.map(c=>"<option value='"+c.lat+","+c.lon+"'>"+c.name+(c.country?", "+c.country:"")+"</option>").join("");
 pickCity();msg("");}catch(e){$("geoRow").classList.add("hide");msg(COPY.failed,"err")}
}
function pickCity(){const v=$("geoSel").value.split(",");$("lat").value=(+v[0]).toFixed(4);$("lon").value=(+v[1]).toFixed(4);saveLoc();}
async function importCfg(el){
 const f=el.files[0];if(!f)return;const t=await f.text();
 el.value="";
 let cfg;try{cfg=JSON.parse(t);}catch(e){msg(COPY.failed,"err");return;}
 const r=await api("/api/import",{password:$("adminPass").value,config:cfg});
 if(r.status!=403)msg(r.ok?COPY.saved:COPY.failed,r.ok?"ok":"err");if(r.ok)load();
}
async function doReboot(){restartNow();}
async function doReset(){
 if(!confirm(COPY.confirmReset))return;
 const r=await api("/api/reset",{password:$("adminPass").value});
 if(r.status!=403)msg(r.ok?COPY.saved:COPY.failed,r.ok?"ok":"err");
}
load();
</script></body></html>)rawliteral";
