#ifndef WIFI_COMM_H
#define WIFI_COMM_H

#include <Arduino.h>
#include <stdint.h>

void WiFiConnect();
void WiFiDisconnect();
void TCPServerStart();
void TCPCheckClient();
void TCPSendRecordingStatus(volatile uint8_t* buttonPressed);
void TCPSendSensorData(unsigned long currentTime, float* filteredAccel, float* filteredGyro);
void sendFallDetected();

#endif