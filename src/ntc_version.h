/**
 * @file        ntc_version.h
 * @brief       The version of ntc, written by libNIMA from libnima.yml.
 *
 * Change version: in libnima.yml, not this file. libNIMA writes it again on every
 * install, and its editor whenever it saves libnima.yml.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef NTC_VERSION_H
#define NTC_VERSION_H

#define NTC_VERSION_MAJOR      2
#define NTC_VERSION_MINOR      0
#define NTC_VERSION_PATCH      0

/** The version as one number, for #if NTC_VERSION >= NTC_VERSION_OF(1, 2, 0). */
#define NTC_VERSION_OF(major, minor, patch)  ((major) * 65536UL + (minor) * 256UL + (patch))
#define NTC_VERSION            NTC_VERSION_OF(NTC_VERSION_MAJOR, NTC_VERSION_MINOR, NTC_VERSION_PATCH)

/** The version as text, such as "1.2.0", made from the three numbers. */
#define NTC_VERSION_STRING     NTC_VERSION_TEXT(NTC_VERSION_MAJOR) "." \
                               NTC_VERSION_TEXT(NTC_VERSION_MINOR) "." \
                               NTC_VERSION_TEXT(NTC_VERSION_PATCH)
#define NTC_VERSION_TEXT(x)    NTC_VERSION_TEXT_(x)
#define NTC_VERSION_TEXT_(x)   #x

#endif /* NTC_VERSION_H */
