/**
 * @file        ntc.c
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

/*
 * ****************************************************************************************************
 * Includes
 * ****************************************************************************************************
*/

#include "ntc.h"
#include <stdbool.h>
#include <string.h>
#include "main.h"

/*
 * ****************************************************************************************************
 * Macros
 * ****************************************************************************************************
*/

/* 0 C in hundredths of a kelvin, which temperatures are held in here. */
#define NTC_KELVIN              27315

/* 2^40 x 100. Divided by hundredths of a kelvin it gives 1/T in units of 2^-40,
   fine enough for a thousandth of a degree, and the other way round. */
#define NTC_INVERSE             109951162777600LL

/* log2() is in units of 2^-24. */
#define NTC_LOG_ONE             0x1000000

/* ln(2) x 2^16, from a log2() in 2^-24 to a natural one in 2^-40. */
#define NTC_LOG_TO_LN           45426

/*
 * ****************************************************************************************************
 * Private function prototypes
 * ****************************************************************************************************
*/

static bool    ntc_ok(ntc_side_t side, uint32_t adc_max, uint32_t r_series);
static int32_t ntc_log2(uint64_t value);
static int64_t ntc_inverse(int32_t temperature);

/*
 * ****************************************************************************************************
 * Public function implementations
 * ****************************************************************************************************
*/

/*****************************************************************************************************/
/**
 * @brief Set up one NTC by its resistance at 25 C and its B value.
 *
 * @param[out] handle    Handle to set up.
 * @param[in]  side      Where the NTC is: NTC_SIDE_GND or NTC_SIDE_VREF.
 * @param[in]  adc_max   The ADC's highest reading: 4095 for 12 bits.
 * @param[in]  r_series  The series resistor in ohms.
 * @param[in]  r25       The NTC at 25 C in ohms: 10000 for a 10 k one.
 * @param[in]  beta      Its B value in kelvin, from the datasheet: 3950 for most.
 * @return NTC_ERR_NONE, or NTC_ERR_INVALID.
 */
ntc_err_t ntc_init(ntc_t *handle, ntc_side_t side, uint32_t adc_max, uint32_t r_series,
                   uint32_t r25, uint16_t beta)
{
    ntc_err_t err = NTC_ERR_INVALID;

    assert_param(handle != NULL);

    /* An adc_max of 0 marks the handle as not set up, and ntc_convert() refuses it. */
    (void)memset(handle, 0, sizeof(*handle));

    if (ntc_ok(side, adc_max, r_series) && (r25 != 0U) && (beta != 0U))
    {
        handle->priv.adc_max  = adc_max;
        handle->priv.r_series = r_series;
        handle->priv.r25      = r25;
        handle->priv.beta     = beta;
        handle->priv.side     = (uint8_t)side;
        err                   = NTC_ERR_NONE;
    }

    handle->data.result = err;

    return err;
}

/*****************************************************************************************************/
/**
 * @brief Set up one NTC by rows of its datasheet's table, which is closer than the B value.
 *
 * @param[out] handle    Handle to set up.
 * @param[in]  side      Where the NTC is: NTC_SIDE_GND or NTC_SIDE_VREF.
 * @param[in]  adc_max   The ADC's highest reading: 4095 for 12 bits.
 * @param[in]  r_series  The series resistor in ohms.
 * @param[in]  table     The rows, the coldest first. They have to stay: the handle points at them.
 * @param[in]  count     How many, 2 or more.
 * @return NTC_ERR_NONE, or NTC_ERR_INVALID, also for a table out of order.
 */
ntc_err_t ntc_init_table(ntc_t *handle, ntc_side_t side, uint32_t adc_max, uint32_t r_series,
                         const ntc_point_t *table, uint8_t count)
{
    ntc_err_t err = NTC_ERR_INVALID;
    bool      ok;
    uint8_t   i;

    assert_param(handle != NULL);
    assert_param(table != NULL);

    /* An adc_max of 0 marks the handle as not set up, and ntc_convert() refuses it. */
    (void)memset(handle, 0, sizeof(*handle));

    ok = ntc_ok(side, adc_max, r_series) && (count >= 2U) &&
         (table[0].temperature >= NTC_TEMPERATURE_MIN);

    /* Every row warmer than the one before, and of less ohms. A row with a typing
       error is found here, not as a wrong temperature later. */
    for (i = 1U; ok && (i < count); i++)
    {
        ok = (table[i].temperature > table[i - 1U].temperature) &&
             (table[i].ohms < table[i - 1U].ohms);
    }

    if (ok && (table[count - 1U].temperature <= NTC_TEMPERATURE_MAX) && (table[count - 1U].ohms != 0U))
    {
        handle->priv.table    = table;
        handle->priv.count    = count;
        handle->priv.adc_max  = adc_max;
        handle->priv.r_series = r_series;
        handle->priv.side     = (uint8_t)side;
        err                   = NTC_ERR_NONE;
    }

    handle->data.result = err;

    return err;
}

/*****************************************************************************************************/
/**
 * @brief Turn an ADC reading into a temperature.
 *
 * @param[in,out] handle  Handle from ntc_init() or ntc_init_table().
 * @param[in]     adc     The reading, or a sum of readings when adc_max is as many times larger.
 * @return NTC_ERR_NONE, or the NTC_ERR_ value that says what went wrong.
 */
ntc_err_t ntc_convert(ntc_t *handle, uint32_t adc)
{
    ntc_err_t         err = NTC_ERR_INVALID;
    const ntc_point_t *row;
    uint32_t          on_ntc;
    uint32_t          on_series;
    uint64_t          scaled;
    int32_t           log;
    int32_t           log_row;
    int64_t           inverse;
    uint8_t           i;

    assert_param(handle != NULL);

    /* Runs once. A check that fails breaks out to the one return at the end. */
    do
    {
        if ((handle->priv.adc_max == 0U) || (adc > handle->priv.adc_max))
        {
            break;
        }

        /* The reference divides between the two as their ohms do. */
        on_ntc    = (handle->priv.side == (uint8_t)NTC_SIDE_GND) ? adc : (handle->priv.adc_max - adc);
        on_series = handle->priv.adc_max - on_ntc;

        if (on_ntc == 0U)
        {
            err = NTC_ERR_SHORT;
            break;
        }

        if (on_series == 0U)
        {
            err = NTC_ERR_OPEN;
            break;
        }

        /* The NTC's ohms are scaled / on_series. Their logarithm needs no division. */
        scaled = (uint64_t)handle->priv.r_series * on_ntc;
        log    = ntc_log2(scaled) - ntc_log2(on_series);

        /* 1/T is a straight line over the logarithm of the ohms. */
        if (handle->priv.table == NULL)
        {
            /* The B value is its slope, and 25 C the point it goes through. */
            inverse = ntc_inverse(25) +
                      (((int64_t)(log - ntc_log2(handle->priv.r25)) * NTC_LOG_TO_LN) /
                       handle->priv.beta);
        }
        else
        {
            /* Between two rows the line goes through both. Outside the table the
               first or the last two are drawn out. */
            i = 0U;
            while ((i < (handle->priv.count - 2U)) &&
                   (scaled < ((uint64_t)handle->priv.table[i + 1U].ohms * on_series)))
            {
                i++;
            }

            row     = &handle->priv.table[i];
            log_row = ntc_log2(row[0].ohms);
            inverse = ntc_inverse(row[0].temperature);
            inverse += ((int64_t)(log_row - log) * (ntc_inverse(row[1].temperature) - inverse)) /
                       (log_row - ntc_log2(row[1].ohms));
        }

        /* An open wire or a short reads a few counts from the ends, not always 0
           or adc_max, and that is far past what an NTC can be. */
        if (inverse > ntc_inverse(NTC_TEMPERATURE_MIN))
        {
            err = NTC_ERR_OPEN;
            break;
        }

        if (inverse < ntc_inverse(NTC_TEMPERATURE_MAX))
        {
            err = NTC_ERR_SHORT;
            break;
        }

        handle->data.temperature = (int32_t)((NTC_INVERSE + (inverse / 2)) / inverse) - NTC_KELVIN;
        err                      = NTC_ERR_NONE;
    }
    while (false);

    handle->data.result = err;

    return err;
}

/*
 * ****************************************************************************************************
 * Private function implementations
 * ****************************************************************************************************
*/

/*****************************************************************************************************/
/**
 * @brief Check what both inits take.
 *
 * @param[in] side      Where the NTC is.
 * @param[in] adc_max   The ADC's highest reading.
 * @param[in] r_series  The series resistor in ohms.
 * @return true when all three make sense.
 */
static bool ntc_ok(ntc_side_t side, uint32_t adc_max, uint32_t r_series)
{
    return ((side == NTC_SIDE_GND) || (side == NTC_SIDE_VREF)) && (adc_max != 0U) &&
           (r_series != 0U);
}

/*****************************************************************************************************/
/**
 * @brief The logarithm to base 2, a bit at a time.
 *
 * @param[in] value  1 or more.
 * @return log2(value) in units of 2^-24.
 */
static int32_t ntc_log2(uint64_t value)
{
    int32_t  log = 63 * NTC_LOG_ONE;
    int32_t  bit;
    uint64_t square;
    uint32_t top;

    /* The whole part: where the first 1 is. */
    while ((value >> 63U) == 0U)
    {
        value <<= 1U;
        log    -= NTC_LOG_ONE;
    }

    /* What is left is from 1 to 2. Squared, its logarithm doubles, and it passes 2
       when the next bit of it is 1. */
    top = (uint32_t)(value >> 32U);
    for (bit = NTC_LOG_ONE / 2; bit != 0; bit /= 2)
    {
        square = (uint64_t)top * top;
        if ((square >> 63U) != 0U)
        {
            top  = (uint32_t)(square >> 32U);
            log += bit;
        }
        else
        {
            top = (uint32_t)(square >> 31U);
        }
    }

    return log;
}

/*****************************************************************************************************/
/**
 * @brief 1/T.
 *
 * @param[in] temperature  Whole degrees Celsius.
 * @return 1/T with T in kelvin, in units of 2^-40.
 */
static int64_t ntc_inverse(int32_t temperature)
{
    return NTC_INVERSE / ((temperature * 100) + NTC_KELVIN);
}
