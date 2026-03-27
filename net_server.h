#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <PubSubClient.h>
#include <WiFiClient.h>
#include <ArduinoJson.h>
#include "config.h"
#include "state.h"

// Внешние зависимости из других модулей
extern BoilerStatus   g_status;
extern BoilerSettings g_settings;
extern BoilerTimings  g_timings;
extern bool g_wifi_ok, g_mqtt_ok;
extern int32_t g_dmp_current, g_dmp_open, g_dmp_closed, g_dmp_work;
void uart_send(const char *cmd); // объявление без include uart_mgr.h

static WebServer    _api(80);
static WiFiClient   _mqtt_wc;
static PubSubClient _mqtt(_mqtt_wc);

// Auth
char   _admin_pass[32] = "1234";  // определение (extern в uart_mgr.h)
static bool   _auth_ok = false;  // сессия до перезагрузки ESP

static bool auth_check() {
    return _auth_ok;
}
static void auth_deny() {
    _api.send(403, "application/json", "{\"error\":\"Unauthorized\"}");
}

// - Web UI HTML (PROGMEM) -
static const char WEB_HTML[] PROGMEM = R"HTML(
<!DOCTYPE html><html lang="en"><head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Boiler Control</title>
<style>
*{box-sizing:border-box;margin:0;padding:0}
body{font-family:sans-serif;background:#1e1e2e;color:#cdd6f4;min-height:100vh;padding-bottom:40px}
.tabs{display:flex;background:#313244;overflow-x:auto;position:sticky;top:0;z-index:10}
.tab{padding:10px 14px;cursor:pointer;white-space:nowrap;font-size:.85rem;border-bottom:2px solid transparent;flex-shrink:0}
.tab.active{border-bottom-color:#89b4fa;color:#89b4fa}
.pane{display:none;padding:12px;max-width:100%;margin:0}
.pane.active{display:block}
.card{background:#313244;border-radius:10px;padding:12px;margin-bottom:8px}
h3{color:#89b4fa;margin-bottom:10px;font-size:.95rem;font-weight:500}
.row{display:flex;align-items:center;justify-content:space-between;margin-bottom:7px}
.lbl{color:#6c7086;font-size:.82rem}.val{color:#cdd6f4;font-weight:500}
.badge{padding:2px 9px;border-radius:10px;font-size:.78rem;font-weight:500}
.green{background:#1e3a2f;color:#a6e3a1}.red{background:#3a1e1e;color:#f38ba8}
.blue{background:#1e2a3a;color:#89b4fa}.yellow{background:#3a3a1e;color:#f9e2af}
.orange{background:#3a2a1e;color:#fab387}.gray{background:#2a2a3a;color:#cdd6f4}
.btns{display:flex;gap:7px;flex-wrap:wrap;margin-top:6px}
button{padding:7px 14px;border:none;border-radius:7px;cursor:pointer;font-size:.85rem;transition:.15s}
button:active{filter:brightness(.85)}
.btn-green{background:#1e3a2f;color:#a6e3a1;border:1px solid #a6e3a1}
.btn-blue{background:#1e2a3a;color:#89b4fa;border:1px solid #89b4fa}
.btn-red{background:#3a1e1e;color:#f38ba8;border:1px solid #f38ba8}
.btn-gray{background:#2a2a3a;color:#cdd6f4;border:1px solid #45475a}
.btn-active{background:#89b4fa!important;color:#1e1e2e!important;border-color:#89b4fa!important}
.pm{display:flex;align-items:center;gap:6px;margin-bottom:8px;flex-wrap:wrap}
.pm .pm-lbl{color:#6c7086;font-size:.82rem;min-width:120px;flex-shrink:0}
.pm .ctrl{display:flex;align-items:center;gap:5px}
.pm button{width:34px;height:34px;padding:0;font-size:1.1rem}
.pm .disp{min-width:76px;text-align:center;background:#1e1e2e;border-radius:6px;padding:5px 8px;color:#89b4fa;font-weight:500;font-size:.9rem}
.save-btn{width:100%;margin-top:8px;padding:9px;background:#a6e3a1;color:#1e1e2e;border-radius:7px;font-weight:500;font-size:.9rem;border:none;cursor:pointer}
.relay-grid{display:grid;grid-template-columns:1fr 1fr 1fr;gap:7px;margin-top:6px}
.relay-btn{padding:11px 0;text-align:center;border-radius:7px;cursor:pointer;border:1px solid #45475a;background:#1e1e2e;color:#6c7086;transition:.15s;font-size:.85rem}
.relay-btn.on{border-color:#a6e3a1;color:#a6e3a1;background:#1e3a2f}
input[type=number],input[type=text]{padding:6px 8px;background:#1e1e2e;color:#cdd6f4;border:1px solid #45475a;border-radius:6px;font-size:.85rem;max-width:100%}
#status-line{font-size:.75rem;color:#6c7086;text-align:center;padding:6px;position:fixed;bottom:0;left:0;right:0;background:#181825;z-index:20}
.alarm-banner{background:#3a1e1e;border:1px solid #f38ba8;border-radius:8px;padding:12px;margin-bottom:10px;display:none}
.alarm-banner h3{color:#f38ba8}
</style></head><body>
<div class="tabs">
  <div class="tab active" onclick="showTab('main')">Main</div>
  <div class="tab" onclick="showTab('boiler')">Boiler</div>
  <div class="tab" onclick="showTab('fuel')">Fuel</div>
  <div class="tab" onclick="showTab('manual')">Manual</div>
  <div class="tab" onclick="showTab('settings')" id="tab-settings">&#9881; Settings</div>
</div>

<!-- MAIN -->
<div id="pane-main" class="pane active">
  <div id="alarm-banner" class="alarm-banner">
    <h3 id="alarm-title">ALARM</h3>
    <div id="alarm-text" style="color:#f38ba8;margin:6px 0 10px"></div>
    <button class="btn-red" style="width:100%;padding:11px;font-size:.95rem" onclick="sendCmd('ALARM_RESET')">RESET ALARM</button>
  </div>
  <div class="card">
    <h3>Mode</h3>
    <div class="btns">
      <button id="btn-standby" class="btn-gray" onclick="sendCmd('MODE:STANDBY')">Standby</button>
      <button id="btn-auto"    class="btn-green" onclick="sendCmd('MODE:AUTO')">Auto</button>
      <button id="btn-off"     class="btn-red"   onclick="sendCmd('MODE:OFF')">Off</button>
    </div>
  </div>
  <div class="card">
    <div class="row"><span class="lbl">State</span><span id="s-state" class="badge blue">-</span></div>
    <div class="row"><span class="lbl">Fuel type</span><span id="s-fuel" class="badge orange">-</span></div>
    <div class="row"><span class="lbl">Flame</span><span id="s-flame" class="badge gray">-</span></div>
    <div class="row"><span class="lbl">Damper</span><span id="s-dmp" class="val">-</span></div>
  </div>
  <div class="card">
    <h3>Temperatures</h3>
    <div class="row"><span class="lbl">Supply</span><span id="t0" class="val" style="color:#fab387">-</span></div>
    <div class="row"><span class="lbl">Accumulator</span><span id="t1" class="val" style="color:#89b4fa">-</span></div>
    <div class="row"><span class="lbl">Fuel</span><span id="t2" class="val" style="color:#a6e3a1">-</span></div>
  </div>
  <div class="card">
    <button class="btn-gray" style="width:100%;padding:9px" onclick="sendCmd('ALARM_RESET')">Reset alarm (manual)</button>
  </div>
</div>

<!-- BOILER -->
<div id="pane-boiler" class="pane">
  <div class="card"><h3>Coolant settings</h3>
    <div id="pm-boiler"></div>
    <button class="save-btn" onclick="saveBoiler()">Save</button>
  </div>
</div>

<!-- FUEL -->
<div id="pane-fuel" class="pane">
  <div class="card"><h3>Fuel type</h3>
    <div class="btns">
      <button id="btn-diesel" class="btn-gray" onclick="setFuel('DIESEL')">DIESEL (no preheat)</button>
      <button id="btn-oil"    class="btn-gray" onclick="setFuel('OIL')">OIL (preheating)</button>
    </div>
  </div>
  <div class="card"><h3>Fuel temperature (OIL mode)</h3>
    <div id="pm-fuel"></div>
    <button class="save-btn" onclick="saveFuel()">Save</button>
  </div>
</div>

<!-- SETTINGS (password protected) -->
<div id="pane-settings" class="pane">

  <!-- Login form -->
  <div id="settings-lock" class="card" style="text-align:center;padding:30px">
    <div style="font-size:2rem;margin-bottom:12px">&#128274;</div>
    <h3 style="margin-bottom:16px">Settings locked</h3>
    <p style="color:#6c7086;font-size:.85rem;margin-bottom:16px">Enter password to access settings</p>
    <div style="display:flex;gap:8px;justify-content:center">
      <input type="password" id="pass-input" placeholder="Password"
        style="width:160px;padding:9px;background:#1e1e2e;color:#cdd6f4;
               border:1px solid #45475a;border-radius:7px;font-size:.95rem"
        onkeydown="if(event.key==='Enter')doLogin()">
      <button class="btn-blue" onclick="doLogin()">Enter</button>
    </div>
    <div id="login-err" style="color:#f38ba8;margin-top:10px;font-size:.85rem"></div>
  </div>

  <!-- Settings content (hidden until login) -->
  <div id="settings-content" style="display:none">

    <div style="display:flex;justify-content:space-between;align-items:center;margin-bottom:10px">
      <span style="color:#a6e3a1;font-size:.85rem">&#128275; Unlocked</span>
      <button class="btn-gray" onclick="doLogout()" style="padding:5px 12px;font-size:.8rem">Lock</button>
    </div>

    <!-- Timings -->
    <div class="card"><h3>FSM Timings (seconds)</h3>
      <div id="pm-timings"></div>
      <button class="save-btn" onclick="saveTimings()">Save timings</button>
    </div>

    <!-- Damper -->
    <div class="card">
      <h3>Damper calibration</h3>
      <div style="display:grid;grid-template-columns:1fr 1fr 1fr 1fr;gap:6px;margin-bottom:10px;text-align:center">
        <div><div class="badge gray" style="display:block;margin-bottom:3px">Current</div><span id="dmp-cur" style="font-weight:500">-</span></div>
        <div><div class="badge gray" style="display:block;margin-bottom:3px">Open</div><span id="dmp-open" style="color:#89b4fa">-</span></div>
        <div><div class="badge gray" style="display:block;margin-bottom:3px">Closed</div><span id="dmp-closed" style="color:#6c7086">-</span></div>
        <div><div class="badge gray" style="display:block;margin-bottom:3px">Work</div><span id="dmp-work" style="color:#a6e3a1">-</span></div>
      </div>
      <div style="display:grid;grid-template-columns:1fr 1fr 1fr;gap:6px;margin-bottom:8px">
        <button class="btn-blue" onclick="sendCmd('DAMPER_OPEN');setTimeout(fetchDamper,3000)">&#8593; Open</button>
        <button class="btn-gray" onclick="sendCmd('DAMPER_WORK');setTimeout(fetchDamper,3000)">&#9679; Work</button>
        <button class="btn-gray" onclick="sendCmd('DAMPER_CLOSE');setTimeout(fetchDamper,3000)">&#8595; Close</button>
      </div>
      <div style="display:flex;gap:5px;margin-bottom:8px;flex-wrap:wrap">
        <button class="btn-gray" style="flex:1" onclick="dmpStep(-100)">-100</button>
        <button class="btn-gray" style="flex:1" onclick="dmpStep(-10)">-10</button>
        <button class="btn-gray" style="flex:1" onclick="dmpStep(-1)">-1</button>
        <button class="btn-gray" style="flex:1" onclick="dmpStep(1)">+1</button>
        <button class="btn-gray" style="flex:1" onclick="dmpStep(10)">+10</button>
        <button class="btn-gray" style="flex:1" onclick="dmpStep(100)">+100</button>
      </div>
      <div style="display:flex;gap:6px;margin-bottom:8px;align-items:center">
        <span class="lbl" style="white-space:nowrap">Go to position:</span>
        <input type="number" id="dmp-goto" value="0"
          style="flex:1;padding:6px;background:#1e1e2e;color:#cdd6f4;
                 border:1px solid #45475a;border-radius:6px;font-size:.9rem">
        <button class="btn-blue" onclick="sendCmd('DAMPER_MOVE:'+document.getElementById('dmp-goto').value);setTimeout(fetchDamper,4000)">Go</button>
        <button class="btn-gray" onclick="sendCmd('DAMPER_TEST')" title="Test 8 steps">Test</button>
      </div>
      <div style="display:grid;grid-template-columns:1fr 1fr 1fr;gap:6px;margin-bottom:6px">
        <button class="btn-green" onclick="dmpSave('open')">Set OPEN</button>
        <button class="btn-gray"  onclick="dmpSave('closed')">Set CLOSED</button>
        <button class="btn-blue"  onclick="dmpSave('work')">Set WORK</button>
      </div>
      <div id="dmp-msg" style="color:#a6e3a1;font-size:.82rem;min-height:18px"></div>
    </div>

    <!-- Flame calibration -->
    <div class="card"><h3>Flame sensor calibration</h3>
      <div class="row"><span class="lbl">Raw (0-4095)</span><span id="fl-raw" class="badge blue">-</span></div>
      <div class="row"><span class="lbl">Threshold</span><span id="fl-thr" class="val">-</span></div>
      <div class="row"><span class="lbl">Status</span><span id="fl-status" class="badge gray">-</span></div>
      <div style="height:18px;background:#2a2a3a;border-radius:5px;margin:8px 0;overflow:hidden">
        <div id="fl-bar" style="height:100%;width:0%;background:#89b4fa;transition:width .3s;border-radius:5px"></div>
      </div>
      <div class="pm"><span class="pm-lbl">Threshold</span>
        <div class="ctrl">
          <input type="number" id="fl-thr-in" min="0" max="4095" value="500" style="width:80px">
          <button class="btn-blue" onclick="flSetThr()">Set &amp; Save</button>
          <button class="btn-gray" onclick="sendCmd('FLAME_CAL')">Read</button>
        </div>
      </div>
      <div class="btns" style="margin-top:4px">
        <button class="btn-green" onclick="sendCmd('FLAME_AUTOSET_ON')">Auto-set (flame burning)</button>
        <button id="fl-inv-off" class="btn-active btn-gray" onclick="flInvert(0)">Normal</button>
        <button id="fl-inv-on"  class="btn-gray" onclick="flInvert(1)">Inverted</button>
      </div>
    </div>

    <!-- SD Card -->
    <div class="card"><h3>SD Card</h3>
      <div class="row"><span class="lbl">Status</span><span id="sd-status" class="badge gray">-</span></div>
      <div class="row"><span class="lbl">Type</span><span id="sd-type" class="val">-</span></div>
      <div class="row"><span class="lbl">Size</span><span id="sd-size" class="val">-</span></div>
      <div class="btns" style="margin-top:8px">
        <button class="btn-gray" onclick="sdReinit()">Re-init</button>
        <button class="btn-blue" onclick="sdFormat()">Clean &amp; Test</button>
      </div>
      <p style="color:#6c7086;font-size:.78rem;margin-top:7px">
        Card must be FAT32. Max 32GB recommended.<br>
        "Clean" removes boiler files and tests write.
      </p>
      <div id="sd-msg" style="margin-top:7px;font-size:.82rem"></div>
    </div>

    <!-- Change password -->
    <div class="card"><h3>Change password</h3>
      <div class="pm"><span class="pm-lbl">New password</span>
        <div class="ctrl">
          <input type="password" id="new-pass" placeholder="min 4 chars" style="width:130px">
          <button class="btn-blue" onclick="changePass()">Save</button>
        </div>
      </div>
      <div id="pass-msg" style="color:#a6e3a1;margin-top:7px;font-size:.82rem"></div>
    </div>

  </div>
</div>

<div id="status-line">Connecting...</div>

<script>
const STATE_NAMES=['STOP','PURGE','PUMP_START','SPARK','IGNITION','RUN','SHTDN_FUEL','SHTDN_COOL','SHTDN_FAN','PUMP_STOP','STANDBY','ALARM'];
const ALARM_NAMES=['','OVERHEAT','NO FLAME','IGN FAIL','SENSOR'];
const RELAY_NAMES=['Fan','Pump','Spark','Fuel','Heater'];
const RELAY_CMDS=['FAN','PUMP','SPARK','FUEL','HEATER'];

let st={mode:0,state:0,alarm:0,flame:false,temps:[0,0,0],relays:[0,0,0,0,0],fuel_type:0,dmp_pos:0,flame_raw:0,flame_thr:500};
let cfg={temp_set:70,hyst:3,alarm_t:95,fuel_set:60,fuel_hyst:5};
let tim={purge:60,pump_before:15,spark:3,ign_timeout:15,cool:300,fan:300,pump_off:300,alarm_pump:300};
let dmp={pos_current:0,pos_open:4096,pos_closed:0,pos_work:2048};

function showTab(n){
  const names=['main','boiler','fuel','manual','settings'];
  document.querySelectorAll('.tab').forEach((t,i)=>t.classList.toggle('active',names[i]===n));
  document.querySelectorAll('.pane').forEach(p=>p.classList.remove('active'));
  document.getElementById('pane-'+n).classList.add('active');
  if(n==='settings') { checkAuth(); fetchTimings(); fetchDamper(); sendCmd('FLAME_CAL'); fetchSdStatus(); }
}

// - Auth -
async function checkAuth() {
  try {
    const d = await (await fetch('/api/authstat')).json();
    if(d.auth) showSettingsContent();
    else showSettingsLock();
  } catch(e) { showSettingsLock(); }
}
function showSettingsContent() {
  document.getElementById('settings-lock').style.display='none';
  document.getElementById('settings-content').style.display='block';
}
function showSettingsLock() {
  document.getElementById('settings-lock').style.display='block';
  document.getElementById('settings-content').style.display='none';
}
async function doLogin() {
  const pass = document.getElementById('pass-input').value;
  try {
    const d = await (await fetch('/api/login?pass='+encodeURIComponent(pass))).json();
    if(d.ok) {
      document.getElementById('login-err').textContent='';
      document.getElementById('pass-input').value='';
      showSettingsContent();
      fetchTimings(); fetchDamper(); sendCmd('FLAME_CAL');
    } else {
      document.getElementById('login-err').textContent='Wrong password';
    }
  } catch(e) { document.getElementById('login-err').textContent='Error'; }
}
async function doLogout() {
  await fetch('/api/logout');
  showSettingsLock();
}
async function changePass() {
  const np = document.getElementById('new-pass').value;
  if(np.length < 4) { document.getElementById('pass-msg').textContent='Min 4 characters'; return; }
  try {
    const d = await (await fetch('/api/setpass?pass='+encodeURIComponent(np))).json();
    if(d.ok) document.getElementById('pass-msg').textContent='Password changed!';
    else document.getElementById('pass-msg').textContent='Error: '+d.error;
  } catch(e) { document.getElementById('pass-msg').textContent='Error'; }
}

function sendCmd(cmd){fetch('/api/control?cmd='+encodeURIComponent(cmd)).catch(()=>{});}

// - +/- controls -
function buildPM(id,fields){
  const c=document.getElementById(id); c.innerHTML='';
  fields.forEach(f=>{
    const d=document.createElement('div'); d.className='pm';
    d.innerHTML=`<span class="pm-lbl">${f.label}</span>
      <div class="ctrl">
        <button onclick="pmAdj('${f.key}',-${f.step})">-</button>
        <div class="disp" id="pm-${f.key}">${f.val}${f.unit}</div>
        <button onclick="pmAdj('${f.key}',${f.step})">+</button>
      </div>`;
    c.appendChild(d);
  });
}
function pmAdj(k,d){
  if(k in cfg){cfg[k]=Math.round((cfg[k]+d)*10)/10; document.getElementById('pm-'+k).textContent=cfg[k]+' C';}
  else if(k in tim){tim[k]=Math.max(1,tim[k]+d); document.getElementById('pm-'+k).textContent=tim[k]+' s';}
}
function buildBoilerPM(){buildPM('pm-boiler',[
  {key:'temp_set',label:'Target temp',val:cfg.temp_set,step:0.5,unit:' C'},
  {key:'hyst',    label:'Hysteresis', val:cfg.hyst,   step:0.5,unit:' C'},
  {key:'alarm_t', label:'Alarm temp', val:cfg.alarm_t,step:0.5,unit:' C'},
]);}
function buildFuelPM(){buildPM('pm-fuel',[
  {key:'fuel_set', label:'Target fuel temp',val:cfg.fuel_set, step:0.5,unit:' C'},
  {key:'fuel_hyst',label:'Hysteresis',      val:cfg.fuel_hyst,step:0.5,unit:' C'},
]);}
function buildTimingsPM(){buildPM('pm-timings',[
  {key:'purge',       label:'Purge fan',           val:tim.purge,       step:5, unit:' s'},
  {key:'pump_before', label:'Fan->Pump->Spark delay', val:tim.pump_before, step:1, unit:' s'},
  {key:'spark',       label:'Spark before fuel',   val:tim.spark,       step:1, unit:' s'},
  {key:'ign_timeout', label:'Ignition timeout',    val:tim.ign_timeout, step:1, unit:' s'},
  {key:'cool',        label:'Cooldown (fan on)',   val:tim.cool,        step:10,unit:' s'},
  {key:'fan',         label:'Fan off delay',       val:tim.fan,         step:10,unit:' s'},
  {key:'pump_off',    label:'Pump off delay',      val:tim.pump_off,    step:10,unit:' s'},
  {key:'alarm_pump',  label:'Alarm pump on time',  val:tim.alarm_pump,  step:10,unit:' s'},
]);}
function buildRelayGrid(){
  const g=document.getElementById('relay-grid'); g.innerHTML='';
  RELAY_NAMES.forEach((n,i)=>{
    const d=document.createElement('div');
    d.id='relay-'+i; d.className='relay-btn'+(st.relays[i]?' on':'');
    d.textContent=n; d.onclick=()=>sendCmd('RELAY:'+RELAY_CMDS[i]);
    g.appendChild(d);
  });
}
function saveBoiler(){sendCmd(`SET_BOILER:${cfg.temp_set},${cfg.hyst},${cfg.alarm_t}`);}
function saveFuel(){sendCmd(`SET_FUEL:${cfg.fuel_set},${cfg.fuel_hyst}`);}
function saveTimings(){sendCmd(`SET_TIMINGS:${tim.purge},${tim.pump_before},${tim.spark},${tim.ign_timeout},${tim.cool},${tim.fan},${tim.pump_off},${tim.alarm_pump}`);}
function setFuel(t){sendCmd('FUEL:'+t);}

// - Status update -
function applyStatus(d){
  st=d;
  // mode buttons
  ['standby','auto','off'].forEach((m,i)=>document.getElementById('btn-'+m).classList.toggle('btn-active',d.mode===i));
  document.getElementById('s-state').textContent=STATE_NAMES[d.state]||d.state;
  document.getElementById('s-fuel').textContent=d.fuel_type===0?'DIESEL':'OIL';
  document.getElementById('s-flame').textContent=d.flame?'FLAME':'no flame';
  document.getElementById('s-flame').className='badge '+(d.flame?'orange':'gray');
  document.getElementById('s-dmp').textContent=d.dmp_pos||'-';
  document.getElementById('t0').textContent=d.temps[0].toFixed(1)+' C';
  document.getElementById('t1').textContent=d.temps[1].toFixed(1)+' C';
  document.getElementById('t2').textContent=d.temps[2].toFixed(1)+' C';
  // alarm
  const ab=document.getElementById('alarm-banner');
  if(d.alarm){
    ab.style.display='block';
    document.getElementById('alarm-title').textContent='ALARM: '+(ALARM_NAMES[d.alarm]||d.alarm);
    document.getElementById('alarm-text').textContent='State: '+(STATE_NAMES[d.state]||d.state)+' | T='+d.temps[0].toFixed(1)+'C';
  } else ab.style.display='none';
  // fuel type buttons
  ['diesel','oil'].forEach((t,i)=>document.getElementById('btn-'+t).classList.toggle('btn-active',d.fuel_type===i));
  // relays
  RELAY_NAMES.forEach((_,i)=>{const e=document.getElementById('relay-'+i);if(e)e.className='relay-btn'+(d.relays[i]?' on':'');});
  // flame
  if(d.flame_raw!==undefined){
    document.getElementById('fl-raw').textContent=d.flame_raw;
    document.getElementById('fl-thr').textContent=d.flame_thr;
    document.getElementById('fl-thr-in').value=d.flame_thr;
    document.getElementById('fl-bar').style.width=Math.round(d.flame_raw/4095*100)+'%';
    document.getElementById('fl-status').textContent=d.flame_raw>d.flame_thr?'FLAME':'no flame';
    document.getElementById('fl-status').className='badge '+(d.flame_raw>d.flame_thr?'orange':'gray');
  }
  document.getElementById('status-line').textContent='Connected . '+new Date().toLocaleTimeString();
}

async function poll(){
  try{const r=await fetch('/api/status');applyStatus(await r.json());}
  catch(e){document.getElementById('status-line').textContent='Connection error';}
}
async function fetchSettings(){
  try{const d=await (await fetch('/api/settings')).json();
    Object.assign(cfg,{temp_set:d.temp_set,hyst:d.hyst,alarm_t:d.alarm,fuel_set:d.fuel_set,fuel_hyst:d.fuel_hyst});
    buildBoilerPM();buildFuelPM();}catch(e){}
}
async function fetchTimings(){
  try{const d=await (await fetch('/api/timings')).json();Object.assign(tim,d);buildTimingsPM();}catch(e){}
}
async function fetchDamper(){
  try{const d=await (await fetch('/api/damper')).json();
    dmp=d;
    document.getElementById('dmp-cur').textContent=d.pos_current;
    document.getElementById('dmp-open').textContent=d.pos_open;
    document.getElementById('dmp-closed').textContent=d.pos_closed;
    document.getElementById('dmp-work').textContent=d.pos_work;
    document.getElementById('dmp-i-open').value=d.pos_open;
    document.getElementById('dmp-i-closed').value=d.pos_closed;
    document.getElementById('dmp-i-work').value=d.pos_work;
    document.getElementById('dmp-goto').value=d.pos_current;
  }catch(e){}
}
function dmpStep(d){
  const t = dmp.pos_current + d;
  const el = document.getElementById('dmp-goto');
  if(el) el.value = t;
  sendCmd('DAMPER_MOVE:' + t);
  setTimeout(fetchDamper, 3000);
}
function dmpSave(which){
  // Сначала запрашиваем актуальную позицию, потом сохраняем
  fetch('/api/damper').then(r=>r.json()).then(d=>{
    dmp=d;
    const c=d.pos_current;
    let o=d.pos_open, cl=d.pos_closed, w=d.pos_work;
    if(which==='open')   o=c;
    if(which==='closed') cl=c;
    if(which==='work')   w=c;
    sendCmd(`SET_DAMPER:${o},${cl},${w}`);
    document.getElementById('dmp-msg').textContent=
      which.toUpperCase()+' = '+c+' (open='+o+' closed='+cl+' work='+w+')';
    setTimeout(fetchDamper, 800);
  }).catch(()=>{
    // Fallback — используем сохранённые значения
    const c=dmp.pos_current;
    let o=dmp.pos_open, cl=dmp.pos_closed, w=dmp.pos_work;
    if(which==='open')   o=c;
    if(which==='closed') cl=c;
    if(which==='work')   w=c;
    sendCmd(`SET_DAMPER:${o},${cl},${w}`);
    document.getElementById('dmp-msg').textContent=which.toUpperCase()+' saved: '+c;
  });
}
function dmpSaveManual(){
  const o=document.getElementById('dmp-i-open').value;
  const c=document.getElementById('dmp-i-closed').value;
  const w=document.getElementById('dmp-i-work').value;
  sendCmd(`SET_DAMPER:${o},${c},${w}`);
  document.getElementById('dmp-msg').textContent=`Saved open=${o} closed=${c} work=${w}`;
  setTimeout(fetchDamper,500);
}
function flSetThr(){sendCmd('FLAME_THR:'+document.getElementById('fl-thr-in').value);setTimeout(()=>sendCmd('FLAME_CAL'),300);}
function flInvert(v){
  sendCmd('FLAME_INV:'+v);
  document.getElementById('fl-inv-off').classList.toggle('btn-active',v===0);
  document.getElementById('fl-inv-on').classList.toggle('btn-active',v===1);
}

async function fetchSdStatus() {
  try {
    const d = await (await fetch('/api/sd/status')).json();
    const types = ['None','MMC','SD','SDHC','Unknown'];
    document.getElementById('sd-status').textContent = d.ok ? 'OK' : 'NOT FOUND';
    document.getElementById('sd-status').className = 'badge ' + (d.ok?'green':'red');
    document.getElementById('sd-type').textContent = d.ok ? (types[d.type]||'?') : '-';
    document.getElementById('sd-size').textContent = d.ok ? d.size_mb + ' MB' : '-';
  } catch(e) {}
}
async function sdReinit() {
  document.getElementById('sd-msg').textContent = 'Re-initializing...';
  try {
    const d = await (await fetch('/api/sd/reinit')).json();
    document.getElementById('sd-msg').textContent = d.ok ? 'SD OK!' : 'Still not found';
    document.getElementById('sd-msg').style.color = d.ok ? '#a6e3a1' : '#f38ba8';
    fetchSdStatus();
  } catch(e) {}
}
async function sdFormat() {
  if(!confirm('Clean SD card files and test write?')) return;
  document.getElementById('sd-msg').textContent = 'Working...';
  try {
    const d = await (await fetch('/api/sd/format')).json();
    document.getElementById('sd-msg').textContent = d.ok ? 'Done! Card is working.' : (d.error||'Failed');
    document.getElementById('sd-msg').style.color = d.ok ? '#a6e3a1' : '#f38ba8';
    fetchSdStatus();
  } catch(e) {}
}

// Init
buildBoilerPM();buildFuelPM();buildTimingsPM();buildRelayGrid();
fetchSettings();
setInterval(poll,1000);
poll();
</script>
</body></html>
)HTML";

// - REST API endpoints -
static void _api_login() {
    if (!_api.hasArg("pass")) { _api.send(400,"application/json","{\"error\":\"Missing pass\"}"); return; }
    if (_api.arg("pass") == _admin_pass) {
        _auth_ok = true;
        _api.send(200,"application/json","{\"ok\":true}");
    } else {
        _auth_ok = false;
        _api.send(403,"application/json","{\"error\":\"Wrong password\"}");
    }
}
static void _api_logout() {
    _auth_ok = false;
    _api.send(200,"application/json","{\"ok\":true}");
}
static void _api_set_pass() {
    if (!auth_check()) { auth_deny(); return; }
    if (!auth_check()) { auth_deny(); return; }
    if (!_api.hasArg("pass")) { _api.send(400,"text/plain","Missing pass"); return; }
    String np = _api.arg("pass");
    if (np.length() < 4 || np.length() > 31) {
        _api.send(400,"application/json","{\"error\":\"Password must be 4-31 chars\"}"); return;
    }
    np.toCharArray(_admin_pass, sizeof(_admin_pass));
    // Сохранить в EEPROM через uart команду
    char cmd[48]; snprintf(cmd, sizeof(cmd), "SET_WEBPASS:%s", _admin_pass);
    uart_send(cmd);
    _api.send(200,"application/json","{\"ok\":true}");
}
static void _api_auth_status() {
    _api.send(200,"application/json",
        auth_check() ? "{\"auth\":true}" : "{\"auth\":false}");
}

static void _api_root() {
    _api.send_P(200, "text/html", WEB_HTML);
}
static void _api_status() {
    StaticJsonDocument<350> d;
    d["mode"]      = g_status.mode;
    d["state"]     = g_status.state;
    d["alarm"]     = g_status.alarm;
    d["flame"]     = g_status.flame;
    d["flame_raw"] = g_status.flame_raw;
    d["flame_thr"] = g_status.flame_thr;
    d["fuel_type"] = (int)g_status.fuel_type;
    d["dmp_pos"]   = g_dmp_current;
    JsonArray t = d.createNestedArray("temps");
    JsonArray r = d.createNestedArray("relays");
    for (int i=0;i<3;i++) t.add(g_status.temp[i]);
    for (int i=0;i<5;i++) r.add(g_status.relays[i]?1:0);
    String o; serializeJson(d,o);
    _api.send(200,"application/json",o);
}
static void _api_settings() {
    StaticJsonDocument<128> d;
    d["temp_set"]    = g_settings.temp_set;
    d["hyst"]        = g_settings.hyst;
    d["alarm"]       = g_settings.alarm_t;
    d["fuel_set"]    = g_settings.fuel_set;
    d["fuel_hyst"]   = g_settings.fuel_hyst;
    d["max_attempts"]= g_settings.max_att;
    String o; serializeJson(d,o);
    _api.send(200,"application/json",o);
}
static void _api_timings() {
    if (!auth_check()) { auth_deny(); return; }
    StaticJsonDocument<200> d;
    d["purge"]       = g_timings.purge_s;
    d["pump_before"] = g_timings.pump_before_s;
    d["spark"]       = g_timings.spark_s;
    d["ign_timeout"] = g_timings.ign_timeout_s;
    d["cool"]        = g_timings.cool_s;
    d["fan"]         = g_timings.fan_s;
    d["pump_off"]    = g_timings.pump_off_s;
    d["alarm_pump"]  = g_timings.alarm_pump_s;
    String o; serializeJson(d,o);
    _api.send(200,"application/json",o);
}
static void _api_damper() {
    if (!auth_check()) { auth_deny(); return; }
    StaticJsonDocument<128> d;
    d["pos_current"] = g_dmp_current;
    d["pos_open"]    = g_dmp_open;
    d["pos_closed"]  = g_dmp_closed;
    d["pos_work"]    = g_dmp_work;
    String o; serializeJson(d,o);
    _api.send(200,"application/json",o);
}
static void _api_sd_status() {
    char buf[128];
    snprintf(buf, sizeof(buf),
        "{\"ok\":%s,\"type\":%d,\"size_mb\":%llu}",
        g_sd_ok?"true":"false",
        g_sd_ok ? (int)SD.cardType() : 0,
        g_sd_ok ? SD.cardSize()/(1024ULL*1024ULL) : 0);
    _api.send(200,"application/json",buf);
}
static void _api_sd_format() {
    if (!auth_check()) { auth_deny(); return; }
    extern bool sd_format();
    extern void sd_reinit();
    bool ok = sd_format();
    if (!ok) {
        // Попробуем переинициализировать
        sd_reinit();
        ok = sd_format();
    }
    _api.send(200,"application/json",
        ok ? "{\"ok\":true}" : "{\"ok\":false,\"error\":\"Format failed - insert FAT32 card\"}");
}
static void _api_sd_reinit() {
    if (!auth_check()) { auth_deny(); return; }
    extern void sd_reinit();
    sd_reinit();
    char buf[64];
    snprintf(buf,sizeof(buf),"{\"ok\":%s}", g_sd_ok?"true":"false");
    _api.send(200,"application/json",buf);
}

static void _api_ctrl() {
    if (!_api.hasArg("cmd")) { _api.send(400,"text/plain","Missing cmd"); return; }
    uart_send(_api.arg("cmd").c_str());
    _api.send(200,"text/plain","OK");
}

void api_begin() {
    if (!g_wifi_ok) return;
    _api.on("/",             HTTP_GET, _api_root);
    _api.on("/api/status",   HTTP_GET, _api_status);
    _api.on("/api/settings", HTTP_GET, _api_settings);
    _api.on("/api/timings",  HTTP_GET, _api_timings);
    _api.on("/api/damper",   HTTP_GET, _api_damper);
    _api.on("/api/control",  HTTP_GET, _api_ctrl);
    _api.on("/api/login",    HTTP_GET, _api_login);
    _api.on("/api/sd/status", HTTP_GET, _api_sd_status);
    _api.on("/api/sd/format", HTTP_GET, _api_sd_format);
    _api.on("/api/sd/reinit", HTTP_GET, _api_sd_reinit);
    _api.on("/api/logout",   HTTP_GET, _api_logout);
    _api.on("/api/setpass",  HTTP_GET, _api_set_pass);
    _api.on("/api/authstat", HTTP_GET, _api_auth_status);
    _api.onNotFound([]{ _api.send(302,"text/plain",""); _api.sendHeader("Location","/"); });
    _api.begin();
    Serial.println("[API] Started - http://boiler-display.local");
}

// - MQTT -
static void _mqtt_cb(char *topic, byte *payload, unsigned int len) {
    char buf[128]={0}; memcpy(buf,payload,min(len,127u));
    uart_send(buf);
}
void mqtt_begin() {
    if (!g_wifi_ok) return;
    _mqtt.setServer(MQTT_BROKER, MQTT_PORT);
    _mqtt.setCallback(_mqtt_cb);
}
static uint32_t _mp = 0;
void mqtt_loop() {
    if (!g_wifi_ok) return;
    if (!_mqtt.connected()) {
        if (_mqtt.connect(MQTT_CLIENT_ID)) {
            _mqtt.subscribe(MQTT_TOPIC_CMD);
            g_mqtt_ok = true;
        } else { g_mqtt_ok = false; return; }
    }
    _mqtt.loop();
    if (millis()-_mp >= MQTT_PUB_MS) {
        _mp = millis();
        StaticJsonDocument<200> d;
        d["mode"]  = g_status.mode;
        d["state"] = g_status.state;
        d["alarm"] = g_status.alarm;
        d["flame"] = g_status.flame;
        JsonArray t = d.createNestedArray("temps");
        for (int i=0;i<3;i++) t.add(g_status.temp[i]);
        String o; serializeJson(d,o);
        _mqtt.publish(MQTT_TOPIC_ST, o.c_str());
    }
}
void api_loop() {
    if (g_wifi_ok) _api.handleClient();
    mqtt_loop();
}
