/**
 * @file eepromCommandHandler.c
 *
 */
#include "eepromCommandHandler.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

eeprom_config_t eeprom_section1_handler;
eeprom_config_t eeprom_section2_handler;

/**
 * @brief This function is an abstraction function which intiliaze I2c
 *
 * @param arg
 */
void EepromInitCommand(void *arg) { EepromProtocolI2cInit(NULL); }

/**
 * @brief This function is an abstraction function which writes to EEPROM
 *
 * @param reg_address
 * @param buffer
 * @param length
 */
void EepromWriteCommand(uint16_t *reg_address, uint8_t *buffer,
                        uint16_t length) {
  EepromProtocolI2cWrite(reg_address, buffer, length);
}
/**
 * @brief This function is an abstraction Function to read from EEPROM
 *
 * @param reg_address
 * @param buffer
 * @param length
 */
void EepromReadCommand(uint16_t *reg_address, uint8_t *buffer,
                       uint16_t length) {
  EepromProtocolI2cRead(reg_address, buffer, length);
}
/**
 * @brief This function keep track of each section pointer to see if all data
 * written is read to reuse the section
 *
 * @param pointer_status
 */
void EepromCheckPointerCommand(eeprom_config_t *pointer_status) {
  if (pointer_status->writePointer == pointer_status->readPointer) {
    pointer_status->sectionLen = 0;
    pointer_status->writePointer = 0;
    pointer_status->readPointer = 0;
  }
}
/**
 * @brief This function is a section manager where you will prove details of
 * operation, section to operate
 *
 * @param operation
 * @param section
 * @param buffer
 * @param length
 */
void EepromSectionHandlerCommand(bool operation, uint8_t section,
                                 uint8_t *buffer, uint16_t length) {
  uint16_t write_add = 0;
  uint16_t read_add = 0;

  switch (section) {
  case VOID:

    printf("This section is void, no read and write operation will be "
           "performed here\n");
    break;

  case SECTION1:

    if (operation == WRITE) {
      if ((eeprom_section1_handler.sectionLen + length) > SECTION1_END) {
        printf("Space Limit for Section 1 has reached\n");
        break;
      }
      write_add =
          SECTION1_START + eeprom_section1_handler.writePointer * length;
      eeprom_section1_handler.writePointer++;
      EepromWriteCommand(&write_add, buffer, length);
      eeprom_section1_handler.sectionLen += length;
    } else if (operation == READ) {
      read_add = SECTION1_START + eeprom_section1_handler.readPointer * length;
      eeprom_section1_handler.readPointer++;
      EepromReadCommand(&read_add, buffer, length);
      eeprom_section1_handler.sectionLen -= length;
      EepromCheckPointerCommand(&eeprom_section1_handler);
    }

    break;

  case SECTION2:

    if (operation == WRITE) {
      if ((eeprom_section2_handler.sectionLen + length) > SECTION2_END) {
        printf("Space Limit for Section 2 has reached\n");
        break;
      }
      write_add =
          SECTION2_START + eeprom_section2_handler.writePointer * length;
      eeprom_section2_handler.writePointer++;
      EepromWriteCommand(&write_add, buffer, length);
      eeprom_section2_handler.sectionLen += length;
    } else if (operation == READ) {
      read_add = SECTION2_START + eeprom_section2_handler.readPointer * length;
      eeprom_section2_handler.readPointer++;
      EepromReadCommand(&read_add, buffer, length);
      eeprom_section2_handler.sectionLen -= length;
      EepromCheckPointerCommand(&eeprom_section2_handler);
    }
    break;

  default:

    printf("Not a specified section\n");
    break;
  }
}
