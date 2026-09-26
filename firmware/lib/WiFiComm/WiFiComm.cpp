#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiComm.h>

// WiFi credentials
const char* WIFI_SSID = "Nafee";
const char* WIFI_PASSWORD = "Nafee2020";

WiFiServer server(5000);
WiFiClient client;
const char* serverUrl = "https://fall-detector-backend.onrender.com";


void WiFiConnect(){
    // -------------------------
  // WiFi
  // -------------------------
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  Serial.print("Connecting to WiFi");

  while (WiFi.status() != WL_CONNECTED) {
      delay(500);
      Serial.print(".");
  }

  Serial.println();
  Serial.println("WiFi connected!");

  //Serial.print("ESP32 IP address: ");
  //Serial.println(WiFi.localIP());
}
void WiFiDisconnect() {
    /*if (WiFi.status() == WL_CONNECTED) {
        WiFi.disconnect();
        Serial.println("WiFi disconnected.");
    } else {
        Serial.println("WiFi is not connected.");
    }*/
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
}

void TCPServerStart(){
  // -------------------------
  // TCP server
  // -------------------------
  server.begin();

  Serial.println("TCP server started.");
}

void TCPCheckClient(){
    if (!client || !client.connected()) {

      WiFiClient newClient = server.accept();

      if (newClient) {
          client = newClient;

          Serial.println("Python client connected!");

          // Optional header
          client.println("timestamp,ax,ay,az,gx,gy,gz");
      }
  }
}

void TCPSendRecordingStatus(volatile uint8_t* buttonPressed){
    if (client && client.connected() && ((*buttonPressed & 2u) == 0u)) {
        client.printf((*buttonPressed & 1u) ? "Recording\n" : "Idle\n");
        *buttonPressed |= 2u; // Mark that the message has been sent
    }
}

void TCPSendSensorData(unsigned long currentTime,float* filteredAccel,float* filteredGyro){
    if (client && client.connected()) {

        client.printf(
            "%lu,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f\n",
            currentTime,
            filteredAccel[0],
            filteredAccel[1],
            filteredAccel[2],
            filteredGyro[0],
            filteredGyro[1],
            filteredGyro[2]
        );
        
    }
}


void sendFallDetected() {
    #ifndef DEBUG
        WiFiConnect();
    #endif

    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("WiFi not connected");
        return;
    }

    HTTPClient http;

    http.begin(String(serverUrl) + "/fall");

    int httpCode = http.POST("");

    if (httpCode > 0) {
        Serial.print("HTTP response: ");
        Serial.println(httpCode);

        String response = http.getString();
        Serial.println(response);
    } else {
        Serial.print("HTTP request failed: ");
        Serial.println(http.errorToString(httpCode));
    }

    http.end();

    #ifndef DEBUG
        WiFiDisconnect();
    #endif
}