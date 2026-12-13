#include "can_bus.h"
#include "board.h"

#include <stddef.h>

/* Register offsets and flags checked against RM0090 / STM32F407 device header. */
#ifdef CAN_BUS_TEST
uint32_t can_bus_test_read(uint32_t address);
void can_bus_test_write(uint32_t address, uint32_t value);
#define READ32(address) can_bus_test_read(address)
#define WRITE32(address, value) can_bus_test_write((address), (value))
#else
#define READ32(address) (*(volatile uint32_t *)(address))
#define WRITE32(address, value) (*(volatile uint32_t *)(address) = (value))
#endif

#define RCC_APB1RSTR UINT32_C(0x40023820)
#define RCC_AHB1ENR  UINT32_C(0x40023830)
#define RCC_APB1ENR  UINT32_C(0x40023840)
#define GPIOA_MODER  UINT32_C(0x40020000)
#define GPIOA_OTYPER UINT32_C(0x40020004)
#define GPIOA_PUPDR  UINT32_C(0x4002000C)
#define GPIOA_BSRR   UINT32_C(0x40020018)
#define GPIOA_AFRH   UINT32_C(0x40020024)
#define CAN_MCR     UINT32_C(0x40006400)
#define CAN_MSR     UINT32_C(0x40006404)
#define CAN_TSR     UINT32_C(0x40006408)
#define CAN_RF0R    UINT32_C(0x4000640C)
#define CAN_IER     UINT32_C(0x40006414)
#define CAN_ESR     UINT32_C(0x40006418)
#define CAN_BTR     UINT32_C(0x4000641C)
#define CAN_TI0R    UINT32_C(0x40006580)
#define CAN_TDT0R   UINT32_C(0x40006584)
#define CAN_TDL0R   UINT32_C(0x40006588)
#define CAN_TDH0R   UINT32_C(0x4000658C)
#define CAN_RI0R    UINT32_C(0x400065B0)
#define CAN_RDT0R   UINT32_C(0x400065B4)
#define CAN_RDL0R   UINT32_C(0x400065B8)
#define CAN_RDH0R   UINT32_C(0x400065BC)
#define CAN_FMR     UINT32_C(0x40006600)
#define CAN_FM1R    UINT32_C(0x40006604)
#define CAN_FS1R    UINT32_C(0x4000660C)
#define CAN_FFA1R   UINT32_C(0x40006614)
#define CAN_FA1R    UINT32_C(0x4000661C)
#define CAN_F0R1    UINT32_C(0x40006640)
#define CAN_F0R2    UINT32_C(0x40006644)

#define CAN_CLOCK   (UINT32_C(1) << 25)
#define TSR_TME0    (UINT32_C(1) << 26)
#define TIMEOUT_MS  UINT32_C(100)
#define PRESCALER  (BOARD_APB1_CLOCK_HZ / (CAN_BUS_BITRATE * UINT32_C(16)))

#if (BOARD_APB1_CLOCK_HZ % (CAN_BUS_BITRATE * 16)) != 0 || PRESCALER < 1 || PRESCALER > 1024
#error CAN requires a clock divisible into 125 kbit/s with 16 time quanta.
#endif

static can_bus_status_t status;
static bool wait_active;
static bool tx_pending;
static uint32_t phase_started_at_ms;
static uint32_t tx_started_at_ms;
static can_bus_tx_result_t tx_result;

void can_bus_start(uint32_t now_ms)
{
    uint32_t pins;

    WRITE32(RCC_AHB1ENR, READ32(RCC_AHB1ENR) | UINT32_C(1));
    (void)READ32(RCC_AHB1ENR);
    WRITE32(GPIOA_BSRR, UINT32_C(1) << 12);
    /* PA11/12 AF9; preserve PA9/10 USART and PA13/14/15 JTAG/SWD. */
    WRITE32(GPIOA_OTYPER, READ32(GPIOA_OTYPER) & ~UINT32_C(0x1800));
    WRITE32(GPIOA_PUPDR, READ32(GPIOA_PUPDR) & ~UINT32_C(0x03C00000));
    WRITE32(GPIOA_AFRH, (READ32(GPIOA_AFRH) & ~UINT32_C(0x000FF000)) |
                       UINT32_C(0x00099000));
    pins = READ32(GPIOA_MODER) & ~UINT32_C(0x03C00000);
    WRITE32(GPIOA_MODER, pins | UINT32_C(0x02800000));
    /* TJA1040 RXD may be 5 V: FT input with no internal pull. */

    WRITE32(RCC_APB1ENR, READ32(RCC_APB1ENR) | CAN_CLOCK);
    (void)READ32(RCC_APB1ENR);
    WRITE32(RCC_APB1RSTR, READ32(RCC_APB1RSTR) | CAN_CLOCK);
    WRITE32(RCC_APB1RSTR, READ32(RCC_APB1RSTR) & ~CAN_CLOCK);
    WRITE32(CAN_MCR, UINT32_C(0x51)); /* INRQ + NART + ABOM, SLEEP clear. */
    WRITE32(CAN_IER, UINT32_C(0));
    status = CAN_BUS_STARTING;
    wait_active = false;
    tx_pending = false;
    tx_result = CAN_BUS_TX_NONE;
    phase_started_at_ms = now_ms;
}

can_bus_status_t can_bus_poll(uint32_t now_ms)
{
    uint32_t msr;
    uint32_t tsr;

    if (status == CAN_BUS_STARTING) {
        msr = READ32(CAN_MSR) & UINT32_C(3);
        if (!wait_active && msr == UINT32_C(1)) {
            /* Normal: SILM=0/LBKM=0, SJW=1, BS1=13, BS2=2, BRP=21 at PCLK1=42 MHz. */
            WRITE32(CAN_BTR, UINT32_C(0x001C0000) | (PRESCALER - 1U));
            WRITE32(CAN_FMR, READ32(CAN_FMR) | UINT32_C(1));
            WRITE32(CAN_FA1R, UINT32_C(0));
            WRITE32(CAN_FM1R, UINT32_C(0));
            WRITE32(CAN_FS1R, UINT32_C(1));
            WRITE32(CAN_FFA1R, UINT32_C(0));
            WRITE32(CAN_F0R1, UINT32_C(0));
            WRITE32(CAN_F0R2, UINT32_C(6)); /* IDE=0 and RTR=0 only. */
            WRITE32(CAN_FA1R, UINT32_C(1));
            WRITE32(CAN_FMR, READ32(CAN_FMR) & ~UINT32_C(1));
            WRITE32(CAN_TSR, UINT32_C(1));
            WRITE32(CAN_MCR, READ32(CAN_MCR) & ~UINT32_C(1));
            wait_active = true;
            phase_started_at_ms = now_ms;
        } else if (wait_active && msr == 0U) {
            status = CAN_BUS_READY;
        } else if ((uint32_t)(now_ms - phase_started_at_ms) >= TIMEOUT_MS) {
            status = wait_active ? CAN_BUS_START_TIMEOUT : CAN_BUS_INIT_TIMEOUT;
            WRITE32(CAN_MCR, READ32(CAN_MCR) | UINT32_C(1));
        }
    }
    if (status == CAN_BUS_READY && tx_pending) {
        tsr = READ32(CAN_TSR);
        if ((tsr & UINT32_C(1)) != 0U) {
            tx_result = (tsr & UINT32_C(2)) != 0U ? CAN_BUS_TX_OK : CAN_BUS_TX_ERROR;
            tx_pending = false;
            WRITE32(CAN_TSR, UINT32_C(1));
        } else if ((uint32_t)(now_ms - tx_started_at_ms) >= TIMEOUT_MS) {
            WRITE32(CAN_TSR, UINT32_C(0x80)); /* Abort; wait for TME before reuse. */
            tx_pending = false;
            tx_result = CAN_BUS_TX_TIMEOUT;
        }
    }
    return status;
}

bool can_bus_try_send(const can_bus_frame_t *frame, uint32_t now_ms)
{
    uint32_t low = 0U;
    uint32_t high = 0U;
    unsigned int i;

    if (frame == NULL || frame->id > UINT16_C(0x7FF) || frame->dlc > 8U ||
        status != CAN_BUS_READY || tx_pending || tx_result != CAN_BUS_TX_NONE ||
        (READ32(CAN_ESR) & UINT32_C(4)) != 0U ||
        (READ32(CAN_TSR) & TSR_TME0) == 0U) {
        return false;
    }
    for (i = 0U; i < frame->dlc; ++i) {
        if (i < 4U) {
            low |= (uint32_t)frame->data[i] << (8U * i);
        } else {
            high |= (uint32_t)frame->data[i] << (8U * (i - 4U));
        }
    }
    WRITE32(CAN_TSR, UINT32_C(1)); /* Discard any late abort-completion flags. */
    WRITE32(CAN_TDT0R, frame->dlc);
    WRITE32(CAN_TDL0R, low);
    WRITE32(CAN_TDH0R, high);
    WRITE32(CAN_TI0R, ((uint32_t)frame->id << 21) | UINT32_C(1));
    tx_pending = true;
    tx_started_at_ms = now_ms;
    return true;
}

can_bus_tx_result_t can_bus_take_tx_result(void)
{
    can_bus_tx_result_t value = tx_result;
    tx_result = CAN_BUS_TX_NONE;
    return value;
}

bool can_bus_try_receive(can_bus_frame_t *frame)
{
    uint32_t identifier;
    uint32_t low;
    uint32_t high;
    uint8_t length;
    unsigned int i;

    if (frame == NULL || status != CAN_BUS_READY ||
        (READ32(CAN_RF0R) & UINT32_C(3)) == 0U) {
        return false;
    }
    identifier = READ32(CAN_RI0R);
    length = (uint8_t)(READ32(CAN_RDT0R) & UINT32_C(0xF));
    low = READ32(CAN_RDL0R);
    high = READ32(CAN_RDH0R);
    WRITE32(CAN_RF0R, UINT32_C(0x20)); /* Always release consumed FIFO slot. */
    if ((identifier & UINT32_C(6)) != 0U || length > 8U) {
        return false;
    }
    frame->id = (uint16_t)(identifier >> 21);
    frame->dlc = length;
    for (i = 0U; i < 8U; ++i) {
        frame->data[i] = i < length ?
            (uint8_t)((i < 4U ? low : high) >> (8U * (i % 4U))) : 0U;
    }
    return true;
}

bool can_bus_take_overrun(void)
{
    if (status == CAN_BUS_READY && (READ32(CAN_RF0R) & UINT32_C(0x10)) != 0U) {
        WRITE32(CAN_RF0R, UINT32_C(0x10));
        return true;
    }
    return false;
}

uint32_t can_bus_error_status(void)
{
    return status == CAN_BUS_READY ? READ32(CAN_ESR) : 0U;
}
