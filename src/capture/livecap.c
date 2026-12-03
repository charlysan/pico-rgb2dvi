#include <assert.h>
#include "pico/stdlib.h"
#include "pico/sync.h"
#include "hardware/pio.h"
#include "hardware/dma.h"
#include "hardware/irq.h"
#include "board.h"
#include "system.h"
#include "livecap.h"
#include "livecap.pio.h"

static_assert(PIN_DATA_BASE == 0 && PIN_HSOUT == livecap_HS && PIN_DATACLK == livecap_CLK &&
              PIN_HSOUT == livepack_HS && PIN_DATACLK == livepack_CLK, "livecap.pio pins");

#define PINS      20
#define VS_BIT    (1u << PIN_VSOUT)
#define MAX_LINES 1024u     // more lines than this without vsync: wait for the next one
#define IRQ       DMA_IRQ_1 // DVI has DMA_IRQ_0 on core1

static PIO  pio = pio0;
static uint sm, offset, dma[2], mask;
static bool s_pack;
static uint32_t buf[2][LIVECAP_MAX];

static livecap_line_fn s_fn;
static uint s_x0, s_max, s_next, s_line, s_n, s_run, s_vsw;
static bool s_vs_prev;
static bool s_synced;
static volatile uint s_frames;
static volatile bool s_running, s_late, s_stalled;
static livecap_stats_t s_st;

#define RXSTALL (1u << (PIO_FDEBUG_RXSTALL_LSB + sm))

static void __not_in_flash_func(halt)(void)
{
    s_running = false;
    dma_hw->inte1 &= ~mask;
    pio_sm_set_enabled(pio, sm, false);
    for (uint i = 0; i < 2; i++) hw_clear_bits(&dma_hw->ch[dma[i]].al1_ctrl, DMA_CH0_CTRL_TRIG_EN_BITS);
    dma_hw->abort = mask;   // with EN clear, a finishing channel can't trigger its chain
    while (dma_hw->abort & mask) tight_loop_contents();
    dma_hw->ints1 = mask;
}

static void __not_in_flash_func(field_probe)(const uint32_t *s)
{
    bool any = false;
    if (!s_pack)
        for (uint k = 1; k < 5; k++) any |= !(s[(s_n - 1u) * k / 4u] & VS_BIT);
    const bool vs = !(s[0] & VS_BIT) || any, mid = any && (s[0] & VS_BIT);
    const uint i = s_st.nfield & 7u;
    if (vs && !s_vs_prev) {
        s_st.flen[i] = (uint16_t)s_run;
        s_st.vmid[i] = mid;
        s_run = s_vsw = 0;
    }
    if (vs) s_vsw++;
    else if (s_vs_prev) s_st.vsw[s_st.nfield++ & 7u] = (uint8_t)s_vsw;
    s_run++;
    s_vs_prev = vs;
}

static void __not_in_flash_func(line_done)(const uint32_t *s)
{
    field_probe(s);
    if (!(s[0] & VS_BIT)) {
        if (s_synced && s_line) {
            s_st.frames++;
            if (++s_frames == s_max) {
                halt();
                return;
            }
        }
        s_line = 0;
        s_synced = true;
    } else if (++s_line > MAX_LINES) {
        s_synced = false;
    } else if (s_synced) {
        s_fn(s_line, s + s_x0);
    }
}

// The finished channel is idle until the other one finishes (a line), so
// its buffer can be read after its write address is reset.
static void __not_in_flash_func(dma_irq)(void)
{
    const uint32_t t0 = cycles_now();
    if ((dma_hw->ints1 & mask) == mask) {
        s_late = true;
        s_st.late++;
    }
    if (pio->fdebug & RXSTALL) {
        pio->fdebug = RXSTALL;
        s_stalled = true;
        s_st.stalls++;
    }
    while (s_running && dma_hw->ints1 & (1u << dma[s_next])) {
        const uint i = s_next;
        dma_hw->ints1 = 1u << dma[i];
        dma_channel_set_write_addr(dma[i], buf[i], false);
        s_next ^= 1u;
        s_st.lines++;
        line_done(buf[i]);
    }
    const uint32_t c = cycles_now() - t0;
    if (c > s_st.cyc_max) s_st.cyc_max = c;
    s_st.cyc_sum += c;
}

static void sm_setup(void)
{
    pio_sm_config c = s_pack ? livepack_program_get_default_config(offset)
                             : livecap_program_get_default_config(offset);
    sm_config_set_in_pins(&c, PIN_DATA_BASE);
    sm_config_set_in_shift(&c, false, true, s_pack ? 32 : PINS);
    pio_sm_init(pio, sm, offset, &c);
}

void livecap_set_pack565(bool on)
{
    if (on == s_pack) return;
    livecap_stop();
    pio_remove_program(pio, s_pack ? &livepack_program : &livecap_program, offset);
    s_pack = on;
    offset = pio_add_program(pio, s_pack ? &livepack_program : &livecap_program);
    sm_setup();
}

bool livecap_pack565(void) { return s_pack; }

void livecap_init(void)
{
    for (uint p = PIN_DATA_BASE; p <= PIN_DATACLK; p++) {
        gpio_init(p);
        gpio_disable_pulls(p);
    }
    offset = pio_add_program(pio, &livecap_program);
    sm = pio_claim_unused_sm(pio, true);
    dma[0] = dma_claim_unused_channel(true);
    dma[1] = dma_claim_unused_channel(true);
    mask = 1u << dma[0] | 1u << dma[1];
    sm_setup();

    cycles_init();
    irq_set_exclusive_handler(IRQ, dma_irq);
    irq_set_priority(IRQ, PICO_HIGHEST_IRQ_PRIORITY);
    irq_set_enabled(IRQ, true);
}

bool livecap_start(uint x0, uint w, livecap_line_fn fn, uint frames)
{
    const uint n = x0 + w, words = s_pack ? 1u + n / 2u : n;
    if (!w || words > LIVECAP_MAX || (s_pack && (x0 | w) & 1u)) return false;
    livecap_stop();

    s_fn = fn, s_x0 = s_pack ? 1u + x0 / 2u : x0, s_max = frames, s_n = words;
    s_next = 0, s_line = 0, s_synced = false, s_frames = 0, s_late = false, s_stalled = false;

    pio_sm_clear_fifos(pio, sm);
    pio_sm_restart(pio, sm);
    pio_sm_exec(pio, sm, pio_encode_jmp(offset));
    pio->fdebug = RXSTALL;
    pio_sm_put(pio, sm, n - 1u);

    for (uint i = 0; i < 2; i++) {
        dma_channel_config d = dma_channel_get_default_config(dma[i]);
        channel_config_set_transfer_data_size(&d, DMA_SIZE_32);
        channel_config_set_read_increment(&d, false);
        channel_config_set_write_increment(&d, true);
        channel_config_set_dreq(&d, pio_get_dreq(pio, sm, false));
        channel_config_set_high_priority(&d, true);
        channel_config_set_chain_to(&d, dma[i ^ 1u]);
        dma_channel_configure(dma[i], &d, buf[i], &pio->rxf[sm], words, false);
    }
    dma_hw->ints1 = mask;
    dma_hw->inte1 |= mask;
    s_running = true;
    dma_channel_start(dma[0]);
    pio_sm_set_enabled(pio, sm, true);
    return true;
}

void livecap_stop(void)
{
    const uint32_t save = save_and_disable_interrupts();
    if (s_running) halt();
    restore_interrupts(save);
}

bool livecap_running(void) { return s_running; }
uint livecap_frames(void)  { return s_frames; }
bool livecap_overrun(void) { return s_late || s_stalled || pio->fdebug & RXSTALL; }

void livecap_stats(livecap_stats_t *st)
{
    const uint32_t save = save_and_disable_interrupts();
    *st = s_st;
    restore_interrupts(save);
}

void livecap_stats_reset(void)
{
    const uint32_t save = save_and_disable_interrupts();
    s_st = (livecap_stats_t){ 0 };
    restore_interrupts(save);
}
