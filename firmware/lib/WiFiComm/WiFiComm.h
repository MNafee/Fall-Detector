void WiFiConnect();

void TCPServerStart();

void TCPCheckClient();

void TCPSendRecordingStatus(bool* buttonPressed);

void TCPSendSensorData(unsigned long currentTime,float* filteredAccel,float* filteredGyro);

void sendFallDetected();