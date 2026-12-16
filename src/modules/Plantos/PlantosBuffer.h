#pragma once

#include "PlantosProtocol.h"
#include <cstdint>

namespace plantos {

struct BufferedReading {
    uint32_t timestamp;
    uint8_t sensor_type;
    uint8_t reading_count;
    Reading readings[12]; // max channels per sensor
    bool synced;
};

static constexpr uint16_t BUFFER_CAPACITY = 512;
static constexpr uint16_t FLASH_BUFFER_CAPACITY = 128;

class PlantosBuffer {
  public:
    void push(uint32_t timestamp, uint8_t sensorType, const Reading *readings, uint8_t count);
    uint16_t unsynced() const;
    bool peek(BufferedReading *out) const;
    void markSynced(uint16_t count);
    void clear();

    void saveToFlash();
    void loadFromFlash();

  private:
    BufferedReading entries[BUFFER_CAPACITY];
    uint16_t head = 0;
    uint16_t size = 0;

    uint16_t oldest() const { return (head + BUFFER_CAPACITY - size) % BUFFER_CAPACITY; }
};

} // namespace plantos
