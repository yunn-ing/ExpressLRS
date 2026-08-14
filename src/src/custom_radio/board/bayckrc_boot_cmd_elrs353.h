#pragma once
/*
 * bayckrc_boot_cmd_elrs353.h
 *
 * BAYCKRC_FLRC_RADIO software-boot command hook
 * Strict target: ExpressLRS 3.5.3 + ESP8285/ESP8266.
 *
 * Why this is compatible with ELRS 3.5.3:
 *   ELRS 3.5.3's rx_main.cpp already uses:
 *
 *       ESP.rebootIntoUartDownloadMode();
 *
 *   for PLATFORM_ESP8266 in reset_into_bootloader().
 *
 * IMPORTANT INTEGRATION RULE:
 *   Do NOT let this helper independently read Serial.available().
 *   Doing so would steal bytes from BAYCKRC_FLRC_RADIO's existing protocol.
 *
 *   Instead, call bayckrcBoot353FeedByte(c) from the UART receive loop
 *   that already reads each byte for your custom protocol.
 *
 * Example:
 *
 *   while (Serial.available()) {
 *       uint8_t c = Serial.read();
 *
 *       if (bayckrcBoot353FeedByte(c)) {
 *           bayckrcBoot353Enter(Serial);
 *       }
 *
 *       // Existing BAYCKRC_FLRC_RADIO parser still receives normal bytes.
 *       flrcProtocolFeed(c);
 *   }
 */

#if !defined(PLATFORM_ESP8266) && !defined(ESP8266)
#error "bayckrc_boot_cmd_elrs353.h is intended for ELRS 3.5.3 ESP8285/ESP8266 targets only"
#endif

#include <Arduino.h>
#include <Esp.h>

namespace bayckrc_boot353 {

static constexpr char MAGIC[] = "BAYCKRC:BOOT353\n";
static constexpr size_t MAGIC_LEN = sizeof(MAGIC) - 1;
static constexpr char ACK[] = "BAYCKRC:BOOT353:OK\r\n";

// Per translation unit state. Include this header in only the .cpp file
// that owns the BAYCKRC UART receive parser.
static size_t matchIndex = 0;

/*
 * Feed ONE byte that your existing UART parser has already received.
 *
 * Returns true only when the complete magic sequence has just matched.
 * It does not read the UART itself and therefore does not steal normal data.
 */
static inline bool feedByte(uint8_t c)
{
    if (c == static_cast<uint8_t>(MAGIC[matchIndex]))
    {
        ++matchIndex;
        if (matchIndex == MAGIC_LEN)
        {
            matchIndex = 0;
            return true;
        }
        return false;
    }

    // Simple overlap handling: if this byte can start a new magic token,
    // retain one matched byte; otherwise reset.
    matchIndex = (c == static_cast<uint8_t>(MAGIC[0])) ? 1 : 0;
    return false;
}

/*
 * Enter the same ESP8266 UART download mode mechanism used by
 * ExpressLRS 3.5.3's reset_into_bootloader().
 *
 * ELRS 3.5.3 behavior is:
 *   serial flush -> delay(100) -> ESP.rebootIntoUartDownloadMode()
 *
 * We mirror that sequence and add an explicit ACK for the PC tool.
 */
[[noreturn]] static inline void enter(Stream &uart)
{
    uart.print(ACK);
    uart.flush();

    // Match the 100 ms settling delay used by ELRS 3.5.3.
    delay(100);

    ESP.rebootIntoUartDownloadMode();

    // The API is [[noreturn]], but keep compilers/static analyzers happy.
    while (true)
    {
        delay(1000);
    }
}

} // namespace bayckrc_boot353


static inline bool bayckrcBoot353FeedByte(uint8_t c)
{
    return bayckrc_boot353::feedByte(c);
}


[[noreturn]] static inline void bayckrcBoot353Enter(Stream &uart)
{
    bayckrc_boot353::enter(uart);
}
