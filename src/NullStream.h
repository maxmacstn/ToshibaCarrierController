
#include <Arduino.h>
#pragma once

class NullStream : public Stream {
    public:
        int available() override { return 0; }
        int read() override { return -1; }
        int peek() override { return -1; }
        void flush() override {}
        size_t write(uint8_t) override { return 1; }  // pretend to succeed
        int availableForWrite() override { return 0; }


};


static NullStream _nullLogger;  // shared fallback
