// Draws every page into a 480x800 portrait, 1-bit canvas. Same code on the device and in tests.
#pragma once
#include <stdarg.h>
#include <string>
#include "assets.h"
#include "panchang.h"
struct Canvas {
  static constexpr int W = 480, H = 800;
  uint8_t* fb;  // panel buffer: 800x480 landscape, 100 bytes per row, 1 = white
  bool flip = false;
  void px(int x, int y, bool ink) {
    if (x < 0 || y < 0 || x >= W || y >= H) return;
    int X = flip ? H - 1 - y : y, Y = flip ? x : W - 1 - x;  // portrait -> landscape
    uint8_t m = 0x80 >> (X & 7); uint8_t& b = fb[Y * 100 + (X >> 3)];
    ink ? b &= ~m : b |= m;
  }
  void clear() { memset(fb, 0xFF, 48000); }
  void rect(int x, int y, int w, int h, int tone = 4) {  // tone 0 white .. 4 black
    static const uint8_t bay[2][2] = {{0, 2}, {3, 1}};
    for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) px(i, j, bay[j & 1][i & 1] < tone);
  }
  void frame(int x, int y, int w, int h, int t) { rect(x, y, w, t); rect(x, y + h - t, w, t); rect(x, y, t, h); rect(x + w - t, y, t, h); }
  static int width(const Font& f, const char* s) { int w = 0; for (; *s; s++) { uint8_t c = *s; if (c >= f.first && c <= f.last) w += f.g[c - f.first].adv; } return w; }
  void bits(const uint8_t* b, int w, int h, int x, int y, bool ink) {
    int st = (w + 7) / 8; for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) if (b[j * st + (i >> 3)] & (0x80 >> (i & 7))) px(x + i, y + j, ink);
  }
  // align: 0 left, 1 centre, 2 right. y is the baseline. Shortens text wider than maxw.
  void text(const Font& f, int x, int y, const std::string& in, int align = 0, bool ink = true, int maxw = 460) {
    std::string s = in; if (width(f, s.c_str()) > maxw) { while (!s.empty() && width(f, (s + "..").c_str()) > maxw) s.pop_back(); s += ".."; }
    int w = width(f, s.c_str()); if (align) x -= align == 1 ? w / 2 : w;
    for (uint8_t c : s) { if (c < f.first || c > f.last) continue; const Glyph& g = f.g[c - f.first]; if (g.w) bits(f.bits + g.off, g.w, g.h, x + g.x, y + g.y, ink); x += g.adv; }
  }
  void moon(int cx, int cy, int r, double el, bool south) {  // el: 0 new, 180 full
    double k = cos(el * pj::D2R);
    for (int j = -r - 5; j <= r + 5; j++) for (int i = -r - 5; i <= r + 5; i++) {
      double d = sqrt(i * i + j * j); if (d > r + 4) continue; if (d > r) { px(cx + i, cy + j, true); continue; }
      double e = sqrt((double)(r * r - j * j)), x = south ? -i : i; bool lit = el < 180 ? x > e * k : x < -e * k;
      auto sp = [&](double a, double b, double q) { return (i - a * r) * (i - a * r) + (j - b * r) * (j - b * r) < q * q * r * r; };
      bool sea = sp(-.32, -.3, .24) || sp(.25, .2, .3) || sp(.28, -.45, .15);
      px(cx + i, cy + j, lit ? sea && ((i + j) & 1) && (j & 1) : !(((i & 3) == 0) && ((j & 3) == 0)));
    }
  }
};
static const char* const WD[] = {"Sunday","Monday","Tuesday","Wednesday","Thursday","Friday","Saturday"};
static const char* const MN[] = {"January","February","March","April","May","June","July","August","September","October","November","December"};
struct Cfg { std::string city = "Chicago"; pj::Place p{41.88, -87.63}; bool purnimanta = true, h24 = false; };
inline std::string fmtS(const char* f, ...) { char b[96]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); return b; }
// Clock time; adds the weekday when it is not on the page's own date.
inline std::string clk(double jd, const pj::Day& o, const Cfg& c, bool ap = true) {
  time_t t = pj::toUnix(jd) + 30; struct tm k; localtime_r(&t, &k);
  std::string s = c.h24 ? fmtS("%02d:%02d", k.tm_hour, k.tm_min) : fmtS("%d:%02d%s", (k.tm_hour + 11) % 12 + 1, k.tm_min, ap ? (k.tm_hour < 12 ? " am" : " pm") : "");
  return k.tm_mday != o.d ? std::string(WD[k.tm_wday], 3) + " " + s : s;
}
inline void battery(Canvas& c, int pct) {
  if (pct < 0 || pct > 20) return;  // shown only when it needs charging
  c.frame(214, 15, 44, 20, 2); c.rect(258, 21, 4, 8); c.rect(218, 19, 36 * pct / 100 + 2, 12);
}
inline void dots(Canvas& c, int n) { for (int i = 0; i < 3; i++) i == n ? c.rect(213 + i * 22, 783, 12, 8) : c.frame(213 + i * 22, 783, 12, 8, 1); }
inline std::string shakaName(const pj::Day& o) { return fmtS("%s%s %s", o.adhika ? "Adhika " : "", pj::MASA[o.masa - 1], pj::tithiName(o.tithi)); }
inline void pageToday(Canvas& c, const Cfg& g, const pj::Day& o, int bat) {
  c.clear();
  c.text(F22, 22, 34, WD[o.wday], 0, true, 180); c.text(F22, 458, 34, g.city, 2, true, 190); battery(c, bat);
  c.text(FXL, 14, 150, fmtS("%d", o.d)); c.text(F30B, 22, 196, fmtS("%s %d", MN[o.m - 1], o.y), 0, true, 290);
  c.moon(384, 122, 62, pj::elong(o.rise), g.p.lat < 0);
  // Banner: Hindi tithi, then paksha or festival.
  bool full = o.tithi == 15 || o.tithi == 30; bool strong = o.fest || full || o.ekadashi;
  if (strong) c.rect(0, 216, 480, 112); else { c.rect(0, 216, 480, 3); c.rect(0, 325, 480, 3); }
  const Bmp* w[4]; int n = 0; if (o.adhika) w[n++] = &HP[2];
  w[n++] = &HM[pj::masaShown(o, g.purnimanta) - 1]; if (!full) w[n++] = &HP[o.tithi > 15];
  w[n++] = &HT[o.tithi == 30 ? 15 : (o.tithi - 1) % 15];
  int tw = -14; for (int i = 0; i < n; i++) tw += w[i]->w + 14;
  if (tw > 464 && o.adhika) { tw -= w[0]->w + 14; for (int i = 1; i < n; i++) w[i - 1] = w[i]; n--; }
  int x = 240 - tw / 2; for (int i = 0; i < n; i++) { c.bits(w[i]->bits, w[i]->w, w[i]->h, x, 268 - w[i]->base, !strong); x += w[i]->w + 14; }
  std::string sub = o.fest ? o.fest : full ? pj::tithiName(o.tithi) : fmtS("%s Paksha %s", o.tithi > 15 ? "Krishna" : "Shukla", pj::tithiName(o.tithi));
  if (o.adhika && !o.fest) sub = "Adhika masa, " + std::string(pj::tithiName(o.tithi));
  if (o.ekadashi) {
    sub = std::string(pj::ekadashiName(o)) + " Ekadashi";
    std::string more = o.fest ? std::string(", ") + o.fest : o.tithi % 15 != 11 ? ", from " + clk(o.tithiEnd, o, g) : "";
    if (Canvas::width(F22B, (sub + more).c_str()) <= 460) sub += more;
  }
  c.text(F22B, 240, 312, sub, 1, !strong);
  int y = 372; auto row = [&](const char* a, const std::string& b, bool shade = false) {
    if (shade) c.frame(14, y - 33, 452, 49, 3);
    c.text(F22, 22, y, a); c.text(F22B, 458, y, b, 2, true, 320); if (!shade) c.rect(14, y + 15, 452, 1); y += 48; };
  row("Tithi", fmtS("%s to %s", pj::tithiName(o.tithi), clk(o.tithiEnd, o, g).c_str()));
  row("Nakshatra", fmtS("%s to %s", pj::NAKS[o.nak - 1], clk(o.nakEnd, o, g).c_str()));
  row("Yoga", fmtS("%s to %s", pj::YOGA[o.yoga - 1], clk(o.yogaEnd, o, g).c_str()));
  row("Karana", fmtS("%s to %s", pj::karanaName(o.karana), clk(o.karanaEnd, o, g).c_str()));
  if (o.sunOk) { row("Sunrise", clk(o.rise, o, g)); row("Sunset", clk(o.set, o, g));
    row("Rahu Kaal", clk(o.rahuA, o, g, (o.rahuA < pj::localJD(o.y, o.m, o.d, 12)) != (o.rahuB < pj::localJD(o.y, o.m, o.d, 12))) + " - " + clk(o.rahuB, o, g), true); }
  else row("Sun", "No sunrise or sunset today");
  c.text(F22, 240, 752, fmtS("Vikram Samvat %d   Shaka %d", o.vikram, o.shaka), 1); dots(c, 0);
}
inline void pageMonth(Canvas& c, const Cfg& g, int y, int m, int today /*0 = other month*/) {
  c.clear(); c.text(F38B, 22, 54, fmtS("%s %d", MN[m - 1], y));
  std::string names, fl[16], lastEk; int last = -1, nf = 0, ekDay = 0; pj::Day o; int a = y, b = m, d = 1, wd; pj::addDays(a, b, d, 0, &wd);
  for (int i = 0; i < 7; i++) c.text(F20, 44 + i * 65, 126, std::string(WD[i], 3), 1);
  c.rect(14, 138, 452, 2);
  int col = wd, r = 0;
  while (b == m) {
    pj::compute(a, b, d, g.p, o, false); int ms = pj::masaShown(o, g.purnimanta) + (o.adhika ? 100 : 0);
    if (ms != last) { names += (names.empty() ? "" : " - ") + std::string(o.adhika ? "Adhika " : "") + pj::MASA[ms % 100 - 1]; last = ms; }
    int x = 44 + col * 65, t = 146 + r * 66; bool pu = o.tithi == 15, am = o.tithi == 30, ek = o.ekadashi;
    if (pu) c.rect(x - 30, t, 60, 60); if (am) { c.frame(x - 30, t, 60, 60, 1); c.rect(x - 30, t, 60, 7); } if (ek) c.frame(x - 30, t, 60, 60, 3);
    c.text(F30B, x, t + 32, fmtS("%d", d), 1, !pu); c.text(F20, x, t + 53, fmtS("%d", (o.tithi - 1) % 15 + 1), 1, !pu);
    if (d == today) c.rect(x - 20, t + 61, 40, 4);
    if (o.ekadashi && nf < 16) {
      std::string e = std::string(pj::ekadashiName(o)) + " Ekadashi";
      if (e == lastEk && ekDay == d - 1 && fl[nf - 1] == fmtS("%d  %s", d - 1, e.c_str())) fl[nf - 1] = fmtS("%d-%d  %s", d - 1, d, e.c_str());
      else fl[nf++] = fmtS("%d  %s", d, e.c_str());
      lastEk = e; ekDay = d;
    }
    if (o.fest && nf < 16) fl[nf++] = fmtS("%d  %s", d, o.fest);
    if (++col == 7) { col = 0; r++; } pj::addDays(a, b, d, 1);
  }
  c.text(F20, 22, 88, names);
  int yy = 146 + (r + (col > 0)) * 66 + 12; c.rect(14, yy, 452, 1); yy += 28;
  c.frame(22, yy - 17, 18, 18, 3); c.text(F20, 48, yy, "Ekadashi"); c.rect(172, yy - 17, 18, 18); c.text(F20, 198, yy, "Purnima"); c.frame(318, yy - 17, 18, 18, 1); c.rect(318, yy - 17, 18, 6); c.text(F20, 344, yy, "Amavasya");
  yy += 36;
  if (nf <= (773 - yy) / 31 + 1) for (int i = 0; i < nf; i++, yy += 31) c.text(F22B, 22, yy, fl[i], 0, true, 436);
  else for (int i = 0, h = (nf + 1) / 2; i < nf; i++) {
    for (const char* cut : {" Ekadashi", ","}) { size_t k = fl[i].find(cut); if (k != std::string::npos && Canvas::width(F20, fl[i].c_str()) > 222) fl[i].resize(k); }
    c.text(F20, i < h ? 22 : 250, yy - 4 + i % h * 25, fl[i], 0, true, 222);
  }  // busy months: two columns
  dots(c, 1);
}
inline void pageRegional(Canvas& c, const Cfg& g, const pj::Day& o) {
  c.clear(); c.text(F38B, 22, 54, "Across India"); c.text(F22, 22, 92, fmtS("%s, %d %s %d", WD[o.wday], o.d, MN[o.m - 1], o.y));
  int y = 140; auto row = [&](const char* a, const std::string& b) { c.text(F20, 22, y, a); c.text(F30B, 22, y + 38, b, 0, true, 436); c.rect(14, y + 56, 452, 1); y += 88; };
  const char* pk = o.tithi > 15 ? "Krishna" : "Shukla"; std::string tail = o.tithi % 15 ? fmtS("%s %d", pk, (o.tithi - 1) % 15 + 1) : pj::tithiName(o.tithi);
  const char* ad = o.adhika ? "Adhika " : "";
  row("Vikram Samvat (north)", fmtS("%s%s %s, %d", ad, pj::MASA[pj::masaShown(o, true) - 1], tail.c_str(), o.vikram));
  row("Shaka (south and west)", fmtS("%s%s %s, %d", ad, pj::MASA[o.masa - 1], tail.c_str(), o.shaka));
  static const char* const NM[] = {"Chaitra","Vaishakha","Jyeshtha","Ashadha","Shravana","Bhadra","Ashwin","Kartika","Agrahayana","Pausha","Magha","Phalguna"};
  row("Indian national", fmtS("%d %s %d", o.natD, NM[o.natM - 1], o.natY));
  row("Tamil", fmtS("%d %s", o.tamD, pj::TAMIL[o.tamM - 1])); row("Malayalam", fmtS("%d %s %d", o.malD, pj::MALA[o.malM - 1], o.kollam));
  row("Bengali", fmtS("%d %s %d", o.benD, pj::BANG[o.benM - 1], o.bangla)); 
  c.text(F20, 22, 752, "Regional dates can differ by a day."); dots(c, 2);
}
extern "C" {
#include "qrcode.h"
}
inline void pageSetup(Canvas& c, const std::string& ssid, const std::string& pass, const std::string& note) {
  c.clear(); c.text(F38B, 22, 54, "Set up your calendar"); c.text(F22, 22, 100, "1. Scan to join the calendar's Wi-Fi");
  std::string s = "WIFI:T:WPA;S:" + ssid + ";P:" + pass + ";;"; QRCode q; uint8_t buf[256]; qrcode_initText(&q, buf, 4, ECC_MEDIUM, s.c_str());
  int k = 8, x0 = 240 - q.size * k / 2; for (int j = 0; j < q.size; j++) for (int i = 0; i < q.size; i++) if (qrcode_getModule(&q, i, j)) c.rect(x0 + i * k, 134 + j * k, k, k);
  c.text(F22, 240, 442, "Network: " + ssid, 1); c.text(F22, 240, 474, "Password: " + pass, 1); c.rect(14, 496, 452, 1);
  c.text(F22, 22, 536, "2. Open this address in your browser"); c.text(F30B, 240, 582, "http://192.168.4.1", 1);
  c.text(F22, 22, 632, "3. Pick your Wi-Fi and confirm your city"); c.rect(0, 668, 480, 60); c.text(F22B, 240, 706, note, 1, false);
}
inline void pageNote(Canvas& c, const char* a, const char* b) { c.clear(); c.text(F38B, 240, 380, a, 1); c.text(F22, 240, 426, b, 1); }
