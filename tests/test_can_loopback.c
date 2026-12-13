#include "can_loopback.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#define RCC_RESET UINT32_C(0x40021010)
#define RCC_ENABLE UINT32_C(0x4002101C)
#define MCR UINT32_C(0x40006400)
#define MSR UINT32_C(0x40006404)
#define TSR UINT32_C(0x40006408)
#define RF0R UINT32_C(0x4000640C)
#define IER UINT32_C(0x40006414)
#define BTR UINT32_C(0x4000641C)
#define TIR UINT32_C(0x40006580)
#define TDTR UINT32_C(0x40006584)
#define TDLR UINT32_C(0x40006588)
#define TDHR UINT32_C(0x4000658C)
#define RIR UINT32_C(0x400065B0)
#define RDTR UINT32_C(0x400065B4)
#define RDLR UINT32_C(0x400065B8)
#define RDHR UINT32_C(0x400065BC)
#define FMR UINT32_C(0x40006600)
#define FM1R UINT32_C(0x40006604)
#define FS1R UINT32_C(0x4000660C)
#define FFA1R UINT32_C(0x40006614)
#define FA1R UINT32_C(0x4000661C)
#define F0R1 UINT32_C(0x40006640)
#define F0R2 UINT32_C(0x40006644)
#define CLOCK_BIT UINT32_C(0x02000000)
#define MAILBOX_EMPTY UINT32_C(0x04000000)
#define EXPECTED_RIR UINT32_C(0x24600000)

typedef struct {
    uint32_t address;
    uint32_t value;
} mock_register_t;

static mock_register_t registers[32];
static size_t register_count;
static unsigned int writes;
static unsigned int reads;
static unsigned int transmit_requests;
static unsigned int abort_requests;
static unsigned int releases;
static unsigned int checks;
static unsigned int failures;
static unsigned int tests;
static unsigned int passed;

static void check(bool condition, const char *text, int line)
{
    ++checks;
    if (!condition) {
        ++failures;
        printf("  line %d: %s\n", line, text);
    }
}
#define CHECK(expression) check((expression), #expression, __LINE__)

static uint32_t get(uint32_t address)
{
    size_t index;
    for (index = 0U; index < register_count; ++index) {
        if (registers[index].address == address) {
            return registers[index].value;
        }
    }
    return 0U;
}

static void put(uint32_t address, uint32_t value)
{
    size_t index;
    for (index = 0U; index < register_count; ++index) {
        if (registers[index].address == address) {
            registers[index].value = value;
            return;
        }
    }
    CHECK(register_count < sizeof(registers) / sizeof(registers[0]));
    if (register_count < sizeof(registers) / sizeof(registers[0])) {
        registers[register_count].address = address;
        registers[register_count].value = value;
        ++register_count;
    }
}

uint32_t can_loopback_test_read(uint32_t address)
{
    ++reads;
    return get(address);
}

void can_loopback_test_write(uint32_t address, uint32_t value)
{
    size_t index;
    ++writes;
    /* Reject writes outside CAN1 and its two RCC control registers. */
    CHECK(address == RCC_RESET || address == RCC_ENABLE ||
          (address >= MCR && address <= F0R2 && (address & 3U) == 0U));
    if (address == RCC_RESET && (value & CLOCK_BIT) != 0U) {
        for (index = 0U; index < register_count; ++index) {
            if (registers[index].address >= MCR && registers[index].address <= F0R2) {
                registers[index].value = 0U;
            }
        }
        put(MCR, UINT32_C(0x00010002));
        put(MSR, UINT32_C(2));
        put(TSR, UINT32_C(0x1C000000));
    }
    if (address == BTR) {
        CHECK((get(MSR) & 1U) != 0U); /* Timing is writable only in init mode. */
    }
    if (address == TIR && (value & 1U) != 0U) {
        ++transmit_requests;
        CHECK((get(MSR) & 3U) == 0U);
        CHECK((get(TSR) & MAILBOX_EMPTY) != 0U);
        CHECK(get(TDTR) == 8U);
        CHECK(get(TDLR) == UINT32_C(0x44332211));
        CHECK(get(TDHR) == UINT32_C(0x88776655));
        put(TSR, get(TSR) & ~MAILBOX_EMPTY);
    }
    if (address == TSR) {
        if ((value & 1U) != 0U) {
            put(TSR, get(TSR) & ~UINT32_C(0xF)); /* RQCP0 clears its status bits. */
        }
        if ((value & UINT32_C(0x80)) != 0U) {
            ++abort_requests;
            put(TSR, get(TSR) | MAILBOX_EMPTY);
        }
        return;
    }
    if (address == RF0R && (value & UINT32_C(0x20)) != 0U) {
        ++releases;
        if ((get(RF0R) & 3U) != 0U) {
            put(RF0R, get(RF0R) - 1U);
        }
        return;
    }
    put(address, value);
}

static void fixture(uint32_t now_ms)
{
    memset(registers, 0, sizeof(registers));
    register_count = 0U;
    writes = reads = transmit_requests = abort_requests = releases = 0U;
    put(RCC_ENABLE, UINT32_C(4));
    put(RCC_RESET, UINT32_C(2));
    can_loopback_start(now_ms);
}

static void enter_tx(void)
{
    fixture(0U);
    put(MSR, 1U);
    CHECK(can_loopback_poll(1U) == CAN_LOOPBACK_BUSY);
    put(MSR, 0U);
    CHECK(can_loopback_poll(2U) == CAN_LOOPBACK_BUSY);
    CHECK(transmit_requests == 1U);
}

static void enter_rx(void)
{
    enter_tx();
    put(TSR, MAILBOX_EMPTY | 3U);
    CHECK(can_loopback_poll(3U) == CAN_LOOPBACK_BUSY);
    CHECK((get(TSR) & 3U) == 0U);
}

static void supply_frame(uint32_t identifier, uint32_t length,
                          uint32_t low, uint32_t high)
{
    put(RIR, identifier);
    put(RDTR, length);
    put(RDLR, low);
    put(RDHR, high);
    put(RF0R, 1U);
}

static void idle_does_not_access_hardware(void)
{
    CHECK(can_loopback_poll(1000U) == CAN_LOOPBACK_IDLE);
    CHECK(reads == 0U && writes == 0U);
}

static void startup_preserves_other_rcc_bits_and_disables_sleep(void)
{
    fixture(0U);
    CHECK(get(RCC_ENABLE) == (CLOCK_BIT | 4U));
    CHECK(get(RCC_RESET) == 2U);
    CHECK(get(MCR) == UINT32_C(0x10011));
    CHECK(get(IER) == 0U);
    CHECK(transmit_requests == 0U);
}

static void handshakes_configure_timing_filters_before_transmission(void)
{
    unsigned int unchanged;
    fixture(0U);
    unchanged = writes;
    CHECK(can_loopback_poll(1U) == CAN_LOOPBACK_BUSY);
    CHECK(writes == unchanged);
    put(MSR, 3U); /* INAK alone is insufficient while sleep acknowledgement remains. */
    CHECK(can_loopback_poll(2U) == CAN_LOOPBACK_BUSY);
    CHECK(get(BTR) == 0U);
    put(MSR, 1U);
    CHECK(can_loopback_poll(3U) == CAN_LOOPBACK_BUSY);
    CHECK(get(BTR) == UINT32_C(0xC03A0003));
    CHECK((get(FMR) & 1U) == 0U);
    CHECK(get(FM1R) == 0U && get(FS1R) == 1U);
    CHECK(get(FFA1R) == 0U && get(FA1R) == 1U);
    CHECK(get(F0R1) == 0U && get(F0R2) == 0U);
    CHECK((get(MCR) & 1U) == 0U);
    CHECK(can_loopback_poll(4U) == CAN_LOOPBACK_BUSY);
    CHECK(transmit_requests == 0U);
    put(MSR, 0U);
    CHECK(can_loopback_poll(5U) == CAN_LOOPBACK_BUSY);
    CHECK(get(TIR) == (EXPECTED_RIR | 1U));
    CHECK(transmit_requests == 1U);
}

static void init_timeout_is_bounded_and_latched(void)
{
    unsigned int unchanged;
    fixture(0U);
    CHECK(can_loopback_poll(99U) == CAN_LOOPBACK_BUSY);
    CHECK(can_loopback_poll(100U) == CAN_LOOPBACK_INIT_TIMEOUT);
    CHECK((get(MCR) & 1U) != 0U);
    unchanged = writes;
    CHECK(can_loopback_poll(200U) == CAN_LOOPBACK_INIT_TIMEOUT);
    CHECK(writes == unchanged);
}

static void active_acknowledgement_times_out(void)
{
    fixture(0U);
    put(MSR, 1U);
    CHECK(can_loopback_poll(1U) == CAN_LOOPBACK_BUSY);
    CHECK(can_loopback_poll(100U) == CAN_LOOPBACK_BUSY);
    CHECK(can_loopback_poll(101U) == CAN_LOOPBACK_START_TIMEOUT);
    CHECK(transmit_requests == 0U);
}

static void busy_mailbox_times_out_without_overwriting_it(void)
{
    fixture(0U);
    put(MSR, 1U);
    CHECK(can_loopback_poll(1U) == CAN_LOOPBACK_BUSY);
    put(MSR, 0U);
    put(TSR, 0U);
    CHECK(can_loopback_poll(2U) == CAN_LOOPBACK_BUSY);
    CHECK(can_loopback_poll(101U) == CAN_LOOPBACK_START_TIMEOUT);
    CHECK(transmit_requests == 0U);
}

static void tx_timeout_aborts_pending_mailbox(void)
{
    enter_tx();
    CHECK(can_loopback_poll(101U) == CAN_LOOPBACK_BUSY);
    CHECK(can_loopback_poll(102U) == CAN_LOOPBACK_TX_TIMEOUT);
    CHECK(abort_requests == 1U);
}

static void completed_failed_transmission_is_not_a_pass(void)
{
    enter_tx();
    put(TSR, MAILBOX_EMPTY | UINT32_C(9)); /* RQCP0 + TERR0, no TXOK0. */
    CHECK(can_loopback_poll(3U) == CAN_LOOPBACK_TX_ERROR);
    CHECK(abort_requests == 1U);
}

static void txok_without_completion_cannot_report_success(void)
{
    enter_tx();
    put(TSR, 2U);
    CHECK(can_loopback_poll(3U) == CAN_LOOPBACK_BUSY);
    CHECK(can_loopback_poll(102U) == CAN_LOOPBACK_TX_TIMEOUT);
}

static void successful_tx_still_requires_a_received_frame(void)
{
    enter_rx();
    CHECK(can_loopback_poll(102U) == CAN_LOOPBACK_BUSY);
    CHECK(can_loopback_poll(103U) == CAN_LOOPBACK_RX_TIMEOUT);
    CHECK(releases == 0U);
}

static void matching_frame_passes_releases_fifo_and_stays_latched(void)
{
    unsigned int unchanged;
    enter_rx();
    supply_frame(EXPECTED_RIR, 8U, UINT32_C(0x44332211), UINT32_C(0x88776655));
    CHECK(can_loopback_poll(4U) == CAN_LOOPBACK_PASS);
    CHECK(releases == 1U && get(RF0R) == 0U);
    CHECK((get(MCR) & 1U) != 0U);
    unchanged = writes;
    CHECK(can_loopback_poll(500U) == CAN_LOOPBACK_PASS);
    CHECK(transmit_requests == 1U && writes == unchanged);
}

static void mismatch(uint32_t identifier, uint32_t length, uint32_t low, uint32_t high)
{
    enter_rx();
    supply_frame(identifier, length, low, high);
    CHECK(can_loopback_poll(4U) == CAN_LOOPBACK_MISMATCH);
    CHECK(releases == 1U && get(RF0R) == 0U);
}

static void wrong_id_is_rejected(void)
{ mismatch(EXPECTED_RIR ^ UINT32_C(0x200000), 8U, UINT32_C(0x44332211), UINT32_C(0x88776655)); }
static void remote_frame_is_rejected(void)
{ mismatch(EXPECTED_RIR | 2U, 8U, UINT32_C(0x44332211), UINT32_C(0x88776655)); }
static void extended_frame_is_rejected(void)
{ mismatch(EXPECTED_RIR | 4U, 8U, UINT32_C(0x44332211), UINT32_C(0x88776655)); }
static void wrong_length_is_rejected(void)
{ mismatch(EXPECTED_RIR, 7U, UINT32_C(0x44332211), UINT32_C(0x88776655)); }
static void wrong_low_data_is_rejected(void)
{ mismatch(EXPECTED_RIR, 8U, UINT32_C(0x44332210), UINT32_C(0x88776655)); }
static void wrong_high_data_is_rejected(void)
{ mismatch(EXPECTED_RIR, 8U, UINT32_C(0x44332211), UINT32_C(0x89776655)); }

static void timeout_survives_millisecond_rollover(void)
{
    fixture(UINT32_MAX - 49U);
    CHECK(can_loopback_poll(49U) == CAN_LOOPBACK_BUSY);
    CHECK(can_loopback_poll(50U) == CAN_LOOPBACK_INIT_TIMEOUT);
}

static void explicit_restart_can_recover_after_a_failure(void)
{
    fixture(0U);
    CHECK(can_loopback_poll(100U) == CAN_LOOPBACK_INIT_TIMEOUT);
    matching_frame_passes_releases_fifo_and_stays_latched();
}

static void run_test(const char *name, void (*test)(void))
{
    unsigned int before = failures;
    ++tests;
    test();
    if (failures == before) { ++passed; printf("[PASS] %s\n", name); }
    else { printf("[FAIL] %s\n", name); }
}
#define RUN(test) run_test(#test, test)

int main(void)
{
    RUN(idle_does_not_access_hardware);
    RUN(startup_preserves_other_rcc_bits_and_disables_sleep);
    RUN(handshakes_configure_timing_filters_before_transmission);
    RUN(init_timeout_is_bounded_and_latched);
    RUN(active_acknowledgement_times_out);
    RUN(busy_mailbox_times_out_without_overwriting_it);
    RUN(tx_timeout_aborts_pending_mailbox);
    RUN(completed_failed_transmission_is_not_a_pass);
    RUN(txok_without_completion_cannot_report_success);
    RUN(successful_tx_still_requires_a_received_frame);
    RUN(matching_frame_passes_releases_fifo_and_stays_latched);
    RUN(wrong_id_is_rejected);
    RUN(remote_frame_is_rejected);
    RUN(extended_frame_is_rejected);
    RUN(wrong_length_is_rejected);
    RUN(wrong_low_data_is_rejected);
    RUN(wrong_high_data_is_rejected);
    RUN(timeout_survives_millisecond_rollover);
    RUN(explicit_restart_can_recover_after_a_failure);
    printf("RESULT: %u/%u tests passed, %u checks, %u failed\n", passed, tests, checks, failures);
    return failures == 0U ? 0 : 1;
}
