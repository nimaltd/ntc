# 🌡️ ntc

[![CI](https://github.com/nimaltd/ntc/actions/workflows/ci.yml/badge.svg)](https://github.com/nimaltd/ntc/actions/workflows/ci.yml)
[![Stars](https://img.shields.io/github/stars/nimaltd/ntc?style=social)](https://github.com/nimaltd/ntc)
[![License](https://img.shields.io/badge/license-Apache--2.0-blue)](LICENSE.md)

The temperature of an NTC thermistor from an ADC reading, written in C for STM32.

One NTC, one resistor, one ADC pin. You read the ADC in any way you like, and `ntc_convert()` turns the number into hundredths of a degree, with no floating point. It works on any STM32 family, bare metal or with any RTOS.

---

## ✨ What you get

- `ntc_init()` with the two numbers printed on every NTC's page: its ohms at 25 C and its
  B value
- `ntc_init_table()` with a few rows of the datasheet's table instead, for a tenth of a degree
  where the B value is off by three
- A broken wire and a short are errors, not temperatures
- The NTC on either side of the divider, and as many NTCs as you have, a handle each
- Works on a sum of readings as it is, so averaging costs nothing
- Whole numbers only: within a hundredth of a degree of the exact formula, on a core with no
  FPU as well
- No HAL calls, no interrupt, no configuration file
- Small: about 1.6 KB of flash and 28 bytes of RAM for each NTC
- Unit tested on every commit, against the exact formula and a maker's own table

---

## 📁 Layout

```
src/    ntc.h, ntc.c, ntc_version.h
test/   host unit tests, run on a PC
```

Installed into a project, the code keeps its `src/` folder, with the README, changelog and licence files around it. There is no `test/`: the section below about the tests refers to this repository, not to an installed copy.

`ntc_version.h` is for code that needs to know the version: `#if NTC_VERSION >= NTC_VERSION_OF(2, 0, 0)`, or `NTC_VERSION_STRING` to print it.

---

## ⚙️ Installing it

[libNIMA](https://github.com/nimaltd/libNIMA) copies the library into your project and adds it to your CMake, STM32CubeIDE, Keil, IAR or Makefile project for you. Your project file is backed up first.

Get it once per machine from [its releases page](https://github.com/nimaltd/libNIMA/releases/latest): the installer for Windows, macOS or Linux, which puts the `libnima` command on your PATH as well.

Then, from the root of your STM32 project:

```bash
libnima nimaltd/ntc
```

ntc needs no other library, so nothing else is installed with it.

### From a downloaded zip

Downloaded this repository with **Code**, **Download ZIP**? Give libNIMA the zip in place of `nimaltd/ntc`, with no need to unpack it:

```bash
libnima D:/Downloads/ntc-main.zip
```

Only the files the library needs are copied into your project, and the zip is left alone. An unpacked folder works the same way. [libNIMA's README](https://github.com/nimaltd/libNIMA#using-it) has every option, and how to install on a machine with no internet at all.

### Updating, and pinning a version

Run the same command again, and the code is replaced. ntc has no settings of its own to keep.

By default you get the newest code on `main`. To hold a project on one version, add `--ref` with a commit:

```bash
libnima nimaltd/ntc --ref eccfe57
```

### Or copy the files in by hand

1. Copy `src/ntc.h` and `src/ntc_version.h` into your project's `Core/Inc`
2. Copy `src/ntc.c` into your project's `Core/Src`

### Or add the whole repository to a CMake build

If you keep this repository as a submodule rather than installing it:

```cmake
add_subdirectory(ntc)
target_link_libraries(${CMAKE_PROJECT_NAME} nimaltd::ntc)
```

`target_link_libraries` has no `PRIVATE` on purpose. CubeMX links your application without one, and CMake refuses to mix the two forms on one target.

The target is INTERFACE, the same kind `libnima` writes: the sources compile as part of your own target, so they find `main.h` and the HAL with your include paths and defines.

---

## 🔌 Wiring and CubeMX

```
   VDDA (VREF+)                VDDA (VREF+)
      |                           |
     [R]  series, 1 %            [NTC]
      |                           |
      +---- ADC pin               +---- ADC pin
      |                           |
    [NTC]                        [R]  series, 1 %
      |                           |
     GND                         GND

   NTC_SIDE_GND                NTC_SIDE_VREF
```

- Take the top from the same supply the ADC measures against: VDDA, or the VREF+ pin on a package that has one. Then a supply that is 3.2 V rather than 3.3 V changes nothing, since both ends of the sum move together
- The series resistor: about what the NTC has at the temperature you care about most, so 10 k for a 10 k NTC around 25 C. The steps of the ADC are finest there: with 12 bits, about 0.02 C each
- 100 nF from the pin to ground, close to the pin, if the wires are long

In CubeMX: enable the pin's ADC channel, single ended, and give it the **longest Sampling Time** there is. The ADC takes its charge through several kilohms, and with a short time every reading comes out wrong by the same few counts.

---

## 🚀 Getting started

A 10 k NTC with a B value of 3950, to ground, on a 12 bit ADC:

```c
#include "ntc.h"

ntc_t ntc;

int main(void)
{
    /* ... HAL init, MX_ADC1_Init() ... */

    ntc_init(&ntc, NTC_SIDE_GND, 4095, 10000, 10000, 3950);

    while (1)
    {
        HAL_ADC_Start(&hadc1);
        HAL_ADC_PollForConversion(&hadc1, 10);

        if (ntc_convert(&ntc, HAL_ADC_GetValue(&hadc1)) == NTC_ERR_NONE)
        {
            show(ntc.data.temperature);      /* 2437 is 24.37 C */
        }

        HAL_Delay(500);
    }
}
```

The numbers are the ADC's highest reading, the series resistor, and the NTC's ohms at 25 C and B value. Every call returns `NTC_ERR_NONE` when it worked, which is 0. So check for it by name: `if (ntc_convert(...))` would mean "if it failed".

If your family has `HAL_ADCEx_Calibration_Start()`, call it once before the first reading. The ADC is several counts off without it.

By DMA, from an interrupt, with a scan of ten channels: it is all the same to ntc, which only wants the number.

### A steadier temperature

One reading of a 12 bit ADC moves by a few counts, a few hundredths of a degree or a tenth. Add 16 of them, and make `adc_max` 16 times larger. There is nothing to divide, and the sum has finer steps than one reading does:

```c
ntc_init(&ntc, NTC_SIDE_GND, 16 * 4095, 10000, 10000, 3950);

uint32_t sum = 0;

for (int i = 0; i < 16; i++)
{
    HAL_ADC_Start(&hadc1);
    HAL_ADC_PollForConversion(&hadc1, 10);
    sum += HAL_ADC_GetValue(&hadc1);
}

ntc_convert(&ntc, sum);
```

### The datasheet's table

The B value is one straight line drawn through two points of the NTC's curve, mostly 25 and 85 C. Away from them it drifts off. The table in the datasheet is the curve itself, so give ntc some of its rows, the coldest first:

```c
/* Vishay NTCLE100E3103. */
static const ntc_point_t table[] =
{
    { -40, 332094 }, { -20, 96358 }, { 0, 32554 }, { 25, 10000 },
    {  50, 3605 },   {  85, 1070 },  { 125, 339 },
};

ntc_init_table(&ntc, NTC_SIDE_GND, 4095, 10000, table, 7);
```

What each is off by, for this NTC, against every row of its datasheet:

| At | B value, 3977 | The 7 rows above |
|---|---|---|
| -40 C | +3.0 C | 0.0 |
| -20 C | +1.7 C | 0.0 |
| 0 C | +0.8 C | 0.0 |
| 25 C | 0.0 | 0.0 |
| 40 C | -0.2 C | within 0.1 C |
| 60 C | -0.3 C | within 0.1 C |
| 100 C | +0.4 C | within 0.1 C |
| 120 C | +1.2 C | within 0.1 C |

For a room, the B value will do. For a freezer, a boiler or a 3D printer's hot end, take the table. Three rows are enough for a narrow range: with 0, 25 and 50 C this one stays within 0.1 C between them. The table has to stay where it is, as the handle points at it, so make it `static const`.

The NTC has a tolerance of its own, which neither can remove: a 5 % one may be 1.1 C off at 25 C, and a 1 % one 0.2 C.

### An open wire, a short

An NTC that has come off reads as very cold, and one that is shorted as very hot. A heater that takes that for a temperature never switches off. So past -55 C and 300 C `ntc_convert()` returns an error:

```c
switch (ntc_convert(&ntc, adc))
{
    case NTC_ERR_NONE:  control(ntc.data.temperature);  break;
    case NTC_ERR_OPEN:                             /* the wire is off */
    case NTC_ERR_SHORT: heater_off();              break;
    default:            break;
}
```

`ntc.data.temperature` keeps the last good value then, and `ntc.data.result` the error.

---

## 🧰 API

| Function | What it does |
|---|---|
| `ntc_err_t ntc_init(ntc_t *handle, ntc_side_t side, uint32_t adc_max, uint32_t r_series, uint32_t r25, uint16_t beta)` | Set up one NTC by its ohms at 25 C and its B value |
| `ntc_err_t ntc_init_table(ntc_t *handle, ntc_side_t side, uint32_t adc_max, uint32_t r_series, const ntc_point_t *table, uint8_t count)` | Set up one NTC by 2 to 255 rows of its datasheet's table. Beyond the first and last row, the line goes on |
| `ntc_err_t ntc_convert(ntc_t *handle, uint32_t adc)` | Turn a reading into `data.temperature` |

What an `ntc_t` holds for you to read:

| Member | Is |
|---|---|
| `data.temperature` | Hundredths of a degree Celsius, -5500 to 30000, from the last reading that worked |
| `data.result` | What the last `ntc_convert()` returned |

| Error | Means |
|---|---|
| `NTC_ERR_NONE` | Done: `temperature` is new |
| `NTC_ERR_INVALID` | From an init: an argument of 0, a side that is not one, or a table that is not in order: the coldest row first, every next one warmer and of less ohms, from -55 to 300 C. From `ntc_convert()`: a handle no init accepted, or a reading over `adc_max` |
| `NTC_ERR_OPEN` | Colder than -55 C: the NTC or a wire of it is open |
| `NTC_ERR_SHORT` | Hotter than 300 C: the NTC or its wires are shorted |

No call waits, and none uses the HAL. `ntc_convert()` may be called from an interrupt or from any thread, as long as only one of them uses a handle.

A `NULL` pointer is a bug in the calling code, so it is not returned as an error: `assert_param()` stops at it, the way the HAL does. That needs **Enable Full Assert** in CubeMX (Project Manager, Code Generator), which defines `USE_FULL_ASSERT`. Turn it on while developing, and a `NULL` lands in `assert_failed()` with the file and line. Without it, nothing checks.

---

## 🧪 Running the tests

The tests run on your PC, not on hardware. Thousands of readings, over the whole range and on both sides of the divider, are converted and held against the exact formula in `double`: none may be more than half a hundredth of a degree off, apart from the rounding. The table is held against every row of a Vishay datasheet, and open wires, shorts, wrong tables and the largest numbers there are get tests of their own. You need cmake and any C compiler, nothing else: [Unity](https://github.com/ThrowTheSwitch/Unity) is vendored into `test/unity/`, so there is nothing to install.

One command does everything:

```bash
python test/run_tests.py
```

It configures, builds and runs the suite, then tells you plainly whether it passed. Add `--clean` to start from an empty build folder.

If you prefer doing it by hand:

```bash
cmake -S test -B test/build
cmake --build test/build
ctest --test-dir test/build --output-on-failure
```

---

## ⬆️ Coming from version 1

Version 1 is kept as the release [v1.0.0](https://github.com/nimaltd/ntc/releases/tag/v1.0.0), for a project that stays on it.

| Was | Is now |
|---|---|
| `ntcConfig.h` | `ntc_init(&ntc, NTC_SIDE_GND, _NTC_ADC_MAX, _NTC_R_SERIES, _NTC_R_NOMINAL, _NTC_BETA)`, with your numbers |
| `float t = ntc_convertToC(adc)` | `ntc_convert(&ntc, adc)`, then `ntc.data.temperature` in hundredths of a degree |
| `float t = ntc_convertToF(adc)` | `(ntc.data.temperature * 9 / 5) + 3200`, in hundredths of a degree F |
| `_NTC_TEMP_NOMINAL` | Gone: 25 C, as in every datasheet. For another point, use two rows of a table |

Version 1 gave -273.15 for an open wire and for a short, as if it had measured it. If your code looks for that value, look at what `ntc_convert()` returns instead.

---

## 🛠️ Troubleshooting

**The temperature is mirrored: it falls when it should rise.** The NTC is on the other side of the divider. Use the other `NTC_SIDE_`.

**`NTC_ERR_OPEN` or `NTC_ERR_SHORT` all the time.** Look at the reading itself. Near 0 or near `adc_max`, it is the wiring. Around the middle, `adc_max` is not your ADC's: 4095 for 12 bits, 65535 for 16.

**`NTC_ERR_INVALID` from `ntc_convert()`.** The init refused its arguments, so look at what it returned, or the reading is over `adc_max`.

**A few degrees off everywhere.** Give the channel a longer sampling time, and calibrate the ADC. Then measure the series resistor: 5 % there is more than a degree.

**Right at 25 C and off when hot or cold.** That is the B value. Use the datasheet's table. Datasheets give several B values too, such as B25/50 and B25/85: take the one for your range.

**The temperature jumps.** Add up 16 readings, as above, and put 100 nF from the pin to ground.

---

## 🤝 Contributing

Bug reports and pull requests are welcome. See [CONTRIBUTING.md](CONTRIBUTING.md) for the style rules and how to run the tests. Nothing to sign, just open a pull request.

---

## 💖 Support

I write these libraries in my own time and give them away, because good tools should be easy to get. If this one saved you an afternoon, there are two things that genuinely help:

**⭐ Star the repo.** It costs you one click, it helps other engineers find the library, and it is the main reason I keep going.

**☕ [Buy me a coffee on Ko-fi](https://ko-fi.com/nimaltd).** Any amount is a real motivation to keep writing, documenting and maintaining this work.

[![GitHub](https://img.shields.io/badge/GitHub-Follow-black?style=for-the-badge&logo=github)](https://github.com/NimaLTD)
[![YouTube](https://img.shields.io/badge/YouTube-Subscribe-red?style=for-the-badge&logo=youtube)](https://youtube.com/@nimaltd)
[![Instagram](https://img.shields.io/badge/Instagram-Follow-purple?style=for-the-badge&logo=instagram)](https://instagram.com/github.nimaltd)
[![LinkedIn](https://img.shields.io/badge/LinkedIn-Connect-blue?style=for-the-badge&logo=linkedin)](https://linkedin.com/in/nimaltd)
[![Email](https://img.shields.io/badge/Email-Contact-red?style=for-the-badge&logo=gmail)](mailto:nima.askari@gmail.com)
[![Ko-fi](https://img.shields.io/badge/Ko--fi-Support-orange?style=for-the-badge&logo=ko-fi)](https://ko-fi.com/nimaltd)

---

## 📜 License

Apache License 2.0. See [LICENSE.md](LICENSE.md).

You are free to use this in commercial and closed source products. What the license asks in return is that you keep the copyright notice and pass along the [NOTICE](NOTICE) file, so the credit travels with the code.

The test folder vendors [Unity](https://github.com/ThrowTheSwitch/Unity) under its own MIT license, kept in [test/unity/LICENSE.txt](test/unity/LICENSE.txt). It is only used for testing and is not part of what you flash to a device.
