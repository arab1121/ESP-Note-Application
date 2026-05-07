#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <LittleFS.h>

// =========================
// إعدادات النظام
// =========================
struct SystemConfig {
  String ssidAP;
  String adminUser;
  String adminPass;
  IPAddress localIP;
};

SystemConfig config = {
  "ArabNAS_JEA",
  "arab",
  "163919",
  IPAddress(192, 168, 4, 1)
};

DNSServer dnsServer;
WebServer webServer(80);

IPAddress loggedIP;
bool hasLogin = false;

// =========================
// وظائف المساعدة (تعدد الأسطر والأمان)
// =========================
String encodeNote(String input) {
  input.replace("\r\n", "\n");
  input.replace("\n", "_BR_");
  return input;
}

String decodeNote(String input) {
  input.replace("_BR_", "\n<br>");
  return input;
}

String sanitizeInput(String input) {
  input.trim();
  input.replace("&", "&amp;");
  input.replace("<", "&lt;");
  input.replace(">", "&gt;");
  return input;
}

// =========================
// تسجيل الزوار
// =========================
void logVisitor() {
  File f = LittleFS.open("/visitors.txt", FILE_APPEND);
  if (f) {
    f.println(webServer.client().remoteIP().toString() + " | " + String(__DATE__) + " " + String(__TIME__));
    f.close();
  }
}

bool isAuthenticated() {
  if (!hasLogin) return false;
  return webServer.client().remoteIP() == loggedIP;
}

// =========================
// التصميم (CSS)
// =========================
String getCSS() {
  return R"rawliteral(
body{
  font-family:sans-serif;
  direction:rtl;
  margin:0;
  padding:0;
  background:linear-gradient(135deg,#f0f2f5,#e6e9ef);
  
}

/* NAV */
nav{
  background:#1d263d;
  padding:15px;
  color:white;
  text-align:right;
  font-weight:bold;
  box-shadow:0 4px 12px rgba(0,0,0,0.25);
}

/* LAYOUT */
.container{
  max-width:900px;
  margin:20px auto;
  padding:15px;
}

/* CARD */
.card{
  background:rgba(255,255,255,0.85);
  backdrop-filter: blur(8px);
  padding:22px;
  border-radius:16px;
  box-shadow:0 8px 20px rgba(0,0,0,0.08);
  margin-bottom:20px;
  transition:0.3s;
}

.card:hover{
  transform:translateY(-3px);
  box-shadow:0 12px 25px rgba(0,0,0,0.12);
}
.note-content{
  line-height: 1.8;
  word-break: break-word;
}

/* INPUTS */
input,textarea{
  width:100%;
  padding:14px;
  border:1px solid #ddd;
  border-radius:10px;
  font-size:15px;
  margin-top:10px;
  outline:none;
  transition:0.3s;
}

input:focus,textarea:focus{
  border-color:#b1002d;
  box-shadow:0 0 8px rgba(177,0,45,0.2);
}

/* BUTTON */
.btn{
  width:100%;
  padding:14px;
  background:linear-gradient(135deg,#1d263d,#b1002d);
  color:#fff;
  border:none;
  border-radius:30px;
  font-weight:bold;
  cursor:pointer;
  margin-top:12px;
  transition:0.3s;
  text-decoration:none;
  display:inline-block;
  text-align:center;
}

.btn:hover{
  opacity:0.9;
  transform:scale(1.02);
}

/* LOGIN SPECIAL */
.login-box{
  max-width:380px;
  margin:120px auto;
  padding:30px;
  border-radius:18px;
  background:rgba(255,255,255,0.9);
  backdrop-filter: blur(10px);
  box-shadow:0 10px 30px rgba(0,0,0,0.15);
  text-align:center;
}

.login-box h2{
  margin-bottom:15px;
  color:#1d263d;
}

/* NOTE */
.note-item{
  background:#fff;
  padding:15px;
  border-right:5px solid #b1002d;
  margin-bottom:15px;
  border-radius:10px;
  box-shadow:0 3px 10px rgba(0,0,0,0.05);
}

.date{
  font-size:11px;
  color:#888;
}
)rawliteral";
}

// =========================
// الواجهة الرئيسية
// =========================
void handleIndex() {
  logVisitor();
  if (webServer.hasArg("u") && webServer.hasArg("p")) {
    if (webServer.arg("u") == config.adminUser && webServer.arg("p") == config.adminPass) {
      loggedIP = webServer.client().remoteIP();
      hasLogin = true;
    }
  }

  if (!isAuthenticated()) {
   String html =
"<html><head>"
"<meta charset='UTF-8'>"
"<meta name='viewport' content='width=device-width,initial-scale=1'>"
"<style>" + getCSS() + "</style>"
"</head><body>"

"<div class='login-box'>"
"<h2>🔐 دخول النظام</h2>"

"<form method='POST'>"

"<input name='u' placeholder='اسم المستخدم'>"
"<input name='p' type='password' placeholder='كلمة المرور'>"

"<button class='btn'>دخول</button>"

"</form>"

"<p style='font-size:11px;color:#888;margin-top:15px'>Arab Storage System</p>"

"</div>"

"</body></html>";
webServer.send(200, "text/html", html);
    return;
  }

  // بناء قائمة الملاحظات
  String notesHtml = "";
  File f = LittleFS.open("/notes.txt", FILE_READ);
  int id = 0;
  if (f) {
    while (f.available()) {
      String line = f.readStringUntil('\n');
      line.trim();
      if (line.length() > 0) {
        int sep = line.lastIndexOf('|');
        if (sep != -1) {
          String content = decodeNote(line.substring(0, sep));
          String date = line.substring(sep + 1);
          notesHtml = "<div class='note-item'><div class='note-content'>" + content + "</div>"
                      "<span class='date'>" + date + "</span>"
                      "<div class='actions'>"
                      "<a class='del' href='/delete?id=" + String(id) + "'>حذف</a>"
                      "<a class='edt' href='/edit?id=" + String(id) + "'>تعديل</a>"
                      "</div></div>" + notesHtml;
        }
      }
      id++;
    }
    f.close();
  }

 String fullHtml =
"<html><head>"
"<meta charset='UTF-8'>"
"<meta name='viewport' content='width=device-width,initial-scale=1'>"
"<style>" + getCSS() + "</style>"
"</head><body>"

"<nav>📦 Arab Storage Dashboard (ESP32-C6)</nav>"

"<div class='container'>"

"<div class='card'>"
"<h3>➕ ملاحظة جديدة</h3>"
"<form action='/add' method='POST'>"
"<textarea name='note' rows='4' placeholder='اكتب هنا...' required></textarea>"
"<button class='btn'>💾 حفظ الملاحظة</button>"
"</form>"
"</div>"

"<h3 style='margin-right:5px'>📁 الأرشيف</h3>"

+ (notesHtml == "" 
   ? "<div class='empty'>لا يوجد بيانات حالياً</div>" 
   : notesHtml) +

"<br>"

"<a href='/logout' class='btn' style='background:linear-gradient(135deg,#444,#222)'>🚪 خروج</a>"

"</div>"

"</body></html>";

webServer.send(200, "text/html", fullHtml);
}

// =========================
// العمليات (CRUD)
// =========================
void handleAdd() {
  if (!isAuthenticated()) return;
  String note = sanitizeInput(webServer.arg("note"));
  File f = LittleFS.open("/notes.txt", FILE_APPEND);
  if (f) {
    String encoded = encodeNote(note);
    f.println(encoded + "|" + String(__DATE__) + " " + String(__TIME__));
    f.close();
  }
  webServer.sendHeader("Location", "/");
  webServer.send(303);
}

void handleDelete() {
  if (!isAuthenticated()) return;
  int targetId = webServer.arg("id").toInt();
  File f = LittleFS.open("/notes.txt", FILE_READ);
  File temp = LittleFS.open("/temp.txt", FILE_WRITE);
  int currentId = 0;
  while (f.available()) {
    String line = f.readStringUntil('\n');
    if (currentId != targetId) temp.println(line);
    currentId++;
  }
  f.close(); temp.close();
  LittleFS.remove("/notes.txt");
  LittleFS.rename("/temp.txt", "/notes.txt");
  webServer.sendHeader("Location", "/");
  webServer.send(303);
}

void handleEdit() {
  if (!isAuthenticated()) return;

  int targetId = webServer.arg("id").toInt();
  String content = "";

  File f = LittleFS.open("/notes.txt", FILE_READ);
  int currentId = 0;

  while (f.available()) {
    String line = f.readStringUntil('\n');

    if (currentId == targetId) {
      content = decodeNote(line.substring(0, line.lastIndexOf('|')));
      break;
    }
    currentId++;
  }
  f.close();

  String html =
    "<html><head>"
    "<meta charset='UTF-8'>"
    "<meta name='viewport' content='width=device-width,initial-scale=1'>"
    "<style>" + getCSS() + "</style>"
    "</head><body>"

    "<div class='container'>"
    "<div class='card'>"

    "<h3>✏️ تعديل الملاحظة</h3>"

    "<form action='/update' method='POST'>"

    "<input type='hidden' name='id' value='" + String(targetId) + "'>"

    // 🔥 المهم هنا
    "<textarea name='note' rows='6' required>" + content + "</textarea>"

    "<button class='btn'>تحديث</button>"

    "</form>"

    "<a href='/' style='display:block;text-align:center;margin-top:10px;color:#888;'>إلغاء</a>"

    "</div></div></body></html>";

  webServer.send(200, "text/html", html);
}

void handleUpdate() {
  if (!isAuthenticated()) return;
  int targetId = webServer.arg("id").toInt();
  String newNote = sanitizeInput(webServer.arg("note"));
  File f = LittleFS.open("/notes.txt", FILE_READ);
  File temp = LittleFS.open("/temp.txt", FILE_WRITE);
  int currentId = 0;
  while (f.available()) {
    String line = f.readStringUntil('\n');
    if (currentId == targetId) temp.println(encodeNote(newNote) + "|" + String(__DATE__) + " (معدل)");
    else temp.println(line);
    currentId++;
  }
  f.close(); temp.close();
  LittleFS.remove("/notes.txt");
  LittleFS.rename("/temp.txt", "/notes.txt");
  webServer.sendHeader("Location", "/");
  webServer.send(303);
}

void handleLogout() {
  hasLogin = false;
  webServer.sendHeader("Location", "/");
  webServer.send(303);
}

// =========================
// التشغيل الأساسي
// =========================
void setup() {
  Serial.begin(115200);
  if (!LittleFS.begin(true)) Serial.println("FS Error");

  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(config.localIP, config.localIP, IPAddress(255, 255, 255, 0));
  WiFi.softAP(config.ssidAP.c_str());

  dnsServer.start(53, "*", config.localIP);

  webServer.on("/", HTTP_GET, handleIndex);
  webServer.on("/", HTTP_POST, handleIndex);
  webServer.on("/add", HTTP_POST, handleAdd);
  webServer.on("/delete", handleDelete);
  webServer.on("/edit", handleEdit);
  webServer.on("/update", HTTP_POST, handleUpdate);
  webServer.on("/logout", handleLogout);
  
  webServer.onNotFound([]() {
    webServer.sendHeader("Location", "http://ArabNas.com", true);
    webServer.send(302, "text/plain", "");
  });

  webServer.begin();
  Serial.println("System Ready on ESP32-C6");
}

void loop() {
  dnsServer.processNextRequest();
  webServer.handleClient();
}