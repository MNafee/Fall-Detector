#include <Arduino.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <Wire.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <EEPROM.h>

bool detectFall(float accelMag, float gyroMag);
void sendFallDetected();

#define LED_PIN 15
#define BUTTON_PIN 39
unsigned long blinkTime = 0;
bool ledState = false;
const unsigned long LED_BLINK_INTERVAL = 2000;

// WiFi credentials
const char* WIFI_SSID = "REDACTED_SSID";
const char* WIFI_PASSWORD = "REDACTED_PASSWORD";

WiFiServer server(5000);
WiFiClient client;
const char* serverUrl = "https://fall-detector-backend.onrender.com";


// IMU
Adafruit_MPU6050 mpu;
float accelBias[3] = {0, 0, 0};
float gyroBias[3] = {0, 0, 0};
int count;
float filteredAccel[3] = {0, 0, 0};
float filteredGyro[3] = {0, 0, 0};
float alpha = 0.08;

struct CalibrationData {
    uint32_t magic;
    float accelBias[3];
    float gyroBias[3];
    uint32_t checksum;
};

const uint32_t CALIBRATION_MAGIC = 0xCA1BCA1B;
const int EEPROM_SIZE = sizeof(CalibrationData);



// Sampling rate
const unsigned long SAMPLE_INTERVAL_MS = 10;  // 100 Hz
unsigned long lastSampleTime = 0;
unsigned long startTime = 0;


enum FallState {
    FALL_STATE_NORMAL = 0,
    FALL_STATE_FALLING = 1
};

FallState fallState = FALL_STATE_NORMAL;
unsigned long fallingTime = 0;

const float FALLING_THRESHOLD = 4.8;
const float IMPACT_THRESHOLD = 9;
const unsigned long MAX_FALL_TIME = 2000; // 1 second

uint32_t calculateCalibrationChecksum(const CalibrationData &data) {
    const uint8_t *bytes = reinterpret_cast<const uint8_t *>(&data);
    uint32_t checksum = 0x811C9DC5;

    for (size_t i = 0; i < sizeof(CalibrationData) - sizeof(data.checksum); ++i) {
        checksum ^= bytes[i];
        checksum *= 16777619UL;
    }

    return checksum;
}

bool loadCalibrationFromEEPROM() {
    CalibrationData calibrationData;
    EEPROM.get(0, calibrationData);

    if (calibrationData.magic != CALIBRATION_MAGIC) {
        return false;
    }

    if (calibrationData.checksum != calculateCalibrationChecksum(calibrationData)) {
        return false;
    }

    for (int i = 0; i < 3; i++) {
        accelBias[i] = calibrationData.accelBias[i];
        gyroBias[i] = calibrationData.gyroBias[i];
    }

    return true;
}

void saveCalibrationToEEPROM() {
    CalibrationData calibrationData;
    calibrationData.magic = CALIBRATION_MAGIC;

    for (int i = 0; i < 3; i++) {
        calibrationData.accelBias[i] = accelBias[i];
        calibrationData.gyroBias[i] = gyroBias[i];
    }

    calibrationData.checksum = calculateCalibrationChecksum(calibrationData);

    EEPROM.put(0, calibrationData);
    EEPROM.commit();
}


char buttonPressed = 0; // using 2bits, one for state, and one to indicate if the message was sent
unsigned long lastButtonPressTime = 0;
void IRAM_ATTR buttonISR() {
    if (millis() - lastButtonPressTime < 300) return; // Debounce for 300ms
    Serial.println("Button pressed!");
    buttonPressed = (buttonPressed&1) ? 0 : 1; // Toggle button state
    lastButtonPressTime = millis();
}

void setup(void) {
  Serial.begin(115200);
  Wire.begin(21,16); // SDA, SCL
 

  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, HIGH); 

  unsigned long Serial_wait_time = millis();
  while (!Serial && millis() - Serial_wait_time < 2000) {
    delay(10); // will pause Zero, Leonardo, etc until serial console opens
  }



  pinMode(BUTTON_PIN, INPUT);
  attachInterrupt(
        digitalPinToInterrupt(BUTTON_PIN),
        buttonISR,
        RISING
  );

    if (!EEPROM.begin(EEPROM_SIZE)) {
        Serial.println("Failed to initialize EEPROM");
        while (1) {
            delay(10);
        }
    }


  Serial.println("Adafruit MPU6050 test!");

  // Try to initialize!
  if (!mpu.begin()) {
    Serial.println("Failed to find MPU6050 chip");
    while (1) {
      delay(10);
    }
  }
  Serial.println("MPU6050 Found!");

  //setupt motion detection
  mpu.setHighPassFilter(MPU6050_HIGHPASS_0_63_HZ);
  mpu.setMotionDetectionThreshold(1);
  mpu.setMotionDetectionDuration(20);
  mpu.setInterruptPinLatch(true);	// Keep it latched.  Will turn off when reinitialized.
  mpu.setInterruptPinPolarity(true);
  mpu.setMotionInterrupt(true);

  Serial.println("");
  delay(100);


  // -------------------------
  // WiFi
  // -------------------------
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  Serial.print("Connecting to WiFi");

  while (WiFi.status() != WL_CONNECTED) {
      delay(500);
      Serial.print(".");
  }

  Serial.println();
  Serial.println("WiFi connected!");

  Serial.print("ESP32 IP address: ");
  Serial.println(WiFi.localIP());

  // -------------------------
  // TCP server
  // -------------------------
  server.begin();

  Serial.println("TCP server started.");

    if (loadCalibrationFromEEPROM()) {
        Serial.println("Loaded calibration from EEPROM.");
    } else {
        Serial.println("No valid calibration in EEPROM. Calibrating...");

        count = 0;

        // gettings offsets 
        uint32_t time = millis(); 
        while(millis() - time < 5000) {
            sensors_event_t a, g, temp;
            mpu.getEvent(&a, &g, &temp);
            accelBias[0] += a.acceleration.x;
            accelBias[1] += a.acceleration.y;
            accelBias[2] += (a.acceleration.z) - 9.81; // Subtract gravity
            gyroBias[0] += g.gyro.x;
            gyroBias[1] += g.gyro.y;
            gyroBias[2] += g.gyro.z;
            count++;
            delay(10);
        }

        accelBias[0] = accelBias[0] / count;
        accelBias[1] = accelBias[1] / count;
        accelBias[2] = accelBias[2] / count;
        gyroBias[0] = gyroBias[0] / count;
        gyroBias[1] = gyroBias[1] / count;
        gyroBias[2] = gyroBias[2] / count;

        saveCalibrationToEEPROM();
        Serial.println("Calibration saved to EEPROM.");
    }
  // accelBias[0] = 0;
  // accelBias[1] = 0;
  // accelBias[2] = 0;
  // gyroBias[0] = 0;
  // gyroBias[1] = 0;
  // gyroBias[2] = 0;


  filteredAccel[0] = accelBias[0];
  filteredAccel[1] = accelBias[1];
  filteredAccel[2] = accelBias[2];
  filteredGyro[0] = gyroBias[0];
  filteredGyro[1] = gyroBias[1];
  filteredGyro[2] = gyroBias[2];



    //mpu.setDLPFMode();
    digitalWrite(LED_PIN, LOW); 
    startTime = millis();
}

void loop() {

  // =========================
  // Check for new TCP client
  // =========================
  if (!client || !client.connected()) {

      WiFiClient newClient = server.accept();

      if (newClient) {
          client = newClient;

          Serial.println("Python client connected!");

          // Optional header
          client.println("timestamp,ax,ay,az,gx,gy,gz");
      }
  }

  if (client && client.connected() && (buttonPressed & 2) == 0) {
        client.printf(
            (buttonPressed&1 ? "Recording\n" : "Idle\n")
        );
        buttonPressed |= 2; // Mark that the message has been sent
        
    }

  unsigned long currentTime = millis();

  if (currentTime - lastSampleTime >= SAMPLE_INTERVAL_MS) {
    lastSampleTime = currentTime;
    sensors_event_t a, g, temp;
    mpu.getEvent(&a, &g, &temp);

    filteredAccel[0] = round( (alpha*(a.acceleration.x - accelBias[0]) + (1-alpha)*filteredAccel[0]) * 10.0 ) / 10.0;
    filteredAccel[1] = round( (alpha*(a.acceleration.y - accelBias[1]) + (1-alpha)*filteredAccel[1]) * 10.0 ) / 10.0;
    filteredAccel[2] = round( (alpha*(a.acceleration.z - accelBias[2]) + (1-alpha)*filteredAccel[2]) * 10.0 ) / 10.0;

    filteredGyro[0] = round( (alpha*(g.gyro.x - gyroBias[0]) + (1-alpha)*filteredGyro[0]) * 10.0 ) / 10.0;
    filteredGyro[1] = round( (alpha*(g.gyro.y - gyroBias[1]) + (1-alpha)*filteredGyro[1]) * 10.0 ) / 10.0;
    filteredGyro[2] = round( (alpha*(g.gyro.z - gyroBias[2]) + (1-alpha)*filteredGyro[2]) * 10.0 ) / 10.0;


    // -------------------------
        // Send data
        // -------------------------
        if (client && client.connected()) {

            client.printf(
                "%lu,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f\n",
                currentTime,
                filteredAccel[0],
                filteredAccel[1],
                filteredAccel[2],
                filteredGyro[0],
                filteredGyro[1],
                filteredGyro[2]
            );
            
        }

  
  
        float accelMag = sqrt(
            filteredAccel[0] * filteredAccel[0] +
            filteredAccel[1] * filteredAccel[1] +
            filteredAccel[2] * filteredAccel[2]
        );

        float gyroMag = sqrt(
            filteredGyro[0] * filteredGyro[0] +
            filteredGyro[1] * filteredGyro[1] +
            filteredGyro[2] * filteredGyro[2]
        );

        if (detectFall(accelMag, gyroMag))
        {
            ledState = true;  // Toggle LED state
            digitalWrite(LED_PIN, ledState);  // Turn on LED to indicate fall detected
            blinkTime = millis();  // Reset blink timer
            sendFallDetected();  // Send fall detected signal
        }

      }
      
      if (ledState && millis() - blinkTime >= LED_BLINK_INTERVAL) {
          ledState = false;  // Reset LED state
          digitalWrite(LED_PIN, LOW);  // Turn off LED after blink interval
      }
    


  delay(10);
}







bool detectFall(float accelMag, float gyroMag)
{
    unsigned long now = millis();
    if(now  - startTime < 1000 ) return false; // ignore first second

    switch (fallState)
    {
        case FALL_STATE_NORMAL:

            if (accelMag < FALLING_THRESHOLD)
            {
                fallState = FALL_STATE_FALLING;
                fallingTime = now;
            }

            break;


        case FALL_STATE_FALLING:

            // Too much time passed -> cancel
            if (now - fallingTime > MAX_FALL_TIME)
            {
                fallState = FALL_STATE_NORMAL;
            }

            // Acceleration went back up -> possible impact
            else if (accelMag > IMPACT_THRESHOLD)
            {
                Serial.println("FALL DETECTED!");

                fallState = FALL_STATE_NORMAL;
                return true;
            }

            break;
    }
    return false;
}


void sendFallDetected() {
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
}