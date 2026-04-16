
#include <esp_now.h>
#include <WiFi.h>

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "RTClib.h" // Bibliothek für die DS3231

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 32
#define OLED_RESET    -1
#define SCREEN_ADDRESS 0x3C 

#define I2C_SDA 8
#define I2C_SCL 9

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);
RTC_DS3231 rtc;

String cities[] = {"Darmstadt", "Frankfurt", "Kassel", "G\x94ttingen", "Hannover", "Harburg", "Hamburg"};
// ö : \x94
// ü : \x81
// ä : \x84
// Ö : \x99
// Ü : \x9A
// Ä : \x8E
// ß : \xE1
int cityIndex = 0;             // Aktuelle Stadt
int numCities = sizeof(cities) / sizeof(cities[0]);             // Anzahl der Städte im Array
//String message = "Darmstadt";

// const int sensorPin = 2; 
// const int ledPinR = 0; // Pin für die LED am Sender (beim Super Mini meist GPIO 8)
// const int ledPinG = 1;
#define sensorPin 2
#define ledPinR 0
#define ledPinG 1

//uint8_t broadcastAddress[] = {0x1C, 0xDB, 0xD4, 0xE0, 0xA1, 0xEC}; // DEINE MAC HIER
uint8_t broadcastAddress[] = {0x50, 0x78, 0x7D, 0x47, 0x3E, 0xA0}; // DEINE MAC HIER

bool isWaiting = false;      // Status: Wartet der Zug gerade?
unsigned long stopTime = 0;  // Wann wurde der Stopp ausgelöst?
const int waitDuration = 5000; // 5 Sekunden Wartezeit

bool isBlind = false; // Neu: Ignoriert den Sensor kurzzeitig


void setup() {
  Serial.begin(115200);
  Serial.println("init");

  pinMode(sensorPin, INPUT);
  pinMode(ledPinR, OUTPUT);
  pinMode(ledPinG, OUTPUT);
  digitalWrite(ledPinR, HIGH);
  digitalWrite(ledPinG, LOW);

  Wire.begin(I2C_SDA, I2C_SCL);
  
  if(!display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS)) {
    for(;;); 
  }

  if (!rtc.begin()) {
    // Wenn RTC nicht gefunden wurde, hier stoppen oder Fehler zeigen
    while (1) delay(10);
  }

  // Einmalig zum Stellen nutzen (danach auskommentieren):
  rtc.adjust(DateTime(F(__DATE__), F(__TIME__))); 

  Serial.println("ok");

  display.setTextColor(SSD1306_WHITE);
  display.setTextWrap(false);
  display.clearDisplay();
  display.display();

  WiFi.mode(WIFI_STA);
Serial.println("ok2");
  if (esp_now_init() != ESP_OK) return;

  esp_now_peer_info_t peerInfo = {};
  memcpy(peerInfo.peer_addr, broadcastAddress, 6);
  peerInfo.channel = 0;  
  peerInfo.encrypt = false;
  esp_now_add_peer(&peerInfo);
}

void stationOLED (bool on) {
  if (on) {
    DateTime now = rtc.now(); // Aktuelle Zeit vom Modul holen
  
    display.clearDisplay();
    
    // Uhrzeit oben links formatieren (HH:mm)
    display.setTextSize(1);
    display.setCursor(0, 0); 
    if(now.hour() < 10) display.print('0');
    display.print(now.hour());
    display.print(':');
    if(now.minute() < 10) display.print('0');
    display.print(now.minute());

    // Stadt-Name darunter
    display.setTextSize(2); 
    display.setCursor(0, 12);
    display.print(cities[cityIndex]);
    
    display.display();
  } else {
    display.clearDisplay();
    display.display();
  }
}

bool rueck = false;

void loop() {

  bool sensorStatus = (digitalRead(sensorPin) == LOW);
  bool befehlAnZug; // Das senden wir an den Zug

  // Logik für den Stopp-Zyklus
  if (sensorStatus && !isWaiting && !isBlind) {
    Serial.println("Halt! Hindernis erkannt.");
    digitalWrite(ledPinR, HIGH); // Lampe an (falls Low-Active)
    digitalWrite(ledPinG, LOW); 
    stationOLED(true);
    isWaiting = true;
    stopTime = millis();
  }

  if (isWaiting && (millis() - stopTime > waitDuration)) {
    Serial.println("Wartezeit vorbei. Fahre los...");
    digitalWrite(ledPinR, LOW);
    digitalWrite(ledPinG, HIGH);
    isWaiting = false;
    isBlind = true;
    stopTime = millis(); // Nsutze stopTime für die Blind-Dauer um
  }

  if (isBlind && (millis() - stopTime > 2000)) {
    isBlind = false;
    digitalWrite(ledPinR, HIGH); // Lampe aus
    digitalWrite(ledPinG, LOW); 
    stationOLED(false);
    
    if (rueck) {
      cityIndex--;
      if(cityIndex < 0) { 
        cityIndex = 0;
        rueck = false;
      }
    } else {
      cityIndex++;
      if(cityIndex >= numCities) { 
        cityIndex = numCities - 1; 
        rueck = true;
      }
    }
    Serial.println("Sensor wieder aktiv.");
  }

  // ENTSCHEIDUNG: Was schicken wir dem Zug?
  // Wenn wir warten, schicke "Hindernis" (true), damit der Zug steht.
  // Wenn wir nicht warten, schicke den echten Sensorstatus (oder false).
  if (isWaiting) {
    befehlAnZug = true; 
  } else if (isBlind) {
    befehlAnZug = false; // Ignoriere Sensor, schicke "Fahrt frei"
  } else {
    befehlAnZug = sensorStatus;
  }

  esp_now_send(broadcastAddress, (uint8_t *) &befehlAnZug, sizeof(befehlAnZug));
  delay(100); 
}

