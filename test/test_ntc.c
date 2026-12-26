/**
 * @file        test_ntc.c
 * @brief       Host unit tests for ntc, against the exact formula and a maker's own table.
 *
 * @author      Nima Askari (NimaLTD)
 * @website     https://nimaltd.com
 * @email       nima.askari@gmail.com
 * @github      https://www.github.com/nimaltd
 *
 * @copyright   (c) 2026 Nima Askari (NimaLTD)
 *              SPDX-License-Identifier: Apache-2.0
 *              See LICENSE.md in the project root for the full license text.
 *
 * @note        exact() is the B value's formula in double, and reading() what an ADC
 *              gives for an NTC of so many ohms. The table is the one Vishay prints
 *              for the NTCLE100E3103, 10 k with a B value of 3977, document 29049.
 */

/*
 * ****************************************************************************************************
 * Includes
 * ****************************************************************************************************
*/

#include <math.h>
#include <setjmp.h>
#include <stdbool.h>
#include <string.h>

#include "ntc.h"
#include "unity.h"
#include "main.h"

/*
 * ****************************************************************************************************
 * Macros
 * ****************************************************************************************************
*/

#define COUNT_OF(array)     (sizeof(array) / sizeof((array)[0]))

#define ADC_12BIT           4095U
#define ADC_16BIT           65535U

/* Every argument that is a pointer, each tried with a NULL. */
#define NULL_CALLS          4

/*
 * ****************************************************************************************************
 * Variables
 * ****************************************************************************************************
*/

static ntc_t ntc;

/* assert_param() */
static jmp_buf  assert_jump;
static bool     assert_expected;
static uint32_t asserts;

/* Vishay NTCLE100E3103, every 5 C from -40. */
static const double datasheet[] =
{
    332094.0, 239900.0, 175200.0, 129287.0, 96358.0, 72500.0, 55046.0, 42157.0, 32554.0, 25339.0,
    19872.0,  15698.0,  12488.0,  10000.0,  8059.0,  6535.0,  5330.0,  4372.0,  3605.0,  2989.0,
    2490.0,   2084.0,   1753.0,   1481.0,   1256.0,  1070.0,  915.4,   786.0,   677.3,   585.7,
    508.3,    442.6,    386.6,    338.7,
};

/* Seven of its rows, as a user would copy them. */
static const ntc_point_t vishay[] =
{
    { -40, 332094U }, { -20, 96358U }, { 0, 32554U }, { 25, 10000U },
    { 50, 3605U },    { 85, 1070U },   { 125, 339U },
};

/*
 * ****************************************************************************************************
 * Helpers
 * ****************************************************************************************************
*/

/*****************************************************************************************************/
/**
 * @brief assert_param() found a NULL. Back to the test that sent it.
 */
void assert_failed(uint8_t *file, uint32_t line)
{
    (void)file;
    (void)line;

    TEST_ASSERT_TRUE_MESSAGE(assert_expected, "assert_param() failed");
    asserts++;
    longjmp(assert_jump, 1);
}

/*****************************************************************************************************/
/**
 * @brief The ohms of an NTC with this B value.
 */
static double ohms_at(double celsius, double r25, double beta)
{
    return r25 * exp(beta * ((1.0 / (celsius + 273.15)) - (1.0 / 298.15)));
}

/*****************************************************************************************************/
/**
 * @brief The temperature for a reading, in hundredths, by the B value's formula in double.
 */
static double exact(double on_ntc, double adc_max, double r_series, double r25, double beta)
{
    double ohms = (r_series * on_ntc) / (adc_max - on_ntc);

    return 100.0 * ((1.0 / ((1.0 / 298.15) + (log(ohms / r25) / beta))) - 273.15);
}

/*****************************************************************************************************/
/**
 * @brief The reading for an NTC of so many ohms, between the pin and ground.
 */
static uint32_t reading(double ohms, double r_series, uint32_t adc_max)
{
    return (uint32_t)lround((adc_max * ohms) / (ohms + r_series));
}

/*****************************************************************************************************/
/**
 * @brief Every reading of an ADC, on both sides of the divider, against the exact formula.
 */
static void check_every_reading(uint32_t adc_max, uint32_t r_series, uint32_t r25, uint16_t beta)
{
    uint32_t  step = (adc_max / 4096U) + 1U;
    uint32_t  good = 0U;
    uint32_t  adc;
    uint32_t  side;
    double    want;
    double    worst = 0.0;
    ntc_err_t err;

    for (side = NTC_SIDE_GND; side <= NTC_SIDE_VREF; side++)
    {
        err = ntc_init(&ntc, (ntc_side_t)side, adc_max, r_series, r25, beta);
        TEST_ASSERT_EQUAL(NTC_ERR_NONE, err);

        for (adc = 1U; adc < adc_max; adc += step)
        {
            err  = ntc_convert(&ntc, (side == NTC_SIDE_GND) ? adc : (adc_max - adc));
            want = exact(adc, adc_max, r_series, r25, beta);

            /* Past the point where 1/T goes below 0, the formula itself turns over. */
            if ((want > 30000.0) || (want < -27315.0))
            {
                TEST_ASSERT_EQUAL(NTC_ERR_SHORT, err);
            }
            else if (want < -5500.0)
            {
                TEST_ASSERT_EQUAL(NTC_ERR_OPEN, err);
            }
            else
            {
                TEST_ASSERT_EQUAL(NTC_ERR_NONE, err);
                worst = fmax(worst, fabs(want - ntc.data.temperature));
                good++;
            }
        }
    }

    TEST_ASSERT_GREATER_THAN(2000U, good);

    /* Half a hundredth is what rounding takes. */
    TEST_ASSERT_TRUE_MESSAGE(worst < 0.6, "over half a hundredth of a degree off");
}

/*
 * ****************************************************************************************************
 * Setup
 * ****************************************************************************************************
*/

void setUp(void)
{
    (void)memset(&ntc, 0, sizeof(ntc));
    assert_expected = false;
    asserts         = 0U;
}

void tearDown(void)
{
}

/*
 * ****************************************************************************************************
 * Tests
 * ****************************************************************************************************
*/

static void test_half_the_reference_is_25_degrees(void)
{
    TEST_ASSERT_EQUAL(NTC_ERR_NONE, ntc_init(&ntc, NTC_SIDE_GND, 4096U, 10000U, 10000U, 3950U));
    TEST_ASSERT_EQUAL(NTC_ERR_NONE, ntc_convert(&ntc, 2048U));
    TEST_ASSERT_EQUAL_INT32(2500, ntc.data.temperature);
    TEST_ASSERT_EQUAL(NTC_ERR_NONE, ntc.data.result);
}

static void test_every_reading_of_the_common_ones(void)
{
    check_every_reading(ADC_12BIT, 10000U, 10000U, 3950U);
    check_every_reading(ADC_16BIT, 10000U, 10000U, 3435U);
    check_every_reading(ADC_12BIT, 4700U, 100000U, 3950U);
    check_every_reading(ADC_12BIT, 1000U, 2200U, 4300U);
}

static void test_a_sum_of_readings(void)
{
    /* 16 readings of 12 bits. */
    check_every_reading(16U * ADC_12BIT, 10000U, 10000U, 3950U);
}

static void test_the_largest_values_do_not_overflow(void)
{
    TEST_ASSERT_EQUAL(NTC_ERR_NONE, ntc_init(&ntc, NTC_SIDE_GND, 0xFFFFFFFEU, 0xFFFFFFFFU, 0xFFFFFFFFU,
                                             3950U));
    TEST_ASSERT_EQUAL(NTC_ERR_NONE, ntc_convert(&ntc, 0x7FFFFFFFU));
    TEST_ASSERT_EQUAL_INT32(2500, ntc.data.temperature);

    /* The steepest slope there is: the ends are still an open wire and a short. */
    TEST_ASSERT_EQUAL(NTC_ERR_NONE, ntc_init(&ntc, NTC_SIDE_GND, 0xFFFFFFFFU, 0xFFFFFFFFU, 1U, 1U));
    TEST_ASSERT_EQUAL(NTC_ERR_OPEN, ntc_convert(&ntc, 0xFFFFFFFEU));
    TEST_ASSERT_EQUAL(NTC_ERR_NONE, ntc_init(&ntc, NTC_SIDE_GND, 0xFFFFFFFFU, 1U, 0xFFFFFFFFU, 1U));
    TEST_ASSERT_EQUAL(NTC_ERR_SHORT, ntc_convert(&ntc, 1U));
}

static void test_the_table_follows_the_datasheet(void)
{
    uint32_t i;
    int32_t  celsius;

    TEST_ASSERT_EQUAL(NTC_ERR_NONE, ntc_init_table(&ntc, NTC_SIDE_GND, 0xFFFFFFU, 10000U, vishay,
                                                   COUNT_OF(vishay)));

    for (i = 0U; i < COUNT_OF(datasheet); i++)
    {
        celsius = -40 + (5 * (int32_t)i);

        /* The B value is 3 degrees off at -40 and 0.8 at 0. */
        TEST_ASSERT_EQUAL(NTC_ERR_NONE, ntc_convert(&ntc, reading(datasheet[i], 10000.0, 0xFFFFFFU)));
        TEST_ASSERT_INT32_WITHIN(11, celsius * 100, ntc.data.temperature);
    }
}

static void test_the_table_is_exact_on_its_rows(void)
{
    uint32_t i;
    uint32_t adc;

    for (i = 0U; i < COUNT_OF(vishay); i++)
    {
        adc = reading(vishay[i].ohms, 10000.0, 0xFFFFFFU);

        TEST_ASSERT_EQUAL(NTC_ERR_NONE, ntc_init_table(&ntc, NTC_SIDE_GND, 0xFFFFFFU, 10000U, vishay,
                                                       COUNT_OF(vishay)));
        TEST_ASSERT_EQUAL(NTC_ERR_NONE, ntc_convert(&ntc, adc));
        TEST_ASSERT_INT32_WITHIN(1, vishay[i].temperature * 100, ntc.data.temperature);

        TEST_ASSERT_EQUAL(NTC_ERR_NONE, ntc_init_table(&ntc, NTC_SIDE_VREF, 0xFFFFFFU, 10000U, vishay,
                                                       COUNT_OF(vishay)));
        TEST_ASSERT_EQUAL(NTC_ERR_NONE, ntc_convert(&ntc, 0xFFFFFFU - adc));
        TEST_ASSERT_INT32_WITHIN(1, vishay[i].temperature * 100, ntc.data.temperature);
    }
}

static void test_two_rows_are_a_b_value(void)
{
    ntc_point_t rows[2];
    uint32_t    adc;
    double      want;

    rows[0].temperature = 0;
    rows[0].ohms        = (uint32_t)lround(ohms_at(0.0, 1e6, 3950.0));
    rows[1].temperature = 50;
    rows[1].ohms        = (uint32_t)lround(ohms_at(50.0, 1e6, 3950.0));

    TEST_ASSERT_EQUAL(NTC_ERR_NONE, ntc_init_table(&ntc, NTC_SIDE_GND, ADC_16BIT, 1000000U, rows, 2U));

    /* Between them, and far outside both. */
    for (adc = 2000U; adc < 64000U; adc += 7U)
    {
        want = exact(adc, ADC_16BIT, 1e6, 1e6, 3950.0);
        TEST_ASSERT_EQUAL(NTC_ERR_NONE, ntc_convert(&ntc, adc));
        TEST_ASSERT_TRUE(fabs(want - ntc.data.temperature) < 1.0);
    }
}

static void test_outside_the_table(void)
{
    TEST_ASSERT_EQUAL(NTC_ERR_NONE, ntc_init_table(&ntc, NTC_SIDE_GND, 0xFFFFFFU, 10000U, vishay,
                                                   COUNT_OF(vishay)));

    /* 150 C, 25 degrees past the last row: 182.6 ohms in the datasheet. */
    TEST_ASSERT_EQUAL(NTC_ERR_NONE, ntc_convert(&ntc, reading(182.6, 10000.0, 0xFFFFFFU)));
    TEST_ASSERT_INT32_WITHIN(100, 15000, ntc.data.temperature);

    /* And the ends are found as ever. */
    TEST_ASSERT_EQUAL(NTC_ERR_OPEN, ntc_convert(&ntc, 0xFFFFFFU - 10U));
    TEST_ASSERT_EQUAL(NTC_ERR_SHORT, ntc_convert(&ntc, 10U));
}

static void test_open_and_short_on_each_side(void)
{
    TEST_ASSERT_EQUAL(NTC_ERR_NONE, ntc_init(&ntc, NTC_SIDE_GND, ADC_12BIT, 10000U, 10000U, 3950U));
    TEST_ASSERT_EQUAL(NTC_ERR_NONE, ntc_convert(&ntc, 1000U));

    TEST_ASSERT_EQUAL(NTC_ERR_OPEN, ntc_convert(&ntc, 4095U));
    TEST_ASSERT_EQUAL(NTC_ERR_OPEN, ntc.data.result);
    TEST_ASSERT_EQUAL(NTC_ERR_OPEN, ntc_convert(&ntc, 4070U));
    TEST_ASSERT_EQUAL(NTC_ERR_SHORT, ntc_convert(&ntc, 5U));
    TEST_ASSERT_EQUAL(NTC_ERR_SHORT, ntc_convert(&ntc, 0U));
    TEST_ASSERT_EQUAL(NTC_ERR_SHORT, ntc.data.result);

    TEST_ASSERT_EQUAL(NTC_ERR_NONE, ntc_init(&ntc, NTC_SIDE_VREF, ADC_12BIT, 10000U, 10000U, 3950U));
    TEST_ASSERT_EQUAL(NTC_ERR_SHORT, ntc_convert(&ntc, 4095U));
    TEST_ASSERT_EQUAL(NTC_ERR_SHORT, ntc_convert(&ntc, 4090U));
    TEST_ASSERT_EQUAL(NTC_ERR_OPEN, ntc_convert(&ntc, 25U));
    TEST_ASSERT_EQUAL(NTC_ERR_OPEN, ntc_convert(&ntc, 0U));
}

static void test_the_limits(void)
{
    /* The first reading on each side of -55 and of 300. */
    TEST_ASSERT_EQUAL(NTC_ERR_NONE, ntc_init(&ntc, NTC_SIDE_GND, 0xFFFFFFU, 10000U, 10000U, 3950U));

    TEST_ASSERT_EQUAL(NTC_ERR_NONE,
                      ntc_convert(&ntc, reading(ohms_at(-54.99, 1e4, 3950.0), 1e4, 0xFFFFFFU)));
    TEST_ASSERT_EQUAL_INT32(-5499, ntc.data.temperature);
    TEST_ASSERT_EQUAL(NTC_ERR_OPEN,
                      ntc_convert(&ntc, reading(ohms_at(-55.01, 1e4, 3950.0), 1e4, 0xFFFFFFU)));

    TEST_ASSERT_EQUAL(NTC_ERR_NONE,
                      ntc_convert(&ntc, reading(ohms_at(299.9, 1e4, 3950.0), 1e4, 0xFFFFFFU)));
    TEST_ASSERT_INT32_WITHIN(2, 29990, ntc.data.temperature);
    TEST_ASSERT_EQUAL(NTC_ERR_SHORT,
                      ntc_convert(&ntc, reading(ohms_at(300.1, 1e4, 3950.0), 1e4, 0xFFFFFFU)));
}

static void test_an_error_keeps_the_temperature(void)
{
    TEST_ASSERT_EQUAL(NTC_ERR_NONE, ntc_init(&ntc, NTC_SIDE_GND, 4096U, 10000U, 10000U, 3950U));
    TEST_ASSERT_EQUAL(NTC_ERR_NONE, ntc_convert(&ntc, 2048U));

    TEST_ASSERT_EQUAL(NTC_ERR_OPEN, ntc_convert(&ntc, 4096U));
    TEST_ASSERT_EQUAL_INT32(2500, ntc.data.temperature);
    TEST_ASSERT_EQUAL(NTC_ERR_SHORT, ntc_convert(&ntc, 0U));
    TEST_ASSERT_EQUAL_INT32(2500, ntc.data.temperature);

    /* A reading the ADC cannot give: adc_max is set for fewer bits than it has. */
    TEST_ASSERT_EQUAL(NTC_ERR_INVALID, ntc_convert(&ntc, 4097U));
    TEST_ASSERT_EQUAL(NTC_ERR_INVALID, ntc.data.result);
    TEST_ASSERT_EQUAL_INT32(2500, ntc.data.temperature);
}

static void test_init_refuses(void)
{
    TEST_ASSERT_EQUAL(NTC_ERR_INVALID, ntc_init(&ntc, (ntc_side_t)0, 4095U, 10000U, 10000U, 3950U));
    TEST_ASSERT_EQUAL(NTC_ERR_INVALID, ntc_init(&ntc, (ntc_side_t)3, 4095U, 10000U, 10000U, 3950U));
    TEST_ASSERT_EQUAL(NTC_ERR_INVALID, ntc_init(&ntc, NTC_SIDE_GND, 0U, 10000U, 10000U, 3950U));
    TEST_ASSERT_EQUAL(NTC_ERR_INVALID, ntc_init(&ntc, NTC_SIDE_GND, 4095U, 0U, 10000U, 3950U));
    TEST_ASSERT_EQUAL(NTC_ERR_INVALID, ntc_init(&ntc, NTC_SIDE_GND, 4095U, 10000U, 0U, 3950U));
    TEST_ASSERT_EQUAL(NTC_ERR_INVALID, ntc_init(&ntc, NTC_SIDE_GND, 4095U, 10000U, 10000U, 0U));
    TEST_ASSERT_EQUAL(NTC_ERR_INVALID, ntc.data.result);

    /* Refused, a handle that worked before works no more. */
    TEST_ASSERT_EQUAL(NTC_ERR_NONE, ntc_init(&ntc, NTC_SIDE_GND, 4095U, 10000U, 10000U, 3950U));
    TEST_ASSERT_EQUAL(NTC_ERR_INVALID, ntc_init(&ntc, NTC_SIDE_GND, 4095U, 10000U, 10000U, 0U));
    TEST_ASSERT_EQUAL(NTC_ERR_INVALID, ntc_convert(&ntc, 2048U));
}

static void test_a_wrong_table_is_refused(void)
{
    static const ntc_point_t warm[]     = { { 50, 3605U }, { 25, 10000U }, { 0, 32554U } };
    static const ntc_point_t first[]    = { { 0, 3255U }, { 25, 10000U }, { 50, 3605U } };
    static const ntc_point_t degrees[]  = { { 0, 32554U }, { 25, 10000U }, { 25, 9000U } };
    static const ntc_point_t typing[]   = { { 0, 32554U }, { 25, 10000U }, { 50, 36050U } };
    static const ntc_point_t equal[]    = { { 0, 32554U }, { 25, 10000U }, { 50, 10000U } };
    static const ntc_point_t no_ohms[]  = { { 0, 32554U }, { 25, 10000U }, { 50, 0U } };
    static const ntc_point_t cold[]     = { { -56, 99999U }, { 25, 10000U } };
    static const ntc_point_t too_hot[]  = { { 25, 10000U }, { 301, 50U } };
    static const ntc_point_t ends[]     = { { -55, 990000U }, { 300, 50U } };

    /* Refused, a handle that worked before works no more. */
    TEST_ASSERT_EQUAL(NTC_ERR_NONE, ntc_init_table(&ntc, NTC_SIDE_GND, 4095U, 10000U, vishay, 7U));
    TEST_ASSERT_EQUAL(NTC_ERR_INVALID, ntc_init_table(&ntc, NTC_SIDE_GND, 4095U, 10000U, warm, 3U));
    TEST_ASSERT_EQUAL(NTC_ERR_INVALID, ntc_convert(&ntc, 2048U));

    TEST_ASSERT_EQUAL(NTC_ERR_INVALID, ntc_init_table(&ntc, NTC_SIDE_GND, 4095U, 10000U, first, 3U));
    TEST_ASSERT_EQUAL(NTC_ERR_INVALID, ntc_init_table(&ntc, NTC_SIDE_GND, 4095U, 10000U, degrees, 3U));
    TEST_ASSERT_EQUAL(NTC_ERR_INVALID, ntc_init_table(&ntc, NTC_SIDE_GND, 4095U, 10000U, typing, 3U));
    TEST_ASSERT_EQUAL(NTC_ERR_INVALID, ntc_init_table(&ntc, NTC_SIDE_GND, 4095U, 10000U, equal, 3U));
    TEST_ASSERT_EQUAL(NTC_ERR_INVALID, ntc_init_table(&ntc, NTC_SIDE_GND, 4095U, 10000U, no_ohms, 3U));
    TEST_ASSERT_EQUAL(NTC_ERR_INVALID, ntc_init_table(&ntc, NTC_SIDE_GND, 4095U, 10000U, cold, 2U));
    TEST_ASSERT_EQUAL(NTC_ERR_INVALID, ntc_init_table(&ntc, NTC_SIDE_GND, 4095U, 10000U, too_hot, 2U));
    TEST_ASSERT_EQUAL(NTC_ERR_INVALID, ntc.data.result);
    TEST_ASSERT_EQUAL(NTC_ERR_INVALID, ntc_convert(&ntc, 2048U));

    /* One row is no line, and none at all is no table. */
    TEST_ASSERT_EQUAL(NTC_ERR_INVALID, ntc_init_table(&ntc, NTC_SIDE_GND, 4095U, 10000U, vishay, 1U));
    TEST_ASSERT_EQUAL(NTC_ERR_INVALID, ntc_init_table(&ntc, NTC_SIDE_GND, 4095U, 10000U, vishay, 0U));

    TEST_ASSERT_EQUAL(NTC_ERR_INVALID, ntc_init_table(&ntc, (ntc_side_t)0, 4095U, 10000U, vishay, 7U));
    TEST_ASSERT_EQUAL(NTC_ERR_INVALID, ntc_init_table(&ntc, NTC_SIDE_GND, 0U, 10000U, vishay, 7U));
    TEST_ASSERT_EQUAL(NTC_ERR_INVALID, ntc_init_table(&ntc, NTC_SIDE_GND, 4095U, 0U, vishay, 7U));

    TEST_ASSERT_EQUAL(NTC_ERR_NONE, ntc_init_table(&ntc, NTC_SIDE_GND, 4095U, 10000U, ends, 2U));
    TEST_ASSERT_EQUAL(NTC_ERR_NONE, ntc.data.result);
}

static void test_before_init(void)
{
    TEST_ASSERT_EQUAL(NTC_ERR_INVALID, ntc_convert(&ntc, 0U));
    TEST_ASSERT_EQUAL(NTC_ERR_INVALID, ntc_convert(&ntc, 100U));
}

static void test_null_pointers_are_caught_by_assert(void)
{
    int call;

    assert_expected = true;

    for (call = 0; call < NULL_CALLS; call++)
    {
        if (setjmp(assert_jump) == 0)
        {
            switch (call)
            {
                case 0: (void)ntc_init(NULL, NTC_SIDE_GND, 4095U, 10000U, 10000U, 3950U); break;
                case 1: (void)ntc_init_table(NULL, NTC_SIDE_GND, 4095U, 10000U, vishay, 7U); break;
                case 2: (void)ntc_init_table(&ntc, NTC_SIDE_GND, 4095U, 10000U, NULL, 7U); break;
                default: (void)ntc_convert(NULL, 2048U); break;
            }

            TEST_FAIL_MESSAGE("a NULL went through");
        }
    }

    TEST_ASSERT_EQUAL_UINT32(NULL_CALLS, asserts);
}

/*
 * ****************************************************************************************************
 * main
 * ****************************************************************************************************
*/

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_half_the_reference_is_25_degrees);
    RUN_TEST(test_every_reading_of_the_common_ones);
    RUN_TEST(test_a_sum_of_readings);
    RUN_TEST(test_the_largest_values_do_not_overflow);
    RUN_TEST(test_the_table_follows_the_datasheet);
    RUN_TEST(test_the_table_is_exact_on_its_rows);
    RUN_TEST(test_two_rows_are_a_b_value);
    RUN_TEST(test_outside_the_table);
    RUN_TEST(test_open_and_short_on_each_side);
    RUN_TEST(test_the_limits);
    RUN_TEST(test_an_error_keeps_the_temperature);
    RUN_TEST(test_init_refuses);
    RUN_TEST(test_a_wrong_table_is_refused);
    RUN_TEST(test_before_init);
    RUN_TEST(test_null_pointers_are_caught_by_assert);
    return UNITY_END();
}
