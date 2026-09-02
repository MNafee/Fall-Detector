# Fall Detector

Fall Detector is a personal safety project built for my grandpa and for other elderly people who may be prone to falls. The goal is simple: when a fall is detected, nearby relatives who use the companion app are notified so they can check in and help as quickly as possible.

The system is built around an ESP32-S2 Mini with an MPU6050 IMU, a Flutter mobile app, and a separate FastAPI backend that receives fall events and uses the Firebase SDK to send notifications. Today, the device primarily uses threshold-based fall detection, while an ML-based approach is being explored in the `ML` branch for improved accuracy.

## What It Does

- Detects a fall from motion data collected by the ESP32-S2 Mini and MPU6050.
- Sends an alert when a fall event is triggered.
- Supports a physical on-device button for manual alerting.
- Uses a Flutter app to receive notifications and show the current device state.
- Is designed to grow from one device and one user into a multi-user, multi-device system.

## Project Layout

- `firmware/` - ESP32 firmware written with PlatformIO and Arduino.
- `app/fall_detection/` - Flutter app for relatives and caregivers.
- FastAPI backend - maintained in a separate repository and not included here.
- `data/raw/` - Recorded sensor data for experimentation and ML work.
- `scripts/` - Data collection, parsing, and plotting helpers.

## How It Works

1. The ESP32-S2 Mini reads acceleration and gyro data from the MPU6050.
2. The firmware applies basic filtering and a threshold-based fall check.
3. When a fall is detected, the device posts the event to the FastAPI backend.
4. The backend uses the Firebase SDK to notify relatives who are connected to the system.
5. The physical button on the device can also be used to trigger an alert manually.

## Hardware

- ESP32-S2 Mini
- MPU6050 IMU
- Physical button for manual alerting
- Status LED for local feedback

## Software Stack

- Flutter for the mobile app
- FastAPI for the alert backend
- Firebase SDK for notifications
- Python for backend and data tooling
- PlatformIO / Arduino for the embedded firmware


## Current Status

This project currently uses a threshold-based fall detection approach on the device. That version is useful for a working end-to-end system, but it can still be improved. The next major step is to compare that approach with machine learning models trained on recorded motion data.

The app currently focuses on one device, but the longer-term plan is to support multiple users and multiple devices so relatives can manage several family members from the same app.

## ML Roadmap

The `ML` branch is where I am exploring machine learning approaches for fall detection. The long-term goal is to:

- Use recorded sensor data to train a better fall detection model.
- Reduce false positives caused by simple thresholding.
- Make detection more reliable across different users and motion patterns.

## Notes

- The repository includes raw sensor data and scripts used during experimentation.
- The project is still evolving, so the structure and behavior may change as the ML and multi-device features mature.

