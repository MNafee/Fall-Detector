


uint32_t calculateCalibrationChecksum(const CalibrationData &data);

bool loadCalibrationFromEEPROM();
void saveCalibrationToEEPROM();
void ImuSetup();
void ImuCalibrate();
void ImuRead();