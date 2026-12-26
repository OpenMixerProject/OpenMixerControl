/*
	____                  __   ______ ___
   / __ \                 \ \ / /___ \__ \
  | |  | |_ __   ___ _ __  \ V /  __) | ) |
  | |  | | '_ \ / _ \ '_ \  > <  |__ < / /
  | |__| | |_) |  __/ | | |/ . \ ___) / /_
   \____/| .__/ \___|_| |_/_/ \_\____/____|
		 | |
		 |_|

  OpenX32 - The OpenSource Operating System for the Behringer X32 Audio Mixing Console
  Copyright 2025 OpenMixerProject
  https://github.com/OpenMixerProject/OpenX32

  This program is free software; you can redistribute it and/or
  modify it under the terms of the GNU General Public License
  version 3 as published by the Free Software Foundation.

  This program is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
  GNU General Public License for more details.
*/

#include "fpga.h"

namespace OMC
{

Fpga::Fpga(X32BaseParameter* basepar) : X32Base(basepar)
{
    uart = new Uart(basepar);
    spi = new SPI(basepar);

    if (!(state->bodyless || config->IsModelAnyWing()))
    {
        if (spi->UploadBitstreamFpgaLattice() == -1)
        {
            // uploading the Lattice-Bitstream was not successful (or not set), so try to upload the Xilinx-bitstream
            spi->UploadBitstreamFpgaXilinx();
        }
        spi->OpenConnectionFpga();
    }

    // configData -> at the moment all bits are unused
    configData = 0b00000000;
    if (!(state->bodyless || config->IsModelAnyWing()))
    {
        SendConfig();
    }

    AES50Counter = 0;
    AES50Device = 'C'; // X32Fullsize
}

void Fpga::Init()
{
    const uint speed = 115200;
    String serial;

    if (state->bodyless)
    {
        serial = "/tmp/ttyLocalFpga";
    }
    else if (state->raspi)
    {
        //serial = "/dev/ttymxc3";
        return;
    }
    else
    {
        if (config->IsModelAnyXM32())
        {
            serial = "/dev/ttymxc3";
        }
        else if (config->IsModelAnyWing())
        {
            // TODO
            return;
        }
    }

    helper->DEBUG_FPGA(DEBUGLEVEL_NORMAL, "opening %s with %d baud", serial.c_str(), speed);
    uart->Open(serial.c_str(), speed, true);

    // Send all Routing config to FPGA
    SendRoutingToFpga(0);
}

// get the absolute input-source (global channel-number)
uint8_t Fpga::GetInputIndex(uint8_t group, uint8_t channel)
{
    // input-sources:
    // 1-32 = XLR-inputs
    // 33-64 = Card-inputs
    // 65-72 = AUX-inputs
    // 73-112 = DSP-outputs
    // 113-160 = AES50A-inputs
    // 161-208 = AES50B-inputs

    if (channel == 0)
    {
        return 0;
    }

    switch (group)
    {
        case 'x': // XLR-Inputs 1-32
            return channel;
            break;
        case 'c': // Card-Inputs 1-32
            return channel + 32;
            break;
        case 'a': // Aux-Inputs 1-8
            return channel + 64;
            break;
        case 'd': // DSP-Outputs 1-40
            return channel + 72;
            break;
        case 'A': // AES50A-Inputs 1-48
            return channel + 112;
            break;
        case 'B': // AES50B-Inputs 1-48
            return channel + 160;
            break;
    }

    return 0;
}

uint8_t Fpga::GetOutputIndex(uint8_t group, uint8_t channel)
{
    // output-taps
    // 1-16 = XLR-outputs
    // 17-32 = UltraNet/P16-outputs
    // 33-64 = Card-outputs
    // 65-72 = AUX-outputs
    // 73-112 = DSP-inputs
    // 113-160 = AES50A-outputs
    // 161-208 = AES50B-outputs

    if (channel == 0)
    {
        return 0;
    }

    switch (group)
    {
        case 'x': // XLR-Inputs 1-16
            return channel;
            break;
        case 'p': // UltraNet/P16-outputs 1-16
            return channel + 16;
            break;
        case 'c': // Card-Inputs 1-32
            return channel + 32;
            break;
        case 'a': // Aux-Inputs 1-8
            return channel + 64;
            break;
        case 'd': // DSP-Outputs 1-40
            return channel + 72;
            break;
        case 'A': // AES50A-Inputs 1-48
            return channel + 112;
            break;
        case 'B': // AES50B-Inputs 1-48
            return channel + 160;
            break;
    }

    return 0;
}

void Fpga::GetInputGroupAndChannelByIndex(uint8_t sourceIndex, uint8_t* group, uint8_t* channel)
{
    // Inputs
    //
    // 1-32 = XLR-inputs
    // 33-64 = Card-inputs
    // 65-72 = AUX-inputs
    // 73-112 = DSP-return
    // 113-160 = AES50A-inputs
    // 161-208 = AES50B-inputs

    if (sourceIndex == 0)
    {
        // OFF
        *group = 0;
        *channel = 0;
    }
    else if ((sourceIndex >= 1) && (sourceIndex <= 32))
    {
        *group = 'x';
        *channel = sourceIndex;
    }
    else if ((sourceIndex >= 33) && (sourceIndex <= 64))
    {
        *group = 'c';
        *channel = sourceIndex - 32;
    }
    else if ((sourceIndex >= 65) && (sourceIndex <= 72))
    {
        *group = 'a';
        *channel = sourceIndex - 64;
    }
    else if ((sourceIndex >= 73) && (sourceIndex <= 112))
    {
        *group = 'd';
        *channel = sourceIndex - 72;
    }
    else if ((sourceIndex >= 113) && (sourceIndex <= 160))
    {
        *group = 'A';
        *channel = sourceIndex - 112;
    }
    else if ((sourceIndex >= 161) && (sourceIndex <= 208))
    {
        *group = 'B';
        *channel = sourceIndex - 160;
    }
}

void Fpga::GetOutputGroupAndChannelByIndex(uint8_t outputIndex, uint8_t* group, uint8_t* channel)
{
    // output-taps
    // 1-16 = XLR-outputs
    // 17-32 = UltraNet/P16-outputs
    // 33-64 = Card-outputs
    // 65-72 = AUX-outputs
    // 73-112 = DSP-inputs
    // 113-160 = AES50A-outputs
    // 161-208 = AES50B-outputs

    if (outputIndex == 0)
    {
        *group = 0;
        *channel = 0;
        return;
    }

    if ((outputIndex >= 1) && (outputIndex <= 16))
    {
        *group = 'x';
        *channel = outputIndex;
    }
    else if ((outputIndex >= 17) && (outputIndex <= 32))
    {
        *group = 'p';
        *channel = outputIndex - 16;
    }
    else if ((outputIndex >= 33) && (outputIndex <= 64))
    {
        *group = 'c';
        *channel = outputIndex - 32;
    }
    else if ((outputIndex >= 65) && (outputIndex <= 72))
    {
        *group = 'a';
        *channel = outputIndex - 64;
    }
    else if ((outputIndex >= 73) && (outputIndex <= 112))
    {
        *group = 'd';
        *channel = outputIndex - 72;
    }
    else if ((outputIndex >= 113) && (outputIndex <= 160))
    {
        *group = 'A';
        *channel = outputIndex - 112;
    }
    else if ((outputIndex >= 161) && (outputIndex <= 208))
    {
        *group = 'B';
        *channel = outputIndex - 160;
    }
}

// void Fpga::fpgaRoutingGetSourceGroupAndChannelByDspChannel(uint8_t dspChannel, uint8_t* group, uint8_t* channel) {
//     // first lets find the connected source to this dspChannel
//     uint8_t sourceIndex = fpgaRoutingGetOutputSource('d', dspChannel);
//     fpgaRoutingGetSourceGroupAndChannelByIndex(sourceIndex, group, channel);
// }

String Fpga::GetInputName(uint8_t group, uint8_t channel)
{
    // Inputs
    //       0 = OFF
    //    1-32 = XLR-inputs
    //   33-64 = Card-inputs
    //   65-72 = AUX-inputs
    //  73-112 = DSP1 Return
    // 113-160 = AES50A-inputs
    // 161-208 = AES50B-inputs

    if (channel == 0)
    {
        return "Off";
    }

    switch (group)
    {
        case 'x': // XLR-Inputs 1-32
            return String("XLR In ") + String(channel);
        case 'c': // Card-Inputs 1-32
            return String("Card In ") + String(channel);
        case 'a': // Aux-Inputs 1-8
            return String("AUX In ") + String(channel);
        case 'd': // DSP-Outputs 1-40
            return String("DSP1 Return ") + String(channel);
        case 'A': // AES50A-Inputs 1-48
            return String("AES50A In ") + String(channel);
        case 'B': // AES50B-Inputs 1-48
            return String("AES50B In ") + String(channel);
    }

    return "";
}

String Fpga::GetInputNameByIndex(uint8_t sourceIndex)
{
    uint8_t group = 0;
    uint8_t channel = 0;
    GetInputGroupAndChannelByIndex(sourceIndex, &group, &channel); // index = 0 .. 208
    return GetInputName(group, channel);
}

// get the output destination name
String Fpga::GetOutputName(uint8_t group, uint8_t channel)
{
    // output-taps
    // 1-16 = XLR-outputs
    // 17-32 = UltraNet/P16-outputs
    // 33-64 = Card-outputs
    // 65-72 = AUX-outputs
    // 73-112 = DSP-inputs
    // 113-160 = AES50A-outputs
    // 161-208 = AES50B-outputs

    if (channel == 0)
    {
        return "Off";
    }

    switch (group)
    {
        case 'x':
            return "XLR Out " + String(channel);
        case 'p':
            return "P16-" + String(channel);
        case 'c':
            return "Card Out " + String(channel);
        case 'a':
            switch (channel)
            {
                case 1 ... 6:
                    return "AUX Out " + String(channel);
                case 7:
                    return String("Monitor L");
                case 8:
                    return String("Monitor R");
            }
            break;
        case 'd':
            return "DSP In " + String(channel);
        case 'A':
            return "AES50A Out " + String(channel);
        case 'B':
            return "AES50B Out " + String(channel);
    }

    return "";
}

String Fpga::GetOutputNameByIndex(uint8_t index)
{
    uint8_t group = 0;
    uint8_t channel = 0;
    GetOutputGroupAndChannelByIndex(index, &group, &channel); // index = 1..208
    return GetOutputName(group, channel);
}

// helper-function to send the audio-routing to the fpga
void Fpga::SendRoutingToFpga(int channel)
{
    if (state->bodyless || config->IsModelAnyWing())
    {
        return;
    }

    uint8_t txData[2] = {0, 0};
    uint8_t rxData[2] = {0, 0};

    // FPGA expects data in this format:
    // 15 14 13 12 11 10 9 8 7 6 5 4 3 2 1 0
    // |------- DATA ------||---- ADDR ----|

    if ((channel >= 0) && (channel < 208))
    {
        // send only one routing-data to FPGA

        uint8_t signalSource = (uint8_t)config->GetUint(ROUTING_FPGA, channel);
        txData[0] = fixInputRoutingForDifferentProductTypes(signalSource);
        txData[1] = fixOutputRoutingForDifferentProductTypes(channel);

        // create the names only if they are really printed
        if (helper->DEBUG_FPGA(DEBUGLEVEL_NORMAL))
        {
            helper->DEBUG_FPGA(DEBUGLEVEL_NORMAL, "SendRoutingToFpga() %s -> %s",
                config->GetParameter(ROUTING_FPGA)->GetFormatedValue(channel).c_str(),
                GetOutputNameByIndex(channel + 1).c_str());
        }

        spi->SendFpgaData(&txData[0], &rxData[0], 2);

        if ((rxData[0] != txData[0]) || (rxData[1] != txData[1]))
        {
            // FPGA is sending the same data back to the i.MX25 at the moment so check the received values against the sent values
            helper->Error("FPGA-Routing: Received values (0x%02x 0x%02x) does not match the sent values (0x%02x 0x%02x)\n", rxData[0], rxData[1], txData[0], txData[1]);
        }
    }
    else
    {
        // send all routing-data to FPGA

        for (uint8_t i = 0; i < 208; i++)
        {
            helper->DEBUG_FPGA(DEBUGLEVEL_TRACE, "send routing data %d", channel + 1);

            uint8_t signalSource = (uint8_t)config->GetUint(ROUTING_FPGA, i);
            txData[0] = fixInputRoutingForDifferentProductTypes(signalSource);
            txData[1] = fixOutputRoutingForDifferentProductTypes(i);
            spi->SendFpgaData(&txData[0], &rxData[0], 2);

            if ((rxData[0] != txData[0]) || (rxData[1] != txData[1]))
            {
                // FPGA is sending the same data back to the i.MX25 at the moment so check the received values against the sent values
                helper->Error("FPGA-Routing: Received values (0x%02x 0x%02x) does not match the sent values (0x%02x 0x%02x)\n", rxData[0], rxData[1], txData[0], txData[1]);
            }
        }
    }
}

bool Fpga::GetConfigBit(uint8_t bitNumber)
{
    return (configData & (1 << bitNumber)) != 0;
}

void Fpga::SetConfigBit(uint8_t bitNumber, bool value)
{
    if (value)
    {
        configData |= (1 << bitNumber);
    }
    else
    {
        configData &= ~(1 << bitNumber);
    }

    // send data to FPGA
    if (state->bodyless || state->raspi)
    {
        return;
    }

    SendConfig();
}

void Fpga::SendConfig()
{
    uint8_t txData[2] = {0, 0};
    uint8_t rxData[2] = {0, 0};
    txData[0] = configData;
    txData[1] = 255; // address
    spi->SendFpgaData(&txData[0], &rxData[0], 2);

    if ((rxData[0] != txData[0]) || (rxData[1] != txData[1]))
    {
        // FPGA is sending the same data back to the i.MX25 at the moment so check the received values against the sent values
        helper->Error("FPGA-ConfigBits: Received values (0x%02x 0x%02x) does not match the sent values (0x%02x 0x%02x)\n", rxData[0], rxData[1], txData[0], txData[1]);
    }
}

void Fpga::AES50SetPhantomPowerState(uint8_t aes50Port, uint8_t channel, bool phantomState)
{
    if (aes50Port > 0 || channel == 0 || channel > 48)
    {
        helper->Error("AES50SetPhantomPowerState: Invalid AES50 port (%d) or channel (%d)!", aes50Port, channel);
        return;
    }

    if (AES50PhantomPowerState[aes50Port][channel - 1] != phantomState)
    {
        AES50PhantomPowerState[aes50Port][channel - 1] = phantomState;
        AES50HeadampChanged = true; // will be sent with the next AES50Tick()
    }
}


void Fpga::AES50SetHeadampGain(uint8_t aes50Port, uint8_t channel, float gain)
{
    if (aes50Port > 0 || channel == 0 || channel > 48)
    {
        helper->Error("AES50SetHeadampGain: Invalid AES50 port (%d) or channel (%d)", aes50Port, channel);
        return;
    }

    // CHANNEL_GAIN allows additional digital trim, but the headamp is limited to -2.0dB ... 45.5dB
    //
    // An S16/SD16 has settings between -2.0dB and 45.5dB in steps of 2.5dB: 0 = -2.0dB and 19 = 45.5dB
    // (a WING uses the same 20 steps, but between -2.5dB and 45.0dB)
    //
    // Always round down, like Adda::SetGain(): DSP1::CalcMissingGain() adds the remaining gain within the DSP
    uint8_t step = (uint8_t)((helper->Saturate(gain, -2.0f, 45.5f) + 2.0f) / 2.5f);

    if (AES50HeadampSteps[aes50Port][channel - 1] != step)
    {
        AES50HeadampSteps[aes50Port][channel - 1] = step;
        AES50HeadampChanged = true; // will be sent with the next AES50Tick()
    }
}

// value for a single channel within the headamp-message: gain in bits 0-4 and phantom power in bit 7
uint8_t Fpga::AES50GetHeadampValue(uint8_t aes50Port, uint8_t channel)
{
    if (aes50Port > 1 || channel == 0 || channel > 48)
    {
        return 0;
    }

    return AES50HeadampSteps[aes50Port][channel - 1] | (AES50PhantomPowerState[aes50Port][channel - 1] ? 0x80 : 0x00);
}


// collect all bytes in a buffer and process a message as soon as it is complete
void Fpga::AES50Receive()
{
    int readBytes;

    do
    {
        // the buffer is bigger than the longest possible message, so there is always some free space left
        // after AES50ProcessRxBuffer()
        readBytes = uart->Rx(&fpgaRxBufferUart[fpgaRxBufferLength], sizeof(fpgaRxBufferUart) - fpgaRxBufferLength);

        if (readBytes > 0)
        {
            fpgaRxBufferLength += readBytes;
            fpgaRxLastDataTime = std::chrono::steady_clock::now();
            AES50ProcessRxBuffer(false);
        }
    } while (readBytes > 0);

    if (readBytes < 0)
    {
        // serial port is not available (anymore) -> the rest of the message will never arrive
        fpgaRxBufferLength = 0;
        return;
    }

    // a message is transmitted without gaps. If the rest is missing for a longer time, some bytes got lost
    // -> dont wait any longer, otherwise the next message would be appended to the incomplete one
    if ((fpgaRxBufferLength > 0) && ((std::chrono::steady_clock::now() - fpgaRxLastDataTime) > std::chrono::milliseconds(FPGA_UART_RX_TIMEOUT_MS)))
    {
        AES50ProcessRxBuffer(true);
    }
}

// process all complete messages within the receive-buffer and keep the begin of an incomplete message.
// discardIncomplete = true: no more data is expected, so remove incomplete messages as well
void Fpga::AES50ProcessRxBuffer(bool discardIncomplete)
{
    uint position = 0;
    uint discardedBytes = 0;

    while (position < fpgaRxBufferLength)
    {
        char* message = &fpgaRxBufferUart[position];
        uint availableBytes = fpgaRxBufferLength - position;

        // the first 8 bytes contain ID, length (in 32-bit words), checksum and the device-characters
        bool headerIsValid = true;
        bool messageIsComplete = false;
        uint messageLength = 0;
        if (availableBytes >= 2)
        {
            messageLength = (uint8_t)message[1] * 4;
            headerIsValid = (messageLength >= 8);
            messageIsComplete = headerIsValid && (availableBytes >= messageLength);
        }

        if (messageIsComplete && AES50CalcChecksum(message, false))
        {
            AES50ProcessMessage(message);
            position += messageLength;
            continue;
        }

        if (headerIsValid && !messageIsComplete && !discardIncomplete)
        {
            // rest of the message is still on its way
            break;
        }

        // this is not the begin of a valid message -> search for it at the next byte
        position++;
        discardedBytes++;
    }

    // move the remaining bytes to the begin of the buffer
    fpgaRxBufferLength -= position;
    if ((position > 0) && (fpgaRxBufferLength > 0))
    {
        memmove(&fpgaRxBufferUart[0], &fpgaRxBufferUart[position], fpgaRxBufferLength);
    }

    if (discardedBytes > 0)
    {
        helper->DEBUG_FPGA(DEBUGLEVEL_VERBOSE, "AES50: discarded %u received bytes (incomplete message or checksum error)", discardedBytes);
    }
}

// process a single, complete message with valid checksum
void Fpga::AES50ProcessMessage(const char* message)
{
    switch (message[0])
    {
        case 0x01:
            // headamp-configuration-message

            break;
        case 0x05:
            // device-type and properties-message
            // Display like this "AES50A: S16 | SD8 | WING | P24"
            {
                String deviceNames = GetAES50DeviceName(message[7]) + " | " + GetAES50DeviceName(message[6]) + " | " + GetAES50DeviceName(message[5]) + " | " + GetAES50DeviceName(message[4]);

                // this message is received periodically, but a changed Mixerparameter triggers a
                // sync of the whole system -> only set it if there is something new
                if (deviceNames != config->GetString(AES50A_DEVICE_NAME))
                {
                    config->Set(AES50A_DEVICE_NAME, deviceNames);
                }
            }

            break;
        case 0x10:
            // device- and channelname-message

            // take the name of the connected device and display it in OMC
            /*
			char AES50ConnectedDeviceName[17];
			AES50ConnectedDeviceName[16] = 0; // terminate string
			memcpy(&AES50ConnectedDeviceName[0], &message[8], 16);
			config->Set(AES50A_DEVICE_NAME, String(AES50ConnectedDeviceName));
			//config->Set(AES50A_DEVICE_NAME, "Message 0x10");
			*/

            break;
        default:
            // unknown message
            //config->Set(AES50A_DEVICE_NAME, "Unknown Message");
            break;
    }
}

// this function is called every 100ms
void Fpga::AES50Tick()
{
    if ((AES50Device < 65) || (AES50Device > 105))
    {
        AES50Device = 65;
    }

    AES50Counter++;

    // read AES50 messages every 500ms
    if ((AES50Counter == 5) || (AES50Counter == 10) || (AES50Counter == 15) || (AES50Counter == 20))
    {
        AES50Receive();
    }

    // send device-properties every 2 seconds
    if (AES50Counter == 10)
    {
        AES50SendDeviceTypeAndProperty();
    }

    // send headamp-controls every 2 seconds, or immediately if something has changed. As this function
    // is called every 100ms, all changes since the last call are sent with a single message
    if (AES50HeadampChanged || (AES50Counter >= 20))
    {
        AES50HeadampChanged = false;
        AES50SendHeadampMessage();
    }

    if (AES50Counter >= 20)
    {
        AES50Counter = 0;

        // flexMode: cycle through all known devices every 4 seconds
        //AES50Device++;
        //if (AES50Device > 105) {
        //	AES50Device = 65;
        //}
    }
}

void Fpga::AES50SendDeviceTypeAndProperty()
{
    fpgaTxBufferUart[0] = 0x05;
    fpgaTxBufferUart[1] = (16 / 4); // message-length in 32-bit words
    fpgaTxBufferUart[2] = 0; // checksum (will be set in AES50CalcChecksum-Function)
    fpgaTxBufferUart[3] = 0; // checksum (will be set in AES50CalcChecksum-Function)

    // AES50-DeviceChars for the last four connected devices
    // (AES50 seems to support up to 6, but only the last 4 are transmitted)
    fpgaTxBufferUart[4] = 0; // fourth device in AES50-chain
    fpgaTxBufferUart[5] = 0; // third device in AES50-chain
    fpgaTxBufferUart[6] = 0; // second device in AES50-chain
    fpgaTxBufferUart[7] = AES50Device; // first device in AES50-chain

    // data[8 .. 13] <- '0' if no headamp-control, '2' if headamp-
    // control is present
    fpgaTxBufferUart[8] = '0'; // AES50 Ch 1-8 have headamp-controls
    fpgaTxBufferUart[9] = '0'; // AES50 Ch 9-16 have headamp-controls
    fpgaTxBufferUart[10] = '0'; // AES50 Ch 17-24 have headamp-controls
    fpgaTxBufferUart[11] = '0'; // AES50 Ch 25-32 have headamp-controls
    fpgaTxBufferUart[12] = '0'; // AES50 Ch 33-40 have headamp-controls
    fpgaTxBufferUart[13] = '0'; // AES50 Ch 41-48 have headamp-controls

    // byte-stuffing to have full divider by 4
    fpgaTxBufferUart[14] = 0x00;
    fpgaTxBufferUart[15] = 0x00;

    // calculate and add checksum to begin of message
    AES50CalcChecksum(&fpgaTxBufferUart[0], true);

    // send data over UART to AES50 IP-core
    AES50Send(&fpgaTxBufferUart[0], 16);
}

void Fpga::AES50SendNames()
{
    fpgaTxBufferUart[0] = 0x10;
    fpgaTxBufferUart[1] = (408 / 4); // message-length in 32-bit words
    fpgaTxBufferUart[2] = 0; // checksum (will be set in AES50CalcChecksum-Function)
    fpgaTxBufferUart[3] = 0; // checksum (will be set in AES50CalcChecksum-Function)

    // AES50-DeviceChars for the last four connected devices
    // (AES50 seems to support up to 6, but only the last 4 are transmitted)
    fpgaTxBufferUart[4] = 0; // fourth device in AES50-chain
    fpgaTxBufferUart[5] = 0; // third device in AES50-chain
    fpgaTxBufferUart[6] = 0; // second device in AES50-chain
    fpgaTxBufferUart[7] = AES50Device; // first device in AES50-chain

    // the next bytes are zero-terminated ASCII-strings.
    // First clear the data-array with zeros
    for (int i = 8; i < 408; i++)
    {
        fpgaTxBufferUart[i] = 0x00;
    }

    // insert zero-terminated device-string of current AES50-device
    sprintf((char*)&fpgaTxBufferUart[8], "X32");

    // from data[24] 48x 8 bytes are sent: 0x02 as "START OF TEXT" followed by
    // the ASCII-Name of the channel (7 chars, filled up with zeros)
    for (int i = 0; i < 48; i++)
    {
        fpgaTxBufferUart[24 + (i * 8)] = 0x02;
        snprintf(&fpgaTxBufferUart[25 + (i * 8)], 7, "IN %u", (uint)(i + 1));
    }
    fpgaTxBufferUart[407] = 0x0A; // add a linefeed at the end

    // calculate and add checksum to begin of message
    AES50CalcChecksum(&fpgaTxBufferUart[0], true);

    // send data over UART to AES50 IP-core
    AES50Send(&fpgaTxBufferUart[0], 408);
}

void Fpga::AES50SendHeadampMessage()
{
    fpgaTxBufferUart[0] = 0x01;
    fpgaTxBufferUart[1] = (60 / 4); // message-length in 32-bit words
    fpgaTxBufferUart[2] = 0; // checksum (will be set in AES50CalcChecksum-Function)
    fpgaTxBufferUart[3] = 0; // checksum (will be set in AES50CalcChecksum-Function)

    // AES50-DeviceChars for the last four connected devices
    // (AES50 seems to support up to 6, but only the last 4 are transmitted)
    fpgaTxBufferUart[4] = 0; // fourth device in AES50-chain
    fpgaTxBufferUart[5] = 0; // third device in AES50-chain
    fpgaTxBufferUart[6] = 0; // second device in AES50-chain
    fpgaTxBufferUart[7] = AES50Device; // first device in AES50-chain

    // now insert gain and phantom power of all 48 channels
    for (int i = 0; i < 48; i++)
    {
        fpgaTxBufferUart[8 + i] = AES50GetHeadampValue(0, i + 1);
    }

    // a single 32-bit word with zeros for finalizing the message
    fpgaTxBufferUart[56] = 0;
    fpgaTxBufferUart[57] = 0;
    fpgaTxBufferUart[58] = 0;
    fpgaTxBufferUart[59] = 0;

    // calculate and add checksum to begin of message
    AES50CalcChecksum(&fpgaTxBufferUart[0], true);

    // send data over UART to AES50 IP-core
    AES50Send(&fpgaTxBufferUart[0], 60);
}

void Fpga::AES50Send(char* data, uint len)
{
    MessageBase* message = new MessageBase();

    if (message->AddRawDataArray(data, len) != 0)
    {
        // message is too long -> dont send an empty message
        helper->Error("AES50Send: message with %u bytes is too long", len);
        delete (message);
        return;
    }

    if (helper->DEBUG_FPGA(DEBUGLEVEL_TRACE))
    {
        printf("DEBUG_FPGA: Transmit: ");
        for (int i = 0; i < message->current_length; i++)
        {
            printf("%c", message->buffer[i]);
        }
        printf("\n");
    }

    uart->Tx(message);

    delete (message);
}

bool Fpga::AES50CalcChecksum(char* buf, bool insertChecksum)
{
    //uint8_t messageID = buf[0];
    uint8_t len = buf[1];
    uint32_t ids4;
    memcpy(&ids4, &buf[4], sizeof(ids4));
    uint16_t cks = (uint16_t)(ids4 >> 16) ^ (uint16_t)(ids4 & 0xFFFF);


    if (len > 2)
    {
        for (int i = 0; i <= (len - 3); i++)
        {
            // buf is not aligned to 4 bytes. The ARM926 does not support unaligned 32-bit access
            // and returns wrong data in this case -> copy the bytes
            uint32_t currentWord;
            memcpy(&currentWord, &buf[8 + (i * 4)], sizeof(currentWord));
            cks -= (uint16_t)(currentWord >> 16) ^ (uint16_t)(currentWord & 0xFFFF);
        }
    }
    uint16_t finalCks = cks ^ 0xFFFF;

    if (insertChecksum)
    {
        // insert calculated checksum into message
        buf[2] = (uint8_t)(finalCks & 0xFF);
        buf[3] = (uint8_t)(finalCks >> 8);

        return true;
    }
    else
    {
        // just compare calculated checksum against message
        return (((uint8_t)buf[2] == (uint8_t)(finalCks & 0xFF)) && ((uint8_t)buf[3] == (uint8_t)(finalCks >> 8)));
    }
}

int Fpga::wrapRingBufferIndex(int index, int bufLen)
{
    if (index < 0)
    {
        return (index + bufLen);
    }
    else if (index >= bufLen)
    {
        return (index - bufLen);
    }
    else
    {
        return index;
    }
}

uint8_t Fpga::fixInputRoutingForDifferentProductTypes(uint8_t signalSource)
{
    uint8_t signalSourceNew = signalSource;

    // check if the signal source is one of the channels which change on different types of X32/M32-models
    if (signalSource >= 1 && signalSource <= 32)
    {
        if (config->IsModelX32FullOrM32())
        {
            // Inputs 1-8 are connected to Board 1
            // Inputs 9-16 are connected to Board 3
            // Inputs 17-24 are connected to Board 0
            // Inputs 25-32 are connected to Board 2

            // so dont change anything for these models as the FPGA is set for this configuration
        }
        else if (config->IsModelX32Compact())
        {
            // Inputs 1-8 are connected to Board 3 (reroute Board 1 to Board 3)
            // Inputs 9-16 are connected to Board 2 (reroute Board 3 to Board 2)

            if (signalSource >= 1 && signalSource <= 16)
            {
                signalSourceNew = signalSource + 16;
            }
            else
            {
                // Inputs 17-32 are not available on the X32Producer, so map them to zero (OFF)
                signalSourceNew = 0;
            }
        }
        else if (config->IsModelX32Producer())
        {
            // Inputs 1-8 are connected to Board 1 (dont change anything)
            // Inputs 9-16 are connected to Board 0 (reroute Board 3 to Board 0)

            if (signalSource >= 1 && signalSource <= 16)
            {
                // XLR-Inputs 1-16 are the same, but 17-32 are the Card-Inputs 1-16
                if (signalSource >= 9 && signalSource <= 16)
                {
                    signalSourceNew = signalSource + 8; // reroute Board 3 to Board 0
                }
            }
            else
            {
                // Inputs 17-32 are not available on the X32Rack, so map them to zero (OFF)
                signalSourceNew = 0;
            }
        }
        else if (config->IsModelX32Rack())
        {
            // my rack seems to have the same routing as the X32Fullsize, so dont change anything for these models as the FPGA is set for this configuration
            if (signalSource >= 17 && signalSource <= 32)
            {
                // Inputs 17-32 are not available on the X32Rack, so map them to zero (OFF)
                signalSourceNew = 0;
            }
        }
        else if (config->IsModelX32Core())
        {
            // we do not have analog inputs at all, so map all XLR-Inputs to zero (OFF)
            signalSourceNew = 0;
        }
    }

    if (helper->DEBUG_FPGA(DEBUGLEVEL_TRACE))
    {
        printf("fixInputRoutingForDifferentProductTypes: %d -> %d\n", signalSource, signalSourceNew);
    }

    return signalSourceNew;
}

uint8_t Fpga::fixOutputRoutingForDifferentProductTypes(uint8_t signalSink)
{
    uint8_t signalSinkNew = signalSink;

    // check if the signal sink is one of the channels which change on different types of X32/M32-models
    if (signalSink >= 0 && signalSink <= 15)
    {
        if (config->IsModelX32FullOrM32())
        {
            // do nothing, all boards are connected as they should
        }
        else if (config->IsModelX32CompactOrM32R() || config->IsModelX32Rack())
        {
            if (signalSink >= 0 && signalSink <= 7)
            {
                signalSinkNew = signalSink + 8;
            }
            else
            {
                signalSinkNew = 0; // Outputs 9-16 are not available on the X32Compact, so map them to zero (OFF)
            }
        }
        else if (config->IsModelX32Producer())
        {
            // for now dont change the routing for the X32Producer, but we should check if the routing is correct for this model
        }
        else if (config->IsModelX32Core())
        {
            // we do not have analog outputs at all, so dont change the sink
            signalSinkNew = 0; // Outputs 1-16 are not available on the X32Core, so map them to zero (OFF)
        }
    }

    if (helper->DEBUG_FPGA(DEBUGLEVEL_TRACE))
    {
        printf("fixOutputRoutingForDifferentProductTypes: %d -> %d\n", signalSink, signalSinkNew);
    }

    return signalSinkNew;
}

String Fpga::GetAES50DeviceName(uint8_t deviceChar)
{
    switch (deviceChar)
    {
        case 0:
            // no device connected
            return "n/a";
            break;
        case 32: // 0x20
            // no device connected
            return "n/a";
            break;
        case 65:
            return "S16";
            break;
        case 66:
            return "X32 Compact";
            break;
        case 67:
            return "X32";
            break;
        case 68:
            return "DL251";
            break;
        case 69:
            return "DL251HA";
            break;
        case 70:
            return "S16 B";
            break;
        case 73:
            return "X32 Producer";
            break;
        case 74:
            return "X32 Rack";
            break;
        case 75:
            return "X32 Core";
            break;
        case 76:
            return "M32";
            break;
        case 77:
            return "M32 Rack";
            break;
        case 78:
            return "DL16";
            break;
        case 79:
            return "DL16B";
            break;
        case 80:
            return "SD16";
            break;
        case 81:
            return "SD16B";
            break;
        case 82:
            return "SD8";
            break;
        case 83:
            return "SD8B";
            break;
        case 87:
            return "S32";
            break;
        case 88:
            return "S32B";
            break;
        case 89:
            return "DL32";
            break;
        case 90:
            return "DL32B";
            break;
        case 91:
            return "WING";
            break;
        case 92:
            return "WING Compact";
            break;
        case 93:
            return "WING Compact";
            break;
        case 94:
            return "WING Rack";
            break;
        case 95:
            return "WING Black";
            break;
        case 97:
            return "M32 Compact";
            break;
        case 98:
            return "DP48";
            break;
        case 99:
            return "HUB4";
            break;
        case 100:
            return "DL8";
            break;
        case 101:
            return "DL8B";
            break;
        case 103:
            return "P24 Hub";
            break;
        case 104:
            return "P24 Hub";
            break;
        default:
            return "0x" + String(deviceChar, HEX);
            break;
    }
}

}
