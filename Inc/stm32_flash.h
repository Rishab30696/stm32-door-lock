#ifndef STM32_FLASH_H
#define STM32_FLASH_H

#include <stdint.h>
#include <stdbool.h>
#include "stm32f0xx_hal.h"

/*----------------------------------------------------------------------------
 * STM32F030R8 Emulated D-Flash Region (Pages 60..63, 4 x 1 KB = 4 KB)
 * Reserved in STM32F030R8Tx_FLASH.ld (FLASH LENGTH = 60K)
 *---------------------------------------------------------------------------*/
#define STM32_FLASH_NVM_START_ADDR  (0x0800F000UL)
#define STM32_FLASH_NVM_END_ADDR    (0x08010000UL)
#define STM32_FLASH_PAGE_SIZE       (FLASH_PAGE_SIZE)   /* 1024 bytes on F030R8 */

#define STM32_FLASH_TEST_PAGE_ADDR  (0x0800F000UL)      /* Page 60 */
#define STM32_FLASH_SLOTA_ADDR      (0x0800F800UL)      /* Page 62 */
#define STM32_FLASH_SLOTB_ADDR      (0x0800FC00UL)      /* Page 63 */

bool Stm32Flash_ErasePage(uint32_t PageAddr);
bool Stm32Flash_Write(uint32_t Addr, const uint8_t *Data, uint32_t Length);
bool Stm32Flash_Read(uint32_t Addr, uint8_t *Data, uint32_t Length);
bool Stm32Flash_Verify(uint32_t Addr, const uint8_t *Data, uint32_t Length);

#endif /* STM32_FLASH_H */
