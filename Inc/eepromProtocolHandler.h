/**
 * @file    eepromProtocolHandler.h
 * @brief   Byte-level access to a 24Cxx-style I2C EEPROM: page-aware writes,
 *          write-cycle polling and write-control pin handling.
 */
#ifndef INC_EEPROMPROTOCOLHANDLER_H_
#define INC_EEPROMPROTOCOLHANDLER_H_

#include <stdbool.h>
#include <stdint.h>
#include "eeprom_config.h"

/** Result of every driver call */
typedef enum
{
    EEPROM_OK = 0,
    EEPROM_ERROR_I2C,     /* the device did not respond or the transfer failed */
    EEPROM_ERROR_TIMEOUT, /* the internal write cycle did not finish in time */
    EEPROM_ERROR_RANGE,   /* address and length run past the end of the EEPROM */
    EEPROM_ERROR_PARAM,   /* invalid argument, such as a NULL buffer */
    EEPROM_ERROR_FULL,    /* the section has no room for this record */
    EEPROM_ERROR_EMPTY,   /* the section holds less data than requested */
} EepromStatus;

/** Put the write-control pin in its protected (high) state. */
void EepromProtocolI2cInit(void);

/** Write @p length bytes starting at @p address. Writes are split at page
 *  boundaries and each page waits for the EEPROM's internal write cycle. */
EepromStatus EepromProtocolI2cWrite(uint16_t address, const uint8_t *buffer, uint16_t length);

/** Read @p length bytes starting at @p address. */
EepromStatus EepromProtocolI2cRead(uint16_t address, uint8_t *buffer, uint16_t length);

#endif /* INC_EEPROMPROTOCOLHANDLER_H_ */
