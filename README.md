# LPC2138 Automated Irrigation Control System

A soil-moisture-driven irrigation controller for the NXP LPC2138 (ARM7TDMI-S), written in C and simulated in Proteus ISIS. It reads a moisture sensor through the on-chip ADC, decides when to run a water pump using hysteresis, shows status on a 16x2 LCD, and remembers its operating mode across power cuts in an external I2C EEPROM.

## Features

- **Sensing:** 10-bit ADC on P0.28 (AD0.1), scaled to 0-100 % moisture. A potentiometer stands in for the sensor in simulation.
- **Hysteresis control:** pump ON at 48 % or below, OFF at 55 % or above, so the relay does not chatter near one threshold.
- **Dry protection:** below 15 % the pump is forced off and a buzzer pulses. It overrides every other mode and releases at 20 % or above.
- **Three-state button:** AUTO, then MANUAL pump ON, then MANUAL pump OFF, with a 40 ms software debounce.
- **Persistent mode:** the mode is saved to an AT24C02 EEPROM (addresses 0x00 and 0x01) and restored at boot. Blank or invalid values fall back to AUTO / pump off.
- **Fault-tolerant I2C:** every bus wait has a timeout, so a missing EEPROM stops persistence but never freezes the controller.
- **Display:** HD44780 / LM016L LCD in 8-bit mode, with moisture on line 1 and mode / pump status on line 2.

## Pin map

| Signal | Pin | Notes |
|---|---|---|
| LCD RS / RW / EN | P1.16 / P1.17 / P1.18 | control lines |
| LCD D0-D7 | P1.24 - P1.31 | 8-bit data bus |
| Moisture sensor | P0.28 (AD0.1) | ADC input |
| Pump relay | P0.16 | relay driven through a transistor stage, flyback diode across the coil |
| Buzzer | P0.7 | active high |
| AUTO LED / MANUAL LED | P0.17 / P0.18 | mode indicators |
| Mode button | P0.15 | active low, pull-up, debounced |
| I2C0 SCL / SDA | P0.2 / P0.3 | AT24C02, 4.7 k pull-ups |

## Repository layout

```
firmware/    irrigation_controller.c    C source (LPC21xx.h)
simulation/  irrigation_system.pdsprj   Proteus project
docs/        technical-report.pdf       design write-up
             proteus-schematic.png      schematic screenshot
```

## Build and run

1. Build `firmware/irrigation_controller.c` for the LPC2138 with an ARM7 toolchain (for example Keil uVision or an arm-none-eabi GCC setup that provides `LPC21xx.h`) to produce a `.hex` file.
2. Open `simulation/irrigation_system.pdsprj` in Proteus, double-click the LPC2138 and load your built `.hex` as its program file.
3. Run the simulation and move the potentiometer to change the moisture reading.

## Notes

- The LPC2138 has a single ADC, so the header exposes it as `ADCR` / `ADDR`. The I2C registers are `I2CONSET`, `I2CONCLR`, `I2SCLL`, `I2SCLH` and `I2DAT`. The firmware defines `I2C0xxx` aliases on top of them for readability.
- The Proteus project is a simulation only and has not been run on physical hardware.
- `docs/proteus-schematic.png` shows the complete circuit: LCD, moisture pot, button, LEDs, buzzer, relay and motor, and the I2C EEPROM.
