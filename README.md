# LVGL on TFT with Touch – Raspberry Pi Pico

A minimal example project running [LVGL](https://lvgl.io/) on a TFT display with touch input on the **Raspberry Pi Pico** (RP2040).

## Hardware

- Raspberry Pi Pico
- ILI9341-based TFT display
- Resistive touch controller (XPT2046 / compatible)

## Building

Requirements: [Pico SDK](https://github.com/raspberrypi/pico-sdk) and CMake.

```bash
mkdir build && cd build
cmake ..
ninja
```

Flash the generated `tft_lvgl.uf2` to the Pico by copying it to the USB mass-storage drive, or use the provided VS Code tasks.

## Project structure

| Path       | Description                             |
| ---------- | --------------------------------------- |
| `src/`     | Application entry point                 |
| `ili9341/` | ILI9341 display driver and touch driver |
| `lvgl/`    | LVGL library source                     |
