#include "stm32_flash.h"
#include <string.h>

static bool Stm32Flash_IsRangeValid(uint32_t Addr, uint32_t Length)
{
    if ((Length == 0U) || (Addr < STM32_FLASH_NVM_START_ADDR) || (Addr >= STM32_FLASH_NVM_END_ADDR))
    {
        return false;
    }

    return (Length <= (STM32_FLASH_NVM_END_ADDR - Addr));
}

bool Stm32Flash_ErasePage(uint32_t PageAddr)
{
    if (!Stm32Flash_IsRangeValid(PageAddr, STM32_FLASH_PAGE_SIZE) ||
        ((PageAddr % STM32_FLASH_PAGE_SIZE) != 0UL))
    {
        return false;
    }

    if (HAL_FLASH_Unlock() != HAL_OK)
    {
        return false;
    }

    __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_EOP | FLASH_FLAG_WRPERR | FLASH_FLAG_PGERR);

    FLASH_EraseInitTypeDef eraseInit = {0};
    uint32_t pageError = 0UL;

    eraseInit.TypeErase   = FLASH_TYPEERASE_PAGES;
    eraseInit.PageAddress = PageAddr;
    eraseInit.NbPages     = 1U;

    HAL_StatusTypeDef st = HAL_FLASHEx_Erase(&eraseInit, &pageError);
    (void)HAL_FLASH_Lock();

    return ((st == HAL_OK) && (pageError == 0xFFFFFFFFUL));
}

bool Stm32Flash_Write(uint32_t Addr, const uint8_t *Data, uint32_t Length)
{
    if ((Data == NULL) ||
        !Stm32Flash_IsRangeValid(Addr, Length) ||
        ((Addr % 4UL) != 0UL) ||
        ((Length % 4UL) != 0UL))
    {
        return false;
    }

    if (HAL_FLASH_Unlock() != HAL_OK)
    {
        return false;
    }

    __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_EOP | FLASH_FLAG_WRPERR | FLASH_FLAG_PGERR);

    bool ok = true;
    for (uint32_t offset = 0UL; offset < Length; offset += 4UL)
    {
        uint32_t wordVal = 0UL;
        memcpy(&wordVal, &Data[offset], sizeof(uint32_t));

        if (HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, Addr + offset, wordVal) != HAL_OK)
        {
            ok = false;
            break;
        }
    }

    (void)HAL_FLASH_Lock();
    return ok;
}

bool Stm32Flash_Read(uint32_t Addr, uint8_t *Data, uint32_t Length)
{
    if ((Data == NULL) || !Stm32Flash_IsRangeValid(Addr, Length))
    {
        return false;
    }

    memcpy(Data, (const void *)Addr, Length);
    return true;
}

bool Stm32Flash_Verify(uint32_t Addr, const uint8_t *Data, uint32_t Length)
{
    if ((Data == NULL) || !Stm32Flash_IsRangeValid(Addr, Length))
    {
        return false;
    }

    return (memcmp((const void *)Addr, Data, Length) == 0);
}
