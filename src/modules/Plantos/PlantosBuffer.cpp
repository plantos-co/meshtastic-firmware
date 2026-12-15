#include "PlantosBuffer.h"
#include <cstring>

namespace plantos {

void PlantosBuffer::push(uint32_t timestamp, uint8_t sensorType, const Reading *readings, uint8_t count)
{
    auto &entry = entries[head];
    entry.timestamp = timestamp;
    entry.sensor_type = sensorType;
    entry.reading_count = (count > 12) ? 12 : count;
    memcpy(entry.readings, readings, entry.reading_count * sizeof(Reading));
    entry.synced = false;

    head = (head + 1) % BUFFER_CAPACITY;
    if (size < BUFFER_CAPACITY)
        size++;
}

uint16_t PlantosBuffer::unsynced() const
{
    uint16_t count = 0;
    uint16_t idx = oldest();
    for (uint16_t i = 0; i < size; i++) {
        if (!entries[idx].synced)
            count++;
        idx = (idx + 1) % BUFFER_CAPACITY;
    }
    return count;
}

bool PlantosBuffer::peek(BufferedReading *out) const
{
    uint16_t idx = oldest();
    for (uint16_t i = 0; i < size; i++) {
        if (!entries[idx].synced) {
            *out = entries[idx];
            return true;
        }
        idx = (idx + 1) % BUFFER_CAPACITY;
    }
    return false;
}

void PlantosBuffer::markSynced(uint16_t count)
{
    uint16_t marked = 0;
    uint16_t idx = oldest();
    for (uint16_t i = 0; i < size && marked < count; i++) {
        if (!entries[idx].synced) {
            entries[idx].synced = true;
            marked++;
        }
        idx = (idx + 1) % BUFFER_CAPACITY;
    }
}

void PlantosBuffer::clear()
{
    head = 0;
    size = 0;
}

} // namespace plantos
