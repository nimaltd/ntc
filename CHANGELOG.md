# Changelog

The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project follows [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [2.0.0] - 2026-12-26

A rewrite. Code written for version 1 will not compile until it is updated.

### Changed

- **Each NTC has a handle of its own**, set up by `ntc_init()`, and
  `ntcConfig.h` is gone:

  | Was | Is now |
  |---|---|
  | `ntc.h`, `ntc.c` at the top of the repository | `src/ntc.h`, `src/ntc.c` |
  | `ntcConfig.h`: one `_NTC_R_SERIES`, `_NTC_R_NOMINAL`, `_NTC_BETA` and `_NTC_ADC_MAX` for the whole project | the arguments of `ntc_init(&ntc, side, adc_max, r_series, r25, beta)`, for each NTC |
  | `float t = ntc_convertToC(adc)` | `ntc_convert(&ntc, adc)`, then `ntc.temperature`, in hundredths of a degree |
  | `float t = ntc_convertToF(adc)` | `(ntc.temperature * 9 / 5) + 3200`, in hundredths of a degree F |
  | `_NTC_TEMP_NOMINAL` | gone: every datasheet gives the resistance at 25 C. For another point, use two rows of a table |

- **No floating point.** The sums are whole numbers, and within a hundredth of
  a degree of the exact formula. On a Cortex-M0, version 1 brought in about 5 KB
  of floating point code. Version 2 is about 1.5 KB in all.
- Installed with [libNIMA](https://github.com/nimaltd/libNIMA), and licensed
  under Apache-2.0 rather than GPL-3.0.
- **What the handle holds is in groups**: the last reading in `data`, so
  `ntc.data.temperature`, and what the library keeps for itself in `priv`.

### Added

- `ntc_init_table()` takes rows of the datasheet's own table in place of the B
  value. Seven rows of a common 10 k NTC follow its datasheet to 0.1 C from
  -40 to 125 C, where its B value is 3 C off at -40.
- The NTC may be on either side of the divider, `NTC_SIDE_GND` or
  `NTC_SIDE_VREF`.
- `NTC_ERR_OPEN` and `NTC_ERR_SHORT`, for a broken wire and a short.
- `adc_max` takes any number, so a sum of readings can be converted as it is,
  with no division and none of its finer steps lost.
- A NULL pointer is caught by `assert_param()`, as the HAL does.
- Host unit tests, run on every commit.
- `ntc_version.h`, with `NTC_VERSION` for `#if` and `NTC_VERSION_STRING` to
  print.

### Fixed

- An open wire and a short both came out as -273.15 C, like a reading. Code that
  turned a heater on below a limit would keep it on for a broken sensor.
- A reading just short of an end gave a temperature no NTC works at, 4094 of
  4095 was -90 C, with nothing to say so.

## [1.0.0] - 2020-05-04

- First release.
