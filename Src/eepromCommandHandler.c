/**
 * @file    eepromCommandHandler.c
 * @brief   Application-level API of the I2C EEPROM driver: raw reads and
 *          writes, and sections that work as persistent FIFOs.
 *
 * Section layout:
 *   | write offset (2 bytes) | read offset (2 bytes) | data ...              |
 *   ^ section start          the offsets count bytes from the start of data
 *
 * The header is rewritten after every section operation, so the FIFO
 * survives resets and power loss.
 */
#include <stddef.h>
#include "eepromCommandHandler.h"

typedef struct
{
    uint16_t start;       /* first EEPROM address of the section */
    uint16_t size;        /* total size, header included */
    uint16_t writeOffset; /* next data byte to write */
    uint16_t readOffset;  /* next data byte to read */
} EepromSectionState;

static EepromSectionState Sections[] = {
    {0, 0, 0, 0},                          /* SECTION_NONE */
    {SECTION1_START, SECTION1_SIZE, 0, 0}, /* SECTION1 */
    {SECTION2_START, SECTION2_SIZE, 0, 0}, /* SECTION2 */
};
#define SECTION_COUNT (sizeof(Sections) / sizeof(Sections[0]))

/* Compile-time checks on the section layout in eeprom_config.h */
#define EEPROM_STATIC_ASSERT(cond, name) typedef char static_assert_##name[(cond) ? 1 : -1]
EEPROM_STATIC_ASSERT(SECTION1_SIZE > EEPROM_SECTION_HEADER_SIZE, section1_too_small);
EEPROM_STATIC_ASSERT(SECTION2_SIZE > EEPROM_SECTION_HEADER_SIZE, section2_too_small);
EEPROM_STATIC_ASSERT(SECTION1_START + SECTION1_SIZE <= EEPROM_SIZE, section1_past_end);
EEPROM_STATIC_ASSERT(SECTION2_START + SECTION2_SIZE <= EEPROM_SIZE, section2_past_end);
EEPROM_STATIC_ASSERT((SECTION1_START + SECTION1_SIZE <= SECTION2_START) ||
                         (SECTION2_START + SECTION2_SIZE <= SECTION1_START),
                     sections_overlap);

static EepromSectionState *GetSection(uint8_t section)
{
    if ((section == SECTION_NONE) || (section >= SECTION_COUNT))
    {
        return NULL;
    }
    return &Sections[section];
}

static uint16_t DataCapacity(const EepromSectionState *s)
{
    return (uint16_t)(s->size - EEPROM_SECTION_HEADER_SIZE);
}

static uint16_t DataAddress(const EepromSectionState *s, uint16_t offset)
{
    return (uint16_t)(s->start + EEPROM_SECTION_HEADER_SIZE + offset);
}

static EepromStatus SaveHeader(const EepromSectionState *s)
{
    uint8_t header[EEPROM_SECTION_HEADER_SIZE] = {
        (uint8_t)(s->writeOffset & 0xFFU),
        (uint8_t)(s->writeOffset >> 8),
        (uint8_t)(s->readOffset & 0xFFU),
        (uint8_t)(s->readOffset >> 8),
    };
    return EepromProtocolI2cWrite(s->start, header, sizeof header);
}

static EepromStatus LoadHeader(EepromSectionState *s)
{
    uint8_t header[EEPROM_SECTION_HEADER_SIZE];
    EepromStatus status = EepromProtocolI2cRead(s->start, header, sizeof header);
    if (status != EEPROM_OK)
    {
        return status;
    }

    uint16_t writeOffset = (uint16_t)(header[0] | (header[1] << 8));
    uint16_t readOffset  = (uint16_t)(header[2] | (header[3] << 8));

    /* A new EEPROM reads 0xFF everywhere; anything inconsistent is treated
     * as an empty section and the header is rewritten. */
    if ((writeOffset > DataCapacity(s)) || (readOffset > writeOffset))
    {
        s->writeOffset = 0;
        s->readOffset  = 0;
        return SaveHeader(s);
    }

    s->writeOffset = writeOffset;
    s->readOffset  = readOffset;
    return EEPROM_OK;
}

EepromStatus EepromInitCommand(void)
{
    EepromProtocolI2cInit();

    for (uint8_t i = 1; i < SECTION_COUNT; i++)
    {
        EepromStatus status = LoadHeader(&Sections[i]);
        if (status != EEPROM_OK)
        {
            return status;
        }
    }
    return EEPROM_OK;
}

EepromStatus EepromWriteCommand(uint16_t address, const uint8_t *buffer, uint16_t length)
{
    return EepromProtocolI2cWrite(address, buffer, length);
}

EepromStatus EepromReadCommand(uint16_t address, uint8_t *buffer, uint16_t length)
{
    return EepromProtocolI2cRead(address, buffer, length);
}

EepromStatus EepromSectionHandlerCommand(EepromOperation operation, uint8_t section, uint8_t *buffer, uint16_t length)
{
    EepromSectionState *s = GetSection(section);
    if ((s == NULL) || (buffer == NULL) || (length == 0U))
    {
        return EEPROM_ERROR_PARAM;
    }

    EepromStatus status;

    if (operation == EEPROM_OP_WRITE)
    {
        if (length > (uint16_t)(DataCapacity(s) - s->writeOffset))
        {
            return EEPROM_ERROR_FULL;
        }
        status = EepromProtocolI2cWrite(DataAddress(s, s->writeOffset), buffer, length);
        if (status != EEPROM_OK)
        {
            return status;
        }
        s->writeOffset = (uint16_t)(s->writeOffset + length);
    }
    else if (operation == EEPROM_OP_READ)
    {
        if (length > (uint16_t)(s->writeOffset - s->readOffset))
        {
            return EEPROM_ERROR_EMPTY;
        }
        status = EepromProtocolI2cRead(DataAddress(s, s->readOffset), buffer, length);
        if (status != EEPROM_OK)
        {
            return status;
        }
        s->readOffset = (uint16_t)(s->readOffset + length);

        /* Everything written has been read: reuse the section from the start */
        if (s->readOffset == s->writeOffset)
        {
            s->readOffset  = 0;
            s->writeOffset = 0;
        }
    }
    else
    {
        return EEPROM_ERROR_PARAM;
    }

    return SaveHeader(s);
}

uint16_t EepromSectionBytesStored(uint8_t section)
{
    const EepromSectionState *s = GetSection(section);
    return (s == NULL) ? 0U : (uint16_t)(s->writeOffset - s->readOffset);
}

uint16_t EepromSectionBytesFree(uint8_t section)
{
    const EepromSectionState *s = GetSection(section);
    return (s == NULL) ? 0U : (uint16_t)(DataCapacity(s) - s->writeOffset);
}

EepromStatus EepromSectionClear(uint8_t section)
{
    EepromSectionState *s = GetSection(section);
    if (s == NULL)
    {
        return EEPROM_ERROR_PARAM;
    }
    s->writeOffset = 0;
    s->readOffset  = 0;
    return SaveHeader(s);
}
