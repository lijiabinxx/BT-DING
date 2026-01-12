#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEServer.h>
#include <BLEBeacon.h>
#include <Preferences.h>

Preferences preferences;

// State variables
bool isConfigMode = false;
bool hasSavedData = false;

struct BeaconData {
    uint16_t major;
    uint16_t minor;
    char uuid[37];
} savedBeacon;

void setup() {
    Serial.begin(115200);
    delay(1000);
    
    preferences.begin("ble-cloner", false);
    hasSavedData = preferences.getBool("valid", false);
    
    if (hasSavedData) {
        loadBeaconData();
        startEmulation();
    } else {
        startConfigMode();
    }
}

void loop() {
    if (Serial.available() > 0) {
        String cmd = Serial.readStringUntil('\n');
        cmd.trim();
        if (cmd.length() > 0) {
            handleCommand(cmd);
        }
    }
}

void loadBeaconData() {
    savedBeacon.major = preferences.getUShort("major", 0);
    savedBeacon.minor = preferences.getUShort("minor", 0);
    String uuidStr = preferences.getString("uuid", "");
    strcpy(savedBeacon.uuid, uuidStr.c_str());
}

void startEmulation() {
    Serial.println("SYSTEM:MODE_EMULATION");
    BLEDevice::init("AetherLink");
    
    BLEBeacon oBeacon = BLEBeacon();
    oBeacon.setManufacturerId(0x4C00); 
    oBeacon.setProximityUUID(BLEUUID(savedBeacon.uuid));
    oBeacon.setMajor(savedBeacon.major);
    oBeacon.setMinor(savedBeacon.minor);
    
    BLEAdvertising *pAdvertising = BLEDevice::getAdvertising();
    BLEAdvertisementData oAdvertisementData = BLEAdvertisementData();
    oAdvertisementData.setFlags(0x06); 
    oAdvertisementData.setManufacturerData(oBeacon.getData());
    
    pAdvertising->setAdvertisementData(oAdvertisementData);
    BLEAdvertisementData oScanResponseData = BLEAdvertisementData();
    pAdvertising->setScanResponseData(oScanResponseData); 
    
    pAdvertising->start();
    Serial.println("SYSTEM:EMULATING_START");
}

void startConfigMode() {
    Serial.println("SYSTEM:MODE_CONFIG");
    isConfigMode = true;
    BLEDevice::init(""); // No name to stay hidden
}

class MyAdvertisedDeviceCallbacks: public BLEAdvertisedDeviceCallbacks {
    void onResult(BLEAdvertisedDevice advertisedDevice) {
        String name = advertisedDevice.getName().c_str();
        String mData = "";
        
        if (advertisedDevice.haveManufacturerData()) {
            std::string md = advertisedDevice.getManufacturerData();
            for (int i = 0; i < md.length(); i++) {
                char buf[3];
                sprintf(buf, "%02X", (unsigned char)md[i]);
                mData += buf;
            }
            // Auto-detect Apple iBeacon
            if (name == "" && mData.startsWith("4C000215")) {
                name = "[iBeacon] Apple";
            }
        }

        if (name == "") name = "Unknown Device";

        Serial.print("DEVICE:");
        Serial.print(advertisedDevice.getAddress().toString().c_str());
        Serial.print("|");
        Serial.print(advertisedDevice.getRSSI());
        Serial.print("|");
        Serial.print(name);
        Serial.print("|");
        Serial.println(mData);
    }
};

void runScan(int duration) {
    Serial.println("SYSTEM:SCAN_START");
    BLEScan* pBLEScan = BLEDevice::getScan();
    pBLEScan->setAdvertisedDeviceCallbacks(new MyAdvertisedDeviceCallbacks());
    pBLEScan->setActiveScan(true); 
    pBLEScan->setInterval(100);
    pBLEScan->setWindow(99);
    pBLEScan->start(duration, false);
    Serial.println("SYSTEM:SCAN_END");
}

void handleCommand(String cmd) {
    if (cmd.startsWith("SCAN:")) {
        runScan(cmd.substring(5).toInt());
    } else if (cmd.startsWith("SAVE:")) {
        // Expected format: SAVE:UUID|MAJOR|MINOR
        int firstPipe = cmd.indexOf('|');
        int secondPipe = cmd.indexOf('|', firstPipe + 1);
        
        if (firstPipe != -1 && secondPipe != -1) {
            String uuid = cmd.substring(5, firstPipe);
            uint16_t major = cmd.substring(firstPipe + 1, secondPipe).toInt();
            uint16_t minor = cmd.substring(secondPipe + 1).toInt();
            
            preferences.putString("uuid", uuid);
            preferences.putUShort("major", major);
            preferences.putUShort("minor", minor);
            preferences.putBool("valid", true);
            
            Serial.println("SYSTEM:SAVE_SUCCESS");
            delay(1000);
            ESP.restart();
        }
    } else if (cmd == "RESET") {
        preferences.clear();
        Serial.println("SYSTEM:RESET_DONE");
        delay(500);
        ESP.restart();
    }
}
