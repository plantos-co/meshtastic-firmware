#pragma once

#include "configuration.h"

#if __has_include(<Adafruit_AS7341.h>)

#include "PlantosSensor.h"
#include <Adafruit_AS7341.h>

namespace plantos {

class PlantosAS7341 : public PlantosSensor {
  public:
    const char *name() const override { return "AS7341"; }
    SensorType sensorType() const override { return SENSOR_AS7341; }
    bool init(TwoWire *bus, uint8_t addr) override;
    uint8_t read(Reading *readings, uint8_t maxReadings) override;
    bool configure(const uint8_t *config, uint8_t configLen) override;

  private:
    Adafruit_AS7341 as7341;
    as7341_gain_t gain = AS7341_GAIN_16X;
    uint8_t atime = 100;
    uint16_t astep = 999;
    bool ledEnabled = true;
};

} // namespace plantos

#endif
