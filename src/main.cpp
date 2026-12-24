// Hindu calendar for the Xteink X4 Classic. Sleep sequence adapted from CrossPoint Reader (MIT).
#include <Arduino.h>
#include <ArduinoJson.h>
#include <BatteryMonitor.h>
#include <BoardConfig.h>
#include <EInkDisplay.h>
#include <HTTPClient.h>
#include <InputManager.h>
#include <NetworkClientSecure.h>
#include <PowerManager.h>
#include <Preferences.h>
#include <Rtc.h>
#include <WebServer.h>
#include <WiFi.h>
#include <XteinkDetect.h>
#include <driver/gpio.h>
#include <esp_mac.h>
#include <esp_sleep.h>
#include <esp_sntp.h>
#include <sys/time.h>
#include "pages.h"
#include "portal.h"

extern const uint8_t caStart[] asm("_binary_x509_crt_bundle_start");
extern const uint8_t caEnd[] asm("_binary_x509_crt_bundle_end");
SET_LOOP_TASK_STACK_SIZE(16 * 1024);  // room for HTTPS lookups made from web handlers
static const auto& B = BoardConfig::ACTIVE;
static EInkDisplay* epd; static InputManager keys; static Rtc rtc; static BatteryMonitor* batt;
static Preferences prefs; static Cfg cfg; static std::string tzName = "", wSsid, wPass; static bool haveCity = false;
RTC_DATA_ATTR static int drawnDay = 0;       // yyyymmdd on screen
RTC_DATA_ATTR static uint32_t lastSync = 0, lastTry = 0;
static int page = 0, off = 0, fastCount = 0; static uint32_t lastKey = 0;

static bool timeOk() { return time(nullptr) > 1766000000; }
static bool useTz(const char* name) {
  for (const TzRule& t : TZS) if (!strcmp(t.name, name)) { setenv("TZ", t.posix, 1); tzset(); return true; }
  return false;
}
static void load() {
  prefs.begin("panchang", true);
  haveCity = prefs.isKey("tz"); cfg.city = prefs.getString("city", "").c_str(); cfg.p = {prefs.getDouble("lat", 0), prefs.getDouble("lon", 0)};
  tzName = prefs.getString("tz", "").c_str(); cfg.purnimanta = prefs.getBool("pm", true); cfg.h24 = prefs.getBool("h24", false);
  wSsid = prefs.getString("ssid", "").c_str(); wPass = prefs.getString("pass", "").c_str(); prefs.end();
  haveCity = haveCity && useTz(tzName.c_str());
}
static void clockFromRtc() {
  Rtc::DateTime t; if (!rtc.now(t) || t.year < 2026) return;  // the RTC holds UTC
  int64_t days = 0; { int y = t.year - (t.month <= 2), e = y / 400, yo = y - e * 400, m = t.month, d = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + t.day - 1; days = (int64_t)e * 146097 + yo * 365 + yo / 4 - yo / 100 + d - 719468; }
  timeval tv{(time_t)(days * 86400 + t.hour * 3600 + t.minute * 60 + t.second), 0}; settimeofday(&tv, nullptr);
}
static bool syncClock() {
  sntp_set_sync_status(SNTP_SYNC_STATUS_RESET);
  std::string keep = getenv("TZ") ? getenv("TZ") : "UTC0"; configTzTime(keep.c_str(), "pool.ntp.org", "time.google.com");
  for (int i = 0; i < 100 && sntp_get_sync_status() != SNTP_SYNC_STATUS_COMPLETED; i++) delay(100);
  bool ok = sntp_get_sync_status() == SNTP_SYNC_STATUS_COMPLETED && timeOk(); esp_sntp_stop();
  if (!ok) return false;
  time_t n = time(nullptr); struct tm u; gmtime_r(&n, &u); Rtc::DateTime t;
  t.year = u.tm_year + 1900; t.month = u.tm_mon + 1; t.day = u.tm_mday; t.hour = u.tm_hour; t.minute = u.tm_min; t.second = u.tm_sec; t.weekday = u.tm_wday;
  if (!rtc.set(t)) Serial.println("RTC write failed");
  lastSync = n; return true;
}
static void weeklySync() {
  uint32_t n = time(nullptr); if (wSsid.empty() || (timeOk() && (n - lastSync < 7 * 86400 || n - lastTry < 20 * 3600))) return;
  WiFi.mode(WIFI_STA); WiFi.begin(wSsid.c_str(), wPass.c_str());
  for (int i = 0; i < 150 && WiFi.status() != WL_CONNECTED; i++) delay(100);
  if (WiFi.status() == WL_CONNECTED) syncClock();
  lastTry = time(nullptr); WiFi.disconnect(true); WiFi.mode(WIFI_OFF);
}
static void flush(bool full) {
  if (++fastCount >= 8) full = true; if (full) fastCount = 0;
  epd->displayBuffer(full ? EInkDisplay::FULL_REFRESH : EInkDisplay::FAST_REFRESH);
}
static struct tm nowLocal() { time_t n = time(nullptr); struct tm t; localtime_r(&n, &t); return t; }
static int dayKey(const struct tm& t) { return (t.tm_year + 1900) * 10000 + (t.tm_mon + 1) * 100 + t.tm_mday; }
static void draw(bool full) {
  Canvas c{epd->getFrameBuffer()}; struct tm t = nowLocal(); int y = t.tm_year + 1900, m = t.tm_mon + 1, d = t.tm_mday;
  if (page == 1) { int k = y * 12 + m - 1 + off; pageMonth(c, cfg, k / 12, k % 12 + 1, off ? 0 : d); }
  else {
    pj::addDays(y, m, d, off); static pj::Day o; pj::compute(y, m, d, cfg.p, o); uint16_t pct = 100; bool ok = batt && batt->readPercentageChecked(pct);
    page == 0 ? pageToday(c, cfg, o, ok ? pct : -1) : pageRegional(c, cfg, o);
  }
  flush(full); drawnDay = dayKey(t);
}
// ---------- Setup over the calendar's own password-protected Wi-Fi ----------
static WebServer web(80); static volatile bool saved = false, lookup = false; static bool triedCity = false; static uint32_t joinAt = 0; static JsonDocument found; static std::string trySsid, tryPass;
static bool httpsJson(const String& url, JsonDocument& out) {
  NetworkClientSecure s; s.setCACertBundle(caStart, caEnd - caStart); s.setTimeout(8000); HTTPClient h; h.setTimeout(8000); h.setConnectTimeout(8000);
  if (!h.begin(s, url)) return false; int code = h.GET(); bool ok = code == 200 && !deserializeJson(out, h.getString()); h.end();
  if (!ok) Serial.printf("Lookup failed, HTTP %d\n", code); return ok;
}
static String enc(const String& s) { String o; char b[4]; for (uint8_t c : s) { if (isalnum(c)) o += (char)c; else { snprintf(b, 4, "%%%02X", c); o += b; } } return o; }
static void sendJson(JsonDocument& d) { String s; serializeJson(d, s); web.sendHeader("Cache-Control", "no-store"); web.send(200, "application/json", s); }
static bool cities(const String& q, JsonArray to, int n) {
  JsonDocument r; if (!httpsJson("https://geocoding-api.open-meteo.com/v1/search?format=json&language=en&count=" + String(n) + "&name=" + enc(q), r)) return false;
  for (JsonObject c : r["results"].as<JsonArray>()) { if (!c["timezone"].is<const char*>()) continue; JsonObject o = to.add<JsonObject>();
    o["name"] = c["name"]; o["region"] = c["admin1"]; o["country"] = c["country"]; o["lat"] = c["latitude"]; o["lon"] = c["longitude"]; o["tz"] = c["timezone"]; }
  return true;
}
static void detectCity() {  // guess from the internet address, then match it to a real city record for its time zone
  JsonDocument ip; if (!httpsJson("https://free.freeipapi.com/api/v1/json", ip)) return;
  const char* n = ip["cityName"]; if (!n || !*n) return; double la = ip["latitude"] | 0.0, lo = ip["longitude"] | 0.0;
  JsonDocument l; JsonArray a = l.to<JsonArray>(); if (!cities(n, a, 10)) return; double best = 9;
  for (JsonObject c : a) { double x = c["lat"].as<double>() - la, y = c["lon"].as<double>() - lo, k = x * x + y * y; if (k < best) { best = k; found.set(c); } }
}
static void setupMode() {
  char ssid[20], pw[9]; uint8_t mac[6]; esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP); snprintf(ssid, sizeof ssid, "Panchang-%02X%02X", mac[4], mac[5]);
  static const char AB[] = "abcdefghjkmnpqrstuvwxyz23456789"; WiFi.persistent(false); WiFi.mode(WIFI_AP_STA);
  for (int i = 0; i < 8; i++) pw[i] = AB[esp_random() % 31]; pw[8] = 0;
  WiFi.softAP(ssid, pw, 1, 0, 2); WiFi.scanNetworks(true); saved = false; triedCity = false; found.clear(); trySsid.clear();
  Canvas c{epd->getFrameBuffer()}; pageSetup(c, ssid, pw, haveCity ? "Press Back to cancel" : "Waiting for your phone"); flush(true);
  static bool routes = false;
  if (!routes) { routes = true;
    web.on("/", [] { web.send_P(200, "text/html; charset=utf-8", PORTAL); });
    web.on("/scan", [] { JsonDocument d; int n = WiFi.scanComplete(); if (n == WIFI_SCAN_FAILED && trySsid.empty()) WiFi.scanNetworks(true); d["done"] = n >= 0; JsonArray l = d["list"].to<JsonArray>();
      for (int i = 0; i < n; i++) { String s = WiFi.SSID(i); bool dup = !s.length(); for (JsonVariant v : l) dup |= s == v.as<const char*>(); if (!dup) l.add(s); } sendJson(d); });
    web.on("/wifi", HTTP_POST, [] { trySsid = web.arg("s").c_str(); tryPass = web.arg("p").c_str(); triedCity = false; found.clear(); joinAt = millis(); JsonDocument d; d["ok"] = true; sendJson(d); lookup = true; });
    web.on("/status", [] { JsonDocument d; bool ok = !trySsid.empty() && WiFi.status() == WL_CONNECTED; d["wifi"] = ok ? "ok" : (!trySsid.empty() && millis() - joinAt > 25000) ? "fail" : "wait"; d["ready"] = triedCity; if (!found.isNull()) d["city"] = found; sendJson(d); });
    web.on("/search", [] { JsonDocument d; if (!cities(web.arg("q").substring(0, 60), d["list"].to<JsonArray>(), 8)) return web.send(502, "text/plain", "lookup failed"); sendJson(d); });
    web.on("/save", HTTP_POST, [] { JsonDocument d; double la = web.arg("lat").toDouble(), lo = web.arg("lon").toDouble(); bool ok = web.arg("name").length() && fabs(la) <= 90 && fabs(lo) <= 180 && useTz(web.arg("tz").c_str());
      if (ok) { prefs.begin("panchang", false); prefs.putString("city", web.arg("name").substring(0, 40)); prefs.putDouble("lat", la); prefs.putDouble("lon", lo); prefs.putString("tz", web.arg("tz")); prefs.putBool("pm", web.arg("pm") != "0"); prefs.putBool("h24", web.arg("h24") == "1"); prefs.putString("ssid", trySsid.c_str()); prefs.putString("pass", tryPass.c_str()); prefs.end(); saved = true; }
      d["ok"] = ok; sendJson(d); });
    web.onNotFound([] { web.sendHeader("Location", "http://192.168.4.1/"); web.send(302, "text/plain", ""); }); }
  web.begin(); uint32_t t0 = millis();
  while (!saved && millis() - t0 < 15 * 60000UL) {
    web.handleClient(); keys.update(); if (haveCity && keys.wasPressed(InputManager::BTN_BACK)) break;
    if (lookup) { lookup = false; delay(300); WiFi.begin(trySsid.c_str(), tryPass.c_str()); }
    if (!trySsid.empty() && !triedCity && WiFi.status() == WL_CONNECTED) { syncClock(); detectCity(); triedCity = true; }
    delay(5);
  }
  for (int i = 0; saved && i < 200; i++) { web.handleClient(); delay(5); }
  if (saved && !timeOk() && WiFi.status() == WL_CONNECTED) { load(); syncClock(); }
  web.stop(); WiFi.softAPdisconnect(true); WiFi.disconnect(true); WiFi.mode(WIFI_OFF); load(); page = off = 0; lastKey = millis();
}
static void sleepNow() {
  uint64_t secs = 6 * 3600;
  if (haveCity && timeOk()) { struct tm t = nowLocal(); int y = t.tm_year + 1900, m = t.tm_mon + 1, d = t.tm_mday; pj::addDays(y, m, d, 1); int64_t s = (int64_t)pj::toUnix(pj::localJD(y, m, d, 0)) + 45 - time(nullptr); secs = s < 60 ? 60 : s; }
  Serial.printf("Sleeping %llu s\n", secs); Serial.flush(); epd->deepSleep();
  for (int8_t p : {B.power.latch0, B.power.latch1}) if (p >= 0) { auto g = (gpio_num_t)p; gpio_hold_dis(g); pinMode(p, OUTPUT); digitalWrite(p, HIGH); gpio_hold_en(g); }
  freeink::PowerManager::powerDownRailsForSleep(); freeink::PowerManager::waitForPowerButtonRelease();
  uint64_t mask = 0; for (int8_t p : {B.input.power, B.input.back, B.input.confirm, B.input.left, B.input.right, B.input.down}) if (p > 0) mask |= 1ULL << p;  // GPIO0 left out: boot pin
  freeink::PowerManager::armWakeOnPins(mask, true); esp_sleep_enable_timer_wakeup(secs * 1000000ULL); freeink::PowerManager::deepSleep();
}
static void act(int b) {
  using K = InputManager;
  if (b == K::BTN_UP) off--; else if (b == K::BTN_DOWN) off++;
  else if (b == K::BTN_LEFT || b == K::BTN_RIGHT) { page = (page + (b == K::BTN_RIGHT ? 1 : 2)) % 3; off = 0; }
  else if (b == K::BTN_CONFIRM || b == K::BTN_POWER) page = off = 0; else return;
  draw(false);
}
void setup() {
  Serial.begin(115200); Serial.setTxTimeoutMs(0);
  for (int8_t p : {B.power.latch0, B.power.latch1}) if (p >= 0) gpio_hold_dis((gpio_num_t)p);
  BoardConfig::holdPowerRails(); delay(20);
  auto why = esp_sleep_get_wakeup_cause(); uint64_t pins = why == ESP_SLEEP_WAKEUP_EXT1 ? esp_sleep_get_ext1_wakeup_status() : 0;
  load(); rtc.begin(); clockFromRtc();
  // Timer woke us a little early: nothing to redraw, sleep out the rest without touching the screen.
  bool quiet = why == ESP_SLEEP_WAKEUP_TIMER && haveCity && timeOk() && drawnDay == dayKey(nowLocal());
  freeink::applyXteinkDisplayController();
  static EInkDisplay disp(B.display.sclk, B.display.mosi, B.display.cs, B.display.dc, B.display.rst, B.display.busy); epd = &disp; static BatteryMonitor bm; batt = &bm;
  epd->begin(); keys.begin(); Serial.printf("Hindu calendar 0.2, panel %s, wake %d\n", epd->getControllerName(), (int)why);
  if (!epd->framebufferReady()) { Serial.println("No screen memory"); delay(5000); esp_restart(); }
  if (quiet) sleepNow();
  if (haveCity) weeklySync();
  if (!haveCity || !timeOk()) setupMode();
  if (!haveCity || !timeOk()) { Canvas c{epd->getFrameBuffer()}; pageNote(c, "Setup not finished", "Press any button to try again"); flush(true); sleepNow(); }
  draw(true);
  if (why == ESP_SLEEP_WAKEUP_TIMER) sleepNow();
  if (pins) { int b = -1; const auto& i = B.input; auto on = [&](int8_t p) { return p >= 0 && (pins >> p & 1); };
    if (on(i.down)) b = InputManager::BTN_DOWN; else if (on(i.left)) b = InputManager::BTN_LEFT; else if (on(i.right)) b = InputManager::BTN_RIGHT;
    if (b >= 0) act(b); }
  keys.update(); lastKey = millis();
}
void loop() {
  static uint32_t backAt = 0; keys.update();
  for (int b = 0; b <= InputManager::BTN_POWER; b++) if (keys.wasPressed(b)) { lastKey = millis(); if (b != InputManager::BTN_BACK) act(b); }
  if (!keys.isPressed(InputManager::BTN_BACK)) backAt = 0; else if (!backAt) backAt = millis();
  else if (millis() - backAt > 2000) { backAt = 0; setupMode(); if (haveCity && timeOk()) draw(true); }
  if (drawnDay != dayKey(nowLocal())) { off = 0; draw(true); }
  if (millis() - lastKey > 60000 && !Serial.isPlugged()) { if (page || off) { page = off = 0; draw(true); } sleepNow(); }
  delay(10);
}
