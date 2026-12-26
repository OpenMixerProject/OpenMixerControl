#include "surface-controller-xm32.h"
#include "helper.h"
#include "surfaceelement.h"

namespace OMC
{

SurfaceControllerXM32::SurfaceControllerXM32(X32BaseParameter* basepar) : SurfaceController(basepar)
{
    uart = new Uart(basepar);

    if (state->bodyless)
    {
        /*

        How to connect x32ctrl bodyless mode to a X32 runnig Linux:

        Developer PC
        ############

        // create two virtual serial ports and connect them together as bridge
        # socat -d -d pty,raw,link=/tmp/ttyLocal,echo=0 pty,raw,link=/tmp/ttyRemote,echo=0

        // start netcat server on port 10000
        # nc -l 10000 </tmp/ttyRemote >/tmp/ttyRemote

        X32
        ###

        // set serial to 115200 baud
        # stty -F /dev/ttymxc1 115200 raw -echo -echoe -echok

        // start netcat client to transmit/receive serial from/to devloper pc
        # nc <ip of Developer PC> 10000 </dev/ttymxc1 >/dev/ttymxc1

        Developer PC
        ############

        // start x32ctrl with bodyless commandline parameter "-b"
        # x32ctrl -b

        */

        uart->Open("/tmp/ttyLocal", 115200, true);
    }
    else if (state->raspi)
    {
        uart->Open("/dev/ttyUSB0", 115200, true);
    }
    else
    {
        uart->Open("/dev/ttymxc1", 115200, true);
    }
}

/*
    Data from the surface:

        FE 88                   BoardId (0x80 + id), valid for all following packages
        66 01 FB 00 FE 12       long package:  class, index, value (LSB), value (MSB), 0xFE, checksum
        62 00 98 FE 33          short package: class, index, value, 0xFE, checksum

    The packages can be split at any position over several UART-readings, for example:

        this run         66 01 FB 00 FE 12 | 66 02
        next run         46 02 FE 44 | 66 03 D6 02 FE 33

    So every byte is put into a small state-machine, which keeps its state until the next reading.

    Caution: the value itself can be 0xFE as well (e.g. an encoder turned two steps to the left or the
    LSB of a fader). There is no package without a value, so a 0xFE at the third position is always data.
*/
void SurfaceControllerXM32::ProcessUartData()
{
    int bytesToProcess = uart->Rx(&surfaceBufferUart[0], sizeof(surfaceBufferUart));

    if (bytesToProcess <= 0)
    {
        return;
    }

    if (helper->DEBUG_SURFACE(DEBUGLEVEL_TRACE))
    {
        printf("DEBUG_SURFACE: ");
        for (int i = 0; i < bytesToProcess; i++)
        {
            printf("%02X ", (uint8_t)surfaceBufferUart[i]); // empfangene Bytes als HEX-Wert ausgeben
        }
        printf("\n");
    }

    for (int i = 0; i < bytesToProcess; i++)
    {
        ProcessSurfaceByte((uint8_t)surfaceBufferUart[i]);
    }
}

void SurfaceControllerXM32::ProcessSurfaceByte(uint8_t data)
{
    switch (surfaceParserState)
    {
        case SurfaceParserState::BoardId:
            switch (data & 0x7F)
            {
                case 0:
                case 1:
                case 4:
                case 5:
                case 8:
                    receivedBoardId = data & 0x7F;
                    break;
            }
            if (data != 0xFE)
            {
                surfaceParserState = SurfaceParserState::Package;
            }
            return;

        case SurfaceParserState::Checksum:
            surfaceParserState = SurfaceParserState::Package;
            surfacePacketLength = 0;

            // TODO: reject packages with wrong checksum
            if ((data == surfaceExpectedChecksum) ||
                ((data != 0xFE) && (data != 'f') && (data != 'b') && (data != 'e')))
            {
                return;
            }
            // this package had no checksum -> data is already the first byte of the next package
            break;

        case SurfaceParserState::Resync:
            // more bytes than expected -> ignore everything until end of package
            if (data == 0xFE)
            {
                surfaceExpectedChecksum = 0;
                surfaceParserState = SurfaceParserState::Checksum;
            }
            return;

        case SurfaceParserState::Package:
            break;
    }

    if ((data == 0xFE) && (surfacePacketLength == 0))
    {
        surfaceParserState = SurfaceParserState::BoardId;
        return;
    }

    if ((data == 0xFE) && (surfacePacketLength >= 3))
    {
        // end of package
        ProcessSurfacePackage();
        surfaceParserState = SurfaceParserState::Checksum;
        return;
    }

    if (surfacePacketLength >= SURFACE_MAX_PACKET_DATA)
    {
        surfacePacketLength = 0;
        surfaceParserState = SurfaceParserState::Resync;
        return;
    }

    surfacePacketBuffer[surfacePacketLength++] = data;
}

void SurfaceControllerXM32::ProcessSurfacePackage()
{
    uint8_t receivedClass = surfacePacketBuffer[0];
    uint8_t receivedIndex = surfacePacketBuffer[1];
    uint16_t receivedValue = surfacePacketBuffer[2]; // short package - uint8_t

    if (surfacePacketLength == 4)
    {
        // long package - uint16_t, for example fader value
        receivedValue |= (uint16_t)surfacePacketBuffer[3] << 8;
    }

    // same calculation as in calculateChecksum()
    int32_t sum = 0xFE - receivedBoardId - (surfacePacketLength - 2);
    for (uint8_t i = 0; i < surfacePacketLength; i++)
    {
        sum -= surfacePacketBuffer[i];
    }
    surfaceExpectedChecksum = sum & 0x7F;

    // only process valid packages
    if ((receivedClass != 'f') && (receivedClass != 'b') && (receivedClass != 'e'))
    {
        return;
    }

    helper->DEBUG_SURFACE(DEBUGLEVEL_TRACE, "Callback: BoardId 0x%02X, Class 0x%02X, Index 0x%02X, Value 0x%04X", receivedBoardId, receivedClass, receivedIndex, receivedValue);
    if (surfaceCallback)
    {
        surfaceCallback(callbackArg, (OMC_BOARD)receivedBoardId, (char)receivedClass, receivedIndex, receivedValue);
    }
}

void SurfaceControllerXM32::Tick100ms()
{
    Blink();
}

void SurfaceControllerXM32::SendData(MessageBase* message, bool addChecksum)
{
    message->AddRawByte(0xFE); // Endbyte

    if (addChecksum)
    {
        char checksum = 0;
        if (message->current_length >= 2)
        { // at least start- and end-byte
            checksum = calculateChecksum(message->buffer, message->current_length);
        }

        // add checksum to message and send data via serial-port
        message->AddRawByte(checksum);
    }

    uart->Tx(message);
}

// incoming message has the form: 0xFE 0x8i Class Index Data[] 0xFE
// Checksum is calculated using the following equation:
// chksum = ( 0xFE - i - class - index - sumof(data[]) - sizeof(data[]) ) and 0x7F
uint8_t SurfaceControllerXM32::calculateChecksum(const char* data, uint16_t len)
{
    // a single message can contain up to max. 64 chars
    int32_t sum = 0xFE;
    for (uint16_t i = 0; i < (len - 1); i++)
    {
        sum -= (uint8_t)data[i];
    }
    sum -= (len - 3); // remove 2-byte HEADER (0xFE 0x8i) and 1-byte end (0xFE)

  // write the calculated sum to the last element of the array
    return (sum & 0x7F);
}


void SurfaceControllerXM32::Reset()
{
    // surface lost its state -> send all meters again
    memset(&meterRefresh[0][0], 0, sizeof(meterRefresh));

    FaderReset();
    FaderReset();
}

void SurfaceControllerXM32::Blink()
{
    if (blinkwait == 0)
    {
        blinkstate = !blinkstate;

        for (SurfaceElementId buttonId : blinklist)
        {
            SurfaceElement* button = config->GetSurfaceElement(buttonId);
            if (button == 0)
            {
                continue;
            }
            SetLedRaw((uint)button->GetBoard(), (uint)button->GetIndex(), blinkstate);
        }

        blinkwait = 5;
    }

    blinkwait--;
}


void SurfaceControllerXM32::FaderReset()
{
    // Reset touchcontrol wait time
    for (uint8_t faderindex = 0; faderindex < XM32_MAX_FADERS; faderindex++)
    {
        faders[faderindex].wait = 0;
    }

    // Reset position of faders
    uint8_t maxfaderindex = 0;
    if (config->IsModelX32FullOrM32())
    {
        maxfaderindex = XM32_MAX_FADERS;
    }
    if (config->IsModelX32CompactOrProducerOrM32R())
    {
        maxfaderindex = XM32_MAX_FADERS - 8;
    }

    for (uint8_t faderindex = 0; faderindex < maxfaderindex; faderindex++)
    {
        faders[faderindex].position_real = 0;
        SetFaderRaw(GetBoardId(faderindex), GetFaderId(faderindex), 0);
    }
}

void SurfaceControllerXM32::SetFader(uint8_t boardId, uint8_t index, uint16_t position)
{
    uint8_t faderindex = GetChannelstripIndex(boardId, index);
    if (faderindex >= XM32_MAX_FADERS)
    {
        return;
    }
    helper->DEBUG_SURFACE(DEBUGLEVEL_VERBOSE, "Want to move fader at index %d to %d", faderindex, position);
    faders[faderindex].position_wanted = position;
}

void SurfaceControllerXM32::FaderMoved(uint8_t boardId, uint8_t index, uint16_t value)
{
    uint8_t faderindex = GetChannelstripIndex(boardId, index);
    if (faderindex >= XM32_MAX_FADERS)
    {
        return;
    }
    helper->DEBUG_SURFACE(DEBUGLEVEL_VERBOSE, "Fader at index %d moved to %d", faderindex, value);
    faders[faderindex].position_wanted = value;
    faders[faderindex].position_real = value;
    faders[faderindex].wait = 10; // wait 100x 10ms
}

void SurfaceControllerXM32::Touchcontrol()
{
    uint8_t maxfaderindex = 0;
    if (config->IsModelX32FullOrM32())
    {
        maxfaderindex = XM32_MAX_FADERS;
    }
    if (config->IsModelX32CompactOrProducerOrM32R())
    {
        maxfaderindex = XM32_MAX_FADERS - 8;
    }

    for (uint8_t faderindex = 0; faderindex < maxfaderindex; faderindex++)
    {
        if (faders[faderindex].wait > 0)
        {
            faders[faderindex].wait--;
            helper->DEBUG_SURFACE(DEBUGLEVEL_TRACE, "Reduced wait time on fader at index %d to %d", faderindex, faders[faderindex].wait);
        }
        else if (faders[faderindex].position_real != faders[faderindex].position_wanted)
        {
            helper->DEBUG_SURFACE(DEBUGLEVEL_VERBOSE, "Move fader at index %d from %d to %d", faderindex, faders[faderindex].position_real, faders[faderindex].position_wanted);
            faders[faderindex].position_real = faders[faderindex].position_wanted;
            SetFaderRaw(GetBoardId(faderindex), GetFaderId(faderindex), faders[faderindex].position_wanted);
        }
    }
}

uint8_t SurfaceControllerXM32::GetChannelstripIndex(uint8_t boardId, uint8_t index)
{
    switch (boardId)
    {
        case X32_BOARD_L:
            return index;
        case X32_BOARD_M: // only X32 Full
            return index + 8;
        case X32_BOARD_R:
            return index + (config->IsModelX32FullOrM32() ? 16 : 8);  // 16 - X32 Full, 8 - X32 Compact/Producer
        default:
            return 0;
    }
}

uint8_t SurfaceControllerXM32::GetBoardId(uint8_t faderindex)
{
    if (config->IsModelX32FullOrM32())
    {
        if (faderindex < 8)
        {
            return X32_BOARD_L;
        }
        if (faderindex < 16)
        {
            return X32_BOARD_M;
        }
        return X32_BOARD_R;
    }

    if (config->IsModelX32CompactOrProducerOrM32R())
    {
        if (faderindex < 8)
        {
            return X32_BOARD_L;
        }
        return X32_BOARD_R;
    }

    return 0;
}

uint8_t SurfaceControllerXM32::GetFaderId(uint8_t faderindex)
{
    if (config->IsModelX32FullOrM32())
    {
        if (faderindex < 8)
        {
            return faderindex;
        }
        if (faderindex < 16)
        {
            return faderindex - 8;
        }
        return faderindex - 16;
    }

    if (config->IsModelX32CompactOrProducerOrM32R())
    {
        if (faderindex < 8)
        {
            return faderindex;
        }
        return faderindex - 8;
    }

    return 0;
}

// position = 0x0000 ... 0x0FFF
void SurfaceControllerXM32::SetFaderRaw(uint8_t boardId, uint8_t index, uint16_t position)
{
    SurfaceMessage message;
    message.AddDataByte(0x80 + boardId); // start message for specific boardId
    message.AddDataByte('F'); // class: F = Fader
    message.AddDataByte(index); // index
    message.AddDataByte((position & 0xFF)); // LSB
    message.AddDataByte((char)((position & 0x0F00) >> 8)); // MSB

    helper->DEBUG_SURFACE(DEBUGLEVEL_TRACE, "Set fader position on board %d at index %d to %d", boardId, index, position);

    SendData(&message, true);
}

void SurfaceControllerXM32::SetLedRaw(uint board, uint index, bool ledOn)
{
    helper->DEBUG_SURFACE(DEBUGLEVEL_VERBOSE, "SetLedRaw() -> Board %d, Index %d, State %s", board, index, ledOn ? "On" : "Off");

    SurfaceMessage message;
    message.AddDataByte(0x80 + board);
    message.AddDataByte('L');  // class: L = LED
    message.AddDataByte(0x80); // index - fixed at 0x80 for LEDs
    if (ledOn)
    {
        message.AddDataByte(index + 0x80); // turn LED on
    }
    else
    {
        message.AddDataByte(index); // turn LED off
    }
    SendData(&message, true);
}

void SurfaceControllerXM32::SetMeterLed(uint8_t boardId, uint8_t index, uint8_t leds)
{
    // boardId = 0, 1, 4, 5, 8
    // index = 0 ... 8
    // leds = 8-bit bitwise (bit 0=-60dB ... 4=-6dB, 5=Clip, 6=Gate, 7=Comp)

    // send only changed values (and a refresh from time to time)
    if ((boardId < METER_BOARDS) && (index < METER_INDEXES))
    {
        if ((meterRefresh[boardId][index] > 0) && (meterLeds[boardId][index] == leds))
        {
            meterRefresh[boardId][index]--;
            return;
        }
        meterLeds[boardId][index] = leds;
        meterRefresh[boardId][index] = SURFACE_METER_REFRESH;
    }

    // 0xFE, 0x8i, class, index, data[], 0xFE, chksum
    // 0x4C, index, leds.b[]
    SurfaceMessage message;
    message.AddDataByte(0x80 + boardId); // start message for specific boardId
    message.AddDataByte('M'); // class: M = Meter
    message.AddDataByte(index); // index
    message.AddDataByte(leds);
    SendData(&message, true);
}

void SurfaceControllerXM32::SetLcd(LcdData* p_data, uint p_textCount)
{
    SurfaceMessage message;
    message.AddDataByte(0x80 + p_data->boardId);
    message.AddDataByte('D'); // class: D = Display
    message.AddDataByte(p_data->lcdIndex);
    message.AddDataByte((p_data->color) & 0x0F);
    message.AddDataByte(p_data->icon.icon);
    message.AddDataByte(p_data->icon.x);
    message.AddDataByte(p_data->icon.y);
    for (int i = 0; i < p_textCount; i++)
    {
        // size and length share one byte: 0x00 = small, 0x20 = large -> maximum of 31 characters
        String text = p_data->texts[i].text.substring(0, 31);
        message.AddDataByte(p_data->texts[i].size + text.length()); // size + textLength
        message.AddDataByte(p_data->texts[i].x);
        message.AddDataByte(p_data->texts[i].y);
        message.AddString(text.c_str()); // this is ASCII, so we can omit byte-stuffing
    }
    SendData(&message, true);
}

void SurfaceControllerXM32::SetLed(SurfaceElementId buttonOrLed, bool ledOn, bool blink)
{
    if (blink)
    {
        blinklist.insert(buttonOrLed);
    }
    else
    {
        if (!blinklist.empty())
        {
            set<SurfaceElementId>::iterator it = blinklist.find(buttonOrLed);
            if (it != blinklist.end())
            {
                blinklist.erase(it);
            }
        }
    }

    SurfaceElement* element = config->GetSurfaceElement(buttonOrLed);
    if (element == 0)
    {
        return;
    }
    SetLedRaw((uint)element->GetBoard(), (uint)element->GetIndex(), ledOn);
}
}
