# STM32 Nucleo-F030R8 FreeRTOS Door Lock System

FreeRTOS-based Door Lock controller for the **STM32 Nucleo-F030R8** using an SG90 servo motor (`TIM1_CH1` on `PA8`), onboard Blue User Button (`PC13`), and status LED (`PA5`).

## Pin Connections

| SG90 Wire | STM32 Nucleo Pin | Function |
| :--- | :--- | :--- |
| Brown / Black | GND | Ground |
| Red | 5V | Power Supply |
| Orange / Yellow | `PA8` (`D7`) | `TIM1_CH1` 50 Hz PWM |

## FreeRTOS Architecture (Heap-Free Static Allocation)

- **`Button_Task` (Priority 2):** Polls `PC13` every 10 ms, debounces (50 ms via `vTaskDelay`), and sends `DOOR_CMD_TOGGLE` to `DoorLock_Queue`.
- **`DoorLock_Task` (Priority 1):** Blocks on `DoorLock_Queue`, toggles lock state, updates `TIM1_CH1` PWM (`100` = 1 ms / 0° Locked, `200` = 2 ms / 180° Unlocked), and drives `PA5` (`LED2` ON = Locked, OFF = Unlocked).
- **HAL Timebase:** Uses `TIM14` (`src/stm32f0xx_hal_timebase_tim.c`) so `SysTick` is dedicated to FreeRTOS.

## Build & Flash

```powershell
.\build.ps1
Copy-Item .\build\door_lock.bin E:\door_lock.bin -Force
```
