#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <EEPROM.h>
#include <time.h>

const char* ssid = "SSID";
const char* password = "PASSWORD";

#define RELAY_PIN 0
#define EEPROM_SIZE 512
#define MAGIC_KEY 54321

long timezone = 2; 
byte days_dst = 0;

struct Settings {
  int magic;
  bool schedActive;
  int startHour;
  int startMinute;
  int endHour;
  int endMinute;
  unsigned long totalRuntimeMinutes;
};

Settings data;
ESP8266WebServer server(80);

unsigned long lastRuntimeCheck = 0;

const char htmlPage[] PROGMEM = R"====(
<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>Grow Light Control</title>
  <style>
    :root { --bg: #121212; --card: #1e1e1e; --text: #e0e0e0; --accent: #bb86fc; --danger: #cf6679; --green: #03dac6; }
    body { background-color: var(--bg); color: var(--text); font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, Helvetica, Arial, sans-serif; display: flex; flex-direction: column; align-items: center; min-height: 100vh; margin: 0; padding: 20px; box-sizing: border-box; }
    .header-info { width: 100%; max-width: 400px; display: flex; justify-content: space-between; margin-bottom: 20px; font-size: 0.9rem; color: #888; }
    .container { width: 100%; max-width: 400px; background: var(--card); border-radius: 20px; padding: 30px 20px; text-align: center; box-shadow: 0 8px 16px rgba(0,0,0,0.3); }
    h1 { margin: 0 0 20px 0; font-size: 1.5rem; font-weight: 600; }
    .switch-btn { width: 140px; height: 140px; border-radius: 50%; margin: 0 auto 30px auto; display: flex; align-items: center; justify-content: center; font-size: 1.8rem; font-weight: bold; cursor: pointer; transition: all 0.3s ease; background: #333; box-shadow: 0 5px 15px rgba(0,0,0,0.3); user-select: none; -webkit-tap-highlight-color: transparent; }
    .switch-btn.on { background-color: var(--green); box-shadow: 0 0 30px rgba(3, 218, 198, 0.4); color: #000; }
    .switch-btn.off { background-color: #333; color: #666; border: 2px solid #444; }
    
    .stats-box { background: #252525; padding: 15px; border-radius: 12px; margin-bottom: 20px; display: flex; justify-content: center; align-items: center; }
    .stat-label { font-size: 0.8rem; color: #aaa; margin-right: 10px;}
    .stat-value { font-size: 1.2rem; font-weight: bold; color: var(--accent); }

    .schedule-box { background: #252525; border-radius: 12px; padding: 20px; text-align: left; }
    .row { display: flex; justify-content: space-between; align-items: center; margin-bottom: 15px; }
    .row:last-child { margin-bottom: 0; }
    label { font-size: 0.95rem; }
    input[type="time"] { background: #333; border: 1px solid #444; color: white; padding: 8px; border-radius: 8px; font-size: 1.1rem; outline: none; text-align: center; cursor: pointer; }
    
    .toggle-switch { position: relative; display: inline-block; width: 50px; height: 28px; }
    .toggle-switch input { opacity: 0; width: 0; height: 0; }
    .slider { position: absolute; cursor: pointer; top: 0; left: 0; right: 0; bottom: 0; background-color: #444; border-radius: 34px; transition: .4s; }
    .slider:before { position: absolute; content: ""; height: 20px; width: 20px; left: 4px; bottom: 4px; background-color: white; border-radius: 50%; transition: .4s; }
    input:checked + .slider { background-color: var(--green); }
    input:checked + .slider:before { transform: translateX(22px); }

    .btn-danger { background: transparent; border: 1px solid var(--danger); color: var(--danger); padding: 10px 20px; border-radius: 8px; cursor: pointer; margin-top: 30px; width: 100%; transition: 0.2s; font-size: 0.9rem;}
    .btn-danger:active { background: var(--danger); color: white; }
    .status-text { margin-top: 15px; font-size: 0.85rem; color: #666; min-height: 18px; }
  </style>
</head>
<body>
  <div class="header-info">
    <span id="clock">--:--</span>
    <span id="date">--/--</span>
  </div>

  <div class="container">
    <h1>Grow Light</h1>
    
    <div id="relayBtn" class="switch-btn off" onclick="toggleRelay()">OFF</div>

    <div class="stats-box">
      <span class="stat-label">Total Lamp Runtime:</span>
      <span class="stat-value" id="totalTime">0h 0m</span>
    </div>

    <div class="schedule-box">
      <div class="row">
        <label>Daily Schedule</label>
        <label class="toggle-switch">
          <input type="checkbox" id="schedToggle" onchange="saveSettings()">
          <span class="slider"></span>
        </label>
      </div>
      <div class="row">
        <label>Turn ON at</label>
        <input type="time" id="startTime" onchange="saveSettings()">
      </div>
      <div class="row">
        <label>Turn OFF at</label>
        <input type="time" id="endTime" onchange="saveSettings()">
      </div>
    </div>

    <div class="status-text" id="statusMsg">Connecting...</div>
    <button class="btn-danger" onclick="factoryReset()">Reset Stats & Settings</button>
  </div>

<script>
  function updateClock() {
    const now = new Date();
    document.getElementById('clock').innerText = now.toLocaleTimeString([], {hour:'2-digit', minute:'2-digit'});
    document.getElementById('date').innerText = now.toLocaleDateString();
  }
  setInterval(updateClock, 1000);

  function render(data) {
    const btn = document.getElementById("relayBtn");
    if (data.relay) { 
      btn.className = "switch-btn on"; 
      btn.innerText = "ON"; 
    } else { 
      btn.className = "switch-btn off"; 
      btn.innerText = "OFF"; 
    }

    document.getElementById("schedToggle").checked = data.schedActive;
    
    if (document.activeElement.id !== "startTime") document.getElementById("startTime").value = data.start;
    if (document.activeElement.id !== "endTime") document.getElementById("endTime").value = data.end;
    
    const hours = Math.floor(data.totalRuntime / 60);
    const mins = data.totalRuntime % 60;
    document.getElementById("totalTime").innerText = hours + "h " + mins + "m";
    
    if(data.schedActive) {
      document.getElementById("statusMsg").innerText = "Schedule Active: " + data.start + " - " + data.end;
      document.getElementById("statusMsg").style.color = "#03dac6";
    } else {
      document.getElementById("statusMsg").innerText = "Manual Control Mode";
      document.getElementById("statusMsg").style.color = "#888";
    }
  }

  function fetchStatus() { fetch('/api/status').then(r=>r.json()).then(d=>render(d)); }
  function toggleRelay() { fetch('/api/toggle').then(r=>r.json()).then(d=>render(d)); }
  
  function saveSettings() {
    const active = document.getElementById("schedToggle").checked ? 1 : 0;
    const start = document.getElementById("startTime").value;
    const end = document.getElementById("endTime").value;
    
    fetch(`/api/save?act=${active}&s=${start}&e=${end}`)
      .then(r=>r.json()).then(d=>render(d));
  }

  function factoryReset() {
    if(confirm("Reset all settings and zero out the total runtime counter?")) {
      fetch('/api/reset').then(r=>r.json()).then(d=>render(d));
    }
  }

  setInterval(fetchStatus, 3000);
  window.onload = fetchStatus;
</script>
</body>
</html>
)====";

void loadConfig() {
  EEPROM.begin(EEPROM_SIZE);
  EEPROM.get(0, data);
  if (data.magic != MAGIC_KEY) {
    data.magic = MAGIC_KEY;
    data.schedActive = false;
    data.startHour = 6; data.startMinute = 0;
    data.endHour = 22; data.endMinute = 0;
    data.totalRuntimeMinutes = 0;
    EEPROM.put(0, data);
    EEPROM.commit();
  }
}

void saveConfig() {
  EEPROM.put(0, data);
  EEPROM.commit();
}

void updateRuntime() {
  if (digitalRead(RELAY_PIN) == LOW) {
    unsigned long now = millis();
    if (now - lastRuntimeCheck >= 60000) { 
      data.totalRuntimeMinutes++;
      lastRuntimeCheck = now;
      if (data.totalRuntimeMinutes % 5 == 0) saveConfig();
    }
  } else {
    lastRuntimeCheck = millis();
  }
}

void handleRoot() { server.send(200, "text/html", htmlPage); }

void sendJSON() {
  char sBuf[6], eBuf[6];
  sprintf(sBuf, "%02d:%02d", data.startHour, data.startMinute);
  sprintf(eBuf, "%02d:%02d", data.endHour, data.endMinute);

  String json = "{";
  json += "\"relay\":" + String(digitalRead(RELAY_PIN) == LOW ? "true" : "false") + ",";
  json += "\"schedActive\":" + String(data.schedActive ? "true" : "false") + ",";
  json += "\"start\":\"" + String(sBuf) + "\",";
  json += "\"end\":\"" + String(eBuf) + "\",";
  json += "\"totalRuntime\":" + String(data.totalRuntimeMinutes);
  json += "}";
  server.send(200, "application/json", json);
}

void handleToggle() {
  bool isOn = digitalRead(RELAY_PIN) == LOW;
  digitalWrite(RELAY_PIN, isOn ? HIGH : LOW);
  saveConfig();
  sendJSON();
}

void handleSave() {
  if (server.hasArg("act")) data.schedActive = (server.arg("act") == "1");
  
  if (server.hasArg("s")) {
    String s = server.arg("s");
    data.startHour = s.substring(0, s.indexOf(':')).toInt();
    data.startMinute = s.substring(s.indexOf(':') + 1).toInt();
  }
  if (server.hasArg("e")) {
    String e = server.arg("e");
    data.endHour = e.substring(0, e.indexOf(':')).toInt();
    data.endMinute = e.substring(e.indexOf(':') + 1).toInt();
  }
  saveConfig();
  sendJSON();
}

void handleReset() {
  data.magic = MAGIC_KEY;
  data.schedActive = false;
  data.startHour = 11; 
  data.startMinute = 0;
  data.endHour = 23; 
  data.endMinute = 0;
  data.totalRuntimeMinutes = 0;
  saveConfig(); 
  digitalWrite(RELAY_PIN, HIGH);
  sendJSON();
}

void checkSchedule() {
  updateRuntime();
  if (!data.schedActive) return;

  time_t now = time(nullptr);
  struct tm* p_tm = localtime(&now);
  int curMins = p_tm->tm_hour * 60 + p_tm->tm_min;
  int startMins = data.startHour * 60 + data.startMinute;
  int endMins = data.endHour * 60 + data.endMinute;

  bool shouldBeOn = false;
  if (startMins < endMins) {
    shouldBeOn = (curMins >= startMins && curMins < endMins);
  } else {
    shouldBeOn = (curMins >= startMins || curMins < endMins);
  }

  bool isCurrentlyOn = (digitalRead(RELAY_PIN) == LOW);
  
  if (shouldBeOn && !isCurrentlyOn) {
    digitalWrite(RELAY_PIN, LOW);
    saveConfig();
  } else if (!shouldBeOn && isCurrentlyOn) {
    digitalWrite(RELAY_PIN, HIGH);
    saveConfig();
  }
}

void setup() {
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, HIGH);
  
  loadConfig();
  
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) delay(500);

  configTime(timezone * 3600, days_dst, "pool.ntp.org", "time.nist.gov");

  server.on("/", handleRoot);
  server.on("/api/status", sendJSON);
  server.on("/api/toggle", handleToggle);
  server.on("/api/save", handleSave);
  server.on("/api/reset", handleReset);

  server.begin();
}

void loop() {
  server.handleClient();
  checkSchedule();
}