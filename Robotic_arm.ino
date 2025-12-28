#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Firebase_ESP_Client.h>
#include <ESP32Servo.h>
#include "addons/TokenHelper.h"
#include "addons/RTDBHelper.h"
#include "time.h"

// --- KULLANICI AYARLARI ---
#define WIFI_SSID "Alkan"
#define WIFI_PASSWORD "MertAli12"
#define API_KEY "AIzaSyANUgAtqBmbyBC83SZ1Fq23i0i91K8d6bs"
#define DATABASE_URL "https://robotkol-78eeb-default-rtdb.firebaseio.com/"

// SAAT AYARLARI (UTC+3)
const char* ntpServer = "pool.ntp.org";
const long  gmtOffset_sec = 10800;
const int   daylightOffset_sec = 0;

// Pinler
const int PIN_SERVO[4] = {13, 12, 14, 27};
const int PIN_POT[4]   = {34, 35, 32, 33}; 

// Global Nesneler
WebServer server(80);
FirebaseData fbdo;      
FirebaseData fbdo_read; 
FirebaseAuth auth;
FirebaseConfig config;
Servo servolar[4];

// Değişkenler
volatile int hedefAcilar[4] = {90, 90, 90, 0};
volatile int anlikAcilar[4] = {90, 90, 90, 0}; 
volatile bool webKontrolModu = false;
volatile bool veriGonderimAktif = false; 
unsigned long sonWebKomutu = 0;

// İsimlendirmeler
String motorIsimleri[4] = {"Gövde", "Omuz", "Dirsek", "Kıskaç"};
int minAcilar[4] = {0, 10, 20, 0};
int maxAcilar[4] = {180, 170, 160, 110};

// --- ZAMAN FONKSİYONU ---
String getTamTarihSaat() {
  struct tm timeinfo;
  if(!getLocalTime(&timeinfo)){
    return "--:--:--";
  }
  char timeStringBuff[50];
  strftime(timeStringBuff, sizeof(timeStringBuff), "%Y-%m-%d %H:%M:%S", &timeinfo);
  return String(timeStringBuff);
}

// --- WEB SAYFASINI PARÇA PARÇA GÖNDEREN FONKSİYON ---
void handleRoot() {
  // 1. Tarayıcıya "Ben sana parça parça veri göndereceğim" de.
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "text/html", ""); 

  // 2. PARÇA: Başlık ve CSS
  String html_head = "<!DOCTYPE html><html><head><meta charset='UTF-8'><meta name='viewport' content='width=device-width, initial-scale=1'>";
  html_head += "<style>";
  html_head += ":root { --bg: #050505; --panel: #111; --accent: #00ff41; --danger: #ff003c; --text: #eee; --border: #333; }";
  html_head += "body { background-color: var(--bg); color: var(--text); font-family: 'Courier New', monospace; margin: 0; padding: 10px; text-align: center; user-select: none; touch-action: manipulation; }";
  html_head += "h1 { margin: 10px 0 5px 0; font-size: 20px; color: var(--accent); text-shadow: 0 0 10px rgba(0,255,65,0.3); }";
  html_head += "h3 { margin: 0 0 20px 0; font-size: 14px; color: #888; letter-spacing: 1px; }";
  html_head += ".container { max-width: 600px; margin: 0 auto; }";
  html_head += ".panel { background: var(--panel); border: 1px solid var(--border); border-radius: 8px; padding: 15px; margin-bottom: 15px; box-shadow: 0 4px 10px rgba(0,0,0,0.5); }";
  html_head += ".panel-title { color: var(--accent); font-size: 14px; border-bottom: 1px solid var(--border); padding-bottom: 5px; margin-bottom: 15px; text-align: left; }";
  html_head += ".control-group { display: flex; align-items: center; margin-bottom: 15px; }";
  html_head += ".label { width: 60px; text-align: right; font-weight: bold; font-size: 14px; color: #ccc; }";
  html_head += "input[type=range] { flex-grow: 1; margin: 0 15px; height: 30px; background: #333; outline: none; -webkit-appearance: none; border-radius: 5px; }";
  html_head += "input[type=range]::-webkit-slider-thumb { -webkit-appearance: none; width: 20px; height: 20px; background: var(--accent); border-radius: 50%; cursor: pointer; box-shadow: 0 0 10px var(--accent); }";
  html_head += ".val-box { width: 35px; background: #222; border: 1px solid #444; color: var(--accent); font-size: 12px; padding: 4px; text-align: center; border-radius: 4px; }";
  html_head += "table { width: 100%; border-collapse: collapse; font-size: 11px; margin-top: 10px; }";
  html_head += "th { text-align: left; color: #888; padding: 5px; border-bottom: 1px solid var(--accent); }";
  html_head += "td { padding: 6px 5px; border-bottom: 1px solid #222; color: #bbb; }";
  html_head += "tr:first-child td { color: var(--accent); font-weight: bold; }";
  html_head += ".btn-mini { background: transparent; border: 1px solid #555; color: #aaa; padding: 2px 8px; font-size: 10px; cursor: pointer; border-radius: 4px; transition: 0.2s; margin-left: 10px;}";
  html_head += ".btn-mini.active { border-color: var(--accent); color: var(--accent); box-shadow: 0 0 5px rgba(0,255,65,0.2); }";
  html_head += "</style></head><body>";
  html_head += "<div class='container'>";
  html_head += "<h1>Mert Ali Alkan - 2023481034</h1>";
  html_head += "<h3>Nazlının Eli</h3>";
  server.sendContent(html_head); // İLK PARÇAYI GÖNDER

  // 3. PARÇA: Motor Kontrolleri
  String html_ctrl = "<div class='panel'><div class='panel-title'>/// MOTOR KONTROL</div>";
  for(int i=0; i<4; i++) {
    html_ctrl += "<div class='control-group'>";
    html_ctrl += "<span class='label'>" + motorIsimleri[i] + "</span>";
    html_ctrl += "<input id='s" + String(i) + "' type='range' min='" + String(minAcilar[i]) + "' max='" + String(maxAcilar[i]) + "' value='" + String(anlikAcilar[i]) + "' ";
    html_ctrl += "oninput='smartSend(" + String(i) + ",this.value)' onmousedown='act()' onmouseup='pas()' ontouchstart='act()' ontouchend='pas()'>";
    html_ctrl += "<span id='v" + String(i) + "' class='val-box'>" + String(anlikAcilar[i]) + "</span>";
    html_ctrl += "</div>";
  }
  html_ctrl += "</div>";
  server.sendContent(html_ctrl); // İKİNCİ PARÇAYI GÖNDER

  // 4. PARÇA: Durum Paneli ve Başlangıç JS
  String html_status = "<div class='panel'><div class='panel-title'>/// CANLI VERİ AKIŞI & LOGLAR</div>";
  html_status += "<div style='display:flex; justify-content:space-between; align-items:center; margin-bottom:10px; font-size:12px; border-bottom:1px solid #222; padding-bottom:10px;'>";
  html_status += "<span>SİSTEM: <span id='modText' style='color:#fff'>...</span></span>";
  html_status += "<span>KAYIT: <span id='logStatus' style='color:var(--danger)'>DURDURULDU</span> <button id='btnLog' class='btn-mini' onclick='toggleLog()'>BAŞLAT</button></span>";
  html_status += "</div>";
  html_status += "<div id='historyTable'>Veri bekleniyor...</div></div></div>";
  server.sendContent(html_status); // ÜÇÜNCÜ PARÇAYI GÖNDER

  // 5. PARÇA: JavaScript Kodları (En önemlisi burası, kesilmemeli)
  String html_js = "<script>";
  html_js += "var userTouching = false;";
  html_js += "var lastSendTime = 0;";
  
  html_js += "function act(){ userTouching = true; }";
  html_js += "function pas(){ userTouching = false; }";
  
  html_js += "function smartSend(id,val){";
  html_js += "  document.getElementById('v'+id).innerText=val;";
  html_js += "  var now = Date.now();";
  html_js += "  if (now - lastSendTime > 40) {"; 
  html_js += "     fetch('/set?id='+id+'&val='+val).catch(console.log);";
  html_js += "     lastSendTime = now;";
  html_js += "  }";
  html_js += "}";

  html_js += "function toggleLog(){";
  html_js += "  fetch('/toggleLog').then(r => r.text());"; // Butona basınca isteği at
  html_js += "}";

  html_js += "setInterval(function(){";
  html_js += "  fetch('/status').then(r => r.json()).then(d => {";
  
  html_js += "    var modTxt = (d.mod == 'WEB') ? 'WEB KONTROL' : 'POTANSİYOMETRE';";
  html_js += "    document.getElementById('modText').innerText = modTxt;";
  html_js += "    document.getElementById('modText').style.color = (d.mod == 'WEB') ? 'var(--accent)' : '#f39c12';";

  html_js += "    var logSpan = document.getElementById('logStatus');";
  html_js += "    var logBtn = document.getElementById('btnLog');";
  html_js += "    if(d.log){";
  html_js += "       logSpan.innerText = 'AKTİF'; logSpan.style.color = 'var(--accent)';";
  html_js += "       logBtn.innerText = 'DURDUR'; logBtn.classList.add('active');";
  html_js += "    } else {";
  html_js += "       logSpan.innerText = 'DURDURULDU'; logSpan.style.color = 'var(--danger)';";
  html_js += "       logBtn.innerText = 'BAŞLAT'; logBtn.classList.remove('active');";
  html_js += "    }";

  html_js += "    if(!userTouching && d.mod === 'POT'){"; 
  html_js += "      for(var i=0; i<4; i++){";
  html_js += "        var slider = document.getElementById('s'+i);";
  html_js += "        if(slider) { slider.value = d.aci[i]; document.getElementById('v'+i).innerText = d.aci[i]; }";
  html_js += "      }";
  html_js += "    }";
  html_js += "  }).catch(e => console.log('Status Err'));";
  html_js += "}, 300);"; 

  html_js += "function updateHistory(){";
  html_js += "  fetch('/history').then(res => res.json()).then(data => {";
  html_js += "    var html = '<table><tr><th>ZAMAN</th><th>GÖV</th><th>OMZ</th><th>DİR</th><th>KIS</th></tr>';";
  html_js += "    var items = [];";
  html_js += "    if(data && typeof data === 'object') {";
  html_js += "      for(var key in data) { items.push(data[key]); }";
  html_js += "      items.sort((a, b) => (a.zaman < b.zaman) ? 1 : -1);"; 
  html_js += "      items = items.slice(0, 10);"; 
  html_js += "      items.forEach(item => {";
  html_js += "         var timeOnly = item.zaman ? item.zaman.split(' ')[1] : '---';"; 
  html_js += "         html += '<tr><td>'+timeOnly+'</td><td>'+item.s0+'</td><td>'+item.s1+'</td><td>'+item.s2+'</td><td>'+item.s3+'</td></tr>';";
  html_js += "      });";
  html_js += "    } else { html += '<tr><td colspan=\"5\">Veri Yok...</td></tr>'; }";
  html_js += "    html += '</table>';";
  html_js += "    document.getElementById('historyTable').innerHTML = html;";
  html_js += "  }).catch(e => { console.log(e); });";
  html_js += "}";
  html_js += "setInterval(updateHistory, 3000); updateHistory();"; 
  html_js += "</script></body></html>";
  
  server.sendContent(html_js); // SON PARÇAYI GÖNDER
  server.sendContent(""); // BİTİR
}

void handleSet() {
  if (server.hasArg("id")) {
    int id = server.arg("id").toInt();
    int val = server.arg("val").toInt();
    if(id >= 0 && id < 4) {
      hedefAcilar[id] = val;
      webKontrolModu = true;
      sonWebKomutu = millis();
    }
  }
  server.send(200, "text/plain", "OK");
}

void handleToggleLog() {
  veriGonderimAktif = !veriGonderimAktif;
  server.send(200, "text/plain", veriGonderimAktif ? "1" : "0");
}

void handleStatus() {
  String json = "{";
  json += "\"aci\":[" + String(anlikAcilar[0]) + "," + String(anlikAcilar[1]) + "," + String(anlikAcilar[2]) + "," + String(anlikAcilar[3]) + "],";
  json += "\"mod\":\"" + String(webKontrolModu ? "WEB" : "POT") + "\",";
  json += "\"log\":" + String(veriGonderimAktif ? "true" : "false");
  json += "}";
  server.send(200, "application/json", json);
}

void handleGetHistory() {
  if (Firebase.ready()) {
    QueryFilter query;
    query.orderBy("$key");
    query.limitToLast(10); 
    if (Firebase.RTDB.getJSON(&fbdo_read, "/Robot/Gecmis", &query)) {
      server.send(200, "application/json", fbdo_read.jsonString());
    } else {
      server.send(200, "application/json", "{}"); 
    }
  } else {
    server.send(500, "text/plain", "Busy");
  }
}

// --- GÖREVLER ---

void TaskNetwork(void *pvParameters) {
  config.api_key = API_KEY;
  config.database_url = DATABASE_URL;
  config.timeout.wifiReconnect = 500;
  Firebase.signUp(&config, &auth, "", "");
  Firebase.begin(&config, &auth);

  unsigned long lastAutoLog = 0;

  for (;;) {
    server.handleClient(); 

    if (veriGonderimAktif && (millis() - lastAutoLog > 5000)) {
      lastAutoLog = millis();
      if (WiFi.status() == WL_CONNECTED && Firebase.ready()) {
        FirebaseJson json;
        json.set("s0", anlikAcilar[0]);
        json.set("s1", anlikAcilar[1]);
        json.set("s2", anlikAcilar[2]);
        json.set("s3", anlikAcilar[3]);
        json.set("zaman", getTamTarihSaat());
        Firebase.RTDB.pushJSON(&fbdo, "/Robot/Gecmis", &json);
      }
    }
    vTaskDelay(5 / portTICK_PERIOD_MS);
  }
}

void TaskMotor(void *pvParameters) {
  for(int i=0; i<4; i++) servolar[i].attach(PIN_SERVO[i]);
  
  for (;;) {
    if (webKontrolModu && (millis() - sonWebKomutu > 2000)) webKontrolModu = false;

    for (int i=0; i<4; i++) {
      int hedef = 0;
      if (!webKontrolModu) {
        int val = analogRead(PIN_POT[i]);
        if(i==0) hedef = map(val, 0, 4095, 0, 180);
        else if(i==1) hedef = map(val, 0, 4095, 10, 170);
        else if(i==2) hedef = map(val, 0, 4095, 20, 160);
        else hedef = map(val, 0, 4095, 0, 110);
        hedefAcilar[i] = hedef;
      } else {
        hedef = hedefAcilar[i];
      }
      
      float fark = hedef - anlikAcilar[i];
      if(abs(fark) > 0) {
        anlikAcilar[i] += fark * 0.15; 
        servolar[i].write(anlikAcilar[i]);
      }
    }
    vTaskDelay(15 / portTICK_PERIOD_MS);
  }
}

void setup() {
  Serial.begin(115200);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  while(WiFi.status() != WL_CONNECTED) { delay(500); }
  Serial.println(WiFi.localIP());

  configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
  
  server.on("/", handleRoot);
  server.on("/set", handleSet);
  server.on("/status", handleStatus); 
  server.on("/history", handleGetHistory); 
  server.on("/toggleLog", handleToggleLog); 
  server.begin();

  xTaskCreatePinnedToCore(TaskNetwork, "Net", 16000, NULL, 1, NULL, 0);
  xTaskCreatePinnedToCore(TaskMotor, "Mot", 4096, NULL, 2, NULL, 1);
}

void loop() { delay(1000); }
