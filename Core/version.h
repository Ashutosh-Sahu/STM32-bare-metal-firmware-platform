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
#define FW_VERSION_MINOR    13
#define FW_VERSION_PATCH    0
#define FW_VERSION_STRING   "0.13.0"
#define FW_TARGET           "NUCLEO-F030R8 (STM32F030R8, Cortex-M0)"

/** Build date/time, e.g. "Dec 14 2026 02:40:11". Defined in version.c,
 *  which the Makefile recompiles on every build so the stamp is never stale
 *  (with __DATE__ in a header it only changed when an including file did). */
extern const char fw_build_date[];

#endif /* VERSION_H */
