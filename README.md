# STM32 Nucleo-F030R8 Door Lock System

This repository contains the `main.c` code for a basic door lock system using an STM32 Nucleo-F030R8 board and an SG90 servo motor.

## Hardware Requirements
- **STM32 Nucleo-F030R8** Development Board
- **SG90 Servo Motor**
- Jumper wires

## Pin Connections

| SG90 Wire | STM32 Nucleo Pin | Function |
| :--- | :--- | :--- |
| Brown / Black | GND | Ground |
| Red | 5V | Power Supply (Use external 5V for permanent installation) |
| Orange / Yellow | PA8 (D7 on Arduino header) | PWM Control Signal |

## How it Works
The code uses STM32 HAL. 
1. It initializes **Timer 1 (TIM1_CH1)** on pin `PA8` to output a 50Hz PWM signal required by the SG90.
2. It monitors the onboard **Blue User Button (`PC13`)**.
3. When the button is pressed, it toggles the `isLocked` state.
4. If locked, the servo moves to the 0-degree position (~1ms pulse) and the onboard LED (`PA5`) turns on.
5. If unlocked, the servo moves to the 180-degree position (~2ms pulse) and the LED turns off.

## Setup Instructions (STM32CubeIDE)

1. Open **STM32CubeIDE** and create a new STM32 Project.
2. Select the **STM32F030R8Tx** MCU (or the Nucleo-F030R8 board).
3. In the Device Configuration Tool (.ioc file), you don't need to manually configure the pins since the provided `main.c` contains the initialization code. However, if you prefer using the GUI:
   - Set `PA8` to `TIM1_CH1`.
   - Set `PC13` to `GPIO_Input`.
   - Set `PA5` to `GPIO_Output`.
   - Under Timers -> TIM1, set Clock Source to Internal Clock, Channel 1 to PWM Generation CH1.
   - Set Prescaler to `480-1` and Counter Period to `2000-1`.
4. Generate the code.
5. Replace the contents of `Core/Src/main.c` with the `main.c` provided in this directory.
6. Build the project (Hammer icon).
7. Connect your Nucleo board via USB and click **Debug** or **Run** to flash the code to the board.

## Troubleshooting
- If the servo twitches but doesn't move, make sure your power supply can provide enough current. The Nucleo's 5V pin might struggle if the servo draws too much peak current.
- If the button requires multiple presses, the simple `HAL_Delay(50)` debounce logic might need tuning based on your specific button wear.
