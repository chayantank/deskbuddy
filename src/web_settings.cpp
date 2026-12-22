#include <Arduino.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <ArduinoJson.h>
#include "web_settings.h"
#include "display_manager.h"
#include "storage.h"
#include "face_renderer.h"
#include "menu_system.h"
#include "app_clock.h"
#include "app_weather.h"
#include "app_settings.h"

extern DisplayManager g_display;
extern Storage g_storage;
extern FaceRenderer g_face;
extern MenuSystem g_menu;
extern AppClock appClock;
extern AppWeather appWeather;
extern AppSettings appSettings;
extern AppID g_currentApp;
void switchApp(AppID newApp);

static WebServer web(80);

static const char PAGE[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>DeskBuddy</title>
<style>
:root{--bg:#0d0f12;--card:#171a1f;--line:#262a31;--fg:#e8eaed;--mute:#8b9099;--acc:#7cc4ff}
*{box-sizing:border-box}body{margin:0;background:var(--bg);color:var(--fg);font:16px/1.4 system-ui,-apple-system,sans-serif}
main{max-width:480px;margin:auto;padding:16px 16px 80px}
h1{font-size:22px;margin:8px 0 2px}.sub{color:var(--mute);font-size:14px;margin-bottom:16px}
section{background:var(--card);border:1px solid var(--line);border-radius:14px;padding:4px 14px;margin:12px 0}
h2{font-size:13px;text-transform:uppercase;letter-spacing:.06em;color:var(--mute);margin:14px 0 4px}
.row{display:flex;align-items:center;justify-content:space-between;gap:12px;min-height:52px;border-top:1px solid var(--line)}
h2+.row{border-top:0}label{flex:1}
.seg{display:flex;border:1px solid var(--line);border-radius:10px;overflow:hidden}
.seg button{background:none;border:0;color:var(--fg);padding:9px 12px;font:inherit;min-width:44px}
.seg button.on{background:var(--acc);color:#04121f;font-weight:600}
select,input{background:#0f1216;color:var(--fg);border:1px solid var(--line);border-radius:10px;padding:9px 10px;font:inherit}
input[type=number]{width:72px;text-align:center}
.sw{appearance:none;width:50px;height:30px;border-radius:15px;background:#3a3f47;position:relative;border:0;padding:0}
.sw:checked{background:var(--acc)}.sw::after{content:"";position:absolute;top:3px;left:3px;width:24px;height:24px;border-radius:50%;background:#fff;transition:left .15s}
.sw:checked::after{left:23px}
.btn{background:var(--acc);color:#04121f;border:0;border-radius:10px;padding:10px 14px;font:inherit;font-weight:600}
.ghost{background:none;color:var(--mute);border:1px solid var(--line)}
.city{display:flex;justify-content:space-between;align-items:center;min-height:48px;border-top:1px solid var(--line)}
.city small{color:var(--mute)}.x{background:none;border:0;color:var(--mute);font-size:22px;padding:4px 10px}
#hits button{display:block;width:100%;text-align:left;background:none;border:0;border-top:1px solid var(--line);color:var(--fg);padding:10px 2px;font:inherit}
.add{display:flex;gap:8px;padding:10px 0}.add input{flex:1}
#toast{position:fixed;left:50%;bottom:20px;transform:translateX(-50%);background:#24303c;padding:10px 16px;border-radius:20px;opacity:0;transition:opacity .2s}
#toast.show{opacity:1}
</style></head><body><main>
<h1>DeskBuddy</h1><div class="sub">Changes apply on the buddy right away.</div>

<section><h2>Display</h2>
<div class="row"><label>Brightness</label><div class="seg" id="bright"></div></div>
<div class="row"><label for="h24">24-hour clock</label><input type="checkbox" class="sw" id="h24"></div>
<div class="row"><label for="flip">Flip screen</label><input type="checkbox" class="sw" id="flip"></div>
<div class="row"><label for="auto">Cycle screens every 2 min</label><input type="checkbox" class="sw" id="auto"></div>
</section>

<section><h2>Face</h2>
<div class="row"><label for="eye">Eye style</label><select id="eye"></select></div>
<div class="row"><label for="sleep">Falls asleep after (min)</label><input type="number" id="sleep" min="1" max="60"></div>
<div class="row"><select id="face" aria-label="Expression"></select><button class="btn" id="show">Show</button></div>
</section>

<section><h2>Pomodoro (minutes)</h2>
<div class="row"><label for="pf">Focus</label><input type="number" id="pf" min="1" max="120"></div>
<div class="row"><label for="ps">Short break</label><input type="number" id="ps" min="1" max="60"></div>
<div class="row"><label for="pl">Long break</label><input type="number" id="pl" min="1" max="60"></div>
</section>

<section><h2>Weather cities (up to 4)</h2>
<div id="cities"></div>
<div class="add"><input id="q" placeholder="Add a city" autocomplete="off"><button class="btn" id="find">Find</button></div>
<div id="hits"></div>
</section>
<div id="toast" role="status"></div>
</main>
<script>
const $=id=>document.getElementById(id);let S={},cities=[];
function toast(t){const e=$('toast');e.textContent=t;e.classList.add('show');clearTimeout(e._t);e._t=setTimeout(()=>e.classList.remove('show'),1500)}
async function save(p){const r=await fetch('/save',{method:'POST',body:new URLSearchParams(p)});
 if(r.ok){S=await r.json();render();toast('Saved')}else toast('Not saved: '+await r.text())}
function render(){
 $('bright').innerHTML=['25%','50%','75%','100%'].map((t,i)=>`<button class="${i==S.bright?'on':''}" onclick="save({bright:${i}})">${t}</button>`).join('');
 for(const k of['h24','flip','auto'])$(k).checked=!!S[k];
 $('eye').innerHTML=S.eyes.map((n,i)=>`<option value="${i}"${i==S.eye?' selected':''}>${n}</option>`).join('');
 if(!$('face').options.length)$('face').innerHTML=S.faces.map((n,i)=>`<option value="${i}">${n}</option>`).join('');
 $('sleep').value=S.sleep;[$('pf').value,$('ps').value,$('pl').value]=S.pomo;
 cities=S.cities?S.cities.split(';').map(c=>c.split(',')):[];
 $('cities').innerHTML=cities.map((c,i)=>`<div class="city"><span>${c[0]} <small>${(+c[1]).toFixed(2)}, ${(+c[2]).toFixed(2)}</small></span>`+
  (cities.length>1?`<button class="x" aria-label="Remove ${c[0]}" onclick="dropCity(${i})">&times;</button>`:'')+`</div>`).join('');
}
function saveCities(){save({cities:cities.map(c=>c.join(',')).join(';')})}
function dropCity(i){cities.splice(i,1);saveCities()}
$('h24').onchange=e=>save({h24:+e.target.checked});$('flip').onchange=e=>save({flip:+e.target.checked});
$('auto').onchange=e=>save({auto:+e.target.checked});$('eye').onchange=e=>save({eye:e.target.value});
$('sleep').onchange=e=>save({sleep:e.target.value});
for(const k of['pf','ps','pl'])$(k).onchange=()=>save({pomo:[$('pf').value,$('ps').value,$('pl').value].join(',')});
$('show').onclick=()=>fetch('/face',{method:'POST',body:new URLSearchParams({e:$('face').value})}).then(()=>toast('Look at the buddy'));
async function find(){const q=$('q').value.trim();if(!q)return;$('hits').innerHTML='Searching...';
 try{const r=await(await fetch('https://geocoding-api.open-meteo.com/v1/search?count=5&name='+encodeURIComponent(q))).json();
  const h=r.results||[];$('hits').innerHTML=h.length?'':'No match';
  h.forEach(c=>{const b=document.createElement('button');b.textContent=`${c.name}, ${c.admin1||''} ${c.country_code||''}`;
   b.onclick=()=>{if(cities.length>=4)return toast('4 cities max');cities.push([c.name.replace(/[,;]/g,' ').slice(0,15),c.latitude.toFixed(4),c.longitude.toFixed(4)]);
    $('hits').innerHTML='';$('q').value='';saveCities()};$('hits').appendChild(b)})}
 catch(e){$('hits').innerHTML='City search needs internet on this phone'}}
$('find').onclick=find;$('q').onkeydown=e=>{if(e.key=='Enter')find()};
fetch('/state').then(r=>r.json()).then(s=>{S=s;render()});
</script></body></html>)HTML";

static void sendState() {
    JsonDocument d;
    d["bright"] = g_storage.getBrightness();
    d["h24"] = g_storage.getTimeFormat24();
    d["flip"] = g_storage.getDisplayFlip();
    d["auto"] = g_storage.getAutoCycle();
    d["eye"] = g_storage.getEyeStyle();
    d["sleep"] = g_storage.getSleepTimeout() / 60000;
    JsonArray p = d["pomo"].to<JsonArray>();
    for (int i = 0; i < 3; i++) p.add(g_storage.getPomoMin(i));
    d["cities"] = appWeather.cityList();
    JsonArray eyes = d["eyes"].to<JsonArray>();
    for (const char* n : {"Round", "Square", "Outline", "Dots"}) eyes.add(n);
    JsonArray faces = d["faces"].to<JsonArray>();
    for (int i = 0; i < (int)Expression::COUNT; i++) faces.add(g_face.getExpressionName((Expression)i));
    String out;
    serializeJson(d, out);
    web.send(200, "application/json", out);
}

static bool argInt(const char* name, int lo, int hi, int& v) {
    if (!web.hasArg(name)) return false;
    v = constrain(web.arg(name).toInt(), lo, hi);
    return true;
}

// Rebuilt from parsed numbers so a bad request can't store junk (max 4, names without , or ;)
static bool cleanCities(const String& in, String& out) {
    out = "";
    int n = 0, from = 0;
    while (from < (int)in.length()) {
        int end = in.indexOf(';', from); if (end < 0) end = in.length();
        String item = in.substring(from, end);
        from = end + 1;
        int c1 = item.indexOf(','), c2 = item.lastIndexOf(',');
        if (c1 <= 0 || c2 <= c1 || ++n > 4) return false;
        float lat = item.substring(c1 + 1, c2).toFloat(), lon = item.substring(c2 + 1).toFloat();
        if (lat < -90 || lat > 90 || lon < -180 || lon > 180) return false;
        String name = item.substring(0, min(c1, 15));
        name.trim();
        out += String(out.length() ? ";" : "") + name + "," + String(lat, 4) + "," + String(lon, 4);
    }
    return true;
}

static void handleSave() {
    int v;
    if (argInt("bright", 0, 3, v)) { g_storage.setBrightness(v); g_display.setBrightness(v); }
    if (argInt("h24", 0, 1, v)) g_storage.setTimeFormat24(v);
    if (argInt("flip", 0, 1, v)) { g_storage.setDisplayFlip(v); g_display.setFlip(v); }
    if (argInt("auto", 0, 1, v)) g_storage.setAutoCycle(v);
    if (argInt("eye", 0, (int)EyeStyle::COUNT - 1, v)) { g_storage.setEyeStyle(v); g_face.setEyeStyle((EyeStyle)v); }
    if (argInt("sleep", 1, 60, v)) { g_storage.setSleepTimeout(v * 60000UL); g_face.setSleepTimeout(v * 60000UL); }
    if (web.hasArg("pomo")) {
        int f = 0, s = 0, l = 0;
        if (sscanf(web.arg("pomo").c_str(), "%d,%d,%d", &f, &s, &l) != 3) return web.send(400, "text/plain", "pomo");
        g_storage.setPomoMin(constrain(f, 1, 120), constrain(s, 1, 60), constrain(l, 1, 60));
        appClock.reloadSettings();
    }
    if (web.hasArg("cities")) {
        String list;
        if (!cleanCities(web.arg("cities"), list)) return web.send(400, "text/plain", "cities");
        g_storage.setCities(list);
        appWeather.reloadCities();
    }
    appSettings.reloadValues();
    sendState();
}

static void handleFace() {
    int v;
    if (!argInt("e", 0, (int)Expression::COUNT - 1, v)) return web.send(400, "text/plain", "e");
    g_menu.hide();
    if (g_currentApp != AppID::FACE) switchApp(AppID::FACE);
    g_face.setExpression((Expression)v, 250);
    web.send(204);
}

namespace WebSettings {
void begin() {
    MDNS.begin("deskbuddy");
    MDNS.addService("http", "tcp", 80);
    web.on("/", HTTP_GET, [] { web.send_P(200, "text/html", PAGE); });
    web.on("/state", HTTP_GET, sendState);
    web.on("/save", HTTP_POST, handleSave);
    web.on("/face", HTTP_POST, handleFace);
    web.begin();
}

void handle() { web.handleClient(); }
}
