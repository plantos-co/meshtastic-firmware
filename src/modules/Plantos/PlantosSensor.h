#pragma once

#include "PlantosProtocol.h"
#include <cstdint>

class TwoWire;

namespace plantos {

class PlantosSensor {
  public:
    virtual ~PlantosSensor() = default;
    virtual const char *name() const = 0;
    virtual SensorType sensorType() const = 0;
    virtual bool init(TwoWire *bus, uint8_t addr) = 0;
    virtual uint8_t read(Reading *readings, uint8_t maxReadings) = 0;
    virtual bool configure(const uint8_t *config, uint8_t configLen) = 0;
};

} // namespace plantos
