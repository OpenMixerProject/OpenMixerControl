#pragma once

#include <stdint.h>
#include <chrono>
#include "../lib/WString.h"
#include "base.h"
#include "uart.h"
#include "message-base.h"
#include "spi.h"

// includes for UDP-communication
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <sys/ioctl.h>

#define FPGA_MAX_PACKET_LENGTH 32
#define FPGA_PACKET_LENGTH 8 // *xxxxSS#
#define FPGA_IDX_ROUTING   0    // reserve 200 slots
#define FPGA_IDX_CH_VOL    200  // here we need 40 values here
#define FPGA_UART_BUFFER_SIZE  450 // slightly more than the longest message (408 bytes)
#define FPGA_UART_RX_BUFFER_SIZE  2048 // must be bigger than the longest possible message (255 * 4 = 1020 bytes)
#define FPGA_UART_RX_TIMEOUT_MS  30 // discard incomplete message if no more data is received within this time

namespace OMC
{

class Fpga : public X32Base
{
    using enum MP_ID;

    public:

        SPI* spi;

        Fpga(X32BaseParameter* basepar);
        void Init();

        uint8_t GetInputIndex(uint8_t group, uint8_t channel);
        uint8_t GetOutputIndex(uint8_t group, uint8_t channel);
        void GetInputGroupAndChannelByIndex(uint8_t sourceIndex, uint8_t* group, uint8_t* channel);
        void GetOutputGroupAndChannelByIndex(uint8_t outputIndex, uint8_t* group, uint8_t* channel);
        void RoutingGetSourceGroupAndChannelByDspChannel(uint8_t dspChannel, uint8_t* group, uint8_t* channel);

        String GetInputName(uint8_t group, uint8_t channel);
        String GetInputNameByIndex(uint8_t sourceIndex);
        String GetOutputName(uint8_t group, uint8_t p_chan);
        String GetOutputNameByIndex(uint8_t index);

        void SendRoutingToFpga(int channel);

        bool GetConfigBit(uint8_t bitNumber);
        void SetConfigBit(uint8_t bitNumber, bool value);
        void SendConfig();
    
        void AES50SetPhantomPowerState(uint8_t aes50Port, uint8_t channel, bool state);
        void AES50SetHeadampGain(uint8_t aes50Port, uint8_t channel, float gain);
        uint8_t AES50GetHeadampValue(uint8_t aes50Port, uint8_t channel);

        void AES50Receive();
        void AES50Send(char* data, uint len);

        void AES50Tick();
        void AES50SendDeviceTypeAndProperty();
        void AES50SendNames();
        void AES50SendHeadampMessage();

    private:
        Uart* uart;
        char fpgaRxBufferUart[FPGA_UART_RX_BUFFER_SIZE] = {};
        uint fpgaRxBufferLength = 0; // number of received bytes that are not processed yet
        std::chrono::steady_clock::time_point fpgaRxLastDataTime;
        char fpgaTxBufferUart[FPGA_UART_BUFFER_SIZE] = {};
        uint8_t configData = 0;
        uint8_t AES50Counter = 0;
        bool AES50PhantomPowerState[2][48] = {}; // [AES50A/B][Channel1-48]
        uint8_t AES50HeadampSteps[2][48] = {}; // [AES50A/B][Channel1-48], 0-19 = -2.0dB to 45.5dB
        bool AES50HeadampChanged = false;
        
      	uint8_t AES50Device;
        void AES50ProcessRxBuffer(bool discardIncomplete);
        void AES50ProcessMessage(const char* message);
        bool AES50CalcChecksum(char* buf, bool insertChecksum);
        int wrapRingBufferIndex(int index, int bufLen);
        uint8_t fixInputRoutingForDifferentProductTypes(uint8_t signalSource);
        uint8_t fixOutputRoutingForDifferentProductTypes(uint8_t signalSink);

        String GetAES50DeviceName(uint8_t deviceChar);
};

}