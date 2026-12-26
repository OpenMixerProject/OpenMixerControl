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

#include "adda.h"

#include "adda-message.h"

namespace OMC
{

Adda::Adda(X32BaseParameter* basepar) : X32Base(basepar)
{
    helper->Log("Mute ADDA-Boards\n");
    SetMuteAll(true);

    uart = new Uart(basepar);
    addaPacketBufLen = 0;
}

void Adda::Init()
{
    const uint16_t speed = 38400;
    String serial;

    if (state->bodyless)
    {

        /*

        How to connect x32ctrl bodyless mode to a X32 runnig Linux:

        Developer PC
        ############

        // create two virtual serial ports and connect them together as bridge
        # socat -d -d pty,raw,link=/tmp/ttyLocalAdda,echo=0 pty,raw,link=/tmp/ttyRemoteAdda,echo=0

        // start netcat server on port 10001
        # nc -l 10001 </tmp/ttyRemoteAdda >/tmp/ttyRemoteAdda

        X32
        ###

		// Load FPGA-Bitstream to enable the serial ADDA communication
		# x32ctrl --X xilinx.bit
		// stop x23ctrl after that to free the serial ports!

        // set serial to 38400 baud
        # stty -F /dev/ttymxc2 38400 raw -echo -echoe -echok

        // start netcat client to transmit/receive serial from/to devloper pc
        # nc <ip of Developer PC> 10001 </dev/ttymxc2 >/dev/ttymxc2

        Developer PC
        ############

        // start x32ctrl with bodyless commandline parameter "-b"
        # x32ctrl -b

        */


        serial = "/tmp/ttyLocalAdda";
    }
    else if (state->raspi)
    {
        //serial = "/dev/ttymxc2";
        return;
    }
    else
    {
        serial = "/dev/ttymxc2";
    }

    helper->DEBUG_ADDA(DEBUGLEVEL_NORMAL, "opening %s with %d baud", serial.c_str(), speed);
    uart->Open(serial.c_str(), speed, true);

    // send identification-commands to all possible boards
    addaBoards[ADDA_BOARD_XLR_IN_0] = SendReceive("*0I#"); // XLR IN
    addaBoards[ADDA_BOARD_XLR_IN_1] = SendReceive("*1I#"); // XLR IN
    addaBoards[ADDA_BOARD_XLR_IN_2] = SendReceive("*2I#"); // XLR IN
    addaBoards[ADDA_BOARD_XLR_IN_3] = SendReceive("*3I#"); // XLR IN
    addaBoards[ADDA_BOARD_XLR_OUT_0] = SendReceive("*4I#"); // XLR OUT
    addaBoards[ADDA_BOARD_XLR_OUT_1] = SendReceive("*5I#"); // XLR OUT
    addaBoards[ADDA_BOARD_EXPANSION] = SendReceive("*8I#"); // Expansion-Card
    addaBoards[ADDA_BOARD_EXPANSION_RETURN] = SendReceive("*8R#"); // Check if Expansion-Card has return?!?

    // set gains to -2dB and turnoff phantom-power
    // do always send to all possible boards, like the original firmware
    for (uint8_t board = 0; board < 4; board++)
    {
        for (uint8_t channel = 0; channel < 8; channel++)
        {
            Send((String("*") + board + "G" + channel + "0000#").c_str());
        }
    }

    // initialize the 8ch-input-boards
    if (HasXlrIn0())
        SendReceive("*0R:W018B#");
    if (HasXlrIn1())
        SendReceive("*1R:W018B#");
    if (HasXlrIn2())
        SendReceive("*2R:W018B#");
    if (HasXlrIn3())
        SendReceive("*3R:W018B#");

    // initialize the 8ch-output-boards
    if (HasXlrOut0())
        SendReceive("*4R:W0281C0:W0800:W0280#");
    if (HasXlrOut1())
        SendReceive("*5R:W0281C0:W0800:W0280#");

    SetSamplerate(config->GetUint(MP_ID::SAMPLERATE));

    usleep(20000); // wait 20ms
}

String Adda::GetXlrIn0()
{
    return addaBoards[ADDA_BOARD_XLR_IN_0];
}

bool Adda::HasXlrIn0()
{
    return GetXlrIn0().length() > 0;
}

String Adda::GetXlrIn1()
{
    return addaBoards[ADDA_BOARD_XLR_IN_1];
}

bool Adda::HasXlrIn1()
{
    return GetXlrIn1().length() > 0;
}

String Adda::GetXlrIn2()
{
    return addaBoards[ADDA_BOARD_XLR_IN_2];
}

bool Adda::HasXlrIn2()
{
    return GetXlrIn2().length() > 0;
}

String Adda::GetXlrIn3()
{
    return addaBoards[ADDA_BOARD_XLR_IN_3];
}

bool Adda::HasXlrIn3()
{
    return GetXlrIn3().length() > 0;
}

String Adda::GetXlrOut0()
{
    return addaBoards[ADDA_BOARD_XLR_OUT_0];
}

bool Adda::HasXlrOut0()
{
    return GetXlrOut0().length() > 0;
}

String Adda::GetXlrOut1()
{
    return addaBoards[ADDA_BOARD_XLR_OUT_1];
}

bool Adda::HasXlrOut1()
{
    return GetXlrOut1().length() > 0;
}

String Adda::GetExpansion()
{
    return addaBoards[ADDA_BOARD_EXPANSION];
}

bool Adda::HasExpansion()
{
    return GetExpansion().length() > 0;
}


void Adda::SetSamplerate(uint32_t samplerate)
{
    helper->DEBUG_ADDA(DEBUGLEVEL_NORMAL, "Set samplerate to %d", samplerate);

    if (samplerate == 44100)
    {
        SendReceive("*8R#*8C40U#");
    }
    else if (samplerate == 48000)
    {
        SendReceive("*8R#*8C80U#");
    }
    else if (samplerate == 96000)
    {
        // currently unknown, but the X32 is able to handle 96kHz for sure
    }
    else
    {
        // unsupported sample-rate
    }

    helper->DEBUG_ADDA(DEBUGLEVEL_VERBOSE, "send initialization-commands to all boards");
    SendReceive("*9R0#");
    SendReceive("*9AF#");
    SendReceive("*9AN#");
    SendReceive("*9AN#");
    SendReceive("*9AN#");
    SendReceive("*9AN#");
    SendReceive("*9AN#");
    SendReceive("*9AN#");
    SendReceive("*9N0#");
}

void Adda::SetGain(uint8_t boardId, uint8_t channel, float gain, bool phantomPower)
{
    helper->DEBUG_ADDA(DEBUGLEVEL_NORMAL, "SetGain: Board=%d Channel=%d Gain=%f Phantom=%d)", boardId, channel, (double)gain, phantomPower);

    if ((boardId >= 4) || (channel < 1) || (channel > 8))
    {
        return;
    }

    String message;

    message += '*';
    message += (char)(boardId + 0x30); // convert to ASCII-number
    message += 'G';
    message += (char)((channel - 1) + 0x30); // convert to ASCII-number

    // convert gain-value between -2dB and +45.5dB to three-digit value
    char buf[4];
    uint8_t gainHardware;
    if (gain < -2.0f)
    {
        gainHardware = 0;
    }
    else if (gain > 45.5f)
    {
        gainHardware = 19;
    }
    else
    {
        gainHardware = (uint8_t)((gain + 2.0f) / 2.5f); // gain is between -2dB and +45.5dB in 2.5dB steps
    }

    sprintf(buf, "%03d", gainHardware);

    message += &buf[0];

    if (phantomPower)
    {
        message += '1';
    }
    else
    {
        message += '0';
    }
    message += '#';

    // send UART-message only when changes occur
    if (lastGainCommand[boardId][channel - 1] == message)
    {
        return;
    }
    lastGainCommand[boardId][channel - 1] = message;

    Send(message);
}

// send without waiting for the response of the individual component
void Adda::Send(String cmd)
{
    AddaMessage* message = new AddaMessage();

    message->AddString(cmd.c_str());

    if (helper->DEBUG_ADDA(DEBUGLEVEL_TRACE))
    {
        printf("DEBUG_ADDA: Transmit: ");
        for (int i = 0; i < message->current_length; i++)
        {
            printf("%c", message->buffer[i]);
        }
        printf("\n");
    }

    uart->Tx(message);

    delete (message);
}

// searches the received data for the next message in the form "*...#"
// returns false if there is no complete message available. The state is kept, so a message
// can be split over several UART-readings and one reading can contain several messages
bool Adda::GetNextMessage(String* message)
{
    if (addaBufferUartPos >= addaBufferUartLen)
    {
        // everything is processed -> read new data
        addaBufferUartPos = 0;
        addaBufferUartLen = uart->Rx(&addaBufferUart[0], sizeof(addaBufferUart));

        if (addaBufferUartLen <= 0)
        {
            // no data (0) or UART not opened (-1)
            addaBufferUartLen = 0;
            return false;
        }

        if (helper->DEBUG_ADDA(DEBUGLEVEL_TRACE))
        {
            printf("Received %d Bytes\n", addaBufferUartLen);
            for (int i = 0; i < addaBufferUartLen; i++)
            {
                printf("%c", addaBufferUart[i]);
            }
            printf("\n");
            fflush(stdout);
        }
    }

    while (addaBufferUartPos < addaBufferUartLen)
    {
        char currentByte = addaBufferUart[addaBufferUartPos++];

        if (currentByte == '*')
        {
            // begin of a new message -> drop everything that was received before
            addaPacketBufLen = 0;
        }
        else if (addaPacketBufLen == 0)
        {
            // we are still waiting for the begin of a message
            continue;
        }

        if (addaPacketBufLen >= ADDA_MAX_PACKET_LENGTH)
        {
            // message is too long -> drop it and wait for the next one
            addaPacketBufLen = 0;
            continue;
        }
        addaPacketBuffer[addaPacketBufLen++] = currentByte;

        if (currentByte == '#')
        {
            // message is complete: copy it including * and # as 0-terminated string
            char payload[ADDA_MAX_PACKET_LENGTH + 1];
            memcpy(&payload[0], &addaPacketBuffer[0], addaPacketBufLen);
            payload[addaPacketBufLen] = '\0';
            addaPacketBufLen = 0;

            *message = payload;
            return true;
        }
    }

    return false;
}

// receive without sending data (e.g. reading current state of X-LIVE-Card)
// returns an empty string if there is no (more) message available
String Adda::Receive()
{
    String answer;

    GetNextMessage(&answer);

    return answer;
}

// Send data and wait for the response of the individual component
// Caution: this function blocks the whole system for up to 10ms!
String Adda::SendReceive(String cmd)
{
    String answer;

    FlushRxBuffer();
    Send(cmd);

    unsigned int waitForMessage = 10; // wait maximum timeoutMs ms
    while (waitForMessage > 0)
    {
        helper->DEBUG_ADDA(DEBUGLEVEL_TRACE, "Waiting for Message from ADDA-Boards, Counter: %d", waitForMessage);

        while (GetNextMessage(&answer))
        {
            // SetGain() is not waiting for its response. So the (late) response of one of the
            // input-boards 0...3 could be received here -> ignore it, if we are talking to another board
            if ((answer[1] >= '0') && (answer[1] <= '3') && (answer[1] != cmd[1]))
            {
                continue;
            }

            helper->DEBUG_ADDA(DEBUGLEVEL_VERBOSE, "%s --> %s", cmd.c_str(), answer.c_str());
            return answer;
        }

        waitForMessage--;
        usleep(1000); // wait 1 ms
    }

    // No Answer
    helper->DEBUG_ADDA(DEBUGLEVEL_VERBOSE, "%s --> No Answer", cmd.c_str());
    return "";
}

void Adda::FlushRxBuffer()
{
    // flush receivebuffer
    uart->FlushRxBuffer();
    addaBufferUartLen = 0;
    addaBufferUartPos = 0;
    addaPacketBufLen = 0;
}

// Mute all ADDA boards
void Adda::SetMuteAll(bool muted)
{
    int fd = open("/sys/class/leds/audio_mute/brightness", O_WRONLY);
    if (fd < 0)
    {
        return;
    }

    if (muted)
    {
        write(fd, "1", 1);
    }
    else
    {
        write(fd, "0", 1);
    }
    close(fd);
}

int8_t Adda::GetXlrInBoardId(uint8_t channel)
{
    // we have up to 4 boards. Now we have to find the right BoardId for the desired channel

    if (config->IsModelX32FullOrM32())
    {
        if ((channel >= 1) && (channel <= 8))
        {
            return ADDA_BOARD_XLR_IN_1;
        }
        else if ((channel >= 9) && (channel <= 16))
        {
            return ADDA_BOARD_XLR_IN_3;
        }
        else if ((channel >= 17) && (channel <= 24))
        {
            return ADDA_BOARD_XLR_IN_0;
        }
        else if ((channel >= 25) && (channel <= 32))
        {
            return ADDA_BOARD_XLR_IN_2;
        }
    }

    if (config->IsModelX32CompactOrProducerOrM32R())
    {
        if ((channel >= 1) && (channel <= 8))
        {
            return ADDA_BOARD_XLR_IN_3;
        }
        else if ((channel >= 9) && (channel <= 16))
        {
            return ADDA_BOARD_XLR_IN_2;
        }
    }

    if (config->IsModelX32Rack())
    {
        if ((channel >= 1) && (channel <= 8))
        {
            return ADDA_BOARD_XLR_IN_1;
        }
        else if ((channel >= 9) && (channel <= 16))
        {
            return ADDA_BOARD_XLR_IN_0;
        }
    }

    return -1;
}

}
