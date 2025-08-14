/**
 * @file eepromProtocolHandler.c
 *
 */
#include "eepromProtocolHandler.h"
#include "gpio.h"
#include "i2c.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

/**
 * @brief This function will low the GPIO on WC pin to write to EEPROM
 *
 * @param arg
 */
static void EnableWrite(void *arg) {
  printf("The WC pin is pulled low by GPIO");
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_12, GPIO_PIN_RESET);
}
/**
 * @brief This function will high the GPIO on WC pin to stop writing EEPROM
 *
 * @param arg
 */
static void DisableWrite(void *arg) {
  printf("The WC pin is pulled high by GPIO");
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_12, GPIO_PIN_SET);
}

/**
 * @brief This function will initiliaze the I2c and gpio that connects to WC pin
 *
 * @param arg
 */
void EepromProtocolI2cInit(void *arg) {
  MX_GPIO_Init();
  MX_I2C1_Init();
  printf("The EEPROM I2c is being initilized");
}

/**
 * @brief This function will enable writing to EEPROM
 *
 * @param reg_address
 * @param buffer
 * @param length
 */
void EepromProtocolI2cWrite(uint16_t *reg_address, uint8_t *buffer,
                            uint16_t length) {
  // Todo: Need to add semaphore Take here
  if (HAL_I2C_IsDeviceReady(&hi2c1, EEPROM_WRITE_ADDRESS, 5, 100) == HAL_OK) {
    EnableWrite(NULL);
    if (HAL_I2C_Mem_Write(&hi2c1, EEPROM_WRITE_ADDRESS, *reg_address, 2, buffer,
                          length, 1000) == HAL_OK) {
      printf("The EEPROM I2c write performed");
    }
    DisableWrite(NULL);
  }
  // Todo: Need to add semaphore give here
}

/**
 * @brief This function will enable reading from EEPROM
 *
 * @param reg_address
 * @param buffer
 * @param length
 */
void EepromProtocolI2cRead(uint16_t *reg_address, uint8_t *buffer,
                           uint16_t length) {
  // Todo: Need to add semaphore Take here
  if (HAL_I2C_IsDeviceReady(&hi2c1, EEPROM_READ_ADDRESS, 5, 100) == HAL_OK) {
    if (HAL_I2C_Mem_Read(&hi2c1, EEPROM_READ_ADDRESS, *reg_address, 2, buffer,
                         length, 1000) == HAL_OK)
      printf("The EEPROM I2c read performed");
  }
  // Todo: Need to add semaphore give here
}
