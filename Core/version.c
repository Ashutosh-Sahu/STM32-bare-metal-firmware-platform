/**
 * @file    version.c
 * @brief   Build stamp. Recompiled on every build (see Makefile: FORCE).
 */
#include "version.h"

const char fw_build_date[] = __DATE__ " " __TIME__;
