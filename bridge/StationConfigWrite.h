#ifndef SINCGARS_STATION_CONFIG_WRITE_H
#define SINCGARS_STATION_CONFIG_WRITE_H
#include <stdint.h>
#include "config.h"  
#include "DataTran.h"  

/* Local function arguments only. Do not serialize the raw struct. */
typedef struct StationRadioConfig {
    uint8_t ChannelIndex; /* 0..7 */
    uint8_t Waveform;     /* SDM 01..04, EDM 05..08 */
    uint8_t Dataformat;   /* voice 0x01, data 0x10 */
    uint8_t Rate;         /* 600/1200/2400/4800/9600/16000 -> 01/02/04/08/10/20 hex */
    uint8_t Version;      /* export 01, domestic 02 */
    uint8_t FskWidth;     /* +/-5 kHz 01, +/-10 kHz 02 */
    uint8_t NetMode;      /* late 01, in network 02 */
    uint16_t Netid;       /* 0..999 */
} StationRadioConfig;

#endif
