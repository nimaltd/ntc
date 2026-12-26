/**
 * @file        ntc.h
 * @brief       NTC thermistors: the temperature from an ADC reading, with no floating point.
 *
 * @author      Nima Askari (NimaLTD)
 * @website     https://nimaltd.com
 * @email       nima.askari@gmail.com
 * @github      https://www.github.com/nimaltd
 * @linkedin    https://www.linkedin.com/in/nimaltd
 * @youtube     https://www.youtube.com/@nimaltd
 * @instagram   https://instagram.com/github.nimaltd
 *
 * @copyright   (c) 2026 Nima Askari (NimaLTD)
 *              SPDX-License-Identifier: Apache-2.0
 *              See LICENSE.md in the project root for the full license text.
 */

#ifndef NTC_H
#define NTC_H

/*
 * ****************************************************************************************************
 * Includes
 * ****************************************************************************************************
*/

#include <stdint.h>

#include "ntc_version.h"

#ifdef __cplusplus
extern "C"
{
#endif

/*
 * ****************************************************************************************************
 * Macros
 * ****************************************************************************************************
*/

/* Degrees Celsius. Past these no NTC works, so its wire is open, or shorted. */
#define NTC_TEMPERATURE_MIN     (-55)
#define NTC_TEMPERATURE_MAX     300

/*
 * ****************************************************************************************************
 * Types
 * ****************************************************************************************************
*/

/*****************************************************************************************************/
/**
 * @brief Where the NTC is in the divider. The series resistor is on the other side.
 */
typedef enum
{
    NTC_SIDE_GND  = 1, /**< Between the ADC pin and ground.               */
    NTC_SIDE_VREF = 2, /**< Between the ADC pin and the ADC's reference.  */

} ntc_side_t;

/*****************************************************************************************************/
/**
 * @brief Error values returned by every function.
 */
typedef enum
{
    NTC_ERR_NONE    = 0, /**< Done: the temperature is new.                                 */
    NTC_ERR_INVALID = 1, /**< No init, a value out of range, or a reading over adc_max.     */
    NTC_ERR_OPEN    = 2, /**< Colder than -55 C: the NTC or its wire is open.               */
    NTC_ERR_SHORT   = 3, /**< Hotter than 300 C: the NTC or its wires are shorted.          */

} ntc_err_t;

/*****************************************************************************************************/
/**
 * @brief One row of the table in an NTC's datasheet.
 */
typedef struct
{
    int16_t  temperature; /**< Whole degrees Celsius.       */
    uint32_t ohms;        /**< The NTC at that temperature. */

} ntc_point_t;

/*****************************************************************************************************/
/**
 * @brief What the last reading was.
 */
typedef struct
{
    int32_t   temperature; /**< Hundredths of a degree Celsius: 2437 is 24.37.  */
    ntc_err_t result;      /**< How the last ntc_convert() ended. Not NONE, and
                                temperature is still the one before.            */

} ntc_data_t;

/*****************************************************************************************************/
/**
 * @brief What the library keeps for itself. Not yours to read or to change.
 */
typedef struct
{
    const ntc_point_t *table;   /**< The datasheet's rows, NULL for the B value.       */
    uint32_t          adc_max;  /**< The ADC's reading at its reference, 0 until init. */
    uint32_t          r_series; /**< The series resistor in ohms.                      */
    uint32_t          r25;      /**< The NTC at 25 C in ohms.                          */
    uint16_t          beta;     /**< Its B value in kelvin.                            */
    uint8_t           count;    /**< Rows of the table.                                */
    uint8_t           side;     /**< An ntc_side_t.                                    */

} ntc_priv_t;

/*****************************************************************************************************/
/**
 * @brief One NTC. Declare one per sensor and hand it to ntc_init() or ntc_init_table().
 */
typedef struct
{
    ntc_data_t data; /**< What the last reading was, for you to read. */
    ntc_priv_t priv; /**< The library's own.                          */

} ntc_t;

/*
 * ****************************************************************************************************
 * Public function prototypes
 * ****************************************************************************************************
*/

/*****************************************************************************************************/
/**
 * @brief Set up one NTC by its resistance at 25 C and its B value.
 */
ntc_err_t ntc_init(ntc_t *handle, ntc_side_t side, uint32_t adc_max, uint32_t r_series,
                   uint32_t r25, uint16_t beta);

/*****************************************************************************************************/
/**
 * @brief Set up one NTC by rows of its datasheet's table, which is closer than the B value.
 */
ntc_err_t ntc_init_table(ntc_t *handle, ntc_side_t side, uint32_t adc_max, uint32_t r_series,
                         const ntc_point_t *table, uint8_t count);

/*****************************************************************************************************/
/**
 * @brief Turn an ADC reading into a temperature.
 */
ntc_err_t ntc_convert(ntc_t *handle, uint32_t adc);

#ifdef __cplusplus
}
#endif

#endif /* NTC_H */
