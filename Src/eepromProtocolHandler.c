/**
 * @file    eepromProtocolHandler.c
 * @brief   Byte-level access to a 24Cxx-style I2C EEPROM: page-aware writes,
 *          write-cycle polling and write-control pin handling.
 */
#include <stddef.h>
#include "eepromProtocolHandler.h"

static void EnableWrite(void)
{
#if defined(EEPROM_WC_PORT) && defined(EEPROM_WC_PIN)
    HAL_GPIO_WritePin(EEPROM_WC_PORT, EEPROM_WC_PIN, GPIO_PIN_RESET);
#endif
}

static void DisableWrite(void)
{
#if defined(EEPROM_WC_PORT) && defined(EEPROM_WC_PIN)
    HAL_GPIO_WritePin(EEPROM_WC_PORT, EEPROM_WC_PIN, GPIO_PIN_SET);
#endif
}

/* After a page write the EEPROM ignores its address until the internal write
 * cycle ends. Poll for the acknowledge instead of waiting a fixed 5 ms. */
static EepromStatus WaitForWriteCycle(void)
{
    uint32_t start = HAL_GetTick();
    while (HAL_I2C_IsDeviceReady(&EEPROM_I2C, EEPROM_I2C_ADDRESS, 1, EEPROM_I2C_TIMEOUT_MS) != HAL_OK)
    {
        if ((HAL_GetTick() - start) > EEPROM_WRITE_CYCLE_TIMEOUT_MS)
        {
            return EEPROM_ERROR_TIMEOUT;
        }
    }
    return EEPROM_OK;
}

static EepromStatus CheckRange(uint16_t address, const void *buffer, uint16_t length)
{
    if ((buffer == NULL) || (length == 0U))
    {
        return EEPROM_ERROR_PARAM;
    }
    if ((uint32_t)address + length > EEPROM_SIZE)
    {
        return EEPROM_ERROR_RANGE;
    }
    return EEPROM_OK;
}

void EepromProtocolI2cInit(void)
{
    DisableWrite();
}

EepromStatus EepromProtocolI2cWrite(uint16_t address, const uint8_t *buffer, uint16_t length)
{
    EepromStatus status = CheckRange(address, buffer, length);
    if (status != EEPROM_OK)
    {
        return status;
    }

    EEPROM_LOCK();

    if (HAL_I2C_IsDeviceReady(&EEPROM_I2C, EEPROM_I2C_ADDRESS, 3, EEPROM_I2C_TIMEOUT_MS) != HAL_OK)
    {
        EEPROM_UNLOCK();
        return EEPROM_ERROR_I2C;
    }

    EnableWrite();

    while ((length > 0U) && (status == EEPROM_OK))
    {
        /* Never cross a page boundary: the EEPROM would wrap to the start of
         * the page and overwrite data there. */
        uint16_t roomInPage = (uint16_t)(EEPROM_PAGE_SIZE - (address % EEPROM_PAGE_SIZE));
        uint16_t chunk      = (length < roomInPage) ? length : roomInPage;

        if (HAL_I2C_Mem_Write(&EEPROM_I2C, EEPROM_I2C_ADDRESS, address, EEPROM_MEM_ADDRESS_SIZE, (uint8_t *)buffer,
                              chunk, EEPROM_I2C_TIMEOUT_MS) != HAL_OK)
        {
            status = EEPROM_ERROR_I2C;
            break;
        }

        /* Keep WC low until the cell write has finished */
        status = WaitForWriteCycle();

        address = (uint16_t)(address + chunk);
        buffer += chunk;
        length = (uint16_t)(length - chunk);
    }

    DisableWrite();
    EEPROM_UNLOCK();
    return status;
}

EepromStatus EepromProtocolI2cRead(uint16_t address, uint8_t *buffer, uint16_t length)
{
    EepromStatus status = CheckRange(address, buffer, length);
    if (status != EEPROM_OK)
    {
        return status;
    }

    EEPROM_LOCK();

    /* Reads have no page limit: the address counter rolls over the whole chip */
    if ((HAL_I2C_IsDeviceReady(&EEPROM_I2C, EEPROM_I2C_ADDRESS, 3, EEPROM_I2C_TIMEOUT_MS) != HAL_OK) ||
        (HAL_I2C_Mem_Read(&EEPROM_I2C, EEPROM_I2C_ADDRESS, address, EEPROM_MEM_ADDRESS_SIZE, buffer, length,
                          EEPROM_I2C_TIMEOUT_MS) != HAL_OK))
    {
        status = EEPROM_ERROR_I2C;
    }

    EEPROM_UNLOCK();
    return status;
}
