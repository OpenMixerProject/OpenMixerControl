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

#include "../lib_ext/doctest/doctest/doctest.h"
#include <errno.h>
#include "uart.h"
#include "base-parameter.h"

namespace OMC
{

Uart::Uart(X32BaseParameter* basepar) : X32Base(basepar) {}


int Uart::Open(const char* ttydev, uint32_t baudrate, bool raw)
{

    if (state->bodyless && !state->bodyless_with_surface_and_adda)
    {
        return 1;
    }

    struct termios tty;

    fd = open(ttydev, O_RDWR | O_NOCTTY | O_NDELAY);
    if (fd < 0)
    {
        helper->DEBUG_UART(DEBUGLEVEL_NORMAL, "Error opening serial-port!");
        return 1;
    }

    if (tcgetattr(fd, &tty) != 0)
    {
        helper->DEBUG_UART(DEBUGLEVEL_NORMAL, "Error reading serial-port-attributes!");
        Close();
        return 1;
    }

    if (raw)
    {
        // https://ftp.gnu.org/old-gnu/Manuals/glibc-2.2.3/html_chapter/libc_17.html
        // from Exmaple: int cfmakeraw (struct termios *termios-p)
        tty.c_iflag &= ~(IGNBRK | BRKINT | PARMRK | ISTRIP | INLCR | IGNCR | ICRNL | IXON);
        tty.c_oflag &= ~OPOST;
        tty.c_lflag &= ~(ECHO | ECHONL | ICANON | ISIG | IEXTEN);
        tty.c_cflag &= ~(CSIZE | PARENB);
        tty.c_cflag |= CS8;
    }
    else
    {
        tty.c_iflag &= ~(IGNPAR | ICRNL);
        tty.c_iflag |= IGNPAR;
        tty.c_oflag &= ~(OPOST | ONLCR);
        tty.c_cflag |= (CLOCAL | CREAD);
        tty.c_cflag &= ~CSIZE;
        tty.c_cflag |= CS8;
        tty.c_cflag &= ~PARENB;
        tty.c_cflag &= ~CSTOPB;
        tty.c_lflag &= ~(ECHO | ECHOE | ECHOK | ICANON | ISIG);
    }

    tty.c_cc[VMIN] = 0; // Nicht blockierend lesen
    tty.c_cc[VTIME] = 0;

    if (baudrate == 9600)
    {
        cfsetispeed(&tty, B9600);
        cfsetospeed(&tty, B9600);
    }
    else if (baudrate == 19200)
    {
        cfsetispeed(&tty, B19200);
        cfsetospeed(&tty, B19200);
    }
    else if (baudrate == 38400)
    {
        cfsetispeed(&tty, B38400);
        cfsetospeed(&tty, B38400);
    }
    else if (baudrate == 57600)
    {
        cfsetispeed(&tty, B57600);
        cfsetospeed(&tty, B57600);
    }
    else if (baudrate == 115200)
    {
        cfsetispeed(&tty, B115200);
        cfsetospeed(&tty, B115200);
    }
    else if (baudrate == 500000)
    {
        cfsetispeed(&tty, B500000);
        cfsetospeed(&tty, B500000);
    }
    else if (baudrate == 921600)
    {
        cfsetispeed(&tty, B921600);
        cfsetospeed(&tty, B921600);
    }
    else if (baudrate == 1000000)
    {
        cfsetispeed(&tty, B1000000);
        cfsetospeed(&tty, B1000000);
    }
    else if (baudrate == 1500000)
    {
        cfsetispeed(&tty, B1500000);
        cfsetospeed(&tty, B1500000);
    }
    else if (baudrate == 2000000)
    {
        cfsetispeed(&tty, B2000000);
        cfsetospeed(&tty, B2000000);
    }
    else if (baudrate == 2500000)
    {
        cfsetispeed(&tty, B2500000);
        cfsetospeed(&tty, B2500000);
    }
    else if (baudrate == 3000000)
    {
        cfsetispeed(&tty, B3000000);
        cfsetospeed(&tty, B3000000);
    }
    else if (baudrate == 3500000)
    {
        cfsetispeed(&tty, B3500000);
        cfsetospeed(&tty, B3500000);
    }
    else if (baudrate == 4000000)
    {
        cfsetispeed(&tty, B4000000);
        cfsetospeed(&tty, B4000000);
    }
    else
    {
        helper->DEBUG_UART(DEBUGLEVEL_NORMAL, "Error: unsupported baudrate!");
        Close();
        return 1;
    }

    if (tcsetattr(fd, TCSANOW, &tty) != 0)
    {
        helper->DEBUG_UART(DEBUGLEVEL_NORMAL, "Error setting serial-port-attributes!");
        Close();
        return 1;
    }

    return 0;
}

// close the serial port and mark it as "not connected". Without resetting fd we would
// continue to read/write on a file-descriptor that may already belong to another device
void Uart::Close()
{
    if (fd >= 0)
    {
        close(fd);
    }
    fd = -1;
    txPending.clear();
}

int Uart::Tx(MessageBase* message)
{
    if (fd < 0)
    {
        helper->DEBUG_UART(DEBUGLEVEL_TRACE, "serial port not opened");
        return -1;
    }

    if (helper->DEBUG_UART(DEBUGLEVEL_TRACE))
    {
        printf("DEBUG_UART: fd=%d TransmitRaw: ", fd);
        printf("hex: ");
        for (size_t i = 0; i < message->current_length; i++)
        {
            printf("%.2X ", message->buffer[i]);
        }
        printf("| char: ");
        for (size_t i = 0; i < message->current_length; i++)
        {
            printf("%c", message->buffer[i]);
        }

        printf("\n");
    }

    // only write in bodyless mode when surface and adda are connected
    if (state->bodyless && !state->bodyless_with_surface_and_adda)
    {
        return 0;
    }

    if (txPending.size() + message->current_length > UART_MAX_TX_PENDING)
    {
        // nobody takes our data -> reject complete message instead of sending fragments
        helper->DEBUG_UART(DEBUGLEVEL_NORMAL, "TX-buffer is full -> message rejected");
        return -1;
    }

    // keep the order: first the bytes that are already waiting, then the new message
    FlushTxBuffer();

    size_t bytes_written = 0;
    if (txPending.empty())
    {
        ssize_t result = write(fd, message->buffer, message->current_length);
        if (result > 0)
        {
            bytes_written = result;
        }
        else if (result < 0 && errno != EAGAIN && errno != EINTR)
        {
            helper->DEBUG_UART(DEBUGLEVEL_NORMAL, "Error writing to serial-port");
            return -1;
        }
    }

    // the port is opened in non-blocking mode, so write() is allowed to take only a part
    // of the message -> keep the rest for later, otherwise the receiver gets broken messages
    if (bytes_written < message->current_length)
    {
        txPending.append(&message->buffer[bytes_written], message->current_length - bytes_written);
    }

    return message->current_length;
}

// try to send the bytes that did not fit into the TX-buffer of the kernel
void Uart::FlushTxBuffer()
{
    if (fd < 0 || txPending.empty())
    {
        return;
    }

    ssize_t result = write(fd, txPending.data(), txPending.size());
    if (result > 0)
    {
        txPending.erase(0, result);
    }
}

int Uart::Rx(char* buf, uint16_t bufLen)
{
    int bytesRead;
    int bytesAvailable;
    int bytesToRead;

    if (fd < 0)
    {
        helper->DEBUG_UART(DEBUGLEVEL_TRACE, "serial port not opened");
        return -1;
    }

    // Rx() is called periodically, so use it to send pending bytes as well
    FlushTxBuffer();

    if (ioctl(fd, FIONREAD, &bytesAvailable) == -1)
    {
        helper->DEBUG_UART(DEBUGLEVEL_NORMAL, "Error on ioctl FIONREAD");
        Close();
        return -1;
    }

    if (bytesAvailable > 0)
    {

        if (bytesAvailable < bufLen)
        {
            bytesToRead = bytesAvailable;
        }
        else
        {
            bytesToRead = bufLen;
            helper->DEBUG_UART(DEBUGLEVEL_NORMAL, "buffer: %d bytes, bytes available to read: %d bytes - Buffer too small, we can not read all bytes!", bufLen, bytesAvailable);
        }

        bytesRead = read(fd, buf, bytesToRead);

        if (bytesRead < 0)
        {
            if (errno == EAGAIN || errno == EINTR)
            {
                return 0; // nothing to read at the moment, but port is still fine
            }
            helper->DEBUG_UART(DEBUGLEVEL_NORMAL, "Error reading from serial-port");
            Close();
            return -1;
        }

        // DEBUG: print received bytes as hex and string
        if (helper->DEBUG_UART(DEBUGLEVEL_TRACE))
        {
            printf("DEBUG_UART: fd=%d Receive: ", fd);
            printf("hex: ");
            for (int i = 0; i < bytesRead; i++)
            {
                printf("%.2X ", buf[i]);
            }
            printf("| char: ");
            for (int i = 0; i < bytesRead; i++)
            {
                printf("%c", buf[i]);
            }

            printf("\n");
        }

        return bytesRead;
    }
    return 0;
}

void Uart::FlushRxBuffer()
{
    char buf[64];
    while (Rx(&buf[0], sizeof(buf)) > 0)
        ;
}

// ######## ########  ######  ########  ######
//    ##    ##       ##    ##    ##    ##    ##
//    ##    ##       ##          ##    ##
//    ##    ######    ######     ##     ######
//    ##    ##             ##    ##          ##
//    ##    ##       ##    ##    ##    ##    ##
//    ##    ########  ######     ##     ######


TEST_CASE("UART")
{
    State* state = new State();
    Helper* helper = new Helper();
    X32BaseParameter* basepar = new X32BaseParameter(nullptr, nullptr, state, helper);
    Uart* u = new Uart(basepar);
    char* buf = 0;
    uint16_t bufLen = 0;

    SUBCASE("open not exisiting device")
    {
        int result = u->Open("/this/dev/does/not/exist", 9600, true);
        CHECK(result == 1);

        SUBCASE("should not receive if not connected")
        {
            result = u->Rx(buf, bufLen);
            CHECK(result == -1);
        }

        SUBCASE("should not send if not connected")
        {
            result = u->Tx(nullptr);
            CHECK(result == -1);
        }
    }

    SUBCASE("bodyless mode without surface and adda")
    {
        state->bodyless = GENERATE(true, false);
        state->bodyless_with_surface_and_adda = GENERATE(true, false);

        SUBCASE("receive")
        {
            int result = u->Rx(buf, bufLen);
            CHECK(result == -1);
        }

        SUBCASE("send")
        {
            int result = u->Tx(nullptr);
            CHECK(result == -1);
        }
    }
}

}
