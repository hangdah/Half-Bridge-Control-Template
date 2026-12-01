# Repository Guidelines

## Project Structure & Module Organization

This repository is a Code Composer Studio (CCS) project for a TMS320F28335 half-bridge control template, being migrated from a boost-converter template. The current CCS project name is `dah_halfbridge_control_template`. `main.c` directly performs system startup and foreground services, owns the private controller instance, and defines `GetHalfBridgeHandle()` (declared in `function.h`). Application peripherals and control logic live in `APP/` (`function.c`, `adc.c`, `epwm.c`, `mppt.c`, timers, LED, and helper functions), with public declarations in `APP/APP_Libraries/`. Device-support sources, linker command files, assembly startup code, and `IQmath.lib` are under `DSP2833x_Librsries/`. CCS metadata is stored in `.project`, `.cproject`, and `.ccsproject`; the target connection is defined by `targetConfigs/TMS320F28335.ccxml`. Treat `Debug/` as generated build output.

## Migration Scope

The template uses `HalfBridgeController` and `GetHalfBridgeHandle()`. ADC data and processing belong to `adc.c` / `adc.h`: `AdcValues` stores `CH1` through `CH4`, per-channel calibration and independent peak/valley filter histories. Initialize it with `ADC_Values_Init()` before `Control_Init()`. Sampling functions accept `AdcValues *`; application algorithms and protection retain explicit physical-role mappings (CH1=IL, CH2=Vout, CH3=Vin, CH4=Iout). CSV output remains CH3, CH2, CH1, CH4. Both sampling phases use each channel's own calibration; the previous peak CH4 calibration mismatch has been corrected. Startup and background services are written directly in `main.c`; the application wrapper layer has been removed. Preserve the existing startup order, controller interfaces, control laws, hardware configuration, and parameters when simplifying structure. Further algorithm adaptation and half-bridge hardware validation depend on the intended application. Original boost bench results do not establish half-bridge behavior. Before changing hardware-related code, confirm the actual half-bridge topology, gate polarity, complementary PWM and dead time, modulation strategy, ADC mapping, startup sequence, and fault shutdown requirements. Do not infer a specific half-bridge application or reuse boost parameters as validated half-bridge defaults.

## Build, Test, and Development Commands

- Import the repository in CCS with **File > Import > CCS Projects**, select the `Debug` or `Release` configuration, then use **Project > Build Project**.
- `gmake -C Debug all` builds from a CCS-enabled command prompt using the generated makefiles.
- `gmake -C Debug clean` removes generated Debug artifacts.

The project expects TI C2000 Compiler `22.6.1.LTS`. Generated makefiles contain machine-specific absolute paths, so prefer rebuilding through CCS after moving the repository; do not hand-edit files under `Debug/`.

## Coding Style & Naming Conventions

Follow the existing embedded-C style: four-space indentation, braces on the next line for functions, and one hardware responsibility per module. Preserve established names and TI types such as `Uint16`. Public peripheral APIs use module-oriented names (`ADC_Init`, `EPWM1_Init`); internal state should remain `static` where possible. Match each new `APP/foo.c` with `APP/APP_Libraries/foo.h` and an uppercase include guard. Keep register writes localized and pair protected-register access with `EALLOW`/`EDIS`. Avoid broad formatting changes and add new comments in English.

## Testing Guidelines

No automated test framework or coverage target is present. At minimum, build without new compiler or linker diagnostics. For control, ADC, PWM, timer, or interrupt changes, load the `.out` file through CCS and document bench checks: target revision, input limits, observed PWM frequency/duty cycle, ADC readings, and trip-zone behavior. Begin testing with PWM output disabled and current-limited power.

## Commit & Pull Request Guidelines

No Git history is available in this checkout, so use concise imperative commits, for example `Fix EPWM SOCB trigger selection`. Keep commits scoped to one behavior. Pull requests should describe the control or peripheral impact, list changed modules, include build and hardware-test results, and call out modifications to linker, target, register, interrupt, ADC, or PWM configuration. Attach scope captures or CCS screenshots when waveform or timing behavior changes.
