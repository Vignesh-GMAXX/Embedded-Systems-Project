#include <WiFi.h>
#include <AsyncUDP.h>
#include <esp_now.h>


#ifndef ESP_ARDUINO_VERSION_MAJOR
#define ESP_ARDUINO_VERSION_MAJOR 2
#endif


/* --- Configuration --- */
const char *ssid = "YOUR_WIFI_SSID";          // <-- set before uploading
const char *password = "YOUR_WIFI_PASSWORD";  // <-- set before uploading


const int BUTTON_1 = 18;
const int BUTTON_2 = 19;


uint8_t lastButtonPressed = 0;
uint8_t targetAddress[] = {0x88, 0x13, 0xBF, 0x0D, 0x69, 0x80};


AsyncUDP udp;
esp_now_peer_info_t peerInfo;


typedef struct struct_message {
    uint8_t table;
    uint8_t coffee;
    uint8_t tea;
    uint8_t biscuit;
} struct_message;


struct_message r1 = {1, 0, 0, 0};
struct_message r2 = {2, 0, 0, 0};


void debugPrintFrame(uint8_t* frame) {
    Serial.print("[IP: ");
    Serial.print(WiFi.localIP());
    Serial.print("] TX to STM32: ");
    for(int i=0; i<6; i++) {
        Serial.printf("0x%02X ", frame[i]);
    }
    Serial.println();
}


void sendToSTM32(struct_message data) {
    // 5th element in uartFrame (index 5) is lastButtonPressed
    uint8_t uartFrame[6] = {0xFF, data.table, data.coffee, data.tea, data.biscuit, lastButtonPressed};
    Serial2.write(uartFrame, 6);
    debugPrintFrame(uartFrame);
}


void sendEspNow(struct_message data) {
    esp_err_t result = esp_now_send(targetAddress, (uint8_t *) &data, sizeof(data));
    if (result == ESP_OK) {
        Serial.printf("ESP-NOW: Sent update for Table %d\n", data.table);
    } else {
        Serial.println("ESP-NOW: Send Failed");
    }
}


// --- NEW RECEIVE CALLBACK FEATURE ---
void handleStatusRx(const uint8_t *srcAddr, const uint8_t *data, int len) {
    Serial.print("[ESP-NOW RX] Data Received. Length: ");
    Serial.println(len);


    if (len == 1) {
        uint8_t receivedValue = data[0];
       
        // Convert ASCII to integer if sender sends characters like '4'
        if (receivedValue >= '0' && receivedValue <= '9') {
            receivedValue = (uint8_t)(receivedValue - '0');
        }


        // Based on your requirement: Update 5th element (lastButtonPressed)
        lastButtonPressed = receivedValue;
       
        Serial.printf("[ESP-NOW RX] Set 5th element to: %u\n", lastButtonPressed);
       
        // Send updated frame to STM32 (using Table 1 as current context)
        sendToSTM32(r1);
    }
}


// Wrapper for different ESP32 Board Manager versions
#if ESP_ARDUINO_VERSION_MAJOR >= 3
void onDataRecv(const esp_now_recv_info_t *info, const uint8_t *data, int len) {
    handleStatusRx(info->src_addr, data, len);
}
#else
void onDataRecv(const uint8_t *mac, const uint8_t *data, int len) {
    handleStatusRx(mac, data, len);
}
#endif


void setup() {
    Serial.begin(115200);
    Serial2.begin(115200, SERIAL_8N1, 16, 17);


    pinMode(BUTTON_1, INPUT_PULLUP);
    pinMode(BUTTON_2, INPUT_PULLUP);


    Serial.printf("\nConnecting to %s...", ssid);
    WiFi.begin(ssid, password);
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial.print(".");
    }
   
    Serial.println("\n[WIFI CONNECTED]");
    Serial.printf("Channel: %d\n", WiFi.channel());


    if (esp_now_init() != ESP_OK) return;


    // Register Receive Callback
    esp_now_register_recv_cb(onDataRecv);


    memcpy(peerInfo.peer_addr, targetAddress, 6);
    peerInfo.channel = 0;
    peerInfo.encrypt = false;
    esp_now_add_peer(&peerInfo);


    if (udp.listen(1234)) {
        udp.onPacket([](AsyncUDPPacket packet) {
            if (packet.length() >= 4) {
                uint8_t* incoming = packet.data();
                uint8_t tableNum = incoming[0];
                if (tableNum == 1) {
                    bool isIdentical = (incoming[1] == r1.coffee && incoming[2] == r1.tea && incoming[3] == r1.biscuit);
                    if (!isIdentical) {
                        lastButtonPressed = 0;
                        r1 = {incoming[0], incoming[1], incoming[2], incoming[3]};
                    }
                    sendToSTM32(r1);
                }
                else if (tableNum == 2) {
                    bool isIdentical = (incoming[1] == r2.coffee && incoming[2] == r2.tea && incoming[3] == r2.biscuit);
                    if (!isIdentical) {
                        lastButtonPressed = 0;
                        r2 = {incoming[0], incoming[1], incoming[2], incoming[3]};
                    }
                    sendToSTM32(r2);
                }
            }
        });
    }
}


void loop() {
    static unsigned long lastCheck = 0;
    if (millis() - lastCheck > 5000) {
        lastCheck = millis();
        if (WiFi.status() == WL_CONNECTED) {
            Serial.printf("[SYSTEM] IP: %s | CHANNEL: %d\n", WiFi.localIP().toString().c_str(), WiFi.channel());
        }
    }


    if (digitalRead(BUTTON_1) == LOW) {
        delay(50);
        if (digitalRead(BUTTON_1) == LOW) {
            lastButtonPressed = 1;
            sendEspNow(r1);
            sendToSTM32(r1);
            while(digitalRead(BUTTON_1) == LOW);
        }
    }


    if (digitalRead(BUTTON_2) == LOW) {
        delay(50);
        if (digitalRead(BUTTON_2) == LOW) {
            lastButtonPressed = 2;
            sendEspNow(r2);
            sendToSTM32(r2);
            while(digitalRead(BUTTON_2) == LOW);
        }
    }
}
