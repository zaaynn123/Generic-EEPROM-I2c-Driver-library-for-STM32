/**
 * @file eepromProtocolHandler.h
 *
 */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

/*These values can be tuned according to the overall memory avaliable*/
#define SECTION1_START 0
#define SECTION1_END 127
#define SECTION2_START 128
#define SECTION2_END 256

/* The EEPROM address can be changed as per requirement*/
#define EEPROM_ADDRESS 0b01010111
#define EEPROM_WRITE_ADDRESS 0b10101110
#define EEPROM_READ_ADDRESS 0b10101111

// This address will be used for testing the commands.
#define TEST_ADDR 0x0000

void EepromProtocolI2cInit(void *arg);
void EepromProtocolI2cWrite(uint16_t *reg_address, uint8_t *buffer,
                            uint16_t length);
void EepromProtocolI2cRead(uint16_t *reg_address, uint8_t *buffer,
                           uint16_t length);
