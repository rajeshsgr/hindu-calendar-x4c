// Panchang engine: plain C++, no Arduino. Works offline for any place on Earth.
// Sun/Moon: Meeus, "Astronomical Algorithms" ch. 25 and 47. Ayanamsha: Lahiri.
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
namespace pj {
constexpr double D2R = M_PI / 180, NAK = 360.0 / 27;
inline double n360(double x) { x = fmod(x, 360); return x < 0 ? x + 360 : x; }
inline double n180(double x) { x = n360(x); return x > 180 ? x - 360 : x; }
inline double sd(double x) { return sin(x * D2R); }
inline double cd(double x) { return cos(x * D2R); }
// All times below are Julian Days in UT.
inline double fromUnix(time_t t) { return t / 86400.0 + 2440587.5; }
inline time_t toUnix(double jd) { return (time_t)floor((jd - 2440587.5) * 86400.0 + 0.5); }
inline double cent(double jd) { return (jd + 70.0 / 86400 - 2451545.0) / 36525; }

inline double sunLon(double jd) {  // mean equinox of date
  double T = cent(jd), M = 357.52911 + 35999.05029 * T - 0.0001537 * T * T;
  double L = 280.46646 + 36000.76983 * T + 0.0003032 * T * T;
  double C = (1.914602 - 0.004817 * T) * sd(M) + (0.019993 - 0.000101 * T) * sd(2 * M) + 0.000289 * sd(3 * M);
  double p = 0.00134 * cd(153.23 + 22518.7541 * T) + 0.00154 * cd(216.57 + 45037.5082 * T) +
             0.00200 * cd(312.69 + 32964.3577 * T) + 0.00179 * sd(350.74 + 445267.1142 * T);
  return n360(L + C + p - 0.00569);
}
struct MT { int8_t d, m, mp, f; int32_t c; };
static const MT MOON[] = {
 {0,0,1,0,6288774},{2,0,-1,0,1274027},{2,0,0,0,658314},{0,0,2,0,213618},{0,1,0,0,-185116},{0,0,0,2,-114332},
 {2,0,-2,0,58793},{2,-1,-1,0,57066},{2,0,1,0,53322},{2,-1,0,0,45758},{0,1,-1,0,-40923},{1,0,0,0,-34720},
 {0,1,1,0,-30383},{2,0,0,-2,15327},{0,0,1,2,-12528},{0,0,1,-2,10980},{4,0,-1,0,10675},{0,0,3,0,10034},
 {4,0,-2,0,8548},{2,1,-1,0,-7888},{2,1,0,0,-6766},{1,0,-1,0,-5163},{1,1,0,0,4987},{2,-1,1,0,4036},
 {2,0,2,0,3994},{4,0,0,0,3861},{2,0,-3,0,3665},{0,1,-2,0,-2689},{2,0,-1,2,-2602},{2,-1,-2,0,2390},
 {1,0,1,0,-2348},{2,-2,0,0,2236},{0,1,2,0,-2120},{0,2,0,0,-2069},{2,-2,-1,0,2048},{2,0,1,-2,-1773},
 {2,0,0,2,-1595},{4,-1,-1,0,1215},{0,0,2,2,-1110},{3,0,-1,0,-892},{2,1,1,0,-810},{4,-1,-2,0,759},
 {0,2,-1,0,-713},{2,2,-1,0,-700},{2,1,-2,0,691},{2,-1,0,-2,596},{4,0,1,0,549},{0,0,4,0,537},{4,-1,0,0,520},
 {1,0,-2,0,-487},{2,1,0,-2,-399},{0,0,2,-2,-381},{1,1,1,0,351},{3,0,-2,0,-340},{4,0,-3,0,330},{2,-1,2,0,327},
 {0,2,1,0,-323},{1,1,-1,0,299},{2,0,3,0,294}};
inline double moonLon(double jd) {
  double T = cent(jd);
  double L = 218.3164477 + 481267.88123421 * T - 0.0015786 * T * T + T * T * T / 538841;
  double D = 297.8501921 + 445267.1114034 * T - 0.0018819 * T * T + T * T * T / 545868;
  double M = 357.5291092 + 35999.0502909 * T - 0.0001536 * T * T;
  double P = 134.9633964 + 477198.8675055 * T + 0.0087414 * T * T + T * T * T / 69699;
  double F = 93.2720950 + 483202.0175233 * T - 0.0036539 * T * T;
  double E = 1 - 0.002516 * T - 0.0000074 * T * T, s = 0;
  for (const MT& t : MOON) {
    double k = t.c;
    if (t.m == 1 || t.m == -1) k *= E;
    if (t.m == 2 || t.m == -2) k *= E * E;
    s += k * sd(t.d * D + t.m * M + t.mp * P + t.f * F);
  }
  s += 3958 * sd(119.75 + 131.849 * T) + 1962 * sd(L - F) + 318 * sd(53.09 + 479264.290 * T);
  return n360(L + s / 1e6);
}
inline double ayan(double jd) { double T = cent(jd); return 23.857092 + (5029.0966 * T + 1.11161 * T * T) / 3600; }
inline double sunS(double jd) { return n360(sunLon(jd) - ayan(jd)); }
inline double elong(double jd) { return n360(moonLon(jd) - sunLon(jd)); }
inline double nakA(double jd) { return n360(moonLon(jd) - ayan(jd)); }
inline double yogA(double jd) { return n360(moonLon(jd) + sunLon(jd) - 2 * ayan(jd)); }
typedef double (*Fn)(double);
// Time near jd when angle f reaches target (degrees); rate in degrees/day.
inline double solve(Fn f, double target, double jd, double rate) {
  for (int i = 0; i < 12; i++) { double e = n180(target - f(jd)); jd += e / rate; if (fabs(e) < 1e-5) break; }
  return jd;
}
inline double nextOf(Fn f, double target, double jd, double rate) {
  double t = solve(f, target, jd + n360(target - f(jd)) / rate, rate);
  return t;
}
struct Place { double lat, lon; };
// Sunrise (rise=true) or sunset for the local civil day whose noon is `noon`. Returns 0 if none (polar).
inline double sunEvent(double noon, Place p, bool rise) {
  double t = noon;
  for (int i = 0; i < 8; i++) {
    double lam = sunLon(t), T = cent(t), eps = 23.439291 - 0.0130042 * T;
    double dec = asin(sd(eps) * sd(lam)) / D2R, ra = atan2(cd(eps) * sd(lam), cd(lam)) / D2R;
    double gmst = 280.46061837 + 360.98564736629 * (t - 2451545.0);
    double ha = n180(gmst + p.lon - ra);
    double c = (sd(-0.8333) - sd(p.lat) * sd(dec)) / (cd(p.lat) * cd(dec));
    if (c < -1 || c > 1) return 0;
    double h0 = acos(c) / D2R, dt = n180((rise ? -h0 : h0) - ha) / 360.98564736629;
    t += dt;
    if (fabs(dt) < 1e-6) break;
  }
  return t;
}
struct Day {
  int y, m, d, wday;                 // civil date, 0 = Sunday
  bool sunOk; double rise, set, riseNext;
  uint8_t tithi, nak, yoga, karana;  // tithi 1..30, nak/yoga 1..27, karana 1..60 (at sunrise)
  double tithiEnd, nakEnd, yogaEnd, karanaEnd, rahuA, rahuB;
  uint8_t masa; bool adhika;         // amanta month 1 = Chaitra .. 12 = Phalguna
  int vikram, shaka;                 // Chaitradi years
  uint8_t tamM, tamD, malM, malD, benM, benD; int kollam, bangla, tamY; // solar months 1 = Mesha
  uint8_t natM, natD; int natY;
  bool ekadashi;                     // Ekadashi fast: tithi at sunrise, or begins and ends before the next sunrise
  const char* fest;
};
// The active timezone (TZ) decides local time.
inline double localJD(int y, int m, int d, double hour) {
  struct tm t; memset(&t, 0, sizeof t);
  t.tm_year = y - 1900; t.tm_mon = m - 1; t.tm_mday = d; t.tm_hour = (int)hour; t.tm_min = (int)((hour - (int)hour) * 60); t.tm_isdst = -1;
  return fromUnix(mktime(&t));
}
inline void addDays(int& y, int& m, int& d, int n, int* wd = nullptr) {
  struct tm t; memset(&t, 0, sizeof t);
  t.tm_year = y - 1900; t.tm_mon = m - 1; t.tm_mday = d + n; t.tm_hour = 12; t.tm_isdst = -1;
  mktime(&t); y = t.tm_year + 1900; m = t.tm_mon + 1; d = t.tm_mday; if (wd) *wd = t.tm_wday;
}
// Lunar month holding instant t: number, adhika flag, and its first new moon.
inline void lunarMonth(double t, uint8_t& masa, bool& adhika, double* start = nullptr) {
  double nm0 = solve(elong, 0, t - elong(t) / 12.1907, 12.1907);
  if (nm0 > t) nm0 = solve(elong, 0, nm0 - 29.53, 12.1907);
  double nm1 = solve(elong, 0, nm0 + 29.53, 12.1907);
  int r0 = (int)(sunS(nm0) / 30), r1 = (int)(sunS(nm1) / 30);
  adhika = r0 == r1; masa = (r0 + 1) % 12 + 1;
  if (start) *start = nm0;
}
// Regional solar date. The month begins on a civil day if the sankranti falls before that day's cutoff.
// rule 0 Tamil (sunset), 1 Malayalam (3/5 of daytime), 2 Bengali (midnight, month starts next day).
inline double cutoff(int y, int m, int d, Place p, int rule) {
  double noon = localJD(y, m, d, 12);
  if (rule == 2) return localJD(y, m, d, 0);
  double r = sunEvent(noon, p, true), s = sunEvent(noon, p, false);
  if (!r || !s) return localJD(y, m, d, 18);
  return rule == 0 ? s : r + (s - r) * 0.6;
}
inline void solarDate(int y, int m, int d, Place p, int rule, uint8_t& sm, uint8_t& sd_) {
  double c = cutoff(y, m, d, p, rule);
  int r = (int)(sunS(c) / 30); sm = r + 1;
  double sk = solve(sunS, r * 30, c - n360(sunS(c) - r * 30) / 0.9856, 0.9856);
  int n = (int)(c - sk);  // near answer; settle on exact civil day
  for (int k = n + 1; k >= 0; k--) {
    int yy = y, mm = m, dd = d; addDays(yy, mm, dd, -k);
    if (cutoff(yy, mm, dd, p, rule) >= sk) { sd_ = k + 1; return; }
  }
  sd_ = 1;
}
inline void national(int y, int m, int d, int& ny, uint8_t& nm, uint8_t& nd) {
  auto leap = [](int g) { return (g % 4 == 0 && g % 100) || g % 400 == 0; };
  static const int cum[] = {0,31,59,90,120,151,181,212,243,273,304,334};
  int doy = cum[m - 1] + d + (leap(y) && m > 2), st = leap(y) ? 81 : 81 - 1 + 0;
  st = leap(y) ? 81 : 81;  // 22 March (day 81), or 21 March (day 81) in leap years
  int k = doy - st; ny = y - 78;
  if (k < 0) { ny--; bool pl = leap(y - 1); k += pl ? 366 : 365; }
  bool lp = leap(ny + 78); int len[12] = {lp ? 31 : 30,31,31,31,31,31,30,30,30,30,30,30}, i = 0;
  while (i < 11 && k >= len[i]) k -= len[i++];
  nm = i + 1; nd = k + 1;
}
// Festival rules: amanta month, tithi 1..30, time of day that must fall in the tithi.
enum Kala : uint8_t { SUNRISE, MIDDAY, AFTERNOON, DUSK, MIDNIGHT };
struct FRule { uint8_t masa, tithi; Kala k; const char* name; bool later = false; };
static const FRule FRULES[] = {
 {1,1,SUNRISE,"Ugadi, Gudi Padwa"},{1,9,MIDDAY,"Rama Navami"},{1,15,SUNRISE,"Hanuman Jayanti"},
 {2,3,MIDDAY,"Akshaya Tritiya"},{2,15,SUNRISE,"Buddha Purnima"},
 {4,2,SUNRISE,"Rath Yatra"},{4,15,SUNRISE,"Guru Purnima"},{5,5,SUNRISE,"Nag Panchami"},
 {5,15,SUNRISE,"Raksha Bandhan"},{5,23,MIDNIGHT,"Krishna Janmashtami"},{6,4,MIDDAY,"Ganesh Chaturthi"},
 {6,14,SUNRISE,"Anant Chaturdashi"},{7,1,SUNRISE,"Navaratri begins"},{7,8,SUNRISE,"Durga Ashtami"},
 {7,10,AFTERNOON,"Vijayadashami"},{7,15,MIDNIGHT,"Sharad Purnima"},{7,19,DUSK,"Karwa Chauth"},
 {7,28,DUSK,"Dhanteras"},{7,30,DUSK,"Diwali, Lakshmi Puja"},{8,1,SUNRISE,"Govardhan Puja"},
 {8,2,AFTERNOON,"Bhai Dooj",true},{8,6,DUSK,"Chhath Puja"},{8,15,DUSK,"Kartik Purnima"},
 {9,11,SUNRISE,"Gita Jayanti"},{9,15,DUSK,"Dattatreya Jayanti"},{11,5,SUNRISE,"Vasant Panchami"},
 {11,7,SUNRISE,"Ratha Saptami"},{11,29,MIDNIGHT,"Maha Shivaratri"},{12,15,DUSK,"Holika Dahan"},{12,16,SUNRISE,"Holi"}};
inline double kala(const Day& x, Kala k) {
  double D = x.set - x.rise;
  switch (k) { case MIDDAY: return x.rise + D * .5; case AFTERNOON: return x.rise + D * .7;
    case DUSK: return x.set + 0.02; case MIDNIGHT: return (x.set + x.riseNext) / 2; default: return x.rise + 1e-4; }
}
inline int tithiAt(double t) { return (int)(elong(t) / 12) + 1; }
inline void basics(int y, int m, int d, Place p, Day& o) {
  o.y = y; o.m = m; o.d = d; addDays(o.y, o.m, o.d, 0, &o.wday);
  double noon = localJD(y, m, d, 12);
  o.rise = sunEvent(noon, p, true); o.set = sunEvent(noon, p, false);
  int a = y, b = m, c = d; addDays(a, b, c, 1); o.riseNext = sunEvent(localJD(a, b, c, 12), p, true);
  o.sunOk = o.rise && o.set && o.riseNext;
  if (!o.sunOk) { o.rise = localJD(y, m, d, 6); o.set = localJD(y, m, d, 18); o.riseNext = localJD(a, b, c, 6); }
}
inline bool festHit(const FRule& f, const Day& x) {
  double t = kala(x, f.k); int prev = (f.tithi + 28) % 30 + 1, next = f.tithi % 30 + 1, now = tithiAt(t);
  if (now == f.tithi) return true;
  // The tithi can slip between two such moments. Use the day it holds at sunrise, else the day it starts.
  if (now == prev && tithiAt(t + 1) == next) return tithiAt(x.riseNext) != f.tithi;
  return now == next && tithiAt(x.rise) == f.tithi && tithiAt(t - 1) == prev;
}
inline const char* festival(const Day& x, Place p) {
  int y = x.y, m = x.m, d = x.d; addDays(y, m, d, -1); Day pv, nx; basics(y, m, d, p, pv);
  addDays(y, m, d, 2); basics(y, m, d, p, nx);
  for (const FRule& f : FRULES) {
    if (!festHit(f, x) || festHit(f, f.later ? nx : pv)) continue;
    uint8_t ms; bool ad; double st;
    // Judge the month in the middle of the named tithi, not at sunrise.
    double t = kala(x, f.k); double mid = solve(elong, n360(f.tithi * 12 - 6), t, 12.19);
    lunarMonth(mid, ms, ad, &st);
    if (ms == f.masa && !ad) return f.name;
  }
  return nullptr;
}
inline void compute(int y, int m, int d, Place p, Day& o, bool full = true) {
  memset(&o, 0, sizeof o); basics(y, m, d, p, o);
  double r = o.rise;
  o.tithi = tithiAt(r); o.tithiEnd = nextOf(elong, n360(o.tithi * 12), r, 12.19);
  o.ekadashi = o.tithi % 15 == 11 || (o.tithi % 15 == 10 && tithiAt(o.riseNext) % 15 == 12);
  lunarMonth(r, o.masa, o.adhika);
  o.fest = festival(o, p);
  if (!full) return;
  o.nak = (int)(nakA(r) / NAK) + 1; o.nakEnd = nextOf(nakA, n360(o.nak * NAK), r, 13.18);
  o.yoga = (int)(yogA(r) / NAK) + 1; o.yogaEnd = nextOf(yogA, n360(o.yoga * NAK), r, 14.16);
  o.karana = (int)(elong(r) / 6) + 1; o.karanaEnd = nextOf(elong, n360(o.karana * 6), r, 12.19);
  static const uint8_t RK[] = {7, 1, 6, 4, 5, 3, 2};
  double q = (o.set - o.rise) / 8; o.rahuA = o.rise + RK[o.wday] * q; o.rahuB = o.rahuA + q;
  // Lunar years turn at Chaitra; Jan..Mar before Chaitra belongs to the previous year.
  int base = y; if (m <= 5 && o.masa >= 9) base--;
  if (o.masa == 1 && o.adhika) base--;
  o.shaka = base - 78; o.vikram = base + 57;
  solarDate(y, m, d, p, 0, o.tamM, o.tamD); solarDate(y, m, d, p, 1, o.malM, o.malD); solarDate(y, m, d, p, 2, o.benM, o.benD);
  auto sy = [&](int mon) { return (m <= 4 && mon >= 9) ? y - 1 : y; };
  o.tamY = sy(o.tamM); o.bangla = sy(o.benM) - 593; o.kollam = sy(o.malM) - (o.malM >= 5 ? 824 : 825);
  national(y, m, d, o.natY, o.natM, o.natD);
}
static const char* const TITHI[] = {"Pratipada","Dwitiya","Tritiya","Chaturthi","Panchami","Shashthi","Saptami","Ashtami","Navami","Dashami","Ekadashi","Dwadashi","Trayodashi","Chaturdashi","Purnima"};
inline const char* tithiName(int t) { return t == 30 ? "Amavasya" : TITHI[(t - 1) % 15]; }
static const char* const MASA[] = {"Chaitra","Vaishakha","Jyeshtha","Ashadha","Shravana","Bhadrapada","Ashwin","Kartika","Margashirsha","Pausha","Magha","Phalguna"};
static const char* const NAKS[] = {"Ashwini","Bharani","Krittika","Rohini","Mrigashira","Ardra","Punarvasu","Pushya","Ashlesha","Magha","P. Phalguni","U. Phalguni","Hasta","Chitra","Swati","Vishakha","Anuradha","Jyeshtha","Mula","P. Ashadha","U. Ashadha","Shravana","Dhanishta","Shatabhisha","P. Bhadrapada","U. Bhadrapada","Revati"};
static const char* const YOGA[] = {"Vishkambha","Priti","Ayushman","Saubhagya","Shobhana","Atiganda","Sukarma","Dhriti","Shula","Ganda","Vriddhi","Dhruva","Vyaghata","Harshana","Vajra","Siddhi","Vyatipata","Variyana","Parigha","Shiva","Siddha","Sadhya","Shubha","Shukla","Brahma","Indra","Vaidhriti"};
inline const char* karanaName(int k) {
  static const char* const R[] = {"Bava","Balava","Kaulava","Taitila","Gara","Vanija","Vishti"};
  static const char* const X[] = {"Shakuni","Chatushpada","Naga"};
  return k == 1 ? "Kimstughna" : k >= 58 ? X[k - 58] : R[(k - 2) % 7];
}
static const char* const TAMIL[] = {"Chithirai","Vaikasi","Aani","Aadi","Aavani","Purattasi","Aippasi","Karthigai","Margazhi","Thai","Maasi","Panguni"};
static const char* const MALA[] = {"Medam","Edavam","Mithunam","Karkidakam","Chingam","Kanni","Thulam","Vrischikam","Dhanu","Makaram","Kumbham","Meenam"};
static const char* const BANG[] = {"Boishakh","Joishtho","Asharh","Shrabon","Bhadro","Ashwin","Kartik","Ogrohayon","Poush","Magh","Falgun","Choitro"};
// Ekadashi name from the amanta month and paksha (dashami counts too, for days that skip the ekadashi sunrise).
inline const char* ekadashiName(const Day& x) {
  static const char* const S[] = {"Kamada","Mohini","Nirjala","Devshayani","Shravana Putrada","Parsva","Papankusha","Prabodhini","Mokshada","Pausha Putrada","Jaya","Amalaki"};
  static const char* const K[] = {"Varuthini","Apara","Yogini","Kamika","Aja","Indira","Rama","Utpanna","Saphala","Shattila","Vijaya","Papamochani"};
  if (x.adhika) return x.tithi > 15 ? "Parama" : "Padmini";
  return (x.tithi > 15 ? K : S)[x.masa - 1];
}
// Purnimanta name: the dark half takes the next month's name.
inline int masaShown(const Day& x, bool purnimanta) { return (purnimanta && x.tithi > 15 && !x.adhika) ? x.masa % 12 + 1 : x.masa; }
}  // namespace pj
