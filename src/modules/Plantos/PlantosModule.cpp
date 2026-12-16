#include "configuration.h"

#ifdef PLANTOS_SENSOR_MODULE

#include "DebugConfiguration.h"
#include "MeshService.h"
#include "PlantosModule.h"
#include "RTC.h"
#include "Router.h"
#include <Preferences.h>

#if __has_include(<Adafruit_AS7341.h>)
#include "PlantosAS7341.h"
#endif

plantos::PlantosModule *plantosModule = nullptr;

namespace plantos {

static const char *PREFS_NS = "plantos";

PlantosModule::PlantosModule()
    : SinglePortModule("plantos", (meshtastic_PortNum)PLANTOS_PORT),
      ScanI2CConsumer(),
      concurrency::OSThread("Plantos")
{
    loadConfig();
    buffer.loadFromFlash();
    setIntervalFromNow(5000);
}

void PlantosModule::i2cScanFinished(ScanI2C *scanner)
{
#if __has_include(<Adafruit_AS7341.h>)
    auto dev = scanner->find(ScanI2C::DeviceType::AS7341);
    if (dev.type != ScanI2C::DeviceType::NONE) {
        auto *s = new PlantosAS7341();
        TwoWire *bus = dev.address.port == ScanI2C::I2CPort::WIRE1 ? &Wire1 : &Wire;
        if (s->init(bus, dev.address.address)) {
            sensor = s;
            LOG_INFO("Plantos: %s sensor ready", s->name());
        } else {
            delete s;
        }
    }
#endif
    initialized = true;
}

int32_t PlantosModule::runOnce()
{
    if (!initialized || !sensor)
        return 1000;

    // sleepStartHour/sleepEndHour define the ACTIVE window (sent by app as "Active from X to Y")
    if (sleepStartHour != sleepEndHour) {
        uint32_t rtcTime = getValidTime(RTCQuality::RTCQualityNone);
        if (rtcTime > 0) {
            uint8_t hour = (rtcTime % 86400) / 3600;
            bool active;
            if (sleepStartHour <= sleepEndHour)
                active = (hour >= sleepStartHour && hour < sleepEndHour);
            else
                active = (hour >= sleepStartHour || hour < sleepEndHour);
            if (!active)
                return 60000;
        }
    }

    uint32_t now = millis();
    if (lastReadMs != 0 && (now - lastReadMs) < cadenceMs)
        return cadenceMs / 4;

    lastReadMs = now;

    // Blink onboard LED during read+send
#ifdef LED_PIN
    digitalWrite(LED_PIN, HIGH);
#endif

    Reading readings[MAX_READINGS_PER_PACKET];
    uint8_t count = sensor->read(readings, MAX_READINGS_PER_PACKET);
    if (count == 0) {
#ifdef LED_PIN
        digitalWrite(LED_PIN, LOW);
#endif
        return cadenceMs / 2;
    }

    uint32_t timestamp = getValidTime(RTCQuality::RTCQualityNone);

    buffer.push(timestamp, (uint8_t)sensor->sensorType(), readings, count);

    if (!sendReading(readings, count, (uint8_t)sensor->sensorType())) {
        LOG_WARN("Plantos: send failed, buffered (%u unsynced)", buffer.unsynced());
        buffer.saveToFlash();
    } else {
        buffer.markSynced(1);
    }

#ifdef LED_PIN
    digitalWrite(LED_PIN, LOW);
#endif

    if (buffer.unsynced() > 1)
        flushBuffer();

    return cadenceMs;
}

bool PlantosModule::sendReading(const Reading *readings, uint8_t count, uint8_t sensorType)
{
    meshtastic_MeshPacket *p = allocDataPacket();
    if (!p)
        return false;

    auto *payload = p->decoded.payload.bytes;
    DataHeader hdr;
    hdr.packet_type = PKT_DATA;
    hdr.sensor_type = sensorType;
    hdr.reading_count = count;
    hdr.sequence = sequence++;
    hdr.timestamp = getValidTime(RTCQuality::RTCQualityNone);

    memcpy(payload, &hdr, sizeof(hdr));
    uint16_t offset = sizeof(hdr);

    for (uint8_t i = 0; i < count && offset + sizeof(Reading) <= 233; i++) {
        memcpy(payload + offset, &readings[i], sizeof(Reading));
        offset += sizeof(Reading);
    }

    p->decoded.payload.size = offset;
    p->to = NODENUM_BROADCAST;
    p->want_ack = true;
    p->priority = meshtastic_MeshPacket_Priority_RELIABLE;

    LOG_INFO("Plantos: sending %u readings (seq=%u, %u bytes)", count, hdr.sequence, offset);
    service->sendToMesh(p, RX_SRC_LOCAL, true);
    return true;
}

bool PlantosModule::flushBuffer()
{
    uint16_t flushed = 0;
    BufferedReading entry;

    while (buffer.peek(&entry) && flushed < 5) {
        meshtastic_MeshPacket *p = allocDataPacket();
        if (!p)
            break;

        auto *payload = p->decoded.payload.bytes;
        DataHeader hdr;
        hdr.packet_type = PKT_BUFFER_DUMP;
        hdr.sensor_type = entry.sensor_type;
        hdr.reading_count = entry.reading_count;
        hdr.sequence = sequence++;
        hdr.timestamp = entry.timestamp;

        memcpy(payload, &hdr, sizeof(hdr));
        uint16_t offset = sizeof(hdr);

        for (uint8_t i = 0; i < entry.reading_count && offset + sizeof(Reading) <= 233; i++) {
            memcpy(payload + offset, &entry.readings[i], sizeof(Reading));
            offset += sizeof(Reading);
        }

        p->decoded.payload.size = offset;
        p->to = NODENUM_BROADCAST;
        p->priority = meshtastic_MeshPacket_Priority_BACKGROUND;

        service->sendToMesh(p, RX_SRC_LOCAL, true);
        buffer.markSynced(1);
        flushed++;
    }

    if (flushed > 0) {
        LOG_INFO("Plantos: flushed %u buffered readings (%u remaining)", flushed, buffer.unsynced());
        buffer.saveToFlash();
    }

    return flushed > 0;
}

ProcessMessage PlantosModule::handleReceived(const meshtastic_MeshPacket &mp)
{
    if (mp.decoded.payload.size < 1)
        return ProcessMessage::CONTINUE;

    uint8_t pktType = mp.decoded.payload.bytes[0];

    if (pktType == PKT_CONFIG && mp.decoded.payload.size >= sizeof(ConfigPacket)) {
        auto *cfg = reinterpret_cast<const ConfigPacket *>(mp.decoded.payload.bytes);
        applyConfig(cfg, mp.from);
        return ProcessMessage::STOP;
    }

    if (pktType == PKT_ACK && mp.decoded.payload.size >= sizeof(AckPacket)) {
        auto *ack = reinterpret_cast<const AckPacket *>(mp.decoded.payload.bytes);
        LOG_INFO("Plantos: ACK received for seq=%u", ack->sequence);
        return ProcessMessage::STOP;
    }

    return ProcessMessage::CONTINUE;
}

void PlantosModule::applyConfig(const ConfigPacket *cfg, uint32_t from)
{
    if (cfg->cadence_ms >= 1000 && cfg->cadence_ms <= 1800000) {
        cadenceMs = cfg->cadence_ms;
        LOG_INFO("Plantos: cadence set to %u ms", cadenceMs);
    }

    ledEnabled = cfg->led_enabled != 0;
    LOG_INFO("Plantos: LED %s", ledEnabled ? "enabled" : "disabled");

    if (cfg->sleep_start_hour < 24 && cfg->sleep_end_hour < 24) {
        sleepStartHour = cfg->sleep_start_hour;
        sleepEndHour = cfg->sleep_end_hour;
        if (sleepStartHour != sleepEndHour)
            LOG_INFO("Plantos: sleep schedule %02u:00–%02u:00", sleepStartHour, sleepEndHour);
        else
            LOG_INFO("Plantos: sleep schedule disabled");
    }

    if (sensor)
        sensor->configure(reinterpret_cast<const uint8_t *>(cfg), sizeof(ConfigPacket));

    saveConfig();
    sendAck(from, 0);
}

void PlantosModule::sendAck(uint32_t dest, uint8_t seq)
{
    meshtastic_MeshPacket *p = allocDataPacket();
    if (!p)
        return;

    AckPacket ack;
    ack.packet_type = PKT_ACK;
    ack.sequence = seq;

    memcpy(p->decoded.payload.bytes, &ack, sizeof(AckPacket));
    p->decoded.payload.size = sizeof(AckPacket);
    p->to = dest;
    p->want_ack = true;
    p->priority = meshtastic_MeshPacket_Priority_RELIABLE;

    LOG_INFO("Plantos: sending ACK to 0x%08x", dest);
    service->sendToMesh(p, RX_SRC_LOCAL, true);
}

void PlantosModule::loadConfig()
{
    Preferences prefs;
    prefs.begin(PREFS_NS, true);
    cadenceMs = prefs.getUInt("cadence", 60000);
    ledEnabled = prefs.getBool("led", true);
    sleepStartHour = prefs.getUChar("sleepStart", 0);
    sleepEndHour = prefs.getUChar("sleepEnd", 0);
    prefs.end();
    LOG_INFO("Plantos: config loaded (cadence=%u ms, led=%s, sleep=%02u-%02u)",
             cadenceMs, ledEnabled ? "on" : "off", sleepStartHour, sleepEndHour);
}

void PlantosModule::saveConfig()
{
    Preferences prefs;
    prefs.begin(PREFS_NS, false);
    prefs.putUInt("cadence", cadenceMs);
    prefs.putBool("led", ledEnabled);
    prefs.putUChar("sleepStart", sleepStartHour);
    prefs.putUChar("sleepEnd", sleepEndHour);
    prefs.end();
    LOG_INFO("Plantos: config saved");
}

} // namespace plantos

#endif // PLANTOS_SENSOR_MODULE
