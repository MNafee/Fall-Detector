#include <Arduino.h>
#include <Wire.h>
#include <EEPROM.h>
#include <Imu.h>
#include <WiFiComm.h>
#include "random_forest50v2.h"

//bool detectFall(float accelMag, float gyroMag);
void addSample(float a_mag, float g_mag);
int getPrediction(int prediction);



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
const unsigned long SAMPLE_INTERVAL_MS = 20;  // 50 Hz
unsigned long lastSampleTime = 0;
unsigned long startTime = 0;


// prediction variables
Eloquent::ML::Port::RandomForest model;
float features[100];
bool bufferFull = false;
int sampleCount = 0;
int last10[10];
bool last10Full = false;
int predictionCount = 0;
unsigned long predictionInterval = 200; // prediction 200 ms
unsigned long lastPredictionTime = 0;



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
        
        addSample(accelMag, gyroMag);
        if (bufferFull && currentTime - lastPredictionTime >= predictionInterval) {
            lastPredictionTime = currentTime;
            int currentPrediction = model.predict(features);
            int prediction =  getPrediction(currentPrediction);
            Serial.print("Current Prediction: ");
            Serial.print(currentPrediction);
            Serial.print(" Prediction: ");
            Serial.println(prediction);

            if(prediction == 3) { // Fall detected
                ledState = true;  // Toggle LED state
                digitalWrite(LED_PIN, ledState);  // Turn on LED to indicate fall detected
                blinkTime = millis();  // Reset blink timer
                sendFallDetected();  // Send fall detected signal (implement this function if needed)
            }
        }
        /*if (detectFall(accelMag, gyroMag))
        {
            ledState = true;  // Toggle LED state
            digitalWrite(LED_PIN, ledState);  // Turn on LED to indicate fall detected
            blinkTime = millis();  // Reset blink timer
            sendFallDetected();  // Send fall detected signal
        }*/

    }
        
    if (ledState && millis() - blinkTime >= LED_BLINK_INTERVAL) {
        ledState = false;  // Reset LED state
        digitalWrite(LED_PIN, LOW);  // Turn off LED after blink interval
    }



    delay(10);
}



/*bool detectFall(float accelMag, float gyroMag)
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
}*/


void addSample(float a_mag, float g_mag)
{
    // Move everything two positions to the left
    for (int i = 0; i < 98; i++) {
        features[i] = features[i + 2];
    }

    // Add newest sample at the end
    features[98] = a_mag;
    features[99] = g_mag;

    if (sampleCount < 50) {
        sampleCount++;
    }

    if (sampleCount >= 50) {
        bufferFull = true;
    }
}
int getPrediction(int prediction)       // since we are predicing every 100ms 
                                        // I will keep the last 10 predictions to see the most common prediction in the last second
{
    // Move everything one position to the left
    for (int i = 0; i < 9; i++) {
        last10[i] = last10[i + 1];
    }

    // Add newest sample at the end
    last10[9] = prediction;

    if (predictionCount < 10) {
        predictionCount++;
        return 0; // return 0 if we don't have enough predictions yet
    }
    if (predictionCount >= 10) {
        last10Full = true;
    }


    int predictionsCount[4] = {0, 0, 0, 0};
    int mx = 0;
    uint8_t mostCommonPrediction = 0;
    uint8_t mxCount = 0;
    for (int i = 0; i < 10; i++) {
        predictionsCount[last10[i]]++;
        mx = max(mx, predictionsCount[last10[i]]);
    }
    for (int i = 0; i < 4; i++) {
        if (predictionsCount[i] == mx){
            mostCommonPrediction |= (1 << i);
            mxCount++;
        }
    }

    if (mxCount == 1 && mx > 6){
        return log(mostCommonPrediction) / log(2); // return the index of the most common prediction
    }
    /*else{
        for(int i=0;i<10;i++){
            if(predictionsCount[last10[i]] == mx){
                return last10[i]; 
            }
        }
    }*/
    return 0; // should never reach here
}
