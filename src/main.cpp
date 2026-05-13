#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <user_interface.h>
#include <time.h>
#include "html_page.h"

const char* ssid = WIFI_SSID;
const char* password = WIFI_PASSWORD;

#define RELAY_PIN 0

const char* timeZone = "EET-2EEST,M3.5.0/3,M10.5.0/4";

struct Settings {
  int startHour;
  int startMinute;
  int endHour;
  int endMinute;
  unsigned long totalRuntimeMinutes;
};

Settings data;
ESP8266WebServer server(80);

unsigned long lastRuntimeCheck = 0;
unsigned long lastScheduleCheck = 0;
int lastScheduleMinute = -1;
bool scheduleStateKnown = false;
bool lastScheduledState = false;

void loadConfig() {
  data.startHour = 10; data.startMinute = 0;
  data.endHour = 22; data.endMinute = 0;
  data.totalRuntimeMinutes = 0;
}

void updateRuntime() {
  if (digitalRead(RELAY_PIN) == LOW) {
    unsigned long now = millis();
    if (now - lastRuntimeCheck >= 60000) { 
      data.totalRuntimeMinutes++;
      lastRuntimeCheck = now;
    }
  } else {
    lastRuntimeCheck = millis();
  }
}

void handleRoot() { server.send(200, "text/html", htmlPage); }

bool parseTimeValue(const String& value, int& hour, int& minute) {
  if (value.length() != 5 || value.charAt(2) != ':') return false;

  for (int i = 0; i < 5; i++) {
    if (i == 2) continue;
    if (!isDigit(value.charAt(i))) return false;
  }

  int parsedHour = value.substring(0, 2).toInt();
  int parsedMinute = value.substring(3, 5).toInt();
  if (parsedHour < 0 || parsedHour > 23 || parsedMinute < 0 || parsedMinute > 59) return false;

  hour = parsedHour;
  minute = parsedMinute;
  return true;
}

bool isClockSynced(struct tm* p_tm) {
  return p_tm != nullptr && p_tm->tm_year + 1900 >= 2021;
}

bool shouldScheduleBeOn(int curMins) {
  int startMins = data.startHour * 60 + data.startMinute;
  int endMins   = data.endHour   * 60 + data.endMinute;

  if (startMins == endMins) return false;
  if (startMins < endMins) return curMins >= startMins && curMins < endMins;
  return curMins >= startMins || curMins < endMins;
}

bool getCurrentScheduleState(bool& shouldBeOn, int& minuteOfDay) {
  time_t now = time(nullptr);
  struct tm* p_tm = localtime(&now);
  if (!isClockSynced(p_tm)) return false;

  minuteOfDay = p_tm->tm_hour * 60 + p_tm->tm_min;
  shouldBeOn = shouldScheduleBeOn(minuteOfDay);
  return true;
}

void applyScheduleState(bool shouldBeOn) {
  digitalWrite(RELAY_PIN, shouldBeOn ? LOW : HIGH);
  lastScheduledState = shouldBeOn;
  scheduleStateKnown = true;
}

void sendJSON() {
  char sBuf[6], eBuf[6];
  sprintf(sBuf, "%02d:%02d", data.startHour, data.startMinute);
  sprintf(eBuf, "%02d:%02d", data.endHour, data.endMinute);

  String json = "{";
  json += "\"relay\":" + String(digitalRead(RELAY_PIN) == LOW ? "true" : "false") + ",";
  json += "\"start\":\"" + String(sBuf) + "\",";
  json += "\"end\":\"" + String(eBuf) + "\",";
  json += "\"totalRuntime\":" + String(data.totalRuntimeMinutes);
  json += "}";
  server.send(200, "application/json", json);
}

void handleToggle() {
  bool isOn = digitalRead(RELAY_PIN) == LOW;
  digitalWrite(RELAY_PIN, isOn ? HIGH : LOW);
  sendJSON();
}

void handleSave() {
  if (server.hasArg("s")) {
    String s = server.arg("s");
    int hour, minute;
    if (!parseTimeValue(s, hour, minute)) {
      server.send(400, "application/json", "{\"error\":\"invalid start time\"}");
      return;
    }
    data.startHour = hour;
    data.startMinute = minute;
  }
  if (server.hasArg("e")) {
    String e = server.arg("e");
    int hour, minute;
    if (!parseTimeValue(e, hour, minute)) {
      server.send(400, "application/json", "{\"error\":\"invalid end time\"}");
      return;
    }
    data.endHour = hour;
    data.endMinute = minute;
  }

  bool shouldBeOn;
  int minuteOfDay;
  if (getCurrentScheduleState(shouldBeOn, minuteOfDay)) {
    applyScheduleState(shouldBeOn);
    lastScheduleMinute = minuteOfDay;
  } else {
    scheduleStateKnown = false;
    lastScheduleMinute = -1;
  }
  sendJSON();
}

void checkSchedule() {
  updateRuntime();

  unsigned long now_ms = millis();
  if (now_ms - lastScheduleCheck < 1000) return;
  lastScheduleCheck = now_ms;

  bool shouldBeOn;
  int minuteOfDay;
  if (!getCurrentScheduleState(shouldBeOn, minuteOfDay)) {
    scheduleStateKnown = false;
    lastScheduleMinute = -1;
    return;
  }

  if (!scheduleStateKnown) {
    applyScheduleState(shouldBeOn);
    lastScheduleMinute = minuteOfDay;
    return;
  }

  if (minuteOfDay == lastScheduleMinute) return;
  lastScheduleMinute = minuteOfDay;

  if (shouldBeOn != lastScheduledState) {
    applyScheduleState(shouldBeOn);
  }
}

void setup() {
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, HIGH);
  
  loadConfig();

  // Derive a stable MAC from the chip ID so DHCP always issues the same lease.
  // 0x02 sets the locally-administered bit and clears the multicast bit.
  uint32_t chipId = ESP.getChipId();
  uint8_t mac[6] = {0x02, 0x00, 0x00,
                    (uint8_t)(chipId >> 16),
                    (uint8_t)(chipId >> 8),
                    (uint8_t)(chipId)};
  wifi_set_macaddr(STATION_IF, mac);

  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) delay(500);

  configTime(timeZone, "pool.ntp.org", "time.nist.gov");

  server.on("/", handleRoot);
  server.on("/api/status", sendJSON);
  server.on("/api/toggle", handleToggle);
  server.on("/api/save", handleSave);

  server.begin();
}

void loop() {
  server.handleClient();
  checkSchedule();
}
