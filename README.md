# enviromon

enviromon is an environmental monitor. It uses an STM32F446RE microcontroller.

The project is in an early stage. The hardware has one sensor at this time.

## Status

| Item | Status |
| --- | --- |
| I2C driver | Uses interrupts. Tests on hardware are not complete. |
| BH1750 light sensor | Connected. The program reads the light level. |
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
| Blue button (B1) | PC13 |

The I2C bus operates at 100 kHz.

The SCL line and the SDA line must have external pull-up resistors.

Connect the ADDR pin of the BH1750 to GND. This sets the address to `0x23`.

## Operation

1. Connect the board to the computer with the USB cable.
2. Open the ST-LINK serial port in a terminal program. Use 115200 baud, 8 data bits, no parity, and 1 stop bit.
3. Push the blue button.

The program then reads the BH1750 every 120 ms for 60 seconds. It sends the light level in lux to USART2. USART2 connects to the ST-LINK serial port.

The program sends error messages to USART1. To see them, connect a USB to serial adapter to USART1.

After 60 seconds, the program waits for the button again.

## I2C driver

The I2C driver is in `Core/Src/main.c`. It controls the I2C registers directly.

STM32CubeMX generates the code that configures the I2C peripheral. This code uses the HAL library.

The driver uses the I2C event interrupt and the I2C error interrupt. The CPU can do other work during a transfer.

| Function | Task |
| --- | --- |
| `I2CTransfer` | Starts a transfer. It can write bytes, read bytes, or write and then read. |
| `I2CWait` | Waits for the end of the transfer. The CPU sleeps between interrupts. |

If an error occurs, the function returns `-1`. If the transfer does not end before the time limit, `I2CWait` stops the transfer and returns `-1`.

Only one transfer can occur at a time. Keep the data buffers valid until the transfer ends.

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
