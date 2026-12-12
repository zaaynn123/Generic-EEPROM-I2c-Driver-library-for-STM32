/**
 * @file    eepromCommandHandler.h
 * @brief   Application-level API of the I2C EEPROM driver: raw reads and
 *          writes, and sections that work as persistent FIFOs.
 *
 * This is the only header application code needs to include.
 */
#ifndef INC_EEPROMCOMMANDHANDLER_H_
#define INC_EEPROMCOMMANDHANDLER_H_

#include <stdbool.h>
#include <stdint.h>
#include "eepromProtocolHandler.h"

/** Sections of the EEPROM, each used as a FIFO */
typedef enum
{
    SECTION_NONE = 0,
    SECTION1,
    SECTION2,
} SectionPortion;

/** Operation for EepromSectionHandlerCommand */
typedef enum
{
    EEPROM_OP_READ = 0,
    EEPROM_OP_WRITE,
} EepromOperation;

/** Bytes at the start of each section used to store its FIFO state. */
#define EEPROM_SECTION_HEADER_SIZE 4U

/** Restore each section's FIFO state from the EEPROM. Call once at start-up,
 *  after the CubeMX GPIO and I2C initialisation. */
EepromStatus EepromInitCommand(void);

/** Raw access to any address. */
EepromStatus EepromWriteCommand(uint16_t address, const uint8_t *buffer, uint16_t length);
EepromStatus EepromReadCommand(uint16_t address, uint8_t *buffer, uint16_t length);

/**
 * Append a record to a section (EEPROM_OP_WRITE) or take the oldest bytes
 * from it (EEPROM_OP_READ). Records may have any length; reads return data in
 * the order it was written. When everything written has been read, the
 * section starts again from its beginning.
 */
EepromStatus EepromSectionHandlerCommand(EepromOperation operation, uint8_t section, uint8_t *buffer, uint16_t length);

/** Bytes written to a section and not yet read. */
uint16_t EepromSectionBytesStored(uint8_t section);

/** Bytes that can still be written to a section. */
uint16_t EepromSectionBytesFree(uint8_t section);

/** Empty a section. */
EepromStatus EepromSectionClear(uint8_t section);

#endif /* INC_EEPROMCOMMANDHANDLER_H_ */
