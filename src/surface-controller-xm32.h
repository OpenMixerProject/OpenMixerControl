#pragma once

#include "defines.h"
#include "types.h"

#include "surface.h"
#include "surface-fader.h"
#include "surface-controller.h"

namespace OMC
{

class Surface;

class SurfaceControllerXM32 : public SurfaceController
{
    private:

        Uart* uart;

        // state-machine for received data
        enum class SurfaceParserState
        {
            Package,
            BoardId,
            Checksum,
            Resync
        };
        SurfaceParserState surfaceParserState = SurfaceParserState::Package;
        uint8_t surfacePacketBuffer[SURFACE_MAX_PACKET_DATA]; // class, index, value (1 or 2 bytes)
        uint8_t surfacePacketLength = 0;
        uint8_t surfaceExpectedChecksum = 0;
        void ProcessSurfaceByte(uint8_t data);
        void ProcessSurfacePackage();

        char surfaceBufferUart[256]; // buffer for UART-readings
        uint8_t receivedBoardId = 0; // BoardID from last received surface event, needed for short messages!

        uint blinkwait = 0;
        bool blinkstate = false;
        set<SurfaceElementId> blinklist;

        // last sent state of the meter-LEDs. Sending all meters every 50ms would use more than
        // one third of the bandwidth of the serial port, so only changed values are sent
        static constexpr uint8_t METER_BOARDS = 9; // highest BoardId + 1
        static constexpr uint8_t METER_INDEXES = 9;
        uint8_t meterLeds[METER_BOARDS][METER_INDEXES] = {};
        uint8_t meterRefresh[METER_BOARDS][METER_INDEXES] = {}; // 0 = send in any case

        SurfaceFader faders[XM32_MAX_FADERS];

        uint8_t GetBoardId(uint8_t faderindex);
        uint8_t GetFaderId(uint8_t faderindex);
        uint8_t GetChannelstripIndex(uint8_t boardId, uint8_t index);

        uint8_t calculateChecksum(const char* data, uint16_t len);

        void Blink();

        void SetLedRaw(uint board, uint index, bool ledOn);
        void SetFaderRaw(uint8_t boardId, uint8_t index, uint16_t position);

    public:

        SurfaceControllerXM32(X32BaseParameter* basepar);
        ~SurfaceControllerXM32() override = default;

        void Reset() override;
        void ProcessUartData() override;

        void Tick100ms() override;

        void SendData(MessageBase* message, bool addChecksum) override;

        void SetFader(uint8_t boardId, uint8_t index, uint16_t position) override;
        void FaderMoved(uint8_t boardId, uint8_t index, uint16_t value) override;
        void Touchcontrol() override;
        void FaderReset() override;


        void SetLed(SurfaceElementId buttonOrLed, bool ledOn, bool blink) override;
        void SetMeterLed(uint8_t boardId, uint8_t index, uint8_t leds) override;
        void SetLcd(LcdData* p_data, uint p_textCount) override;
};

}
