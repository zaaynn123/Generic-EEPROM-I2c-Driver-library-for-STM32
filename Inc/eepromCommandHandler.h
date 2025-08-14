/**
 * @file eepromCommandHandler.h
 *
 */
#include "eepromProtocolHandler.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
/**
 * @brief Section chunks where data can be saved (Two for now)
 *
 */
typedef enum {
  VOID,
  SECTION1,
  SECTION2,
} SectionPortion;

/**
 * @brief To perform the operation whether read or write
 *
 */
typedef enum {

  READ = 0,
  WRITE,
} EepromOperation;

/**
 * @brief Structure where pointers are used to track read and write
 *
 */
typedef struct {
  uint8_t sectionLen;
  uint16_t pendingEvent;
  uint16_t writePointer;
  uint16_t readPointer;

} eeprom_config_t;

//* Generic Functions
void EepromInitCommand(void *arg);
void EepromWriteCommand(uint16_t *reg_address, uint8_t *buffer,
                        uint16_t length);
void EepromReadCommand(uint16_t *reg_address, uint8_t *buffer, uint16_t length);
void EepromSectionHandlerCommand(bool operation, uint8_t section,
                                 uint8_t *buffer, uint16_t length);
void EepromCheckPointerCommand(eeprom_config_t *pointer_status);
