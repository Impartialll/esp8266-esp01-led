#pragma once
#include <pgmspace.h>

const char htmlPage[] PROGMEM = R"====(
<!DOCTYPE html>
<html lang="en-GB">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>Grow Light Control</title>
  <style>
    :root { --bg: #121212; --card: #1e1e1e; --text: #e0e0e0; --accent: #bb86fc; --green: #03dac6; }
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
        <label>Turn ON at</label>
        <input type="time" id="startTime" onchange="saveSettings()">
      </div>
      <div class="row">
        <label>Turn OFF at</label>
        <input type="time" id="endTime" onchange="saveSettings()">
      </div>
    </div>
  </div>

<script>
  function updateClock() {
    const now = new Date();
    document.getElementById('clock').innerText = now.toLocaleTimeString([], {hour:'2-digit', minute:'2-digit', hour12: false});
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

    if (document.activeElement.id !== "startTime") document.getElementById("startTime").value = data.start;
    if (document.activeElement.id !== "endTime") document.getElementById("endTime").value = data.end;
    
    const hours = Math.floor(data.totalRuntime / 60);
    const mins = data.totalRuntime % 60;
    document.getElementById("totalTime").innerText = hours + "h " + mins + "m";
  }

  function fetchStatus() { fetch('/api/status').then(r=>r.json()).then(d=>render(d)); }
  function toggleRelay() { fetch('/api/toggle').then(r=>r.json()).then(d=>render(d)); }
  
  function saveSettings() {
    const start = document.getElementById("startTime").value;
    const end = document.getElementById("endTime").value;
    fetch(`/api/save?act=1&s=${start}&e=${end}`)
      .then(r=>r.json()).then(d=>render(d));
  }

  setInterval(fetchStatus, 3000);
  window.onload = fetchStatus;
</script>
</body>
</html>
)====";
