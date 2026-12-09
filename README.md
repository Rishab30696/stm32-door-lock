# STM32 Nucleo-F030R8 FreeRTOS Door Lock System

Heap-free **FreeRTOS** Door Lock controller for the **STM32 Nucleo-F030R8** using an SG90 servo motor (`TIM1_CH1` on `PA8`), onboard Blue User Button (`PC13`), status LED (`PA5`), and an internal Flash driver (`0x0800F000–0x0800FFFF`) for persistent diagnostic/NVM storage.

---

## Architecture

```mermaid
flowchart TB
    subgraph HW_IN["Hardware Inputs & Timers"]
        BTN["Blue Button (PC13)"]
        TIM14["TIM14 (1 ms HAL Timebase)"]
        SYSTICK["SysTick (1 ms FreeRTOS Tick)"]
    end

    subgraph RTOS["FreeRTOS Scheduler (Static Allocation / No Heap)"]
        BTASK["Button_Task (Priority 2)<br/>10 ms poll + 50 ms debounce"]
        QUEUE["DoorLock_Queue<br/>(Depth: 4, DoorLock_CmdType)"]
        DTASK["DoorLock_Task (Priority 1)<br/>Startup Flash Self-Test + Lock State Machine"]
    end

    subgraph DRIVERS["HAL & Flash Drivers"]
        PWM["TIM1_CH1 PWM Driver<br/>50 Hz (1 ms Locked / 2 ms Unlocked)"]
        GPIO["GPIO Driver<br/>PA5 LED2"]
        FLASH["stm32_flash Driver<br/>HAL_FLASHEx_Erase / HAL_FLASH_Program"]
    end

    subgraph HW_OUT["Actuators & Memory"]
        SERVO["SG90 Servo (PA8 / D7)"]
        LED["Onboard LED2 (PA5)"]
        MEM["Reserved Flash Pages 60..63<br/>0x0800F000 - 0x0800FFFF (4 x 1 KB)"]
    end

    BTN --> BTASK
    SYSTICK --> RTOS
    TIM14 --> DRIVERS
    BTASK -->|"xQueueSend (DOOR_CMD_TOGGLE)"| QUEUE
    QUEUE -->|"xQueueReceive (portMAX_DELAY)"| DTASK
    DTASK --> PWM --> SERVO
    DTASK --> GPIO --> LED
    DTASK --> FLASH --> MEM
```

---

## Pin Connections

| Signal / SG90 Wire | STM32 Nucleo Pin | Function |
| :--- | :--- | :--- |
| Brown / Black | `GND` | Ground |
| Red | `5V` | Power Supply |
| Orange / Yellow | `PA8` (`D7`) | `TIM1_CH1` 50 Hz PWM |
| User Button | `PC13` | Active-Low Lock/Unlock Toggle |
| Status LED (`LD2`) | `PA5` | `ON` = Locked, `OFF` = Unlocked |

---

## Memory Map (`STM32F030R8Tx_FLASH.ld`)

| Region | Address Range | Size | Purpose |
| :--- | :--- | :--- | :--- |
| **Application Flash** | `0x08000000 – 0x0800EFFF` | 60 KB | Firmware code & constants |
| **Test Page (Page 60)** | `0x0800F000 – 0x0800F3FF` | 1 KB | `Stm32Flash_RunDebugTest()` verification |
| **Reserved Page (Page 61)** | `0x0800F400 – 0x0800F7FF` | 1 KB | Spare NVM page |
| **NVM Slot A (Page 62)** | `0x0800F800 – 0x0800FBFF` | 1 KB | Emulated D-Flash Slot A |
| **NVM Slot B (Page 63)** | `0x0800FC00 – 0x0800FFFF` | 1 KB | Emulated D-Flash Slot B |

---

## Flash Driver API (`Inc/stm32_flash.h`, `src/stm32_flash.c`)

- `Stm32Flash_ErasePage(PageAddr)` — Erases a 1 KB page within `0x0800F000–0x0800FC00`.
- `Stm32Flash_Write(Addr, Data, Length)` — Programs 32-bit words (`4`-byte aligned address & length).
- `Stm32Flash_Read(Addr, Data, Length)` — Reads from memory-mapped Flash.
- `Stm32Flash_Verify(Addr, Data, Length)` — Compares Flash contents against a reference buffer.

### Debugger Verification
On startup, `DoorLock_Task` runs `Stm32Flash_RunDebugTest()` on Page 60 (`0x0800F000`). Inspect these watch variables in your debugger:
- `FlashTest_EraseOk` (`1`)
- `FlashTest_WriteOk` (`1`)
- `FlashTest_ReadVerifyOk` (`1`)
- `FlashTest_ReadBack[0..15]` (`0xA5, 0x5A, 0x11, 0x22, ... 0xEE`)

---

## Build & Flash

```powershell
.\build.ps1
Copy-Item .\build\door_lock.bin E:\door_lock.bin -Force
```
