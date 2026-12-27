# enviromon

enviromon is an environmental monitor. It uses an STM32F446RE microcontroller.

The project is in an early stage. The hardware has one sensor at this time.

## Status

| Item | Status |
| --- | --- |
| I2C driver | Written. Not tested on hardware. |
| BH1750 light sensor | Connected. The program does not read it yet. |
| BME688 environmental sensor | Planned |
| Other sensors | Planned |

## Hardware

- Microcontroller: STM32F446RE
- Light sensor: BH1750, I2C address `0x23`

## Connections

| Signal | Pin |
| --- | --- |
| I2C1 SCL | PB6 |
| I2C1 SDA | PB7 |
| USART1 TX | PA9 |
| USART1 RX | PA10 |
| USART2 TX | PA2 |
| USART2 RX | PA3 |

The I2C bus operates at 100 kHz.

The SCL line and the SDA line must have external pull-up resistors.

Connect the ADDR pin of the BH1750 to GND. This sets the address to `0x23`.

## I2C driver

The I2C driver is in `Core/Src/main.c`. It controls the I2C registers directly.

STM32CubeMX generates the code that configures the I2C peripheral. This code uses the HAL library.

The driver can do these tasks:

- Send a start condition or a repeated start condition.
- Send the address of a device.
- Send one or more bytes.
- Read one or more bytes.

Each wait has a time limit of 10 ms. If an error occurs, the function returns `-1`.

## Build the project

1. Install STM32CubeIDE.
2. Open STM32CubeIDE.
3. Import the `STM32CubeIDE` folder as an existing project.
4. Build the project.
5. Connect the board to the computer.
6. Start a debug session.

## Folders

| Folder | Contents |
| --- | --- |
| `Core` | Application code |
| `Drivers` | HAL library and CMSIS files from ST and Arm |
| `STM32CubeIDE` | Project files, startup code, and linker scripts |

To change the pins or the clocks, open `enviromon.ioc` in STM32CubeMX.
