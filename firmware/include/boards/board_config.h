#pragma once

/**
 * @file board_config.h
 * @brief Hardware Abstraction Layer (HAL) dispatcher for the 3-model ESPerdu lineup.
 *
 * Lineup:
 *  - ESPERDU_VARIANT_CORE      : ESPerdu Core (2.41" RM690B0 450x600 — Waveshare or LILYGO T4-S3)
 *  - ESPERDU_VARIANT_ULTRARAID : ESPerdu Ultra-Raid (2.41" Waveshare + SX1262 LoRa 868 + ANT+)
 *  - ESPERDU_VARIANT_ROUND     : ESPerdu Top-Cap Round (1.75" CO5300 466x466, circular UI)
 *  (Legacy ESPERDU_VARIANT_SLIM / ESPERDU_VARIANT_ENDURO remain accepted as Core aliases.)
 */

#if defined(ESPERDU_VARIANT_ROUND)
    #include "boards/board_amoled_175.h"
#elif defined(BOARD_LILYGO_T4_S3)
    #include "boards/board_t4_s3.h"
#else
    #include "boards/board_amoled_241.h"
#endif

#ifndef ESPERDU_VARIANT_NAME
    #define ESPERDU_VARIANT_NAME "Core-Waveshare"
#endif

#ifndef ESPERDU_FW_VERSION
    #define ESPERDU_FW_VERSION "1.1.0"
#endif

// Default GNSS update rate (Hz): 1 Hz cruise at boot on all variants; 5 Hz is manual (Speciale D-)
#ifndef GNSS_DEFAULT_RATE_HZ
    #define GNSS_DEFAULT_RATE_HZ 1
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
