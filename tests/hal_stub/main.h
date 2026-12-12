/* Minimal stand-in for the STM32 HAL, used only by the host tests. */
#ifndef MAIN_H
#define MAIN_H

#include <stdint.h>

typedef struct
{
    void *Instance;
} I2C_HandleTypeDef;

typedef struct
{
    uint32_t ODR;
} GPIO_TypeDef;

typedef enum
{
    HAL_OK    = 0,
    HAL_ERROR = 1
} HAL_StatusTypeDef;

typedef enum
{
    GPIO_PIN_RESET = 0,
    GPIO_PIN_SET   = 1
} GPIO_PinState;

#define I2C_MEMADD_SIZE_8BIT 0x00000001U
#define I2C_MEMADD_SIZE_16BIT 0x00000002U
#define GPIO_PIN_12 ((uint16_t)0x1000)

extern GPIO_TypeDef GPIOA_regs;
#define GPIOA (&GPIOA_regs)

HAL_StatusTypeDef HAL_I2C_IsDeviceReady(I2C_HandleTypeDef *hi2c, uint16_t DevAddress, uint32_t Trials,
                                        uint32_t Timeout);
HAL_StatusTypeDef HAL_I2C_Mem_Write(I2C_HandleTypeDef *hi2c, uint16_t DevAddress, uint16_t MemAddress,
                                    uint16_t MemAddSize, uint8_t *pData, uint16_t Size, uint32_t Timeout);
HAL_StatusTypeDef HAL_I2C_Mem_Read(I2C_HandleTypeDef *hi2c, uint16_t DevAddress, uint16_t MemAddress,
                                   uint16_t MemAddSize, uint8_t *pData, uint16_t Size, uint32_t Timeout);
void HAL_GPIO_WritePin(GPIO_TypeDef *GPIOx, uint16_t GPIO_Pin, GPIO_PinState PinState);
uint32_t HAL_GetTick(void);

#endif /* MAIN_H */
