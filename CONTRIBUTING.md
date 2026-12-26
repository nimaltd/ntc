# Contributing

Thanks for wanting to help. Bug reports, fixes and new features are all welcome.
There is no contributor agreement to sign: under section 5 of the Apache Licence
2.0, anything you submit for inclusion is covered by the project's own licence.

## Reporting a bug

Open an issue and include the NTC you have, with a link to its datasheet, the
series resistor and which side the NTC is on, your ADC's bits, the reading you
gave `ntc_convert()`, and the temperature and error you got back. Those numbers
are enough to repeat it on a PC. A failing test is even better, see below.

## Making a change

1. Add or update a test in `test/test_ntc.c` that fails before your change and
   passes after it. If a change cannot be covered by a test, say why in the pull
   request.
2. Run the tests:

   ```bash
   python test/run_tests.py
   ```

3. Match the existing code style. The short version: 4 spaces and no tabs, Allman
   braces, `snake_case`, every file scope name prefixed with `ntc_`, a Doxygen
   block on every public function, section banners at 103 columns, and comments
   in plain 7-bit ASCII with no em dashes. A `.clang-format` in the project root
   handles the mechanical parts:

   ```bash
   clang-format -i src/ntc.c src/ntc.h
   ```

4. Keep it free of floating point, and of the ADC. ntc is given a number, and
   works with any ADC, on any family, read any way.

## What CI checks

Every pull request runs two jobs, and both must be green:

- the full test suite on Ubuntu, built with `-Wall -Wextra -Wpedantic -Werror`
- a cross compile of `src/ntc.c` for Cortex-M0, M0+, M4, M7 and M33, with the
  same warning settings

Warnings are errors, so a build that warns will not merge.

## Questions

Open an issue, or reach me at nima.askari@gmail.com.
