// BAYCKRC-FLRC-DATALINK 诊断统计实现（纯 C，无硬件依赖）

#include "radio_stats.h"

void statsInit(RadioStats *s)
{
    s->tx_uart_bytes = 0;
    s->rx_uart_bytes = 0;
    s->tx_rf_frames = 0;
    s->rx_rf_frames = 0;
    s->crc_errors = 0;
    s->sync_errors = 0;
    s->timeouts = 0;
    s->retries = 0;
    s->duplicates = 0;
    s->drops = 0;
    s->tx_fifo_highwater = 0;
    s->rx_fifo_highwater = 0;
    s->last_rssi = 0;
    s->min_rssi = 0;
    s->max_rssi = 0;
    s->rssi_count = 0;
    s->resync_count = 0;
}

void statsNoteRssi(RadioStats *s, int16_t rssi)
{
    if (s->rssi_count == 0)
    {
        s->min_rssi = rssi;
        s->max_rssi = rssi;
    }
    else
    {
        if (rssi < s->min_rssi) s->min_rssi = rssi;
        if (rssi > s->max_rssi) s->max_rssi = rssi;
    }
    s->last_rssi = rssi;
    s->rssi_count++;
}
