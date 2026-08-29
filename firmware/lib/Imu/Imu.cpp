
#include <Arduino.h>
#include <Imu.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <EEPROM.h>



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


void ImuSetup(){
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


}


void ImuCalibrate(){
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
}


void ImuRead(){
    sensors_event_t a, g, temp;
    mpu.getEvent(&a, &g, &temp);

    filteredAccel[0] = round( (alpha*(a.acceleration.x - accelBias[0]) + (1-alpha)*filteredAccel[0]) * 10.0 ) / 10.0;
    filteredAccel[1] = round( (alpha*(a.acceleration.y - accelBias[1]) + (1-alpha)*filteredAccel[1]) * 10.0 ) / 10.0;
    filteredAccel[2] = round( (alpha*(a.acceleration.z - accelBias[2]) + (1-alpha)*filteredAccel[2]) * 10.0 ) / 10.0;

    filteredGyro[0] = round( (alpha*(g.gyro.x - gyroBias[0]) + (1-alpha)*filteredGyro[0]) * 10.0 ) / 10.0;
    filteredGyro[1] = round( (alpha*(g.gyro.y - gyroBias[1]) + (1-alpha)*filteredGyro[1]) * 10.0 ) / 10.0;
    filteredGyro[2] = round( (alpha*(g.gyro.z - gyroBias[2]) + (1-alpha)*filteredGyro[2]) * 10.0 ) / 10.0;
}