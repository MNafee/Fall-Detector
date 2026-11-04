

#ifndef IMU_H
#define IMU_H

#include <Arduino.h>
#include <stdint.h>

struct CalibrationData {
    uint32_t magic;
    float accelBias[3];
    float gyroBias[3];
    uint32_t checksum;
};

extern const int EEPROM_SIZE;
extern float filteredAccel[3];
extern float filteredGyro[3];

uint32_t calculateCalibrationChecksum(const CalibrationData &data);
bool loadCalibrationFromEEPROM();
void saveCalibrationToEEPROM();
void ImuSetup();
void ImuCalibrate();
void ImuRead();

#endif