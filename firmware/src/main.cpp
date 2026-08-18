#include <Arduino.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <Wire.h>
#include <WiFi.h>

bool detectFall(float accelMag, float gyroMag);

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



// IMU
Adafruit_MPU6050 mpu;
float accelBias[3] = {0, 0, 0};
float gyroBias[3] = {0, 0, 0};
int count;
float filteredAccel[3] = {0, 0, 0};
float filteredGyro[3] = {0, 0, 0};
float alpha = 0.08;



// Sampling rate
const unsigned long SAMPLE_INTERVAL_MS = 10;  // 100 Hz
unsigned long lastSampleTime = 0;


enum FallState {
    FALL_STATE_NORMAL = 0,
    FALL_STATE_FALLING = 1
};

FallState fallState = FALL_STATE_NORMAL;
unsigned long fallingTime = 0;

const float FALLING_THRESHOLD = 6.7;
const float IMPACT_THRESHOLD = 11.2;
const unsigned long MAX_FALL_TIME = 2000; // 1 second



void IRAM_ATTR buttonISR() {
    Serial.println("Button pressed!");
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



  unsigned long currentTime = millis();

  if (currentTime - lastSampleTime >= SAMPLE_INTERVAL_MS) {
    lastSampleTime = currentTime;
    sensors_event_t a, g, temp;
    mpu.getEvent(&a, &g, &temp);

    // -------------------------
        // Send data
        // -------------------------
        if (client && client.connected()) {

            filteredAccel[0] = round( (alpha*(a.acceleration.x - accelBias[0]) + (1-alpha)*filteredAccel[0]) * 10.0 ) / 10.0;
            filteredAccel[1] = round( (alpha*(a.acceleration.y - accelBias[1]) + (1-alpha)*filteredAccel[1]) * 10.0 ) / 10.0;
            filteredAccel[2] = round( (alpha*(a.acceleration.z - accelBias[2]) + (1-alpha)*filteredAccel[2]) * 10.0 ) / 10.0;

            filteredGyro[0] = round( (alpha*(g.gyro.x - gyroBias[0]) + (1-alpha)*filteredGyro[0]) * 10.0 ) / 10.0;
            filteredGyro[1] = round( (alpha*(g.gyro.y - gyroBias[1]) + (1-alpha)*filteredGyro[1]) * 10.0 ) / 10.0;
            filteredGyro[2] = round( (alpha*(g.gyro.z - gyroBias[2]) + (1-alpha)*filteredGyro[2]) * 10.0 ) / 10.0;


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
        }

      }
      
      if (ledState && millis() - blinkTime >= LED_BLINK_INTERVAL) {
          ledState = false;  // Reset LED state
          digitalWrite(LED_PIN, LOW);  // Turn off LED after blink interval
      }
    
  
    // /* Print out the values */
    // Serial.print("AccelX:");
    // Serial.print(a.acceleration.x - accelBias[0]/count);
    // Serial.print(",");
    // Serial.print("AccelY:");
    // Serial.print(a.acceleration.y - accelBias[1]/count);
    // Serial.print(",");
    // Serial.print("AccelZ:");
    // Serial.print(a.acceleration.z - accelBias[2]/count);
    // Serial.print(", ");
    // Serial.print("GyroX:");
    // Serial.print(g.gyro.x - gyroBias[0]/count);
    // Serial.print(",");
    // Serial.print("GyroY:");
    // Serial.print(g.gyro.y - gyroBias[1]/count);
    // Serial.print(",");
    // Serial.print("GyroZ:");
    // Serial.print(g.gyro.z - gyroBias[2]/count);
    // Serial.println("");


  delay(10);
}







bool detectFall(float accelMag, float gyroMag)
{
    unsigned long now = millis();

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
