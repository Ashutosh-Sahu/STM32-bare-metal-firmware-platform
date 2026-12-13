/**
 * @file    version.h
 * @brief   Firmware identification (semantic versioning: MAJOR.MINOR.PATCH).
 *
 * MINOR follows the milestone number until the 1.0.0 release.
 */
#ifndef VERSION_H
#define VERSION_H

#define FW_NAME             "STM32 Bare-Metal Firmware Platform"
#define FW_VERSION_MAJOR    0
#define FW_VERSION_MINOR    11
#define FW_VERSION_PATCH    0
#define FW_VERSION_STRING   "0.11.0"
#define FW_TARGET           "NUCLEO-F030R8 (STM32F030R8, Cortex-M0)"
#define FW_BUILD_DATE       __DATE__ " " __TIME__

#endif /* VERSION_H */
