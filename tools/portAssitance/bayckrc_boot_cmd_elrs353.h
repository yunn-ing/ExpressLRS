#pragma once
/*
 * bayckrc_boot_cmd_elrs353.h
 *
 * BAYCKRC_FLRC_RADIO software-entry helper for ExpressLRS 3.5.3 ESP8285.
 *
 * Put this file at:
 *   src/src/custom_radio/board/bayckrc_boot_cmd_elrs353.h
 *
 * The router buffers a possible BOOT353 magic sequence so boot-command bytes
 * do not leak into the normal business protocol. On mismatch, buffered bytes
 * are replayed to the business protocol in their original order.
 */

#include <Arduino.h>

#if !defined(PLATFORM_ESP8266)
#error "bayckrc_boot_cmd_elrs353.h is intended for ESP8266/ESP8285 builds only"
#endif

namespace BayckrcBoot353 {

static constexpr char MAGIC[] = "BAYCKRC:BOOT353\n";
static constexpr size_t MAGIC_LEN = sizeof(MAGIC) - 1;

class Router {
public:
    Router() : matched_(0) {}

    void reset()
    {
        matched_ = 0;
    }

    template <typename BusinessFeed>
    bool feed(uint8_t c, BusinessFeed businessFeed)
    {
        if (c == static_cast<uint8_t>(MAGIC[matched_]))
        {
            candidate_[matched_++] = c;
            if (matched_ == MAGIC_LEN)
            {
                matched_ = 0;
                return true;
            }
            return false;
        }

        if (matched_ != 0)
        {
            for (size_t i = 0; i < matched_; ++i)
            {
                businessFeed(candidate_[i]);
            }
            matched_ = 0;
        }

        if (c == static_cast<uint8_t>(MAGIC[0]))
        {
            candidate_[0] = c;
            matched_ = 1;
        }
        else
        {
            businessFeed(c);
        }

        return false;
    }

private:
    uint8_t candidate_[MAGIC_LEN];
    size_t matched_;
};

[[noreturn]] inline void enter(HardwareSerial &uart)
{
    uart.print(F("BAYCKRC:BOOT353:OK\r\n"));
    uart.flush();
    delay(100);
    ESP.rebootIntoUartDownloadMode();

    for (;;)
    {
        delay(1000);
    }
}

} // namespace BayckrcBoot353
