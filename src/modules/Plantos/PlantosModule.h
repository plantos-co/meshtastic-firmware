#pragma once

#include "configuration.h"

#ifdef PLANTOS_SENSOR_MODULE

#include "PlantosBuffer.h"
#include "PlantosProtocol.h"
#include "PlantosSensor.h"
#include "concurrency/OSThread.h"
#include "detect/ScanI2C.h"
#include "detect/ScanI2CConsumer.h"
#include "mesh/SinglePortModule.h"

namespace plantos {

class PlantosModule : public SinglePortModule, public ScanI2CConsumer, private concurrency::OSThread
{
  public:
    PlantosModule();

    void i2cScanFinished(ScanI2C *i2cScanner) override;

  protected:
    virtual int32_t runOnce() override;
    virtual ProcessMessage handleReceived(const meshtastic_MeshPacket &mp) override;

  private:
    bool sendReading(const Reading *readings, uint8_t count, uint8_t sensorType);
    bool flushBuffer();
    void loadConfig();
    void saveConfig();
    void applyConfig(const ConfigPacket *cfg, uint32_t from);
    void sendAck(uint32_t dest, uint8_t seq);

    PlantosSensor *sensor = nullptr;
    PlantosBuffer buffer;

    uint32_t cadenceMs = 60000;
    uint8_t sequence = 0;
    bool initialized = false;
    uint32_t lastReadMs = 0;
    bool ledEnabled = true;
    uint8_t sleepStartHour = 0;
    uint8_t sleepEndHour = 0;
};

} // namespace plantos

extern plantos::PlantosModule *plantosModule;

#endif // PLANTOS_SENSOR_MODULE
