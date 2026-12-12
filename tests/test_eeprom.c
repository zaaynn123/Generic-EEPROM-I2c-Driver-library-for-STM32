/**
 * Host-side tests for the I2C EEPROM driver.
 *
 * The HAL is replaced by a simulated 24C32 that behaves like the real chip:
 * page writes wrap inside the page, the device stops acknowledging during its
 * internal write cycle, and writes are ignored while WC is high.
 * Build and run with:  make -C tests
 */
#include <stdio.h>
#include <string.h>
#include "eepromCommandHandler.h"

/* ---------------------------------------------------------------------------
 * Simulated EEPROM and HAL stubs
 * ------------------------------------------------------------------------- */

static int i2c1_regs;
I2C_HandleTypeDef hi2c1 = {&i2c1_regs};
GPIO_TypeDef GPIOA_regs;

static uint8_t mem[EEPROM_SIZE];
static int wc_high      = 1;   /* write protected */
static int busy_polls   = 0;   /* NACKs left in the current write cycle */
static int present      = 1;   /* device on the bus */
static int stuck        = 0;   /* write cycle never ends */
static int max_page_len = 0;   /* longest single page write seen */
static int write_while_busy;   /* driver wrote before the cycle ended */
static int write_with_wc_high; /* driver wrote while protected */
static uint32_t tick;

HAL_StatusTypeDef HAL_I2C_IsDeviceReady(I2C_HandleTypeDef *hi2c, uint16_t DevAddress, uint32_t Trials, uint32_t Timeout)
{
    (void)hi2c;
    (void)Timeout;
    if (!present || DevAddress != EEPROM_I2C_ADDRESS)
    {
        return HAL_ERROR;
    }
    for (uint32_t i = 0; i < Trials; i++)
    {
        if (busy_polls == 0)
        {
            return HAL_OK;
        }
        busy_polls--;
    }
    return HAL_ERROR;
}

HAL_StatusTypeDef HAL_I2C_Mem_Write(I2C_HandleTypeDef *hi2c, uint16_t DevAddress, uint16_t MemAddress,
                                    uint16_t MemAddSize, uint8_t *pData, uint16_t Size, uint32_t Timeout)
{
    (void)hi2c;
    (void)Timeout;
    if (!present || DevAddress != EEPROM_I2C_ADDRESS || MemAddSize != EEPROM_MEM_ADDRESS_SIZE)
    {
        return HAL_ERROR;
    }
    if (busy_polls > 0)
    {
        write_while_busy = 1; /* a real chip would NACK this */
        return HAL_ERROR;
    }
    if (Size > max_page_len)
    {
        max_page_len = Size;
    }
    if (wc_high)
    {
        write_with_wc_high = 1;
        return HAL_ERROR; /* data bytes are not acknowledged while protected */
    }

    /* Page write: the address counter wraps inside the current page */
    uint16_t page_base = (uint16_t)(MemAddress - MemAddress % EEPROM_PAGE_SIZE);
    for (uint16_t i = 0; i < Size; i++)
    {
        mem[page_base + (MemAddress + i) % EEPROM_PAGE_SIZE] = pData[i];
    }
    busy_polls = stuck ? 1000000 : 3; /* internal write cycle */
    return HAL_OK;
}

HAL_StatusTypeDef HAL_I2C_Mem_Read(I2C_HandleTypeDef *hi2c, uint16_t DevAddress, uint16_t MemAddress,
                                   uint16_t MemAddSize, uint8_t *pData, uint16_t Size, uint32_t Timeout)
{
    (void)hi2c;
    (void)Timeout;
    if (!present || DevAddress != EEPROM_I2C_ADDRESS || MemAddSize != EEPROM_MEM_ADDRESS_SIZE || busy_polls > 0)
    {
        return HAL_ERROR;
    }
    for (uint16_t i = 0; i < Size; i++)
    {
        pData[i] = mem[(MemAddress + i) % EEPROM_SIZE];
    }
    return HAL_OK;
}

void HAL_GPIO_WritePin(GPIO_TypeDef *GPIOx, uint16_t GPIO_Pin, GPIO_PinState PinState)
{
    if (GPIOx == GPIOA && GPIO_Pin == GPIO_PIN_12)
    {
        wc_high = (PinState == GPIO_PIN_SET);
    }
}

uint32_t HAL_GetTick(void)
{
    return tick++;
}

/* ---------------------------------------------------------------------------
 * Test helpers
 * ------------------------------------------------------------------------- */

static int failures;
static int checks;

#define CHECK(cond)                                                                                                    \
    do                                                                                                                 \
    {                                                                                                                  \
        checks++;                                                                                                      \
        if (!(cond))                                                                                                   \
        {                                                                                                              \
            failures++;                                                                                                \
            printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);                                                   \
        }                                                                                                              \
    } while (0)

/* Power-on with a blank chip (all 0xFF), as from the factory */
static void fresh_chip(void)
{
    memset(mem, 0xFF, sizeof mem);
    wc_high      = 1;
    busy_polls   = 0;
    present      = 1;
    stuck        = 0;
    max_page_len = write_while_busy = write_with_wc_high = 0;
}

static void fill_pattern(uint8_t *buf, uint16_t len, uint8_t seed)
{
    for (uint16_t i = 0; i < len; i++)
    {
        buf[i] = (uint8_t)(seed + i * 7);
    }
}

/* ---------------------------------------------------------------------------
 * Tests
 * ------------------------------------------------------------------------- */

static void test_raw_write_read(void)
{
    fresh_chip();
    CHECK(EepromInitCommand() == EEPROM_OK);

    uint8_t out[5] = {1, 2, 3, 4, 5}, in[5] = {0};
    CHECK(EepromWriteCommand(1000, out, 5) == EEPROM_OK);
    CHECK(EepromReadCommand(1000, in, 5) == EEPROM_OK);
    CHECK(memcmp(out, in, 5) == 0);
    CHECK(wc_high); /* protected again afterwards */
    CHECK(!write_with_wc_high && !write_while_busy);
}

static void test_write_across_page_boundaries(void)
{
    /* The original driver sent this as one transfer, which wraps inside a page */
    fresh_chip();
    uint8_t out[100], in[100];
    fill_pattern(out, sizeof out, 3);
    CHECK(EepromWriteCommand(2000 + 20, out, sizeof out) == EEPROM_OK); /* starts mid-page */
    CHECK(max_page_len <= (int)EEPROM_PAGE_SIZE);
    CHECK(!write_while_busy); /* each page waited for the write cycle */
    CHECK(EepromReadCommand(2000 + 20, in, sizeof in) == EEPROM_OK);
    CHECK(memcmp(out, in, sizeof out) == 0);
    CHECK(mem[2000 + 19] == 0xFF && mem[2000 + 120] == 0xFF); /* neighbours untouched */
}

static void test_range_and_parameter_checks(void)
{
    fresh_chip();
    uint8_t b[4] = {0};
    CHECK(EepromWriteCommand(EEPROM_SIZE - 2, b, 4) == EEPROM_ERROR_RANGE);
    CHECK(EepromReadCommand(EEPROM_SIZE - 2, b, 4) == EEPROM_ERROR_RANGE);
    CHECK(EepromWriteCommand(EEPROM_SIZE - 4, b, 4) == EEPROM_OK); /* last 4 bytes fine */
    CHECK(EepromWriteCommand(0, NULL, 4) == EEPROM_ERROR_PARAM);
    CHECK(EepromReadCommand(0, b, 0) == EEPROM_ERROR_PARAM);
}

static void test_device_missing(void)
{
    fresh_chip();
    present      = 0;
    uint8_t b[2] = {9, 9};
    CHECK(EepromWriteCommand(10, b, 2) == EEPROM_ERROR_I2C);
    CHECK(EepromReadCommand(10, b, 2) == EEPROM_ERROR_I2C);
    CHECK(EepromInitCommand() == EEPROM_ERROR_I2C);
    CHECK(wc_high);
}

static void test_write_cycle_timeout(void)
{
    fresh_chip();
    CHECK(EepromInitCommand() == EEPROM_OK);
    uint8_t b[2] = {1, 2};

    /* The chip never finishes its write cycle: give up after the timeout */
    stuck = 1;
    CHECK(EepromWriteCommand(300, b, 2) == EEPROM_ERROR_TIMEOUT);
    CHECK(wc_high); /* protection restored even on failure */

    /* Still busy when the next write starts */
    CHECK(EepromWriteCommand(300, b, 2) == EEPROM_ERROR_I2C);
    CHECK(wc_high);
}

static void test_fifo_mixed_record_lengths(void)
{
    /* The original driver computed addresses as record number x length,
     * which broke as soon as record lengths differed */
    fresh_chip();
    CHECK(EepromInitCommand() == EEPROM_OK);

    uint8_t a[4] = {1, 2, 3, 4}, b[10], c[2] = {0xAA, 0xBB}, in[10];
    fill_pattern(b, sizeof b, 50);
    CHECK(EepromSectionHandlerCommand(EEPROM_OP_WRITE, SECTION1, a, sizeof a) == EEPROM_OK);
    CHECK(EepromSectionHandlerCommand(EEPROM_OP_WRITE, SECTION1, b, sizeof b) == EEPROM_OK);
    CHECK(EepromSectionHandlerCommand(EEPROM_OP_WRITE, SECTION1, c, sizeof c) == EEPROM_OK);
    CHECK(EepromSectionBytesStored(SECTION1) == 16);

    CHECK(EepromSectionHandlerCommand(EEPROM_OP_READ, SECTION1, in, 4) == EEPROM_OK);
    CHECK(memcmp(in, a, 4) == 0);
    CHECK(EepromSectionHandlerCommand(EEPROM_OP_READ, SECTION1, in, 10) == EEPROM_OK);
    CHECK(memcmp(in, b, 10) == 0);
    CHECK(EepromSectionHandlerCommand(EEPROM_OP_READ, SECTION1, in, 2) == EEPROM_OK);
    CHECK(memcmp(in, c, 2) == 0);

    /* Drained: the section starts over */
    CHECK(EepromSectionBytesStored(SECTION1) == 0);
    CHECK(EepromSectionBytesFree(SECTION1) == SECTION1_SIZE - EEPROM_SECTION_HEADER_SIZE);
}

static void test_fifo_full_and_empty(void)
{
    fresh_chip();
    CHECK(EepromInitCommand() == EEPROM_OK);
    uint8_t buf[SECTION2_SIZE];
    fill_pattern(buf, sizeof buf, 1);

    uint16_t capacity = SECTION2_SIZE - EEPROM_SECTION_HEADER_SIZE;
    CHECK(EepromSectionHandlerCommand(EEPROM_OP_WRITE, SECTION2, buf, capacity) == EEPROM_OK);
    CHECK(EepromSectionHandlerCommand(EEPROM_OP_WRITE, SECTION2, buf, 1) == EEPROM_ERROR_FULL);

    /* Section 2 never spills past its end (the old check compared against
     * the end address, letting it grow to twice its size) */
    CHECK(mem[SECTION2_START + SECTION2_SIZE] == 0xFF);

    uint8_t in[SECTION2_SIZE];
    CHECK(EepromSectionHandlerCommand(EEPROM_OP_READ, SECTION2, in, capacity) == EEPROM_OK);
    CHECK(memcmp(in, buf, capacity) == 0);

    /* Reading an empty section is refused (the old code underflowed) */
    CHECK(EepromSectionHandlerCommand(EEPROM_OP_READ, SECTION2, in, 1) == EEPROM_ERROR_EMPTY);
    CHECK(EepromSectionBytesStored(SECTION2) == 0);
}

static void test_sections_are_independent(void)
{
    fresh_chip();
    CHECK(EepromInitCommand() == EEPROM_OK);
    uint8_t one = 0x11, two = 0x22, in = 0;
    CHECK(EepromSectionHandlerCommand(EEPROM_OP_WRITE, SECTION1, &one, 1) == EEPROM_OK);
    CHECK(EepromSectionHandlerCommand(EEPROM_OP_WRITE, SECTION2, &two, 1) == EEPROM_OK);
    CHECK(EepromSectionHandlerCommand(EEPROM_OP_READ, SECTION2, &in, 1) == EEPROM_OK && in == 0x22);
    CHECK(EepromSectionHandlerCommand(EEPROM_OP_READ, SECTION1, &in, 1) == EEPROM_OK && in == 0x11);
}

static void test_fifo_survives_reset(void)
{
    /* The original driver kept the FIFO state in RAM only */
    fresh_chip();
    CHECK(EepromInitCommand() == EEPROM_OK);
    uint8_t rec1[3] = {7, 8, 9}, rec2[2] = {5, 6}, in[3];
    CHECK(EepromSectionHandlerCommand(EEPROM_OP_WRITE, SECTION1, rec1, 3) == EEPROM_OK);
    CHECK(EepromSectionHandlerCommand(EEPROM_OP_WRITE, SECTION1, rec2, 2) == EEPROM_OK);
    CHECK(EepromSectionHandlerCommand(EEPROM_OP_READ, SECTION1, in, 3) == EEPROM_OK);

    /* Simulated reset: driver RAM is rebuilt from the EEPROM */
    CHECK(EepromSectionClear(SECTION2) == EEPROM_OK); /* touch other state */
    CHECK(EepromInitCommand() == EEPROM_OK);
    CHECK(EepromSectionBytesStored(SECTION1) == 2);
    CHECK(EepromSectionHandlerCommand(EEPROM_OP_READ, SECTION1, in, 2) == EEPROM_OK);
    CHECK(in[0] == 5 && in[1] == 6);
}

static void test_corrupt_header_recovers(void)
{
    fresh_chip();
    /* Read offset beyond write offset: impossible, must be reset to empty */
    mem[SECTION1_START + 0] = 4;
    mem[SECTION1_START + 1] = 0;
    mem[SECTION1_START + 2] = 9;
    mem[SECTION1_START + 3] = 0;
    CHECK(EepromInitCommand() == EEPROM_OK);
    CHECK(EepromSectionBytesStored(SECTION1) == 0);
    CHECK(mem[SECTION1_START] == 0 && mem[SECTION1_START + 2] == 0);
}

static void test_invalid_sections(void)
{
    fresh_chip();
    CHECK(EepromInitCommand() == EEPROM_OK);
    uint8_t b = 0;
    CHECK(EepromSectionHandlerCommand(EEPROM_OP_WRITE, SECTION_NONE, &b, 1) == EEPROM_ERROR_PARAM);
    CHECK(EepromSectionHandlerCommand(EEPROM_OP_WRITE, 9, &b, 1) == EEPROM_ERROR_PARAM);
    CHECK(EepromSectionHandlerCommand(EEPROM_OP_WRITE, SECTION1, NULL, 1) == EEPROM_ERROR_PARAM);
    CHECK(EepromSectionHandlerCommand(EEPROM_OP_WRITE, SECTION1, &b, 0) == EEPROM_ERROR_PARAM);
    CHECK(EepromSectionBytesStored(9) == 0);
}

int main(void)
{
    struct
    {
        const char *name;
        void (*fn)(void);
    } tests[] = {
        {"Raw write and read", test_raw_write_read},
        {"Writes split at page boundaries", test_write_across_page_boundaries},
        {"Range and parameter checks", test_range_and_parameter_checks},
        {"Missing device reported", test_device_missing},
        {"Write-cycle timeout and busy device", test_write_cycle_timeout},
        {"FIFO with mixed record lengths", test_fifo_mixed_record_lengths},
        {"FIFO full and empty", test_fifo_full_and_empty},
        {"Sections are independent", test_sections_are_independent},
        {"FIFO survives a reset", test_fifo_survives_reset},
        {"Corrupt header recovers", test_corrupt_header_recovers},
        {"Invalid sections rejected", test_invalid_sections},
    };

    for (size_t i = 0; i < sizeof tests / sizeof tests[0]; i++)
    {
        int before = failures;
        tests[i].fn();
        printf("%s  %s\n", failures == before ? "PASS" : "FAIL", tests[i].name);
    }

    printf("\n%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
