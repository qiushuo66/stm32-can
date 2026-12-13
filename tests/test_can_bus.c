#include "can_bus.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

#ifdef BOARD_STM32F407
#define RESET UINT32_C(0x40023820)
#define APB1 UINT32_C(0x40023840)
#define AHB1 UINT32_C(0x40023830)
#define MODER UINT32_C(0x40020000)
#define OTYPER UINT32_C(0x40020004)
#define PUPDR UINT32_C(0x4002000C)
#define AFRH UINT32_C(0x40020024)
#define BSRR UINT32_C(0x40020018)
#else
#define RESET UINT32_C(0x40021010)
#define APB2 UINT32_C(0x40021018)
#define APB1 UINT32_C(0x4002101C)
#define MAPR UINT32_C(0x40010004)
#define CRH UINT32_C(0x40010804)
#define BSRR UINT32_C(0x40010810)
#endif
#define MCR UINT32_C(0x40006400)
#define MSR UINT32_C(0x40006404)
#define TSR UINT32_C(0x40006408)
#define RF0R UINT32_C(0x4000640C)
#define ESR UINT32_C(0x40006418)
#define BTR UINT32_C(0x4000641C)
#define TIR UINT32_C(0x40006580)
#define TDTR UINT32_C(0x40006584)
#define TDLR UINT32_C(0x40006588)
#define TDHR UINT32_C(0x4000658C)
#define RIR UINT32_C(0x400065B0)
#define RDTR UINT32_C(0x400065B4)
#define RDLR UINT32_C(0x400065B8)
#define RDHR UINT32_C(0x400065BC)
#define F0R2 UINT32_C(0x40006644)
#define EMPTY UINT32_C(0x04000000)

typedef struct { uint32_t address; uint32_t value; } reg_t;
static reg_t regs[48];
static size_t count;
static unsigned int checks, failures, tests, writes, requests, aborts, releases;
static const can_bus_frame_t frame8 = {
    0x321U, 8U, {0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF}
};

static void check(bool ok, const char *name, int line)
{
    ++checks;
    if (!ok) { ++failures; printf("line %d: %s\n", line, name); }
}
#define CHECK(x) check((x), #x, __LINE__)

static uint32_t get(uint32_t address)
{
    size_t i;
    for (i = 0U; i < count; ++i) if (regs[i].address == address) return regs[i].value;
    return 0U;
}

static void put(uint32_t address, uint32_t value)
{
    size_t i;
    for (i = 0U; i < count; ++i) {
        if (regs[i].address == address) { regs[i].value = value; return; }
    }
    CHECK(count < sizeof(regs) / sizeof(regs[0]));
    if (count < sizeof(regs) / sizeof(regs[0])) {
        regs[count].address = address; regs[count++].value = value;
    }
}

uint32_t can_bus_test_read(uint32_t address) { return get(address); }

void can_bus_test_write(uint32_t address, uint32_t value)
{
    bool gpio_address;
    ++writes;
#ifdef BOARD_STM32F407
    gpio_address = address == AHB1 || address == MODER || address == OTYPER ||
                   address == PUPDR || address == AFRH;
#else
    gpio_address = address == APB2 || address == MAPR || address == CRH;
#endif
    CHECK(address == RESET || address == APB1 || address == BSRR || gpio_address ||
          (address >= MCR && address <= F0R2 && (address & 3U) == 0U));
    if (address == RESET && (value & UINT32_C(0x02000000)) != 0U) {
        put(MCR, 2U); put(MSR, 2U); put(TSR, EMPTY); put(ESR, 0U);
        put(RF0R, 0U);
    }
    if (address == BTR) CHECK((get(MSR) & 3U) == 1U);
    if (address == TSR) {
        if ((value & 1U) != 0U) put(TSR, get(TSR) & ~UINT32_C(0xF));
        if ((value & 0x80U) != 0U) ++aborts;
        return;
    }
    if (address == RF0R) {
        uint32_t previous = get(RF0R);
        if ((value & 0x10U) != 0U) previous &= ~UINT32_C(0x10);
        if ((value & 0x20U) != 0U) {
            ++releases;
            if ((previous & 3U) != 0U) --previous;
        }
        put(RF0R, previous);
        return;
    }
    if (address == TIR && (value & 1U) != 0U) {
        ++requests;
        CHECK((get(MSR) & 3U) == 0U);
        CHECK((get(TSR) & EMPTY) != 0U);
        CHECK((value & 6U) == 0U);
        put(TSR, get(TSR) & ~EMPTY);
    }
    put(address, value);
}

static void reset(uint32_t time)
{
    count = 0U; writes = 0U; requests = 0U; aborts = 0U; releases = 0U;
#ifdef BOARD_STM32F407
    put(MODER, UINT32_C(0xA8280000));
    put(AFRH, UINT32_C(0x770));
    put(PUPDR, UINT32_C(0x64000000));
    put(AHB1, UINT32_C(0x30));
#else
    put(CRH, UINT32_C(0x44444A44));
    put(APB2, UINT32_C(0x4000));
    put(MAPR, UINT32_C(0x07006002));
#endif
    put(APB1, UINT32_C(0x100));
    can_bus_start(time);
}

static void active(uint32_t time)
{
    reset(time);
    put(MSR, 1U);
    CHECK(can_bus_poll(time + 1U) == CAN_BUS_STARTING);
    put(MSR, 0U);
    CHECK(can_bus_poll(time + 2U) == CAN_BUS_READY);
}

static void inject(uint32_t rir, uint8_t dlc)
{
    put(RF0R, 1U); put(RIR, rir); put(RDTR, dlc);
    put(RDLR, UINT32_C(0x67452301)); put(RDHR, UINT32_C(0xEFCDAB89));
}

static void initialization(void)
{
    ++tests; reset(0U);
#ifdef BOARD_STM32F407
    /* UART and JTAG settings survive CAN setup. RX has no pull at 5 V. */
    CHECK((get(MODER) & ~UINT32_C(0x03C00000)) == UINT32_C(0xA8280000));
    CHECK((get(MODER) & UINT32_C(0x03C00000)) == UINT32_C(0x02800000));
    CHECK(get(AFRH) == UINT32_C(0x99770));
    CHECK(get(PUPDR) == UINT32_C(0x64000000));
    CHECK((get(OTYPER) & UINT32_C(0x1800)) == 0U);
    CHECK((get(AHB1) & UINT32_C(0x31)) == UINT32_C(0x31));
#else
    CHECK((get(CRH) & UINT32_C(0x00000FF0)) == UINT32_C(0xA40));
    CHECK((get(CRH) & UINT32_C(0x000FF000)) == UINT32_C(0x000A4000));
    CHECK((get(MAPR) & UINT32_C(0x07006000)) == 0U);
    CHECK((get(MAPR) & 2U) != 0U);
    CHECK((get(APB2) & UINT32_C(0x4005)) == UINT32_C(0x4005));
#endif
    CHECK((get(APB1) & UINT32_C(0x02000100)) == UINT32_C(0x02000100));
    CHECK((get(MCR) & UINT32_C(0x53)) == UINT32_C(0x51));
    CHECK(!can_bus_try_send(&frame8, 0U));
    put(MSR, 1U); CHECK(can_bus_poll(1U) == CAN_BUS_STARTING);
#ifdef BOARD_STM32F407
    CHECK(get(BTR) == UINT32_C(0x001C0014));
    CHECK(UINT32_C(42000000) / ((get(BTR) & 0x3FFU) + 1U) / 16U == 125000U);
#else
    CHECK(get(BTR) == UINT32_C(0x001C0003));
#endif
    CHECK((get(BTR) & UINT32_C(0xC0000000)) == 0U);
    CHECK(get(F0R2) == 6U);
    put(MSR, 0U); CHECK(can_bus_poll(2U) == CAN_BUS_READY);
}

static void init_deadline(void)
{
    ++tests; reset(UINT32_C(0xFFFFFFF0));
    CHECK(can_bus_poll(UINT32_C(0x53)) == CAN_BUS_STARTING);
    CHECK(can_bus_poll(UINT32_C(0x54)) == CAN_BUS_INIT_TIMEOUT);
    CHECK((get(MCR) & 1U) != 0U);
    put(MSR, 1U);
    CHECK(can_bus_poll(UINT32_C(0x55)) == CAN_BUS_INIT_TIMEOUT);
}

static void start_deadline(void)
{
    ++tests; reset(10U); put(MSR, 1U);
    CHECK(can_bus_poll(11U) == CAN_BUS_STARTING);
    CHECK(can_bus_poll(110U) == CAN_BUS_STARTING);
    CHECK(can_bus_poll(111U) == CAN_BUS_START_TIMEOUT);
    CHECK((get(MCR) & 1U) != 0U);
}

static void sleeping_not_ready(void)
{
    ++tests; reset(0U); put(MSR, 3U);
    CHECK(can_bus_poll(1U) == CAN_BUS_STARTING);
    CHECK(get(BTR) == 0U);
    put(MSR, 1U); CHECK(can_bus_poll(2U) == CAN_BUS_STARTING);
    put(MSR, 2U); CHECK(can_bus_poll(3U) == CAN_BUS_STARTING);
    CHECK(!can_bus_try_send(&frame8, 3U));
}

static void send_and_ack(void)
{
    ++tests; active(0U);
    CHECK(can_bus_try_send(&frame8, 3U));
    CHECK(get(TIR) == UINT32_C(0x64200001));
    CHECK(get(TDTR) == 8U);
    CHECK(get(TDLR) == UINT32_C(0x67452301));
    CHECK(get(TDHR) == UINT32_C(0xEFCDAB89));
    CHECK(can_bus_take_tx_result() == CAN_BUS_TX_NONE);
    CHECK(!can_bus_try_send(&frame8, 4U));
    put(TSR, EMPTY | 3U); CHECK(can_bus_poll(4U) == CAN_BUS_READY);
    CHECK(!can_bus_try_send(&frame8, 4U)); /* Previous result must be consumed. */
    CHECK(can_bus_take_tx_result() == CAN_BUS_TX_OK);
    CHECK(can_bus_take_tx_result() == CAN_BUS_TX_NONE);
    CHECK(can_bus_try_send(&frame8, 5U));
}

static void tx_failure(void)
{
    ++tests; active(0U); CHECK(can_bus_try_send(&frame8, 3U));
    put(TSR, EMPTY | 9U); put(ESR, UINT32_C(0x00000030));
    CHECK(can_bus_poll(4U) == CAN_BUS_READY);
    CHECK(can_bus_take_tx_result() == CAN_BUS_TX_ERROR);
    CHECK(can_bus_error_status() == UINT32_C(0x30));
    CHECK(can_bus_try_send(&frame8, 5U));
}

static void tx_timeout_and_late_abort(void)
{
    ++tests; active(UINT32_C(0xFFFFFFEC));
    CHECK(can_bus_try_send(&frame8, UINT32_C(0xFFFFFFF0)));
    CHECK(can_bus_poll(UINT32_C(0x53)) == CAN_BUS_READY);
    CHECK(can_bus_take_tx_result() == CAN_BUS_TX_NONE);
    CHECK(can_bus_poll(UINT32_C(0x54)) == CAN_BUS_READY);
    CHECK(can_bus_take_tx_result() == CAN_BUS_TX_TIMEOUT);
    CHECK(aborts == 1U);
    CHECK(!can_bus_try_send(&frame8, UINT32_C(0x55)));
    put(TSR, EMPTY | 1U); /* Late completion of the aborted frame. */
    CHECK(can_bus_try_send(&frame8, UINT32_C(0x56)));
    CHECK((get(TSR) & 1U) == 0U);
    CHECK(can_bus_poll(UINT32_C(0x57)) == CAN_BUS_READY);
    CHECK(can_bus_take_tx_result() == CAN_BUS_TX_NONE);
}

static void reject_invalid_and_busy(void)
{
    can_bus_frame_t bad;
    unsigned int before;
    ++tests; active(0U); before = writes;
    CHECK(!can_bus_try_send(NULL, 3U));
    bad = frame8; bad.id = 0x800U; CHECK(!can_bus_try_send(&bad, 3U));
    bad = frame8; bad.dlc = 9U; CHECK(!can_bus_try_send(&bad, 3U));
    put(TSR, 0U); CHECK(!can_bus_try_send(&frame8, 3U));
    CHECK(writes == before); CHECK(requests == 0U);
}

static void short_and_zero_payload(void)
{
    can_bus_frame_t short_frame = frame8;
    ++tests; active(0U); short_frame.id = 0x7FFU; short_frame.dlc = 1U;
    CHECK(can_bus_try_send(&short_frame, 3U));
    CHECK(get(TDLR) == 1U); CHECK(get(TDHR) == 0U); CHECK(get(TDTR) == 1U);
    put(TSR, EMPTY | 3U); (void)can_bus_poll(4U);
    CHECK(can_bus_take_tx_result() == CAN_BUS_TX_OK);
    short_frame.id = 0U; short_frame.dlc = 0U;
    CHECK(can_bus_try_send(&short_frame, 5U));
    CHECK(get(TIR) == 1U); CHECK(get(TDLR) == 0U); CHECK(get(TDHR) == 0U);
}

static void bus_off_recovery(void)
{
    ++tests; active(0U); put(ESR, 4U);
    CHECK(!can_bus_try_send(&frame8, 3U)); CHECK(requests == 0U);
    CHECK(can_bus_error_status() == 4U);
    put(ESR, 0U); CHECK(can_bus_try_send(&frame8, 4U));
}

static void receive_payloads(void)
{
    can_bus_frame_t rx;
    unsigned int n, i;
    ++tests; active(0U);
    for (n = 0U; n <= 8U; ++n) {
        memset(&rx, 0xFF, sizeof(rx));
        inject(UINT32_C(0x64200000), (uint8_t)n);
        CHECK(can_bus_try_receive(&rx)); CHECK(rx.id == 0x321U); CHECK(rx.dlc == n);
        for (i = 0U; i < 8U; ++i) CHECK(rx.data[i] == (i < n ? frame8.data[i] : 0U));
        CHECK(!can_bus_try_receive(&rx));
    }
    CHECK(releases == 9U);
}

static void reject_rx_formats(void)
{
    can_bus_frame_t rx;
    ++tests; active(0U); memset(&rx, 0x55, sizeof(rx));
    inject(UINT32_C(0x64200004), 8U); CHECK(!can_bus_try_receive(&rx));
    inject(UINT32_C(0x64200002), 8U); CHECK(!can_bus_try_receive(&rx));
    inject(UINT32_C(0x64200000), 9U); CHECK(!can_bus_try_receive(&rx));
    CHECK(releases == 3U); CHECK(rx.id == UINT16_C(0x5555));
    inject(UINT32_C(0x64200000), 8U); CHECK(!can_bus_try_receive(NULL));
    CHECK(releases == 3U); CHECK(can_bus_try_receive(&rx));
}

static void overrun_does_not_release(void)
{
    can_bus_frame_t rx;
    ++tests; active(0U); inject(UINT32_C(0x64200000), 8U); put(RF0R, 0x11U);
    CHECK(can_bus_take_overrun()); CHECK(!can_bus_take_overrun());
    CHECK(releases == 0U); CHECK((get(RF0R) & 3U) == 1U);
    CHECK(can_bus_try_receive(&rx)); CHECK(releases == 1U);
}

static void restart_clears_pending(void)
{
    ++tests; active(0U); CHECK(can_bus_try_send(&frame8, 3U));
    can_bus_start(4U); CHECK(can_bus_take_tx_result() == CAN_BUS_TX_NONE);
    CHECK(!can_bus_try_send(&frame8, 5U));
    put(MSR, 1U); CHECK(can_bus_poll(5U) == CAN_BUS_STARTING);
    put(MSR, 0U); CHECK(can_bus_poll(6U) == CAN_BUS_READY);
    CHECK(can_bus_try_send(&frame8, 7U));
}

int main(void)
{
    initialization(); init_deadline(); start_deadline(); sleeping_not_ready();
    send_and_ack(); tx_failure(); tx_timeout_and_late_abort();
    reject_invalid_and_busy(); short_and_zero_payload(); bus_off_recovery();
    receive_payloads(); reject_rx_formats(); overrun_does_not_release();
    restart_clears_pending();
    printf("CAN bus: %u tests, %u checks, %u failures\n", tests, checks, failures);
    return failures == 0U ? 0 : 1;
}
