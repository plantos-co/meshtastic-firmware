#pragma once

#include <cstdint>

// Plantos custom packet protocol over Meshtastic PRIVATE_APP port.
// Max payload: 233 bytes (DATA_PAYLOAD_LEN).

namespace plantos {

enum PacketType : uint8_t {
    PKT_DATA = 0x01,
    PKT_CONFIG = 0x02,
    PKT_ACK = 0x03,
    PKT_BUFFER_DUMP = 0x04, // batch of buffered readings
};

enum SensorType : uint8_t {
    SENSOR_UNKNOWN = 0x00,
    SENSOR_AS7341 = 0x01,
    SENSOR_PRESSURE = 0x02,
    SENSOR_SOIL = 0x03,
};

// Variable IDs for AS7341 channels
enum AS7341Channel : uint8_t {
    CH_F1_415 = 0x01,
    CH_F2_445 = 0x02,
    CH_F3_480 = 0x03,
    CH_F4_515 = 0x04,
    CH_F5_555 = 0x05,
    CH_F6_590 = 0x06,
    CH_F7_630 = 0x07,
    CH_F8_680 = 0x08,
    CH_CLEAR = 0x09,
    CH_NIR = 0x0A,
    CH_FLICKER = 0x0B,
};

#pragma pack(push, 1)

struct Reading {
    uint8_t variable_id;
    float value;
};

// Data packet: sensor → gateway
// Header (8 bytes) + up to 45 readings (5 bytes each) = 233 bytes max
struct DataHeader {
    uint8_t packet_type; // PKT_DATA
    uint8_t sensor_type;
    uint8_t reading_count;
    uint8_t sequence;
    uint32_t timestamp;
};

// Config packet: gateway → sensor (13 bytes)
struct ConfigPacket {
    uint8_t packet_type; // PKT_CONFIG
    uint32_t cadence_ms;
    uint8_t gain;
    uint16_t atime;
    uint16_t astep;
    uint8_t led_enabled;
    uint8_t sleep_start_hour;
    uint8_t sleep_end_hour;
};

// ACK packet: gateway → sensor
struct AckPacket {
    uint8_t packet_type; // PKT_ACK
    uint8_t sequence;
};

#pragma pack(pop)

static constexpr uint8_t MAX_READINGS_PER_PACKET = 45;
static constexpr uint16_t PLANTOS_PORT = 256; // meshtastic_PortNum_PRIVATE_APP

} // namespace plantos
