#include <Arduino.h>
#include <Wire.h>
#include <EEPROM.h>
#include <Imu.h>
#include <WiFiComm.h>

bool detectFall(float accelMag, float gyroMag);

#define LED_PIN 15
#define BUTTON_PIN 39
unsigned long blinkTime = 0;
bool ledState = false;
const unsigned long LED_BLINK_INTERVAL = 2000;


enum FallState {
    FALL_STATE_NORMAL = 0,
    FALL_STATE_FALLING = 1
};

FallState fallState = FALL_STATE_NORMAL;
unsigned long fallingTime = 0;

const float FALLING_THRESHOLD = 4.8;
const float IMPACT_THRESHOLD = 9;
const unsigned long MAX_FALL_TIME = 2000; // 1 second

// Sampling rate
const unsigned long SAMPLE_INTERVAL_MS = 10;  // 100 Hz
unsigned long lastSampleTime = 0;
unsigned long startTime = 0;




uint8_t buttonPressed = 0; // using 2bits, one for state, and one to indicate if the message was sent
unsigned long lastButtonPressTime = 0;
void IRAM_ATTR buttonISR() {
    if (millis() - lastButtonPressTime < 300) return; // Debounce for 300ms
    Serial.println("Button pressed!");
    buttonPressed = (buttonPressed & 1u) ? 0u : 1u; // Toggle button state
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

    ImuSetup();


    WiFiConnect();
    TCPServerStart();

    ImuCalibrate();

    //mpu.setDLPFMode();
    digitalWrite(LED_PIN, LOW); 
    startTime = millis();
}

void loop() {

    // =========================
    // Check for new TCP client
    // =========================
    TCPCheckClient();

    TCPSendRecordingStatus(&buttonPressed);

    unsigned long currentTime = millis();

    if (currentTime - lastSampleTime >= SAMPLE_INTERVAL_MS) {
        lastSampleTime = currentTime;
        ImuRead();
        // -------------------------
        // Send data
        // -------------------------
        TCPSendSensorData(currentTime,filteredAccel,filteredGyro);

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