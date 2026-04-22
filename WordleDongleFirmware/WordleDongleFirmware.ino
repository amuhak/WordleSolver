#include <Arduino.h>
#include <NimBLEDevice.h>
#include "USB.h"
#include "USBHIDKeyboard.h"

// Made by Arshad Mamarathar and Amulya Jain
// We use the libraries above

/* 
  WordleDongle Firmware

  This is currently running on an Adafruit QT Py ESP32-S3 (4MB PSRAM).
  You can paste the code as an Arduino IDE sketch and use the settings below.


  HID & BLE Configuration on Arduino IDE (Tools Menu)
  | Setting                       | Value                                         |
  | :---------------------------- | :-------------------------------------------- |
  | Board                         | Adafruit QT Py ESP32-S3 (4M Flash 2M PSRAM)   |
  | USB CDC On Boot               | Enabled                                       |
  | USB Mode                      | USB-OTG (TinyUSB)                             |
  | USB Stack                     | TinyUSB                                       |
  | Upload Mode                   | USB-OTG CDC (TinyUSB)                         |
  | PSRAM                         | QSPI PSRAM                                    |
  | Partition Scheme              | TinyUF2 4MB No OTA (2.7MB APP/960KB FATFS)    |
  | USB DFU On Boot               | Disabled                                      |
  | Erase All Flash Before Upload | Enabled (if port is missing)                  |

  Then check if this works in your terminal: (or the relevant equivalent in Windows Device Manager)
  arshad@fedora:~$ lsusb -d 239a:8143 -v | grep Human
      bInterfaceClass         3 Human Interface Device
*/

// Initialize USB Keyboard
USBHIDKeyboard Keyboard;

// BLE Server and Characteristic pointers
NimBLEServer* pServer;
NimBLECharacteristic* pKeyCharacteristic;

bool isPaired = false;

/** * Callback class to handle incoming BLE data
 */
class MyServerCallbacks : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer* pServer, NimBLEConnInfo& connInfo) override {
    Serial.println("Client connected");
    isPaired = true;

  };

  void onDisconnect(NimBLEServer* pServer, NimBLEConnInfo& connInfo, int reason) override {
    Serial.println("Client disconnected. Restarting advertising...");
    isPaired = false;
    
    // This is the critical line:
    NimBLEDevice::startAdvertising();
  }
};

class WordleDongleServiceCallbacks : public NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic* pCharacteristic, NimBLEConnInfo& connInfo) override {
    std::string value = pCharacteristic->getValue();

    if (value.length() > 0) {
      Serial.printf("BLE Received: %s\n", value.c_str());

      // Iterate through the received string and type each character via USB
      for (int i = 0; i < value.length(); i++) {
        Keyboard.write(value[i]);
      }
    }
  }
};

void setup() {
  Serial.begin(115200);

  delay(3000);

  // 1. Initialize USB HID
  Keyboard.begin();
  USB.begin();

  // 2. Initialize NimBLE
  NimBLEDevice::init("WordleDongle");
  // Print BLE MAC for debugging
  NimBLEAddress macAddress = NimBLEDevice::getAddress();
  Serial.print("BLE MAC Address: ");
  Serial.println(macAddress.toString().c_str());
  // MAX Output Power
  NimBLEDevice::setPower(9);

  // 3. Create BLE Server
  pServer = NimBLEDevice::createServer();
  pServer->setCallbacks(new MyServerCallbacks());

  // 4. Create Service (UUID: "ABCD")
  NimBLEService* pService = pServer->createService("ABCD");

  // 5. Create Characteristic (UUID: "1234")
  // We give it WRITE properties so the phone can send keys to it
  pKeyCharacteristic = pService->createCharacteristic(
    "1234",
    NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR);

  // 6. Assign the callback to handle the typing logic
  pKeyCharacteristic->setCallbacks(new WordleDongleServiceCallbacks());

  // 7. Start the service and advertising
  pService->start();

  NimBLEAdvertising* pAdvertising = NimBLEDevice::getAdvertising();
  pAdvertising->addServiceUUID(pService->getUUID());
  pAdvertising->start();

  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, HIGH);
  
  Serial.println("Bridge Ready. Connect via BLE and write to Char 1234.");
}

void loop() {
  // Nothing needed here; the work happens in the onWrite callback
  delay(1);

  // Making the LED blink when unpaired
  static uint32_t lastBlinkTime = 0;
  static bool ledState = HIGH;
  uint32_t currentMillis = millis();

  if (isPaired) {
    // Solid ON when connected
    digitalWrite(LED_BUILTIN, HIGH);
  } else {
    // Blink every second when advertising
    if (currentMillis - lastBlinkTime > 1000) {
      ledState = !ledState;
      lastBlinkTime = currentMillis;
      digitalWrite(LED_BUILTIN, ledState);
    }
  }
}
