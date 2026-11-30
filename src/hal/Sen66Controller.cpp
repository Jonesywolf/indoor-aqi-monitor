#include "hal/Sen66Controller.h"

#include <SensirionI2cSen66.h>
#include <SensirionErrors.h>
#include <Wire.h>

#include "config.h"

namespace {
SensirionI2cSen66 sensor;

int16_t mapWireError(uint8_t status) {
    return static_cast<int16_t>(0x7000u | status);
}
}  // namespace

void Sen66Controller::begin() {
    Wire.begin(AQI_I2C_SDA_PIN, AQI_I2C_SCL_PIN);
    Wire.setTimeOut(AQI_I2C_TIMEOUT_MS);
    sensor.begin(Wire, AQI_SEN66_I2C_ADDRESS);
}

bool Sen66Controller::isAddressNack(int16_t error) {
    return error == mapWireError(2) || error == (WriteError | I2cAddressNack);
}

int16_t Sen66Controller::reset() {
    return sendCommand(SEN66_DEVICE_RESET_CMD_ID);
}

int16_t Sen66Controller::startMeasurement() {
    return sendCommand(SEN66_START_CONTINUOUS_MEASUREMENT_CMD_ID);
}

int16_t Sen66Controller::dataReady(bool &ready) {
    uint8_t padding = 0;
    return sensor.getDataReady(padding, ready);
}

int16_t Sen66Controller::read(aqi::Sen66RawReadings &readings) {
    return sensor.readMeasuredValuesAsIntegers(
        readings.pm1, readings.pm2p5, readings.pm4, readings.pm10, readings.humidity,
        readings.temperature, readings.vocIndex, readings.noxIndex, readings.co2);
}

int16_t Sen66Controller::sendCommand(uint16_t command) {
    // The pinned driver's reset/start wrappers sleep after sending; the state
    // machine owns those waits so startup never blocks the app loop.
    Wire.beginTransmission(AQI_SEN66_I2C_ADDRESS);
    Wire.write(static_cast<uint8_t>(command >> 8));
    Wire.write(static_cast<uint8_t>(command & 0xFF));
    const uint8_t status = Wire.endTransmission();
    return status == 0 ? 0 : mapWireError(status);
}
