#include "configuration.h"

#if !MESHTASTIC_EXCLUDE_ENVIRONMENTAL_SENSOR && __has_include(<Adafruit_AS7341.h>)

#include "../mesh/generated/meshtastic/telemetry.pb.h"
#include "AS7341Sensor.h"
#include "TelemetrySensor.h"
#include <Adafruit_AS7341.h>

AS7341Sensor::AS7341Sensor() : TelemetrySensor(meshtastic_TelemetrySensorType_AS7341, "AS7341") {}

bool AS7341Sensor::initDevice(TwoWire *bus, ScanI2C::FoundDevice *dev)
{
    LOG_INFO("Init sensor: %s", sensorName);
    status = as7341.begin(AS7341_I2CADDR_DEFAULT, bus);
    if (!status) {
        return status;
    }
    as7341.setATIME(100);
    as7341.setASTEP(999);
    as7341.setGain(AS7341_GAIN_16X);
    as7341.enableLED(false);

    initI2CSensor();
    return status;
}

bool AS7341Sensor::getMetrics(meshtastic_Telemetry *measurement)
{
    uint16_t readings[12];
    if (!as7341.readAllChannels(readings)) {
        LOG_WARN("AS7341: failed to read channels");
        return false;
    }

    // Pack 10 spectral channels into ADC voltage fields (ch0-ch7) + lux + ir_lux.
    // F1 415nm through F8 680nm map to adc_voltage_ch0 through adc_voltage_ch7.
    // Clear maps to lux, NIR maps to ir_lux.
    // Values are raw counts (float-cast), not actual voltages or lux.
    measurement->variant.environment_metrics.has_adc_voltage_ch0 = true;
    measurement->variant.environment_metrics.adc_voltage_ch0 = (float)readings[0]; // F1 415nm
    measurement->variant.environment_metrics.has_adc_voltage_ch1 = true;
    measurement->variant.environment_metrics.adc_voltage_ch1 = (float)readings[1]; // F2 445nm
    measurement->variant.environment_metrics.has_adc_voltage_ch2 = true;
    measurement->variant.environment_metrics.adc_voltage_ch2 = (float)readings[2]; // F3 480nm
    measurement->variant.environment_metrics.has_adc_voltage_ch3 = true;
    measurement->variant.environment_metrics.adc_voltage_ch3 = (float)readings[3]; // F4 515nm
    measurement->variant.environment_metrics.has_adc_voltage_ch4 = true;
    measurement->variant.environment_metrics.adc_voltage_ch4 = (float)readings[4]; // F5 555nm
    measurement->variant.environment_metrics.has_adc_voltage_ch5 = true;
    measurement->variant.environment_metrics.adc_voltage_ch5 = (float)readings[5]; // F6 590nm
    measurement->variant.environment_metrics.has_adc_voltage_ch6 = true;
    measurement->variant.environment_metrics.adc_voltage_ch6 = (float)readings[6]; // F7 630nm
    measurement->variant.environment_metrics.has_adc_voltage_ch7 = true;
    measurement->variant.environment_metrics.adc_voltage_ch7 = (float)readings[7]; // F8 680nm

    measurement->variant.environment_metrics.has_lux = true;
    measurement->variant.environment_metrics.lux = (float)readings[8]; // Clear
    measurement->variant.environment_metrics.has_ir_lux = true;
    measurement->variant.environment_metrics.ir_lux = (float)readings[9]; // NIR

    LOG_INFO("AS7341: F1=%u F2=%u F3=%u F4=%u F5=%u F6=%u F7=%u F8=%u Clear=%u NIR=%u",
             readings[0], readings[1], readings[2], readings[3],
             readings[4], readings[5], readings[6], readings[7],
             readings[8], readings[9]);

    return true;
}

#endif
