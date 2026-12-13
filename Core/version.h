/**
 * @file    version.h
 * @brief   Firmware identification (semantic versioning: MAJOR.MINOR.PATCH).
 *
 * 0.x: one MINOR version per development milestone (Day 1..13).
 * 1.0.0: first release, validated on hardware.
 */
#ifndef VERSION_H
#define VERSION_H

#define FW_NAME             "STM32 Bare-Metal Firmware Platform"
#define FW_VERSION_MAJOR    1
#define FW_VERSION_MINOR    0
#define FW_VERSION_PATCH    0
#define FW_VERSION_STRING   "1.0.0"
#define FW_TARGET           "NUCLEO-F030R8 (STM32F030R8, Cortex-M0)"

/** Build date/time, e.g. "Dec 14 2026 02:40:11". Defined in version.c,
 *  which the Makefile recompiles on every build so the stamp is never stale
 *  (with __DATE__ in a header it only changed when an including file did). */
extern const char fw_build_date[];

#endif /* VERSION_H */
