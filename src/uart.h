#pragma once

#include <cstdint>
#include <string>
#include <stdio.h>
#include <string.h>
#include <linux/input.h>
#include <fcntl.h>
#include <termios.h>
#include <sys/ioctl.h> // for FIONREAD
#include <unistd.h>

// maximum number of bytes we are queueing if the serial port is too slow
#define UART_MAX_TX_PENDING 16384

#include "base.h"
#include "message-base.h"
#include "types.h"

namespace OMC
{

class Uart : public X32Base
 {
    
    private:
        int fd = -1; // default: not connected

        // bytes that did not fit into the TX-buffer of the kernel. They will be sent
        // as soon as the kernel has some space left (see FlushTxBuffer())
        std::string txPending;

        void Close();

    public:
        Uart(X32BaseParameter* basepar);
        int Open(const char* ttydev, uint32_t baudrate, bool raw);
        int Tx(MessageBase* message);
        int Rx(char* buf, uint16_t bufLen);
        //void MirrorBack();
        void FlushRxBuffer();
        void FlushTxBuffer();
};

}