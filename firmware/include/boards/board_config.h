#pragma once

/**
 * @file board_config.h
 * @brief Hardware Abstraction Layer (HAL) dispatcher for all 4 ESPerdu variants.
 *
 * Variants:
 *  - ESPERDU_VARIANT_SLIM      : Version A — 2.41" RM690B0 450x600, 2 buttons
 *  - ESPERDU_VARIANT_ENDURO    : Version B — 2.41" RM690B0 450x600, 4 buttons, 5Hz GNSS
 *  - ESPERDU_VARIANT_ULTRARAID : Version C — 2.41" RM690B0 450x600, SX1262 LoRa 868 + ANT+ Bridge
 *  - ESPERDU_VARIANT_ROUND     : Version D — 1.75" CO5300  466x466, circular UI, 2 buttons
 */

#if defined(ESPERDU_VARIANT_ROUND)
    #include "boards/board_amoled_175.h"
#else
    #include "boards/board_amoled_241.h"
#endif

#ifndef ESPERDU_VARIANT_NAME
    #define ESPERDU_VARIANT_NAME "Slim-HFR"
#endif

#ifndef ESPERDU_FW_VERSION
    #define ESPERDU_FW_VERSION "0.9.0-beta"
#endif

// Default GNSS update rate (Hz): 5Hz for Enduro/Round, 1Hz cruise for Slim/UltraRaid
#ifndef GNSS_DEFAULT_RATE_HZ
    #if defined(ESPERDU_VARIANT_ENDURO) || defined(ESPERDU_VARIANT_ROUND)
        #define GNSS_DEFAULT_RATE_HZ 5
    #else
        #define GNSS_DEFAULT_RATE_HZ 1
    #endif
#endif

// Default LiPo nominal capacity (mAh) for runtime estimation
#ifndef BATTERY_CAPACITY_MAH
    #if defined(ESPERDU_VARIANT_ULTRARAID)
        #define BATTERY_CAPACITY_MAH 4000
    #elif defined(ESPERDU_VARIANT_ROUND)
        #define BATTERY_CAPACITY_MAH 1200
    #else
        #define BATTERY_CAPACITY_MAH 2500
    #endif
#endif
