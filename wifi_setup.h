#pragma once
/**
 * wifi_setup.h — WiFi Manager через точку доступа
 * 
 * Логика:
 *  1. Нет сохранённых данных → поднимаем AP "BoilerDisplay"
 *  2. Пользователь подключается к AP и открывает 192.168.4.1
 *  3. Видит список сетей + форму для пароля
 *  4. После сохранения ESP перезагружается и подключается к сети
 */

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <ESPmDNS.h>
#include <time.h>
#include "config.h"
#include "state.h"

static WebServer _ap_server(80);
static bool      _ap_mode = false;

// ── HTML страница ─────────────────────────────────────────────
static const char AP_PAGE[] PROGMEM = R"HTML(
<!DOCTYPE html>
<html lang="ru">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Boiler Display — WiFi Setup</title>
<style>
  *{box-sizing:border-box;margin:0;padding:0}
  body{font-family:sans-serif;background:#1e1e2e;color:#cdd6f4;
       display:flex;align-items:center;justify-content:center;
       min-height:100vh;padding:20px}
  .card{background:#313244;border-radius:12px;padding:28px;
        width:100%;max-width:420px;box-shadow:0 4px 24px #0006}
  h1{color:#89b4fa;font-size:1.4rem;margin-bottom:4px}
  p.sub{color:#6c7086;font-size:.9rem;margin-bottom:20px}
  label{display:block;color:#6c7086;font-size:.85rem;margin-bottom:4px}
  input,select{width:100%;padding:10px 12px;border-radius:8px;border:1px solid #45475a;
               background:#1e1e2e;color:#cdd6f4;font-size:1rem;margin-bottom:14px;outline:none}
  input:focus,select:focus{border-color:#89b4fa}
  .btn{width:100%;padding:12px;border:none;border-radius:8px;
       background:#89b4fa;color:#1e1e2e;font-size:1rem;font-weight:bold;
       cursor:pointer;margin-top:4px}
  .btn:hover{background:#74c7ec}
  .status{margin-top:16px;padding:10px 14px;border-radius:8px;
          font-size:.9rem;display:none}
  .ok{background:#1e3a2f;color:#a6e3a1;display:block}
  .err{background:#3a1e1e;color:#f38ba8;display:block}
  .nets{margin-bottom:4px}
  .net-item{padding:8px 12px;border-radius:6px;cursor:pointer;
            display:flex;justify-content:space-between;align-items:center;
            border:1px solid #45475a;margin-bottom:6px;transition:.15s}
  .net-item:hover{border-color:#89b4fa;background:#1e1e2e}
  .net-item.sel{border-color:#89b4fa;background:#1e2a3a}
  .sig{font-size:.8rem;color:#6c7086}
  .lock{font-size:.8rem;color:#f9e2af}
  hr{border:none;border-top:1px solid #45475a;margin:18px 0}
</style>
</head>
<body>
<div class="card">
  <h1>&#128293; Boiler Display</h1>
  <p class="sub">Wi-Fi Setup</p>

  <div id="scan-wrap">
    <label>Available networks:</label>
    <div class="nets" id="nets">
      <div style="color:#6c7086;font-size:.9rem">Press Scan to find networks...</div>
    </div>
    <button class="btn" style="background:#45475a;color:#cdd6f4" onclick="doScan()">&#128246; Scan</button>
  </div>

  <hr>

  <form id="form" onsubmit="return doConnect(event)">
    <label>Network (SSID):</label>
    <input id="ssid" name="ssid" type="text" placeholder="Enter or select above" required>
    <label>Password:</label>
    <input id="pass" name="pass" type="password" placeholder="Wi-Fi password">
    <button class="btn" type="submit">&#10003; Connect &amp; Save</button>
  </form>

  <div id="status" class="status"></div>
</div>

<script>
function selectNet(ssid) {
  document.getElementById('ssid').value = ssid;
  document.querySelectorAll('.net-item').forEach(e=>e.classList.remove('sel'));
  event.currentTarget.classList.add('sel');
  document.getElementById('pass').focus();
}

function doScan() {
  document.getElementById('nets').innerHTML = '<div style="color:#6c7086">Scanning...</div>';
  fetch('/scan').then(r=>r.json()).then(data=>{
    if(!data.length){
      document.getElementById('nets').innerHTML='<div style="color:#f38BA8">No networks found</div>';
      return;
    }
    let html='';
    data.forEach(n=>{
      let bars = n.rssi>=-50?'&#9608;&#9608;&#9608;&#9608;':
                 n.rssi>=-65?'&#9608;&#9608;&#9608;&#9617;':
                 n.rssi>=-80?'&#9608;&#9608;&#9617;&#9617;':'&#9608;&#9617;&#9617;&#9617;';
      let lock = n.enc ? '<span class="lock">&#128274;</span>' : '';
      html+=`<div class="net-item" onclick="selectNet('${n.ssid}')">
               <span>${n.ssid} ${lock}</span>
               <span class="sig">${bars} ${n.rssi}dBm</span>
             </div>`;
    });
    document.getElementById('nets').innerHTML=html;
  }).catch(()=>{
    document.getElementById('nets').innerHTML='<div style="color:#f38ba8">Scan failed</div>';
  });
}

function doConnect(e) {
  e.preventDefault();
  let ssid=document.getElementById('ssid').value.trim();
  let pass=document.getElementById('pass').value;
  if(!ssid){setStatus('Enter network name','err');return false;}
  setStatus('Connecting...','ok');
  fetch('/save?ssid='+encodeURIComponent(ssid)+'&pass='+encodeURIComponent(pass))
    .then(r=>r.text()).then(t=>{
      setStatus(t,'ok');
    }).catch(()=>setStatus('Error. Try again.','err'));
  return false;
}

function setStatus(msg,cls){
  let s=document.getElementById('status');
  s.className='status '+cls;
  s.textContent=msg;
}

// Auto-scan on load
window.onload=()=>doScan();
</script>
</body>
</html>
)HTML";

// ── Обработчики AP веб-сервера ────────────────────────────────
static void _ap_handle_root() {
    _ap_server.send(200, "text/html", AP_PAGE);
}

static void _ap_handle_scan() {
    WiFi.scanDelete();
    int n = WiFi.scanNetworks();
    String json = "[";
    for (int i = 0; i < n; i++) {
        if (i > 0) json += ",";
        json += "{\"ssid\":\"" + WiFi.SSID(i) + "\","
                "\"rssi\":" + WiFi.RSSI(i) + ","
                "\"enc\":" + (WiFi.encryptionType(i) != WIFI_AUTH_OPEN ? "true" : "false") + "}";
    }
    json += "]";
    _ap_server.send(200, "application/json", json);
}

static void _ap_handle_save() {
    if (!_ap_server.hasArg("ssid")) {
        _ap_server.send(400, "text/plain", "Missing SSID");
        return;
    }
    String ssid = _ap_server.arg("ssid");
    String pass = _ap_server.arg("pass");

    // Пробуем подключиться перед сохранением
    WiFi.mode(WIFI_AP_STA);
    WiFi.begin(ssid.c_str(), pass.c_str());

    uint32_t t = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t < 12000) {
        delay(200);
        _ap_server.handleClient(); // не блокируем сервер
    }

    if (WiFi.status() == WL_CONNECTED) {
        // Сохраняем
        Preferences prefs;
        prefs.begin("wifi", false);
        prefs.putString("ssid", ssid);
        prefs.putString("pass", pass);
        prefs.end();
        _ap_server.send(200, "text/plain",
            "Connected! IP: " + WiFi.localIP().toString() +
            "\nSaved. Rebooting in 2 seconds...");
        Serial.printf("[WIFI] Connected to %s, IP: %s\n",
            ssid.c_str(), WiFi.localIP().toString().c_str());
        delay(2000);
        ESP.restart();
    } else {
        WiFi.disconnect();
        WiFi.mode(WIFI_AP);
        _ap_server.send(200, "text/plain",
            "Connection failed. Check password and try again.");
        Serial.println("[WIFI] Connection failed");
    }
}

// ── Запуск AP + веб-сервера ───────────────────────────────────
void wifi_start_ap() {
    _ap_mode = true;
    WiFi.mode(WIFI_AP);
    WiFi.softAP(WIFI_AP_SSID, WIFI_AP_PASS);
    Serial.printf("[WIFI] AP started: SSID=%s  IP=%s\n",
        WIFI_AP_SSID, WiFi.softAPIP().toString().c_str());

    _ap_server.on("/",     _ap_handle_root);
    _ap_server.on("/scan", _ap_handle_scan);
    _ap_server.on("/save", _ap_handle_save);
    _ap_server.onNotFound([]{ _ap_server.sendHeader("Location", "/"); _ap_server.send(302); });
    _ap_server.begin();
    Serial.println("[WIFI] Web server started at http://192.168.4.1");
}

// ── Проверить — нужна ли настройка WiFi ──────────────────────
bool wifi_needs_setup() {
    Preferences p; p.begin("wifi", true);
    String s = p.getString("ssid", ""); p.end();
    return s.length() == 0;
}

// ── Подключиться к сохранённой сети ──────────────────────────
bool wifi_connect_saved() {
    Preferences p; p.begin("wifi", true);
    String ssid = p.getString("ssid", "");
    String pass = p.getString("pass", ""); p.end();
    if (!ssid.length()) return false;
    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid.c_str(), pass.c_str());
    Serial.printf("[WIFI] Connecting to %s...\n", ssid.c_str());
    uint32_t t = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t < WIFI_TIMEOUT_MS)
        delay(200);
    return WiFi.status() == WL_CONNECTED;
}

// ── После успешного подключения ───────────────────────────────
void wifi_after_connect() {
    g_wifi_ok = true;
    Serial.printf("[WIFI] IP: %s\n", WiFi.localIP().toString().c_str());
    if (MDNS.begin("boiler-display"))
        Serial.println("[MDNS] boiler-display.local");
    configTzTime(NTP_TZ, NTP_SERVER);
    struct tm ti;
    if (getLocalTime(&ti, 5000)) {
        g_ntp_ok = true;
        Serial.println("[NTP] Synced");
    }
}

// ── Loop — вызывать из loop() ─────────────────────────────────
void wifi_loop() {
    if (_ap_mode) {
        _ap_server.handleClient();
        return;
    }
    if (WiFi.status() != WL_CONNECTED && g_wifi_ok) {
        g_wifi_ok = false;
        Serial.println("[WIFI] Lost connection, reconnecting...");
        WiFi.reconnect();
    } else if (WiFi.status() == WL_CONNECTED && !g_wifi_ok) {
        wifi_after_connect();
    }
}
