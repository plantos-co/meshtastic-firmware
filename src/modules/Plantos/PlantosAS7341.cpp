#include "configuration.h"

#if __has_include(<Adafruit_AS7341.h>)

#include "DebugConfiguration.h"
#include "PlantosAS7341.h"

namespace plantos {

bool PlantosAS7341::init(TwoWire *bus, uint8_t addr)
{
    if (!as7341.begin(addr, bus)) {
        LOG_WARN("PlantosAS7341: init failed at 0x%02x", addr);
        return false;
    }
    as7341.setATIME(atime);
    as7341.setASTEP(astep);
    as7341.setGain(gain);
    as7341.enableLED(false);
    LOG_INFO("PlantosAS7341: initialized (gain=%u atime=%u astep=%u)", (uint8_t)gain, atime, astep);
    return true;
}

uint8_t PlantosAS7341::read(Reading *readings, uint8_t maxReadings)
{
    if (ledEnabled) {
        as7341.enableLED(true);
        as7341.setLEDCurrent(20);
    }

    uint16_t raw[12];
    if (!as7341.readAllChannels(raw)) {
        if (ledEnabled)
            as7341.enableLED(false);
        LOG_WARN("PlantosAS7341: read failed");
        return 0;
    }

    if (ledEnabled)
        as7341.enableLED(false);

    static const uint8_t channelIds[] = {
        CH_F1_415, CH_F2_445, CH_F3_480, CH_F4_515,
        CH_F5_555, CH_F6_590, CH_F7_630, CH_F8_680,
        CH_CLEAR, CH_NIR,
    };
    static const uint8_t numChannels = sizeof(channelIds) / sizeof(channelIds[0]);

    uint8_t count = (maxReadings < numChannels) ? maxReadings : numChannels;
    for (uint8_t i = 0; i < count; i++) {
        readings[i].variable_id = channelIds[i];
        readings[i].value = (float)raw[i];
    }

    LOG_INFO("PlantosAS7341: F1=%u F2=%u F3=%u F4=%u F5=%u F6=%u F7=%u F8=%u Clear=%u NIR=%u",
             raw[0], raw[1], raw[2], raw[3], raw[4], raw[5], raw[6], raw[7], raw[8], raw[9]);

    return count;
}

bool PlantosAS7341::configure(const uint8_t *config, uint8_t configLen)
{
    if (configLen < sizeof(ConfigPacket))
        return false;

    auto *cfg = reinterpret_cast<const ConfigPacket *>(config);
    gain = static_cast<as7341_gain_t>(cfg->gain);
    atime = cfg->atime;
    astep = cfg->astep;
    ledEnabled = (cfg->led_enabled != 0);

    as7341.setGain(gain);
    as7341.setATIME(atime);
    as7341.setASTEP(astep);

    LOG_INFO("PlantosAS7341: reconfigured gain=%u atime=%u astep=%u led=%u", (uint8_t)gain, atime, astep, ledEnabled);
    return true;
}

} // namespace plantos

#endif
