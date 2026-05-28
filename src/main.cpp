#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <TFT_eSPI.h>
#include <ESPmDNS.h>

// WIFI
const char* ssid = "pc hotspot";
const char* password = "pc hotspot";

// SERVER
WebServer server(80);

// TFT
TFT_eSPI tft = TFT_eSPI();

// PINS (Veilige pinnen om SPI/mDNS-conflicten te voorkomen)
const int ledTimer = 12;
const int ledAlarm = 13;

const int ledRood  = 2;  
const int ledGroen = 15;
const int ledBlauw = 17;

const int knopPin = 0;
// const int backlightPin = 4;

// VARIABLES
bool timerActief = false;
bool alarmMode = false;
bool triggerTimerStart = false;

unsigned long startTijd = 0;
int timerSeconden = 0;
String eindTekst = "";
uint16_t alarmKleur;
bool blinkState = false;
unsigned long lastBlink = 0;
unsigned long alarmStartTijd = 0;
const int alarmDuur = 30000;
int vorigeWaarde = -1;
bool bevestigd = false;
unsigned long lastPress = 0;

// STATIC IP
IPAddress local_IP(192, 168, 137, 200);
IPAddress gateway(192, 168, 137, 1);
IPAddress subnet(255, 255, 255, 0);

// --- FUNCTIE PROTOTYPES ---
void alleKleurLedsUit();
void handleRoot();
void handleStatus();
void handleStart();

void alleKleurLedsUit(){
  digitalWrite(ledRood, LOW);
  digitalWrite(ledGroen, LOW);
  digitalWrite(ledBlauw, LOW);
}

// WEBPAGE (Met automatische formulier-reset)
void handleRoot(){
  String html =
  "<!DOCTYPE html><html><head>"
  "<meta name='viewport' content='width=device-width, initial-scale=1'>"
  "<style>"
  "body{background:#111;color:white;text-align:center;font-family:Arial;}"
  "input,select,button{font-size:22px;padding:12px;margin:12px;border-radius:10px;}"
  "button{background:#ff5722;color:white;border:none;cursor:pointer;}"
  "</style>"
  "</head><body>";

  html += "<h1>TTGO TIMER APP</h1>";
  html += "<form id='timerForm' onsubmit='startTimer(event)'>";
  html += "<input type='number' id='tijd' placeholder='Seconden' min='1' required><br>";
  html += "<input type='text' id='woord' placeholder='Woord' required><br>";
  html += "<select id='kleur'>";
  html += "<option value='rood'>Rood</option>";
  html += "<option value='groen'>Groen</option>";
  html += "<option value='blauw'>Blauw</option>";
  html += "</select><br>";
  html += "<button type='submit'>START</button>";
  html += "</form>";
  html += "<h2>Status: <span id='status'>WACHTEN</span></h2>";
 
  html += "<script>";
  html += "function startTimer(e){";
  html += "  e.preventDefault();";
  html += "  var t = document.getElementById('tijd').value;";
  html += "  var w = document.getElementById('woord').value;";
  html += "  var k = document.getElementById('kleur').value;";
  html += "  fetch('/start?tijd='+t+'&woord='+w+'&kleur='+k)";
  html += "  .then(r=>r.text()).then(data=>{ console.log('Timer gestart:', data); });";
  html += "  document.getElementById('timerForm').reset();"; // Maakt invoer leeg na klikken
  html += "}";
 
  html += "setInterval(function(){";
  html += "  fetch('/status').then(r=>r.text()).then(t=>{";
  html += "    document.getElementById('status').innerHTML=t;";
  html += "  });";
  html += "},1000);";
  html += "</script>";
  html += "</body></html>";

  server.send(200, "text/html", html);
}

void handleStatus(){
  if(bevestigd) {
    server.send(200, "text/plain", "GEZIEN");
  } else {
    server.send(200, "text/plain", "WACHTEN");
  }
}

void handleStart(){
  if (!server.hasArg("tijd") || !server.hasArg("woord") || !server.hasArg("kleur")) {
    server.sendHeader("Location", "/");
    server.send(303);
    return;
  }

  timerSeconden = server.arg("tijd").toInt();
  eindTekst = server.arg("woord");
  String kleurArg = server.arg("kleur");
  bevestigd = false;

  if(timerSeconden <= 0)  timerSeconden = 10;
  if(eindTekst == "")     eindTekst = "ALARM!";

  alleKleurLedsUit();

  if(kleurArg == "rood")      { alarmKleur = TFT_RED;   digitalWrite(ledRood, HIGH); }
  else if(kleurArg == "groen"){ alarmKleur = TFT_GREEN; digitalWrite(ledGroen, HIGH); }
  else if(kleurArg == "blauw") { alarmKleur = TFT_BLUE;  digitalWrite(ledBlauw, HIGH); }

  vorigeWaarde = -1;
  alarmMode = false;
  timerActief = false;
  triggerTimerStart = true;
 
  digitalWrite(ledTimer, HIGH);
  digitalWrite(ledAlarm, LOW);

  server.send(200, "text/plain", "OK");
}

// SETUP
void setup(){
  Serial.begin(115200);
  delay(200);
  Serial.println("TTGO Starten...");

  // pinMode(backlightPin, OUTPUT);
  // digitalWrite(backlightPin, HIGH);

  pinMode(ledTimer, OUTPUT);
  pinMode(ledAlarm, OUTPUT);
  pinMode(ledRood, OUTPUT);
  pinMode(ledGroen, OUTPUT);
  pinMode(ledBlauw, OUTPUT);
  pinMode(knopPin, INPUT_PULLUP);

  digitalWrite(ledTimer, LOW);
  digitalWrite(ledAlarm, LOW);
  alleKleurLedsUit();

  // TFT INITIALISATIE
  tft.init();
  tft.setRotation(1);
 
  // --- HIER WORDEN DE PRINTERKLEUREN HERSTELD ---
  tft.invertDisplay(true); // Verander naar false als het scherm nu juist vreemd wordt
 
  tft.fillScreen(TFT_BLACK);
 
  // Opstart flits test (Nu hopelijk in echt Rood, Groen, Blauw)
  tft.fillScreen(TFT_RED); delay(150);
  tft.fillScreen(TFT_GREEN); delay(150);
  tft.fillScreen(TFT_BLUE); delay(150);
  tft.fillScreen(TFT_BLACK);

  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawCentreString("DISPLAY OK", 120, 50, 4);
  delay(1000);

  // WIFI CONFIG
  if (!WiFi.config(local_IP, gateway, subnet)) {
    Serial.println("IP Config Failed");
  }

  WiFi.begin(ssid, password);
  tft.fillScreen(TFT_BLACK);
  tft.drawCentreString("Connecting WiFi...", 120, 50, 2);

  while(WiFi.status() != WL_CONNECTED){
    delay(500);
    Serial.print(".");
  }

  tft.fillScreen(TFT_BLACK);
  tft.drawCentreString("WiFi Connected", 120, 25, 2);
  tft.drawCentreString(WiFi.localIP().toString().c_str(), 120, 65, 4);
  delay(2000);

  if(MDNS.begin("alarm")){
    Serial.println("mDNS gestart");
  }

  server.on("/", handleRoot);
  server.on("/start", handleStart);
  server.on("/status", handleStatus);
  server.begin();

  tft.fillScreen(TFT_BLACK);
  tft.drawCentreString("READY", 120, 50, 4);
}

// LOOP
void loop(){
  server.handleClient();

  if(digitalRead(knopPin) == LOW && millis() - lastPress > 300){
    bevestigd = true;
    lastPress = millis();
  }

  if(triggerTimerStart){
    triggerTimerStart = false;
    tft.fillScreen(TFT_BLACK);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.drawCentreString("TIMER:", 120, 15, 4);
    startTijd = millis();
    timerActief = true;
  }

  if(timerActief){
    unsigned long verstrekenTijd = millis() - startTijd;
    int verstrekenSeconden = verstrekenTijd / 1000;
    int resterend = timerSeconden - verstrekenSeconden;

    if(resterend != vorigeWaarde && resterend >= 0){
      vorigeWaarde = resterend;
      tft.setTextColor(TFT_GREEN, TFT_BLACK);
      tft.drawCentreString(String(resterend) + "   ", 120, 60, 4);
    }

    if(resterend <= 0){
      timerActief = false;
      alarmMode = true;
      digitalWrite(ledTimer, LOW);
      alarmStartTijd = millis();
      lastBlink = 0;
      tft.fillScreen(TFT_BLACK);
    }
  }

  if(alarmMode){
    if((millis() - alarmStartTijd > alarmDuur) || bevestigd){
      alarmMode = false;
      digitalWrite(ledAlarm, LOW);
      alleKleurLedsUit();
      bevestigd = false;

      tft.fillScreen(TFT_BLACK);
      tft.setTextColor(TFT_WHITE, TFT_BLACK);
      tft.drawCentreString("READY", 120, 50, 4);
      return;
    }

    if(millis() - lastBlink > 250){
      lastBlink = millis();
      blinkState = !blinkState;
     
      digitalWrite(ledAlarm, blinkState);
      digitalWrite(ledRood,   (alarmKleur == TFT_RED)   ? blinkState : LOW);
      digitalWrite(ledGroen, (alarmKleur == TFT_GREEN) ? blinkState : LOW);
      digitalWrite(ledBlauw,  (alarmKleur == TFT_BLUE)  ? blinkState : LOW);

      if(blinkState){
        tft.fillScreen(alarmKleur);
        tft.setTextColor(TFT_WHITE, alarmKleur);
      } else {
        tft.fillScreen(TFT_BLACK);
        tft.setTextColor(alarmKleur, TFT_BLACK);
      }

      tft.drawCentreString(eindTekst, 120, 50, 4);
    }
  }
}