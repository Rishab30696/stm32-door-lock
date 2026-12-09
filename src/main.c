#include <stdbool.h>
#include <string.h>
#include "main.h"
#include "stm32_flash.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"

/*----------------------------------------------------------------------------
 * Door Lock Hardware & FreeRTOS Configuration
 *---------------------------------------------------------------------------*/
#define SERVO_LOCKED_PULSE          (100U)  /* 1 ms pulse (~0 deg)   */
#define SERVO_UNLOCKED_PULSE        (200U)  /* 2 ms pulse (~180 deg) */

#define BUTTON_TASK_STACK_SIZE      (128U)
#define DOORLOCK_TASK_STACK_SIZE    (128U)
#define BUTTON_TASK_PRIORITY        (2U)
#define DOORLOCK_TASK_PRIORITY      (1U)
#define DOORLOCK_QUEUE_LEN          (4U)

typedef enum
{
    DOOR_CMD_TOGGLE = 0U,
    DOOR_CMD_LOCK,
    DOOR_CMD_UNLOCK
} DoorLock_CmdType;

/*----------------------------------------------------------------------------
 * Peripheral & Static FreeRTOS Objects (No Heap Used)
 *---------------------------------------------------------------------------*/
static TIM_HandleTypeDef htim1;

static StaticTask_t  ButtonTask_Tcb;
static StackType_t   ButtonTask_Stack[BUTTON_TASK_STACK_SIZE];

static StaticTask_t  DoorLockTask_Tcb;
static StackType_t   DoorLockTask_Stack[DOORLOCK_TASK_STACK_SIZE];

static StaticTask_t  IdleTask_Tcb;
static StackType_t   IdleTask_Stack[configMINIMAL_STACK_SIZE];

static StaticQueue_t DoorLock_QueueStruct;
static uint8_t       DoorLock_QueueStorage[DOORLOCK_QUEUE_LEN * sizeof(DoorLock_CmdType)];
static QueueHandle_t DoorLock_Queue = NULL;

/* Debugger Watch Variables for STM32 Flash Driver Self-Test */
volatile bool    FlashTest_EraseOk      = false;
volatile bool    FlashTest_WriteOk      = false;
volatile bool    FlashTest_ReadVerifyOk = false;
volatile uint8_t FlashTest_ReadBack[16];

/*----------------------------------------------------------------------------
 * Prototypes
 *---------------------------------------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_TIM1_Init(void);
static void Error_Handler(void);
static void Button_Task(void *argument);
static void DoorLock_Task(void *argument);

void vApplicationGetIdleTaskMemory(
    StaticTask_t **ppxIdleTaskTCBBuffer,
    StackType_t **ppxIdleTaskStackBuffer,
    uint32_t *pulIdleTaskStackSize)
{
    *ppxIdleTaskTCBBuffer   = &IdleTask_Tcb;
    *ppxIdleTaskStackBuffer = IdleTask_Stack;
    *pulIdleTaskStackSize   = configMINIMAL_STACK_SIZE;
}

static void DoorLock_ApplyState(bool locked)
{
    if (locked)
    {
        __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, SERVO_LOCKED_PULSE);
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_SET);   /* LED2 ON = Locked */
    }
    else
    {
        __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, SERVO_UNLOCKED_PULSE);
        HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_RESET); /* LED2 OFF = Unlocked */
    }
}

/*----------------------------------------------------------------------------
 * FreeRTOS Tasks
 *---------------------------------------------------------------------------*/
static void Button_Task(void *argument)
{
    (void)argument;
    GPIO_PinState lastState = GPIO_PIN_SET;

    for (;;)
    {
        GPIO_PinState curState = HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_13);

        /* Detect falling edge on PC13 (Blue User Button, active low) */
        if ((curState == GPIO_PIN_RESET) && (lastState == GPIO_PIN_SET))
        {
            vTaskDelay(pdMS_TO_TICKS(50U)); /* Non-blocking FreeRTOS debounce */

            if (HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_13) == GPIO_PIN_RESET)
            {
                DoorLock_CmdType cmd = DOOR_CMD_TOGGLE;
                (void)xQueueSend(DoorLock_Queue, &cmd, 0U);
            }
        }

        lastState = curState;
        vTaskDelay(pdMS_TO_TICKS(10U));
    }
}

static void Stm32Flash_RunDebugTest(void)
{
    static const uint8_t testPattern[16] =
    {
        0xA5U, 0x5AU, 0x11U, 0x22U, 0x33U, 0x44U, 0x55U, 0x66U,
        0x77U, 0x88U, 0x99U, 0xAAU, 0xBBU, 0xCCU, 0xDDU, 0xEEU
    };
    uint8_t rxBuf[16] = {0};

    FlashTest_EraseOk = Stm32Flash_ErasePage(STM32_FLASH_TEST_PAGE_ADDR);
    if (FlashTest_EraseOk)
    {
        FlashTest_WriteOk = Stm32Flash_Write(STM32_FLASH_TEST_PAGE_ADDR, testPattern, sizeof(testPattern));
        if (FlashTest_WriteOk && Stm32Flash_Read(STM32_FLASH_TEST_PAGE_ADDR, rxBuf, sizeof(rxBuf)))
        {
            memcpy((void *)FlashTest_ReadBack, rxBuf, sizeof(rxBuf));
            FlashTest_ReadVerifyOk = Stm32Flash_Verify(STM32_FLASH_TEST_PAGE_ADDR, testPattern, sizeof(testPattern));
        }
    }
}

static void DoorLock_Task(void *argument)
{
    (void)argument;
    bool isLocked = true;
    DoorLock_CmdType cmd;

    /* Run Flash driver self-test on reserved Page 60 (0x0800F000) */
    Stm32Flash_RunDebugTest();

    /* Set initial locked position */
    DoorLock_ApplyState(isLocked);

    for (;;)
    {
        if (xQueueReceive(DoorLock_Queue, &cmd, portMAX_DELAY) == pdPASS)
        {
            if (cmd == DOOR_CMD_TOGGLE)
            {
                isLocked = !isLocked;
            }
            else if (cmd == DOOR_CMD_LOCK)
            {
                isLocked = true;
            }
            else if (cmd == DOOR_CMD_UNLOCK)
            {
                isLocked = false;
            }

            DoorLock_ApplyState(isLocked);
        }
    }
}

/*----------------------------------------------------------------------------
 * Application Entry Point
 *---------------------------------------------------------------------------*/
int main(void)
{
    HAL_Init();
    SystemClock_Config();
    MX_GPIO_Init();
    MX_TIM1_Init();

    if (HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1) != HAL_OK)
    {
        Error_Handler();
    }

    DoorLock_Queue = xQueueCreateStatic(
        DOORLOCK_QUEUE_LEN,
        sizeof(DoorLock_CmdType),
        DoorLock_QueueStorage,
        &DoorLock_QueueStruct);

    (void)xTaskCreateStatic(
        Button_Task,
        "ButtonTask",
        BUTTON_TASK_STACK_SIZE,
        NULL,
        BUTTON_TASK_PRIORITY,
        ButtonTask_Stack,
        &ButtonTask_Tcb);

    (void)xTaskCreateStatic(
        DoorLock_Task,
        "DoorLockTask",
        DOORLOCK_TASK_STACK_SIZE,
        NULL,
        DOORLOCK_TASK_PRIORITY,
        DoorLockTask_Stack,
        &DoorLockTask_Tcb);

    vTaskStartScheduler();

    for (;;);
}

/*----------------------------------------------------------------------------
 * System Clock & Peripheral Initialization (48 MHz HSI/2 PLL)
 *---------------------------------------------------------------------------*/
void SystemClock_Config(void)
{
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

    RCC_OscInitStruct.OscillatorType      = RCC_OSCILLATORTYPE_HSI;
    RCC_OscInitStruct.HSIState            = RCC_HSI_ON;
    RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
    RCC_OscInitStruct.PLL.PLLState        = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource       = RCC_PLLSOURCE_HSI;
    RCC_OscInitStruct.PLL.PLLMUL          = RCC_PLL_MUL12;
    RCC_OscInitStruct.PLL.PREDIV          = RCC_PREDIV_DIV1;
    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
    {
        Error_Handler();
    }

    RCC_ClkInitStruct.ClockType      = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_PCLK1;
    RCC_ClkInitStruct.SYSCLKSource   = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.AHBCLKDivider  = RCC_SYSCLK_DIV1;
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
    if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_1) != HAL_OK)
    {
        Error_Handler();
    }
}

static void MX_TIM1_Init(void)
{
    TIM_MasterConfigTypeDef        sMasterConfig        = {0};
    TIM_OC_InitTypeDef             sConfigOC            = {0};
    TIM_BreakDeadTimeConfigTypeDef sBreakDeadTimeConfig = {0};
    GPIO_InitTypeDef               GPIO_InitStruct      = {0};

    __HAL_RCC_TIM1_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();

    htim1.Instance               = TIM1;
    htim1.Init.Prescaler         = 480U - 1U;  /* 48 MHz / 480 = 100 kHz */
    htim1.Init.CounterMode       = TIM_COUNTERMODE_UP;
    htim1.Init.Period            = 2000U - 1U; /* 100 kHz / 2000 = 50 Hz (20 ms) */
    htim1.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    htim1.Init.RepetitionCounter = 0U;
    htim1.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
    if (HAL_TIM_PWM_Init(&htim1) != HAL_OK)
    {
        Error_Handler();
    }

    sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
    sMasterConfig.MasterSlaveMode     = TIM_MASTERSLAVEMODE_DISABLE;
    if (HAL_TIMEx_MasterConfigSynchronization(&htim1, &sMasterConfig) != HAL_OK)
    {
        Error_Handler();
    }

    sConfigOC.OCMode       = TIM_OCMODE_PWM1;
    sConfigOC.Pulse        = SERVO_LOCKED_PULSE;
    sConfigOC.OCPolarity   = TIM_OCPOLARITY_HIGH;
    sConfigOC.OCNPolarity  = TIM_OCNPOLARITY_HIGH;
    sConfigOC.OCFastMode   = TIM_OCFAST_DISABLE;
    sConfigOC.OCIdleState  = TIM_OCIDLESTATE_RESET;
    sConfigOC.OCNIdleState = TIM_OCNIDLESTATE_RESET;
    if (HAL_TIM_PWM_ConfigChannel(&htim1, &sConfigOC, TIM_CHANNEL_1) != HAL_OK)
    {
        Error_Handler();
    }

    sBreakDeadTimeConfig.OffStateRunMode  = TIM_OSSR_DISABLE;
    sBreakDeadTimeConfig.OffStateIDLEMode = TIM_OSSI_DISABLE;
    sBreakDeadTimeConfig.LockLevel        = TIM_LOCKLEVEL_OFF;
    sBreakDeadTimeConfig.DeadTime         = 0U;
    sBreakDeadTimeConfig.BreakState       = TIM_BREAK_DISABLE;
    sBreakDeadTimeConfig.BreakPolarity    = TIM_BREAKPOLARITY_HIGH;
    sBreakDeadTimeConfig.AutomaticOutput  = TIM_AUTOMATICOUTPUT_DISABLE;
    if (HAL_TIMEx_ConfigBreakDeadTime(&htim1, &sBreakDeadTimeConfig) != HAL_OK)
    {
        Error_Handler();
    }

    /* PA8 -> TIM1_CH1 (AF2) */
    GPIO_InitStruct.Pin       = GPIO_PIN_8;
    GPIO_InitStruct.Mode      = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull      = GPIO_NOPULL;
    GPIO_InitStruct.Speed     = GPIO_SPEED_FREQ_LOW;
    GPIO_InitStruct.Alternate = GPIO_AF2_TIM1;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);
}

static void MX_GPIO_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();

    HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_RESET);

    /* PC13: Blue User Button */
    GPIO_InitStruct.Pin  = GPIO_PIN_13;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

    /* PA5: LED2 on Nucleo-F030R8 */
    GPIO_InitStruct.Pin   = GPIO_PIN_5;
    GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull  = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);
}

static void Error_Handler(void)
{
    __disable_irq();
    for (;;);
}
