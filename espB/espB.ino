#include <esp_now.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <HardwareSerial.h>

// Structure for receiving 4-element data from ESP-NOW
typedef struct struct_message {
    uint8_t table;
    uint8_t coffee;
    uint8_t tea;
    uint8_t biscuit;
} struct_message;

struct_message incomingData;

// UART2 for Vega Aries V3
HardwareSerial AriesSerial(2); 
const uint32_t UART_BAUD = 115200;
const int RX2_PIN = 16; // ESP32 RX2 connected to Vega TX
const int TX2_PIN = 17; // ESP32 TX2 connected to Vega RX

// Button Pins
const int BTN_3 = 18;
const int BTN_4 = 19;
const int BTN_5 = 4;
const int BTN_6 = 5;

// Target MAC Address for outgoing ESP-NOW status codes
uint8_t targetAddress[] = {0x88, 0x13, 0xBF, 0x0C, 0xA3, 0x9C};
esp_now_peer_info_t peerInfo;

// --- RECEIVE CALLBACK (ESP-NOW -> UART PAYLOAD) ---
void onDataRecv(const esp_now_recv_info_t *info, const uint8_t *data, int len) {
    if (len == sizeof(struct_message)) {
        memcpy(&incomingData, data, sizeof(incomingData));
        
        Serial.println("\n--- DATA RECEIVED ---");
        
        // Use the payload buffer concept to format the data
        char payload[48];
        snprintf(payload, sizeof(payload), "%u,%u,%u,%u\n", 
                 incomingData.table, 
                 incomingData.coffee, 
                 incomingData.tea, 
                 incomingData.biscuit);

        // Send via UART2 to Vega Aries
        AriesSerial.print(payload);
        
        // Debug output to PC
        Serial.print("Forwarded to Vega: ");
        Serial.print(payload);
    }
}

// --- SEND CALLBACK ---
void onDataSent(const wifi_tx_info_t *tx_info, esp_now_send_status_t status) {
    Serial.print("ESP-NOW Send Status: ");
    Serial.println(status == ESP_NOW_SEND_SUCCESS ? "Success" : "Fail");
}

void sendStatusCode(uint8_t code) {
    Serial.printf("Sending Status Code: %d\n", code);
    esp_err_t result = esp_now_send(targetAddress, &code, sizeof(code));
    if (result != ESP_OK) {
        Serial.println("Error sending ESP-NOW data");
    }
}

void setup() {
    // Debug Serial
    Serial.begin(UART_BAUD);
    
    // Initialize UART2 for Vega Aries
    AriesSerial.begin(UART_BAUD, SERIAL_8N1, RX2_PIN, TX2_PIN);


    // Setup Buttons
    pinMode(BTN_3, INPUT_PULLUP);
    pinMode(BTN_4, INPUT_PULLUP);
    pinMode(BTN_5, INPUT_PULLUP);
    pinMode(BTN_6, INPUT_PULLUP);

    // WiFi and ESP-NOW Setup
    WiFi.mode(WIFI_STA);
    WiFi.STA.begin(); 
    delay(500);
    
    // Lock to Channel 11
    esp_wifi_set_promiscuous(true);
    esp_wifi_set_channel(11, WIFI_SECOND_CHAN_NONE); 
    esp_wifi_set_promiscuous(false);

    if (esp_now_init() != ESP_OK) {
        Serial.println("Error initializing ESP-NOW");
        return;
    }

    esp_now_register_recv_cb(onDataRecv);
    esp_now_register_send_cb(onDataSent);

    // Peer Registration
    memcpy(peerInfo.peer_addr, targetAddress, 6);
    peerInfo.channel = 11; 
    peerInfo.encrypt = false;
    
    if (esp_now_add_peer(&peerInfo) != ESP_OK) {
        Serial.println("Failed to add peer");
        return;
    }

    Serial.println("System Ready.");
    Serial.println("Wiring: G16->Vega TX | G17->Vega RX | GND->GND");
}

void loop() {
    // Button Check logic remains the same
    if (digitalRead(BTN_3) == LOW) {
        delay(50);
        if (digitalRead(BTN_3) == LOW) {
            sendStatusCode(3);
            while (digitalRead(BTN_3) == LOW); 
        }
    }

    if (digitalRead(BTN_4) == LOW) {
        delay(50);
        if (digitalRead(BTN_4) == LOW) {
            sendStatusCode(4);
            while (digitalRead(BTN_4) == LOW);
        }
    }

    if (digitalRead(BTN_5) == LOW) {
        delay(50);
        if (digitalRead(BTN_5) == LOW) {
            sendStatusCode(5);
            while (digitalRead(BTN_5) == LOW);
        }
    }

    if (digitalRead(BTN_6) == LOW) {
        delay(50);
        if (digitalRead(BTN_6) == LOW) {
            sendStatusCode(6);
            while (digitalRead(BTN_6) == LOW);
        }
    }
}
