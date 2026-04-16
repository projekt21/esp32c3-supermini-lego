#include <esp_now.h>
#include <WiFi.h>

// Pins für MX1508 Motortreiber
const int IN1 = 0;
const int IN2 = 1;

// PWM Einstellungen (jetzt direkt beim Attach)
const int freq = 1000;     // 5 kHz
const int resolution = 8;  // 8-Bit (0-255)

bool isWaiting = false;      // Status: Wartet der Zug gerade?
unsigned long stopTime = 0;  // Wann wurde der Stopp ausgelöst?
const int waitDuration = 5000; // 5 Sekunden Wartezeit

// MAC-Adresse deines Senders (Obstacle-ESP)
uint8_t senderMac[] = {0x3C, 0xDC, 0x75, 0xB2, 0x1E, 0xFC}; // Beispiel-Adresse


//bool isBlind = false; // Neu: Ignoriert den Sensor kurzzeitig

void motorStop() {
  //digitalWrite(IN1, LOW);
  //digitalWrite(IN2, LOW);
  ledcWrite(IN1, 0); 
  ledcWrite(IN2, 0);
}

void motorForward() {
  //digitalWrite(IN1, HIGH);
  //digitalWrite(IN2, LOW);
  ledcWrite(IN1, 200);
  ledcWrite(IN2, 0);
}

// Callback wenn Daten vom KY-032 Sender kommen
void onDataRecv(const esp_now_recv_info_t *info, const uint8_t *data, int len) {
  // PRÜFUNG: Kommt das Signal von meinem Sender?
  if (memcmp(info->src_addr, senderMac, 6) == 0) {
    bool obstacle;
    memcpy(&obstacle, data, sizeof(obstacle));
    
    // NUR stoppen, wenn ein Hindernis da ist UND wir nicht gerade warten ODER blind sind
    //if (obstacle && !isWaiting && !isBlind) {
    if (obstacle && !isWaiting) {  
      Serial.println("Halt! Hindernis erkannt. Stoppe für 5 Sekunden...");
      motorStop();
      isWaiting = true;
      stopTime = millis();
    }
  } else {
    // Optional: Nachricht von fremdem ESP ignorieren
    // Serial.println("Fremdes ESP-NOW Signal ignoriert.");
    // Serial.printf("Empfangen von: %02X:%02X:%02X:%02X:%02X:%02X\n", 
    //           info->src_addr[0], info->src_addr[1], info->src_addr[2], 
    //           info->src_addr[3], info->src_addr[4], info->src_addr[5]);
  }
}
void setup() {
  Serial.begin(115200);
  //pinMode(IN1, OUTPUT);
  //pinMode(IN2, OUTPUT);
  // Neue Syntax für ESP32 Core 3.0+
  // ledcAttach(pin, frequenz, auflösung)
  ledcAttach(IN1, freq, resolution);
  ledcAttach(IN2, freq, resolution);


  motorForward(); // Start: Zug fährt los
  
  WiFi.mode(WIFI_STA);
  if (esp_now_init() == ESP_OK) {
    esp_now_register_recv_cb(onDataRecv);
  }
}

void loop() {
// Wenn die 5 Sekunden Warten um sind
  if (isWaiting && (millis() - stopTime > waitDuration)) {
    Serial.println("Wartezeit vorbei. Fahre los...");
    
    isWaiting = false; // Wartemodus beenden
    //isBlind = true;    // Sensor-Ignorieren aktivieren
    
    motorForward();    // Zug fährt los
    
    // delay(3000);       // 3 Sekunden fahren, ohne auf den Sensor zu hören
    
    //isBlind = false;   // Sensor wieder scharf schalten
    // Serial.println("Sensor ist wieder aktiv.");
  }
}
