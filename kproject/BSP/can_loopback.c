#include "can_loopback.h"
#include "board.h"

/* Offsets/flags checked against RM0008 and ST's STM32F1 device header. */
#ifdef CAN_LOOPBACK_TEST
uint32_t can_loopback_test_read(uint32_t address);
void can_loopback_test_write(uint32_t address, uint32_t value);
#define READ32(address) can_loopback_test_read(address)
#define WRITE32(address, value) can_loopback_test_write((address), (value))
#else
#define READ32(address) (*(volatile uint32_t *)(address))
#define WRITE32(address, value) (*(volatile uint32_t *)(address) = (value))
#endif

#define RCC_APB1RSTR UINT32_C(0x40021010)
#define RCC_APB1ENR  UINT32_C(0x4002101C)
#define CAN_MCR      UINT32_C(0x40006400)
#define CAN_MSR      UINT32_C(0x40006404)
#define CAN_TSR      UINT32_C(0x40006408)
#define CAN_RF0R     UINT32_C(0x4000640C)
#define CAN_IER      UINT32_C(0x40006414)
#define CAN_BTR      UINT32_C(0x4000641C)
#define CAN_TI0R     UINT32_C(0x40006580)
#define CAN_TDT0R    UINT32_C(0x40006584)
#define CAN_TDL0R    UINT32_C(0x40006588)
#define CAN_TDH0R    UINT32_C(0x4000658C)
#define CAN_RI0R     UINT32_C(0x400065B0)
#define CAN_RDT0R    UINT32_C(0x400065B4)
#define CAN_RDL0R    UINT32_C(0x400065B8)
#define CAN_RDH0R    UINT32_C(0x400065BC)
#define CAN_FMR      UINT32_C(0x40006600)
#define CAN_FM1R     UINT32_C(0x40006604)
#define CAN_FS1R     UINT32_C(0x4000660C)
#define CAN_FFA1R    UINT32_C(0x40006614)
#define CAN_FA1R     UINT32_C(0x4000661C)
#define CAN_F0R1     UINT32_C(0x40006640)
#define CAN_F0R2     UINT32_C(0x40006644)

#define CAN_CLOCK   (UINT32_C(1) << 25)
#define MCR_INRQ    UINT32_C(1)
#define MCR_SLEEP   UINT32_C(2)
#define MCR_NART    UINT32_C(0x10)
#define MSR_INAK    UINT32_C(1)
#define MSR_SLAK    UINT32_C(2)
#define TSR_RQCP0   UINT32_C(1)
#define TSR_TXOK0   UINT32_C(2)
#define TSR_ABRQ0   UINT32_C(0x80)
#define TSR_TME0    (UINT32_C(1) << 26)
#define RF0R_RFOM0  UINT32_C(0x20)
#define TEST_ID     UINT32_C(0x123)
#define TEST_LOW    UINT32_C(0x44332211)
#define TEST_HIGH   UINT32_C(0x88776655)
#define TIMEOUT_MS  UINT32_C(100)
#define BITRATE     UINT32_C(125000)
#define PRESCALER   (BOARD_CORE_CLOCK_HZ / (BITRATE * UINT32_C(16)))

#if (BOARD_CORE_CLOCK_HZ % (BITRATE * 16)) != 0 || PRESCALER < 1 || PRESCALER > 1024
#error CAN loopback requires a clock divisible into 125 kbit/s with 16 time quanta.
#endif

typedef enum {
    PHASE_IDLE = 0,
    PHASE_WAIT_INIT,
    PHASE_WAIT_ACTIVE,
    PHASE_WAIT_TX,
    PHASE_WAIT_RX,
    PHASE_DONE
} phase_t;

static phase_t phase;
static uint32_t phase_started_at_ms;
static can_loopback_result_t result;

static can_loopback_result_t finish(can_loopback_result_t value)
{
    if (value == CAN_LOOPBACK_TX_TIMEOUT || value == CAN_LOOPBACK_TX_ERROR) {
        WRITE32(CAN_TSR, TSR_ABRQ0);
    }
    WRITE32(CAN_MCR, READ32(CAN_MCR) | MCR_INRQ);
    phase = PHASE_DONE;
    result = value;
    return result;
}

void can_loopback_start(uint32_t now_ms)
{
    WRITE32(RCC_APB1ENR, READ32(RCC_APB1ENR) | CAN_CLOCK);
    (void)READ32(RCC_APB1ENR);
    WRITE32(RCC_APB1RSTR, READ32(RCC_APB1RSTR) | CAN_CLOCK);
    WRITE32(RCC_APB1RSTR, READ32(RCC_APB1RSTR) & ~CAN_CLOCK);

    /* Clear SLEEP while requesting initialization, per RM0008. */
    WRITE32(CAN_MCR, (READ32(CAN_MCR) & ~MCR_SLEEP) | MCR_INRQ | MCR_NART);
    WRITE32(CAN_IER, UINT32_C(0));
    phase = PHASE_WAIT_INIT;
    phase_started_at_ms = now_ms;
    result = CAN_LOOPBACK_BUSY;
}

can_loopback_result_t can_loopback_poll(uint32_t now_ms)
{
    uint32_t status;
    uint32_t identifier;
    uint32_t length;
    uint32_t low;
    uint32_t high;

    switch (phase) {
    case PHASE_WAIT_INIT:
        if ((READ32(CAN_MSR) & (MSR_INAK | MSR_SLAK)) == MSR_INAK) {
            /* SILM + LBKM; SJW=1, BS1=11, BS2=4: 16 time quanta/bit. */
            WRITE32(CAN_BTR, UINT32_C(0xC03A0000) | (PRESCALER - 1U));
            WRITE32(CAN_FMR, READ32(CAN_FMR) | UINT32_C(1));
            WRITE32(CAN_FA1R, UINT32_C(0));
            WRITE32(CAN_FM1R, UINT32_C(0)); /* Identifier-mask mode. */
            WRITE32(CAN_FS1R, UINT32_C(1)); /* Bank 0, 32-bit scale. */
            WRITE32(CAN_FFA1R, UINT32_C(0)); /* FIFO0. */
            WRITE32(CAN_F0R1, UINT32_C(0));
            WRITE32(CAN_F0R2, UINT32_C(0)); /* Accept all IDs for this self-test. */
            WRITE32(CAN_FA1R, UINT32_C(1));
            WRITE32(CAN_FMR, READ32(CAN_FMR) & ~UINT32_C(1));
            WRITE32(CAN_TSR, TSR_RQCP0); /* Write-one-to-clear. */
            WRITE32(CAN_MCR, READ32(CAN_MCR) & ~MCR_INRQ);
            phase = PHASE_WAIT_ACTIVE;
            phase_started_at_ms = now_ms;
        } else if ((uint32_t)(now_ms - phase_started_at_ms) >= TIMEOUT_MS) {
            return finish(CAN_LOOPBACK_INIT_TIMEOUT);
        }
        break;

    case PHASE_WAIT_ACTIVE:
        if ((READ32(CAN_MSR) & (MSR_INAK | MSR_SLAK)) == 0U &&
            (READ32(CAN_TSR) & TSR_TME0) != 0U) {
            WRITE32(CAN_TDT0R, UINT32_C(8));
            WRITE32(CAN_TDL0R, TEST_LOW);
            WRITE32(CAN_TDH0R, TEST_HIGH);
            /* Standard identifier, DATA frame; TXRQ is written last. */
            WRITE32(CAN_TI0R, (TEST_ID << 21) | UINT32_C(1));
            phase = PHASE_WAIT_TX;
            phase_started_at_ms = now_ms;
        } else if ((uint32_t)(now_ms - phase_started_at_ms) >= TIMEOUT_MS) {
            return finish(CAN_LOOPBACK_START_TIMEOUT);
        }
        break;

    case PHASE_WAIT_TX:
        status = READ32(CAN_TSR);
        if ((status & TSR_RQCP0) != 0U) {
            if ((status & TSR_TXOK0) == 0U) {
                return finish(CAN_LOOPBACK_TX_ERROR);
            }
            WRITE32(CAN_TSR, TSR_RQCP0);
            phase = PHASE_WAIT_RX;
            phase_started_at_ms = now_ms;
        } else if ((uint32_t)(now_ms - phase_started_at_ms) >= TIMEOUT_MS) {
            return finish(CAN_LOOPBACK_TX_TIMEOUT);
        }
        break;

    case PHASE_WAIT_RX:
        if ((READ32(CAN_RF0R) & UINT32_C(3)) != 0U) {
            identifier = READ32(CAN_RI0R);
            length = READ32(CAN_RDT0R) & UINT32_C(0xF);
            low = READ32(CAN_RDL0R);
            high = READ32(CAN_RDH0R);
            WRITE32(CAN_RF0R, RF0R_RFOM0);
            /* Check standard ID, IDE=0, RTR=0, DLC and all eight data bytes. */
            if ((identifier & UINT32_C(0xFFE00006)) != (TEST_ID << 21) ||
                length != UINT32_C(8) || low != TEST_LOW || high != TEST_HIGH) {
                return finish(CAN_LOOPBACK_MISMATCH);
            }
            return finish(CAN_LOOPBACK_PASS);
        }
        if ((uint32_t)(now_ms - phase_started_at_ms) >= TIMEOUT_MS) {
            return finish(CAN_LOOPBACK_RX_TIMEOUT);
        }
        break;

    case PHASE_IDLE:
    case PHASE_DONE:
    default:
        break;
    }
    return result;
}
