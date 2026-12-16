#include "configuration.h"
#include "DebugConfiguration.h"
#include "PlantosBuffer.h"
#include <Preferences.h>
#include <cstring>

namespace plantos {

static const char *FLASH_NS = "plantos_buf";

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

#pragma pack(push, 1)
struct FlashRecord {
    uint32_t timestamp;
    uint8_t sensor_type;
    uint8_t reading_count;
    Reading readings[12];
};
#pragma pack(pop)

static_assert(sizeof(FlashRecord) == 66, "FlashRecord must be 66 bytes");

void PlantosBuffer::saveToFlash()
{
    Preferences prefs;
    prefs.begin(FLASH_NS, false);

    uint16_t saved = 0;
    uint16_t idx = oldest();
    char key[8];

    for (uint16_t i = 0; i < size && saved < FLASH_BUFFER_CAPACITY; i++) {
        if (!entries[idx].synced) {
            FlashRecord rec;
            rec.timestamp = entries[idx].timestamp;
            rec.sensor_type = entries[idx].sensor_type;
            rec.reading_count = entries[idx].reading_count;
            memcpy(rec.readings, entries[idx].readings, entries[idx].reading_count * sizeof(Reading));
            memset(rec.readings + entries[idx].reading_count, 0,
                   (12 - entries[idx].reading_count) * sizeof(Reading));

            snprintf(key, sizeof(key), "r%u", saved);
            prefs.putBytes(key, &rec, sizeof(FlashRecord));
            saved++;
        }
        idx = (idx + 1) % BUFFER_CAPACITY;
    }

    prefs.putUShort("count", saved);
    prefs.end();

    if (saved > 0)
        LOG_INFO("Plantos: saved %u unsynced readings to flash", saved);
}

void PlantosBuffer::loadFromFlash()
{
    Preferences prefs;
    prefs.begin(FLASH_NS, true);

    uint16_t count = prefs.getUShort("count", 0);
    if (count == 0) {
        prefs.end();
        return;
    }

    if (count > FLASH_BUFFER_CAPACITY)
        count = FLASH_BUFFER_CAPACITY;

    char key[8];
    uint16_t loaded = 0;

    for (uint16_t i = 0; i < count; i++) {
        snprintf(key, sizeof(key), "r%u", i);
        FlashRecord rec;
        if (prefs.getBytes(key, &rec, sizeof(FlashRecord)) == sizeof(FlashRecord)) {
            auto &entry = entries[head];
            entry.timestamp = rec.timestamp;
            entry.sensor_type = rec.sensor_type;
            entry.reading_count = rec.reading_count;
            memcpy(entry.readings, rec.readings, rec.reading_count * sizeof(Reading));
            entry.synced = false;

            head = (head + 1) % BUFFER_CAPACITY;
            if (size < BUFFER_CAPACITY)
                size++;
            loaded++;
        }
    }

    prefs.end();

    if (loaded > 0) {
        LOG_INFO("Plantos: restored %u buffered readings from flash", loaded);
        // Clear flash now that entries are in RAM
        Preferences clr;
        clr.begin(FLASH_NS, false);
        clr.putUShort("count", 0);
        clr.end();
    }
}

} // namespace plantos
