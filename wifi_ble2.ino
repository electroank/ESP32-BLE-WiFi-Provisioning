#include "WiFi.h"
#include "SPIFFS.h"
#include "BLEDevice.h"
#include "BLEServer.h"
#include "BLEUtils.h"
#include "BLE2902.h"


#define RESET_BUTTON_PIN 4   
#define STATUS_LED_PIN 2      

// BLE UUIDs
#define SERVICE_UUID        "1234"
#define CHARACTERISTIC_UUID "5678"

// Global variables
BLEServer* pServer = nullptr;
BLECharacteristic* pCharacteristic = nullptr;
bool credentialsReceived = false;
String receivedSSID = "";
String receivedPassword = "";
String bleBuffer = ""; // Buffer to accumulate BLE data
unsigned long lastWriteTime = 0; // Track time of last write
const unsigned long WRITE_TIMEOUT = 5000; // 5 seconds timeout for incomplete data

// State management
uint8_t currentState = 0; // 0=init, 1=connecting, 2=connected, 3=ble_config
unsigned long stateTime = 0;
unsigned long btnStart = 0;
bool btnPressed = false;

// Simple string parser
bool parseCredentials(String data, String& ssid, String& password) {
  int delimiterIndex = data.indexOf("~~");
  
  if (delimiterIndex > 0) {
    ssid = data.substring(0, delimiterIndex);
    password = data.substring(delimiterIndex + 2); // Skip the '~~' (2 characters)
    ssid.trim();
    password.trim();
    
    // Validate that both SSID and password are non-empty
    if (ssid.length() > 0 && password.length() > 0) {
      return true;
    }
  }
  return false;
}

// BLE Callbacks
class ServerCallbacks : public BLEServerCallbacks {
  void onConnect(BLEServer* pServer) {
    Serial.println("Connected");
    bleBuffer = ""; // Clear buffer on new connection
  }
  void onDisconnect(BLEServer* pServer) {
    Serial.println("Disconnected");
    pServer->startAdvertising();
    bleBuffer = ""; // Clear buffer on disconnect
  }
};

class CharCallbacks : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic* pCharacteristic) {
    String data = pCharacteristic->getValue();
    
    if (data.length() > 0) {
      Serial.println("RX: " + data);
      bleBuffer += data; // Append to buffer
      lastWriteTime = millis(); // Update last write time
      
      // Try to parse the buffered data
      if (bleBuffer.indexOf("~~") > 0) {
        if (parseCredentials(bleBuffer, receivedSSID, receivedPassword)) {
          credentialsReceived = true;
          Serial.println("SSID: " + receivedSSID);
          Serial.println("Password: " + receivedPassword);
          pCharacteristic->setValue("OK");
          pCharacteristic->notify();
          bleBuffer = ""; // Clear buffer after successful parsing
        } else {
          pCharacteristic->setValue("ERR");
          pCharacteristic->notify();
          bleBuffer = ""; // Clear buffer on error
        }
      }
    }
  }
};

void setup() {
  Serial.begin(115200);
  Serial.println("ESP32 WiFi Config");
  
  pinMode(RESET_BUTTON_PIN, INPUT_PULLUP);
  pinMode(STATUS_LED_PIN, OUTPUT);
  
  if (!SPIFFS.begin(true)) {
    Serial.println("SPIFFS fail");
    return;
  }
  
  String ssid, pass;
  if (loadCredentials(ssid, pass)) {
    Serial.println("Found creds");
    currentState = 1; // connecting
    WiFi.begin(ssid.c_str(), pass.c_str());
  } else {
    Serial.println("No creds");
    currentState = 3; // ble config
    startBLE();
  }
  stateTime = millis();
}

void loop() {
  handleButton();
  updateLED();
  
  // Check for BLE write timeout
  if (currentState == 3 && bleBuffer.length() > 0 && millis() - lastWriteTime > WRITE_TIMEOUT) {
    Serial.println("BLE write timeout, clearing buffer");
    bleBuffer = "";
    if (pCharacteristic) {
      pCharacteristic->setValue("ERR");
      pCharacteristic->notify();
    }
  }
  
  switch (currentState) {
    case 1: // connecting
      if (WiFi.status() == WL_CONNECTED) {
        Serial.println("Connected: " + WiFi.localIP().toString());
        currentState = 2; // connected
      } else if (millis() - stateTime > 15000) {
        Serial.println("Timeout");
        currentState = 3; // ble config
        startBLE();
      }
      break;
      
    case 2: // connected
      if (WiFi.status() != WL_CONNECTED) {
        Serial.println("Lost connection");
        String ssid, pass;
        if (loadCredentials(ssid, pass)) {
          currentState = 1; // connecting
          WiFi.begin(ssid.c_str(), pass.c_str());
          stateTime = millis();
        } else {
          currentState = 3; // ble config
          startBLE();
        }
      }
      break;
      
    case 3: // ble config
      if (credentialsReceived) {
        Serial.println("Saving creds");
        saveCredentials(receivedSSID, receivedPassword);
        stopBLE();
        
        currentState = 1; // connecting
        WiFi.begin(receivedSSID.c_str(), receivedPassword.c_str());
        stateTime = millis();
        
        credentialsReceived = false;
        receivedSSID = "";
        receivedPassword = "";
      }
      break;
  }
  
  delay(50);
}

bool loadCredentials(String& ssid, String& password) {
  if (!SPIFFS.exists("/w.txt")) return false;
  
  File f = SPIFFS.open("/w.txt", "r");
  if (!f) return false;
  
  ssid = f.readStringUntil('\n');
  password = f.readStringUntil('\n');
  f.close();
  
  ssid.trim();
  password.trim();
  
  return (ssid.length() > 0);
}

void saveCredentials(const String& ssid, const String& password) {
  File f = SPIFFS.open("/w.txt", "w");
  if (f) {
    f.println(ssid);
    f.println(password);
    f.close();
    Serial.println("Saved");
  }
}

void startBLE() {
  Serial.println("Start BLE");
  
  BLEDevice::init("ESP32-WiFi");
  BLEDevice::setMTU(128); // Request larger MTU to reduce packet splitting
  pServer = BLEDevice::createServer();
  pServer->setCallbacks(new ServerCallbacks());
  
  BLEService *pService = pServer->createService(SERVICE_UUID);
  
  pCharacteristic = pService->createCharacteristic(
    CHARACTERISTIC_UUID,
    BLECharacteristic::PROPERTY_READ |
    BLECharacteristic::PROPERTY_WRITE |
    BLECharacteristic::PROPERTY_NOTIFY
  );
  
  pCharacteristic->setCallbacks(new CharCallbacks());
  pCharacteristic->addDescriptor(new BLE2902());
  
  pService->start();
  BLEDevice::getAdvertising()->addServiceUUID(SERVICE_UUID);
  BLEDevice::getAdvertising()->start();
}

void stopBLE() {
  if (pServer) {
    BLEDevice::getAdvertising()->stop();
    BLEDevice::deinit(false);
    pServer = nullptr;
    pCharacteristic = nullptr;
  }
}

void handleButton() {
  bool btn = !digitalRead(RESET_BUTTON_PIN);
  
  if (btn && !btnPressed) {
    btnPressed = true;
    btnStart = millis();
  } else if (!btn && btnPressed) {
    btnPressed = false;
    if (millis() - btnStart >= 5000) {
      Serial.println("Reset to BLE");
      WiFi.disconnect();
      if (currentState != 3) {
        currentState = 3;
        startBLE();
        stateTime = millis();
      }
    }
  }
}

void updateLED() {
  static unsigned long lastBlink = 0;
  static bool ledOn = false;
  
  unsigned long interval;
  switch (currentState) {
    case 0: digitalWrite(STATUS_LED_PIN, HIGH); return;
    case 1: interval = 200; break;  // fast blink - connecting
    case 2: digitalWrite(STATUS_LED_PIN, HIGH); return; // solid - connected
    case 3: interval = 1000; break; // slow blink - ble config
    default: interval = 100; break; // very fast - error
  }
  
  if (millis() - lastBlink > interval) {
    ledOn = !ledOn;
    digitalWrite(STATUS_LED_PIN, ledOn);
    lastBlink = millis();
  }
}