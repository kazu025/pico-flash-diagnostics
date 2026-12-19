#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>

#include "pico/stdlib.h"
#include "pico/bootrom.h"
#include "hardware/flash.h"
#include "hardware/sync.h"
#include "hardware/structs/ssi.h"
#include "hardware/structs/io_qspi.h"
#include "hardware/structs/pads_qspi.h"

#if !PICO_NO_FLASH
#error "This program must un from SARM"
#endif

static bool diag_flash_do_cmd(const uint8_t *txbuf, uint8_t *rxbuf, size_t count);

#define CMD_READ_JEDEC_ID 0x9F
#define CMD_READ_SR1  0x05
#define CMD_READ_SR2  0x35
#define CMD_READ_SR3  0x15
#define CMD_WRITE_ENABLE   0x06
#define CMD_WRITE_DISABLE  0x04

#define CMD_READ_DATA     0x03
#define CMD_PAGE_PROGRAM  0x02
#define TEST_ADDRESS      0x001FF000

static bool read_flash_data(uint32_t addr, uint8_t *data)
{
    uint8_t txbuf[8] = {
        CMD_READ_DATA,
        (uint8_t)(addr >> 16),
        (uint8_t)(addr >> 8),
        (uint8_t)addr,
        0, 0, 0, 0
    };

    uint8_t rxbuf[8] = {0};

    if (!diag_flash_do_cmd(txbuf, rxbuf, sizeof(txbuf))) {
        return false;
    }

    for (int i = 0; i < 4; i++) {
        data[i] = rxbuf[i + 4];
    }

    return true;
}

static bool program_flash_data(uint32_t addr)
{
    uint8_t txbuf[8] = {
        CMD_PAGE_PROGRAM,
        (uint8_t)(addr >> 16),
        (uint8_t)(addr >> 8),
        (uint8_t)addr,
        0xA5, 0x5A, 0x00, 0xF0
    };

    uint8_t rxbuf[8] = {0};

    return diag_flash_do_cmd(txbuf, rxbuf, sizeof(txbuf));
}

static bool send_flash_command(uint8_t cmd)
{
    uint8_t rx = 0;

    return diag_flash_do_cmd(&cmd, &rx, 1);
}

/* チップセレクト制御 */
static void diag_flash_cs(bool high)
{
    uint32_t value = high
        ? IO_QSPI_GPIO_QSPI_SS_CTRL_OUTOVER_VALUE_HIGH
        : IO_QSPI_GPIO_QSPI_SS_CTRL_OUTOVER_VALUE_LOW;

    hw_write_masked(
        &io_qspi_hw->io[1].ctrl,
        value << IO_QSPI_GPIO_QSPI_SS_CTRL_OUTOVER_LSB,
        IO_QSPI_GPIO_QSPI_SS_CTRL_OUTOVER_BITS
    );
}


/* 診断用フラッシュコマンド送受信 */
static bool diag_flash_do_cmd(
    const uint8_t *txbuf,
    uint8_t *rxbuf,
    size_t count)
{
    rom_connect_internal_flash_fn connect_flash =
        (rom_connect_internal_flash_fn)
        rom_func_lookup_inline(ROM_FUNC_CONNECT_INTERNAL_FLASH);

    rom_flash_exit_xip_fn exit_xip =
        (rom_flash_exit_xip_fn)
        rom_func_lookup_inline(ROM_FUNC_FLASH_EXIT_XIP);

    rom_flash_flush_cache_fn flush_cache =
        (rom_flash_flush_cache_fn)
        rom_func_lookup_inline(ROM_FUNC_FLASH_FLUSH_CACHE);

    rom_flash_enter_cmd_xip_fn enter_xip =
        (rom_flash_enter_cmd_xip_fn)
        rom_func_lookup_inline(ROM_FUNC_FLASH_ENTER_CMD_XIP);

    if (!connect_flash || !exit_xip ||
        !flush_cache || !enter_xip) {
        return false;
    }

    uint32_t irq_state = save_and_disable_interrupts();

    uint32_t pads[count_of(pads_qspi_hw->io)];

    for (size_t i = 0; i < count_of(pads_qspi_hw->io); i++) {
        pads[i] = pads_qspi_hw->io[i];
    }

    connect_flash();
    exit_xip();

    diag_flash_cs(false);

    bool ok = false;
    uint64_t deadline = time_us_64() + 10000;

    for (size_t i = 0; i < count; i++) {

        /* 送信FIFO空き待ち */
        while (!(ssi_hw->sr & SSI_SR_TFNF_BITS)) {
            if (time_us_64() >= deadline)
                goto cleanup;
        }

        ssi_hw->dr0 = txbuf[i];

        /* 受信FIFOデータ待ち */
        while (!(ssi_hw->sr & SSI_SR_RFNE_BITS)) {
            if (time_us_64() >= deadline)
                goto cleanup;
        }

        rxbuf[i] = (uint8_t)ssi_hw->dr0;
    }

    ok = true;

cleanup:
    diag_flash_cs(true);

    flush_cache();
    enter_xip();

    for (size_t i = 0; i < count_of(pads_qspi_hw->io); i++) {
        pads_qspi_hw->io[i] = pads[i];
    }

    restore_interrupts(irq_state);

    return ok;
}

static bool read_status_register(uint8_t cmd, uint8_t *value)
{
    uint8_t txbuf[2] = {cmd, 0};
    uint8_t rxbuf[2] = {0};

    if (!diag_flash_do_cmd(txbuf, rxbuf, sizeof(txbuf))) {
        return false;
    }

    *value = rxbuf[1];

    return true;
}

int main(void)
{
    uint8_t before[4] = {0};
    uint8_t after[4] = {0};
    uint8_t sr1 = 0;

    stdio_init_all();

    sleep_ms(5000);

    printf("Pico Flash Diagnostics\n");
    printf("Page Program Test\n");

    flash_start_xip();

    /* 書き込み前のデータ確認 */
    if (!read_flash_data(TEST_ADDRESS, before)) {
        printf("Read failed\n");
        return 1;
    }

    printf("Before: %02X %02X %02X %02X\n",
           before[0], before[1], before[2], before[3]);

    /* 消去済みであることを確認 */
    for (int i = 0; i < 4; i++) {
        if (before[i] != 0xFF) {
            printf("Test area is not erased\n");
            return 1;
        }
    }

    /* 書き込み許可 */
    if (!send_flash_command(CMD_WRITE_ENABLE) ||
        !read_status_register(CMD_READ_SR1, &sr1) ||
        !(sr1 & 0x02)) {

        send_flash_command(CMD_WRITE_DISABLE);
        printf("Write Enable failed\n");
        return 1;
    }

    printf("After WREN: 0x%02X\n", sr1);

    /* ページ書き込み */
    if (!program_flash_data(TEST_ADDRESS)) {
        printf("Page Program communication failed\n");
        return 1;
    }

    sleep_ms(10);

    /* ステータス確認 */
    if (!read_status_register(CMD_READ_SR1, &sr1)) {
        printf("Status read failed\n");
        return 1;
    }

    printf("After Program SR1: 0x%02X\n", sr1);

    if (sr1 & 0x01) {
        printf("Flash is still busy\n");
        return 1;
    }

    send_flash_command(CMD_WRITE_DISABLE);

    /* 書き込み後のデータ確認 */
    if (!read_flash_data(TEST_ADDRESS, after)) {
        printf("Read failed\n");
        return 1;
    }

    bool ok = (after[0] == 0xA5 &&
               after[1] == 0x5A &&
               after[2] == 0x00 &&
               after[3] == 0xF0);

    while (true) {

        printf("After: %02X %02X %02X %02X\n",
               after[0], after[1], after[2], after[3]);

        printf("Result: %s\n", ok ? "PASS" : "FAIL");

        sleep_ms(1000);
    }
}