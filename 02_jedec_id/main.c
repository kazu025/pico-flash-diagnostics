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

#define CMD_READ_JEDEC_ID 0x9F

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

int main(void){
    uint8_t txbuf[4] = {CMD_READ_JEDEC_ID, 0, 0, 0};
    uint8_t rxbuf[4] = {0};

    stdio_init_all();

    sleep_ms(2000);

    printf("Pico Flash Diagnostics\n");
    printf("JEDEC ID Test\n");

    flash_start_xip();

    while(true){
        if(diag_flash_do_cmd(txbuf, rxbuf, sizeof(txbuf))){
            printf("JEDEC ID: %02X %02X %02X\n",
                rxbuf[1],
                rxbuf[2],
                rxbuf[3]
            );
            
        }else{
            printf("Flash communication failed\n");   
        }
        sleep_ms(1000);
    }
}


