// ===== CHANGE THESE =====
#define BLYNK_TEMPLATE_ID   "TMPL6gYr-hsnx"
#define BLYNK_TEMPLATE_NAME "MedicineReminder"
#define BLYNK_AUTH_TOKEN    "cdjnhwvA3GJo9bkzQ11J0fU2gVocb6LR"
const char* WIFI_NAME     = "MidMate";
const char* WIFI_PASS     = "11111111";
const char* DEFAULT_PHONE = "";   // empty: numbers come only from the app
// ========================
// V0 phone, V1 status, V2 lastEvent, V3 command, V4 appointment,
// V5 medicines "name,stock,dose,morning,afternoon,evening;...", V6 alert

#include <Wire.h>
#include <WiFi.h>
#include <BlynkSimpleEsp32.h>
#include <Preferences.h>
#include <RTClib.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <DFRobotDFPlayerMini.h>
#include "esp_sntp.h"

const int BUTTON_PIN = 27, BUZZER_PIN = 13, RELAY_PIN = 23;
const bool RELAY_ACTIVE_LOW = true;          // false if your relay turns on with HIGH
const int LEDS[3] = {18, 19, 4};               // morning, afternoon, evening
const int MAX_MEDS = 5;

struct Med { String name; int stock; int dose; int t[3]; };  // stock -1 = unknown
Med meds[MAX_MEDS];
int medCount = 0;
String phone, visit;

Adafruit_SSD1306 display(128, 64, &Wire, -1);
RTC_DS1307 rtc;
HardwareSerial sim(1), dfSerial(2);
DFRobotDFPlayerMini player;
Preferences prefs;
volatile bool gotInternetTime = false;
uint32_t lastMinute = 0;
bool alarming = false, stopRequest = false, stockUnsent = false;
int pendingCommand = 0;

void onTimeSync(struct timeval *tv) { gotInternetTime = true; }

void centerText(const String &t, int y) {   // size 2
  int x = (128 - (int)t.length() * 12) / 2;
  display.setCursor(x < 0 ? 0 : x, y);
  display.print(t);
}

void show(const String &a, const String &b) {
  display.clearDisplay();
  display.setTextSize(2);
  centerText(a, 14);
  centerText(b, 38);
  display.display();
}

// ---------- relay ----------
void relay(bool on) {
  if (on) {
    pinMode(RELAY_PIN, OUTPUT);
    digitalWrite(RELAY_PIN, RELAY_ACTIVE_LOW ? LOW : HIGH);
  } else if (RELAY_ACTIVE_LOW) {
    pinMode(RELAY_PIN, INPUT);        // released: 3.3V HIGH may not switch off a 5V relay
  } else {
    pinMode(RELAY_PIN, OUTPUT);
    digitalWrite(RELAY_PIN, LOW);
  }
}

// ---------- SIM800L ----------
bool cmd(const String &c, const char* expect, unsigned long wait) {
  while (sim.available()) sim.read();
  if (c.length()) sim.println(c);
  String r;
  unsigned long start = millis();
  while (millis() - start < wait) {
    while (sim.available()) r += (char)sim.read();
    if (r.indexOf(expect) >= 0 || r.indexOf("ERROR") >= 0) break;
    delay(5);
  }
  Serial.println(r);
  return r.indexOf(expect) >= 0;
}

String toUCS2(const String &s) {
  String out;
  for (unsigned int i = 0; i < s.length(); ) {
    uint8_t c = s[i];
    uint16_t code;
    if (c < 0x80) { code = c; i += 1; }
    else if ((c & 0xE0) == 0xC0) {
      code = ((c & 0x1F) << 6) | (s[i+1] & 0x3F); i += 2;
    } else {
      code = ((c & 0x0F) << 12) | ((s[i+1] & 0x3F) << 6) | (s[i+2] & 0x3F); i += 3;
    }
    char hex[5];
    snprintf(hex, sizeof(hex), "%04X", code);
    out += hex;
  }
  return out;
}

void keepOnline();

// One SMS attempt. unicode = true for Nepali, false for plain English.
bool trySMS(const String &msg, bool unicode) {
  cmd("AT+CMGF=1", "OK", 2000);
  cmd(unicode ? "AT+CSCS=\"UCS2\"" : "AT+CSCS=\"GSM\"", "OK", 2000);
  cmd(unicode ? "AT+CSMP=17,167,0,8" : "AT+CSMP=17,167,0,0", "OK", 2000);
  bool ok = cmd("AT+CMGS=\"" + (unicode ? toUCS2(phone) : phone) + "\"", ">", 5000);
  if (ok) {
    sim.print(unicode ? toUCS2(msg) : msg);
    sim.write(26);
    ok = cmd("", "+CMGS:", 60000);
  }
  if (!ok) sim.write(27);                 // cancel a half-written message
  delay(500);
  return ok;
}

// Sends Nepali first; if that fails, sends the English text.
bool sendSMS(const String &nepali, const String &english) {
  if (phone.length() == 0) {
    show("No phone", "number");
    delay(2000);
    return false;
  }
  show("Sending", "SMS...");
  cmd("ATH", "OK", 3000);
  cmd("AT+CMEE=2", "OK", 2000);           // show the reason for errors
  cmd("AT+CPIN?", "OK", 2000);
  cmd("AT+CSQ", "OK", 2000);
  cmd("AT+CREG?", "OK", 2000);
  bool ok = trySMS(nepali, true);
  if (!ok) ok = trySMS(english, false);
  cmd("AT+CSCS=\"GSM\"", "OK", 2000);
  show("SMS", ok ? "sent" : "failed");
  delay(2000);
  return ok;
}

// Dials once and watches the module. Returns "" if the call rang, else the reason.
String dial() {
  cmd("ATH", "OK", 3000);                 // clear any old call
  if (!cmd("AT", "OK", 2000)) return "No module";
  cmd("AT+CMEE=2", "OK", 2000);
  cmd("AT+CSCS=\"GSM\"", "OK", 2000);
  cmd("AT+MORING=1", "OK", 2000);         // report ringing / answered
  cmd("AT+CBC", "OK", 2000);              // supply voltage (Serial Monitor)
  cmd("AT+CSQ", "OK", 2000);              // signal strength
  cmd("AT+CREG?", "OK", 2000);            // network registration

  while (sim.available()) sim.read();
  Serial.println("Dialing " + phone);
  sim.println("ATD" + phone + ";");

  String r, problem;
  bool rang = false;
  unsigned long start = millis();
  while (millis() - start < 30000) {
    while (sim.available()) {
      char ch = sim.read();
      Serial.write(ch);
      r += ch;
    }
    if (r.indexOf("MO RING") >= 0 || r.indexOf("MO CONNECTED") >= 0) rang = true;
    if (r.indexOf("UNDER-VOLTAGE") >= 0 || r.indexOf("RDY") >= 0 ||
        r.indexOf("Call Ready") >= 0) problem = "Low power";
    else if (r.indexOf("NO DIALTONE") >= 0) problem = "No tone";
    else if (r.indexOf("NO CARRIER") >= 0) problem = "No carrier";
    else if (r.indexOf("BUSY") >= 0) problem = "Busy";
    else if (r.indexOf("NO ANSWER") >= 0) problem = "No answer";
    else if (r.indexOf("ERROR") >= 0) problem = "Error";
    if (problem.length()) break;
    keepOnline();
    delay(10);
  }
  cmd("AT+CEER", "OK", 2000);             // network's reason for ending
  cmd("ATH", "OK", 3000);

  if (rang && problem != "Low power") return "";
  return problem.length() ? problem : String("No ring");
}

String makeCall() {                    // returns "" if it rang
  if (phone.length() == 0) {
    show("No phone", "number");
    delay(2000);
    return "No number";
  }
  show("Calling", "family...");
  delay(3000);                            // let the module settle after an SMS
  String problem = dial();
  if (problem.length()) {
    delay(5000);
    show("Calling", "again...");
    problem = dial();
  }
  if (problem.length()) {
    show("Call fail", problem);
    delay(4000);
  }
  return problem;
}

// ---------- medicine list ----------
String part(const String &s, char sep, int n) {
  int start = 0;
  for (int k = 0; k < n; k++) {
    start = s.indexOf(sep, start) + 1;
    if (start == 0) return "";
  }
  int end = s.indexOf(sep, start);
  String out = s.substring(start, end < 0 ? s.length() : end);
  out.trim();
  return out;
}

int toMinutes(const String &v) {     // "08:00" -> 480, otherwise -1
  int h, m;
  if (sscanf(v.c_str(), "%d:%d", &h, &m) != 2 || h < 0 || h > 23 || m < 0 || m > 59) return -1;
  return h * 60 + m;
}

String clockText(int minutes) {
  char t[6];
  snprintf(t, sizeof(t), "%02d:%02d", minutes / 60, minutes % 60);
  return String(t);
}

void parseMeds(const String &all) {
  medCount = 0;
  for (int r = 0; medCount < MAX_MEDS && r < 10; r++) {
    String rec = part(all, ';', r);
    String name = part(rec, ',', 0);
    if (name.length() == 0 || name == "-") continue;
    Med &m = meds[medCount++];
    m.name = name.substring(0, 20);
    String stock = part(rec, ',', 1);
    m.stock = stock.length() ? stock.toInt() : -1;
    m.dose = max(1, (int)part(rec, ',', 2).toInt());
    for (int p = 0; p < 3; p++) m.t[p] = toMinutes(part(rec, ',', 3 + p));
  }
}

String packMeds() {
  String out;
  for (int i = 0; i < medCount; i++) {
    if (i) out += ';';
    out += meds[i].name + ",";
    if (meds[i].stock >= 0) out += meds[i].stock;
    out += "," + String(meds[i].dose);
    for (int p = 0; p < 3; p++) {
      out += ',';
      if (meds[i].t[p] >= 0) out += clockText(meds[i].t[p]);
    }
  }
  return out.length() ? out : String("-");
}

// ---------- Blynk ----------
void report(int pin, const String &text) {
  if (Blynk.connected()) Blynk.virtualWrite(pin, text);
}

BLYNK_WRITE(V0) {
  String v = param.asStr();
  v.trim();
  if (v == "-") phone = "";               // app deleted the last contact
  else if (v.startsWith("+") && v.length() >= 10) phone = v;
  else return;
  prefs.putString("phone", phone);
}

BLYNK_WRITE(V3) {
  int c = param.asInt();
  if (c == 0) return;
  if (c == 1) { if (alarming) stopRequest = true; }
  else if (!alarming) pendingCommand = c;
  Blynk.virtualWrite(V3, 0);             // ready for the next command
}

BLYNK_WRITE(V4) {
  String v = param.asStr();
  if (v != visit) prefs.putUInt("vsent", 0);
  visit = v;
  prefs.putString("visit", visit);
}

BLYNK_WRITE(V5) {
  String v = param.asStr();
  parseMeds(v);
  prefs.putString("meds", v);
  stockUnsent = false;
}

BLYNK_CONNECTED() {
  Blynk.syncVirtual(V0, V4);
  if (stockUnsent) {                     // doses taken while offline
    Blynk.virtualWrite(V5, packMeds());
    stockUnsent = false;
  } else {
    Blynk.syncVirtual(V5);
  }
  Blynk.virtualWrite(V3, 0);
}

void keepOnline() {
  if (WiFi.status() == WL_CONNECTED) Blynk.run();
}

// ---------- alerts ----------
void ledsOff() {
  for (int i = 0; i < 3; i++) digitalWrite(LEDS[i], LOW);
}

void alertFamily(const char *event, const String &email, const String &sms, bool call) {
  report(V6, email);
  if (Blynk.connected()) Blynk.logEvent(event, email);
  sendSMS(sms, "Pill Box: " + email);
  if (call) makeCall();
}

void runAlarm(const String &names, int period, int minuteOfDay) {
  alarming = true;
  stopRequest = false;
  ledsOff();
  digitalWrite(LEDS[period], HIGH);
  relay(true);
  delay(2000);                 // DFPlayer may need time to power up
  player.volume(25);
  delay(100);
  show("Take now", names);
  report(V1, "Take now: " + names);

  unsigned long start = millis(), lastVoice = 0;
  bool released = false, taken = false;
  while (millis() - start < 60000 && !taken && !stopRequest) {
    if (lastVoice == 0 || millis() - lastVoice > 10000) {
      player.play(1);
      lastVoice = millis();
    }
    digitalWrite(BUZZER_PIN, (millis() / 500) % 2);
    bool pressed = digitalRead(BUTTON_PIN) == LOW;
    if (!pressed) released = true;
    else if (released) taken = true;
    keepOnline();
    delay(30);
  }
  digitalWrite(BUZZER_PIN, LOW);
  player.stop();
  delay(200);
  relay(false);
  alarming = false;
  String at = " at " + clockText(minuteOfDay);

  if (stopRequest) {
    stopRequest = false;
    ledsOff();
    report(V2, names + " alarm stopped" + at);
    show("Stopped", "");
    delay(2000);
  } else if (taken) {
    ledsOff();
    String low, left;
    for (int i = 0; i < medCount; i++) {
      if (meds[i].t[period] != minuteOfDay || meds[i].stock < 0) continue;
      meds[i].stock = max(0, meds[i].stock - meds[i].dose);
      if (meds[i].stock <= 3) { low = meds[i].name; left = String(meds[i].stock); }
    }
    String packed = packMeds();
    prefs.putString("meds", packed);
    if (Blynk.connected()) Blynk.virtualWrite(V5, packed);
    else stockUnsent = true;
    report(V2, names + " taken" + at);
    report(V6, "No alerts");
    show("Taken", "Thank you");
    delay(3000);
    if (low.length()) {
      alertFamily("low_stock", "Low stock: " + low + ", left " + left,
                  "पिल बक्स: " + low + " सकिन लाग्यो। बाँकी: " + left, false);
    }
  } else {                                // LED stays on for a missed dose
    report(V2, names + " missed" + at);
    show("Missed", names);
    delay(2000);
    alertFamily("missed_dose", names + " missed" + at,
                "पिल बक्स: " + names.substring(0, 20) + " खान छुट्यो। कृपया सम्पर्क गर्नुहोस्।", true);
  }
}

void checkDoses() {
  uint32_t nowMin = rtc.now().unixtime() / 60;
  if (lastMinute == 0 || lastMinute > nowMin + 10) lastMinute = nowMin - 1;
  while (lastMinute < nowMin) {
    if (nowMin - lastMinute > 10) lastMinute = nowMin - 10;
    lastMinute++;
    int minuteOfDay = lastMinute % 1440;
    for (int p = 0; p < 3; p++) {
      String names;
      for (int i = 0; i < medCount; i++) {
        if (meds[i].t[p] != minuteOfDay) continue;
        if (names.length()) names += "+";
        names += meds[i].name;
      }
      if (names.length()) runAlarm(names, p, minuteOfDay);
    }
  }
}

void checkVisit() {
  int y, m, d;
  if (sscanf(visit.c_str(), "%d-%d-%d", &y, &m, &d) != 3) return;
  DateTime now = rtc.now();
  uint32_t today = now.unixtime() / 86400;
  long left = (long)(DateTime(y, m, d).unixtime() / 86400) - (long)today;
  if (now.hour() < 9 || (left != 7 && left != 2 && left != 0)) return;
  if (prefs.getUInt("vsent", 0) == today) return;
  prefs.putUInt("vsent", today);
  String date = visit.substring(0, 10);
  show("Doctor", "visit");
  delay(3000);
  alertFamily("doctor_visit", "Doctor visit on " + date,
              "पिल बक्स: डाक्टर भेट्ने मिति " + date + " हो।", false);
}

void runCommand(int c) {
  if (c == 2) {                           // test box
    show("Testing", "box");
    relay(true);
    delay(2000);                 // DFPlayer may need time to power up
    player.volume(25);
    delay(100);
    player.play(1);
    for (int i = 0; i < 3; i++) {
      digitalWrite(LEDS[i], HIGH);
      digitalWrite(BUZZER_PIN, HIGH);
      delay(200);
      digitalWrite(BUZZER_PIN, LOW);
      delay(800);
      digitalWrite(LEDS[i], LOW);
    }
    delay(2000);
    player.stop();
    relay(false);
    report(V2, "Box test done");
  } else if (c == 3) {                    // test SMS
    bool sent = sendSMS("पिल बक्स: परीक्षण सन्देश।", "Pill Box: test message");
    report(V2, sent ? "Test SMS sent" : "Test SMS failed");
  } else if (c == 4) {                    // call family
    String problem = makeCall();
    report(V2, problem.length() ? "Call failed: " + problem : String("Call rang"));
  }
}

// ---------- screen and status ----------
void showHome() {
  display.clearDisplay();
  display.setTextSize(1);
  display.setCursor(0, 0);
  String name = "No medicine", at = "";
  if (rtc.isrunning()) {
    DateTime now = rtc.now();
    char t[9], d[11];
    snprintf(t, sizeof(t), "%02d:%02d:%02d", now.hour(), now.minute(), now.second());
    snprintf(d, sizeof(d), "%02d-%02d-%04d", now.day(), now.month(), now.year());
    display.print(t);
    display.setCursor(68, 0);
    display.print(d);
    int bestWait = 100000;
    for (int i = 0; i < medCount; i++) {
      for (int p = 0; p < 3; p++) {
        if (meds[i].t[p] < 0) continue;
        int wait = (meds[i].t[p] - now.hour() * 60 - now.minute() + 1440) % 1440;
        if (wait < bestWait) { bestWait = wait; name = meds[i].name; at = clockText(meds[i].t[p]); }
      }
    }
  } else {
    display.print("Time not set");
  }
  display.setTextSize(2);
  centerText(name.substring(0, 10), 18);
  centerText(at, 36);
  display.setTextSize(1);
  display.setCursor(0, 56);
  display.print(WiFi.status() == WL_CONNECTED ? "On" : "Off");
  display.setCursor(80, 56);
  display.print("Pill Box");
  display.display();

  static unsigned long lastSent = 0;
  if (millis() - lastSent > 10000) {
    lastSent = millis();
    report(V1, at.length() ? "Next: " + name + " " + at : name);
  }
}

void setup() {
  relay(false);
  Serial.begin(115200);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(BUZZER_PIN, OUTPUT);
  for (int i = 0; i < 3; i++) pinMode(LEDS[i], OUTPUT);

  Wire.begin(21, 22);
  display.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  display.setTextColor(SSD1306_WHITE);
  display.setTextWrap(false);
  show("Pill Box", "starting");

  prefs.begin("pillbox", false);
  phone = prefs.getString("phone", DEFAULT_PHONE);
  visit = prefs.getString("visit", "");
  parseMeds(prefs.getString("meds", ""));

  if (!rtc.begin()) {
    show("Clock not", "found");
    while (true) delay(100);
  }

  sim.begin(9600, SERIAL_8N1, 26, 25);
  dfSerial.begin(9600, SERIAL_8N1, 16, 17);
  delay(5000);
  player.begin(dfSerial, false, true);
  delay(3000);
  player.volume(25);
  cmd("AT", "OK", 1000);

  sntp_set_time_sync_notification_cb(onTimeSync);
  WiFi.begin(WIFI_NAME, WIFI_PASS);
  configTime(20700, 0, "pool.ntp.org", "time.google.com");
  Blynk.config(BLYNK_AUTH_TOKEN);
}

void loop() {
  keepOnline();

  if (gotInternetTime) {
    gotInternetTime = false;
    struct tm t;
    if (getLocalTime(&t, 100)) {
      rtc.adjust(DateTime(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday,
                          t.tm_hour, t.tm_min, t.tm_sec));
    }
  }

  if (pendingCommand) {
    int c = pendingCommand;
    pendingCommand = 0;
    runCommand(c);
  }

  if (digitalRead(BUTTON_PIN) == LOW) ledsOff();

  if (rtc.isrunning()) {
    checkDoses();
    checkVisit();
  }

  showHome();
  delay(100);
}