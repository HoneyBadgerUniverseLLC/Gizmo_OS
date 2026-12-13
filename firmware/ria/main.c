/* GizmoOS RIA firmware: independent 65C02 boot and console.
 *
 * Boot sequence (model: tests/busmodel/verified_boot_test.py):
 * hold reset, pace PHI2 through the copy loop, read SRAM back via the
 * CPU and boot mailbox, then install vectors and release the kernel.
 * Physical GPIO timing and electrical behavior remain unqualified.
 */
#include "ria_core.h"
#include "ria_console.h"
#include "memload.h"
#include "action.h"
#include "bus.h"
#include "ipc.h"
#ifdef GIZMO_COPROC
#include "coproc.h"
static uint16_t coproc_id;
static uint8_t coproc_submit(uint8_t *ram);
#ifdef GIZMO_COPROC_RETURN
static cp_client_t cp_client;
static ipc_decoder_t cp_rx;
static void coproc_poll(void);
static uint8_t coproc_fetch(uint8_t *ram);
#endif
#endif
#include <hardware/uart.h>

#include <pico/stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <pico/stdio.h>
#ifdef GIZMO_KEYBOARD_HOST
#include "keyboard_host.h"
#endif
#include "storage_service.h"
#ifdef GIZMO_RIA_AUDIO
#include "audio_hw.h"
#endif
#ifdef GIZMO_NET_CLIENT
#include "net_client.h"
#include "net_client_protocol.h"
#endif
#ifdef GIZMO_STORAGE_HOST
#include "storage_host.h"
#endif
#ifdef GIZMO_NET_MGMT
#include "mgmt_link.h"
#include "mgmt_stage.h"
static mgmt_stage_t management;
#ifdef GIZMO_UPDATE_BOOTSEL
#include "update_bootsel.h"
#include <pico/bootrom.h>
static update_bootsel_t update_request;
#endif
#endif
#ifdef GIZMO_NET_DIAG
#include "net_link.h"
#endif
#include <string.h>
#ifndef GIZMO_KEYBOARD_HOST
#include <pico/stdio_usb.h>
#endif

extern const unsigned char gizmo_kernel_image[];
extern const size_t gizmo_kernel_image_len;

#define SRAM_IMAGE_BASE 0x0200
#define SRAM_IMAGE_LEN 0xFD00 /* $0200..$FEFF inclusive */
#define KERNEL_IMAGE_LEN (0x10000u - SRAM_IMAGE_BASE)
#define VECTOR_OFFSET (0xFFFAu - SRAM_IMAGE_BASE)
#define BOOT_TIMEOUT_US 60000000u

static ria_core_t core;
static uint8_t xram[0x10000];
static action_load_t load;
static bool loading;
static bool verifying;
static bool boot_fault;
static action_verify_t verification;
static uint8_t verify_loop[ACTION_VERIFY_LEN];
static volatile uint32_t read_count;
static volatile uint32_t write_count;

#ifdef GIZMO_STORAGE_HOST
static storage_service_t storage;
static uint32_t storage_media_sectors(void *ctx) {
    (void)ctx;
    return storage_host_sectors();
}
static uint32_t storage_media_generation(void *ctx) {
    (void)ctx;
    return storage_host_generation();
}
static bool storage_media_read(void *ctx, uint32_t generation,
                               uint32_t lba, uint8_t *out) {
    (void)ctx;
    return storage_host_read_generation(NULL, generation, lba, out);
}
#ifdef GIZMO_STORAGE_WRITE
static bool storage_media_write(void *ctx, uint32_t generation,
                                uint32_t lba, const uint8_t *in) {
    (void)ctx;
    return storage_host_write(NULL, generation, lba, in);
}
#endif
#endif

/* Run one queued storage command outside every bus phase. The 65C02 polls
 * the control register, so a slow transfer never extends a bus cycle. */
static void storage_poll(void)
{
    if (!core.svc_pending)
        return;
    uint8_t command = core.svc_command;
#ifdef GIZMO_NET_MGMT
    if(command==MGMT_READ || command==MGMT_READY) core.svc_status=mgmt_stage_service(&management,xram,command);
    else
#endif
#ifdef GIZMO_RIA_AUDIO
    if(command>=AUDIO_CAPS_CMD&&command<=AUDIO_STATUS_CMD) core.svc_status=audio_hw_service(xram,command);
    else
#endif
#ifdef GIZMO_NET_CLIENT
#ifdef GIZMO_NET_PERSIST
    if(command>=NC_STATUS && command<=NC_USE_SAVED) core.svc_status=net_client_service(xram,command);
#else
    if(command>=NC_STATUS && command<=NC_TLS_CONNECT) core.svc_status=net_client_service(xram,command);
#endif
    else
#endif
#ifdef GIZMO_COPROC
    if(command==CP_SUBMIT) core.svc_status=coproc_submit(xram);
#ifdef GIZMO_COPROC_RETURN
    else if(command==CP_FETCH) core.svc_status=coproc_fetch(xram);
#endif
    else
#endif
#ifdef GIZMO_STORAGE_HOST
    core.svc_status = storage_service_execute(&storage, command);
#else
    (void)command;
    xram[STORAGE_RESP_ADDR] = 0; /* no stale payload when unsupported */
    core.svc_status = STORAGE_UNSUPPORTED;
#endif
    core.svc_pending = false;
}

/* Retain a bounded CPU-output prefix even when USB is not attached. */
static uint8_t cpu_prefix[64];
static unsigned cpu_prefix_len;
static const char *boot_stage = "initializing";
static const char *boot_error;
static bool usb_was_connected;
static bool report_pending = true;
static uint32_t last_report;

static void report_status(void)
{
#ifdef GIZMO_KEYBOARD_HOST
    return; /* Physical USB port belongs to the host controller. */
#else
    bool connected = stdio_usb_connected();
    if (!connected)
    {
        usb_was_connected = false;
        return;
    }
    uint32_t now = time_us_32();
    bool active = loading || verifying;
    if (!usb_was_connected || report_pending ||
        (active && now - last_report >= 2000000u))
    {
        printf("[RIA] stage=%s loaded=%u verified=%u reads=%u writes=%u reset=%s\r\n",
               boot_stage, (unsigned)load.pos, (unsigned)verification.pos,
               (unsigned)read_count, (unsigned)write_count,
               ria_bus_reset_held() ? "held" : "released");
        if (boot_error)
            printf("[RIA] BOOT FAILED: %s\r\n", boot_error);
        if (cpu_prefix_len)
        {
            printf("[RIA] CPU TX prefix (hex):");
            for (unsigned i = 0; i < cpu_prefix_len; ++i)
                printf(" %02x", (unsigned)cpu_prefix[i]);
            printf("\r\n");
        }
        report_pending = false;
        last_report = now;
    }
    usb_was_connected = true;
#endif
}

static void boot_notice(ipc_boot_stage_t stage)
{
    ipc_frame_t frame; uint8_t wire[IPC_MAX_PAYLOAD+5];
    if(!ipc_boot_frame(&frame,stage))return;
    size_t n=ipc_encode(&frame,wire,sizeof wire);
    unsigned count=stage==IPC_BOOT_START?IPC_BOOT_START_REPEATS:1u;
    if(n)while(count--)uart_write_blocking(uart1,wire,n);
}

static void set_stage(const char *stage,ipc_boot_stage_t notice)
{
    boot_stage = stage;
    boot_notice(notice);
    report_pending = true;
    report_status();
}

static uint8_t loop[MEMLOAD_LEN];
static uint8_t loop_byte_off;
static uint8_t loop_addr_off;

/* Console USB CDC callbacks. */
static void console_tx(void *ctx, uint8_t byte)
{
    (void)ctx;
    #ifdef GIZMO_NET_MGMT
    mgmt_stage_output(&management,byte);
    #endif
    if (cpu_prefix_len < sizeof cpu_prefix)
        cpu_prefix[cpu_prefix_len++] = byte;
#ifndef GIZMO_KEYBOARD_HOST
    putchar_raw((int)byte);
#endif
    /* Independent display link, transmit only. The CPU is between paced
     * cycles here; UART service cannot shorten a bus phase. */
    ipc_frame_t frame = { .version=IPC_PROTOCOL_VERSION, .type=IPC_CONSOLE, .len=1, .payload={byte} };
    uint8_t wire[IPC_MAX_PAYLOAD+5];
    size_t n=ipc_encode(&frame,wire,sizeof wire);
    if(n) uart_write_blocking(uart1,wire,n);
#ifdef GIZMO_COPROC_RETURN
    /* Drain reverse traffic between short console frames, including while
     * the console FIFO is being drained. Long USB stalls may still cause
     * a timeout; never silently treat an incomplete reply as a result. */
    coproc_poll();
#endif
}

#ifdef GIZMO_COPROC
/* Forward-only submission. Status OK means sent, not completed. */
static uint8_t coproc_submit(uint8_t *ram) {
    const uint8_t *p=ram+STORAGE_REQ_ADDR;
    ram[STORAGE_RESP_ADDR]=0;
    if(p[1]>CP_ARGS_MAX) return STORAGE_BAD_REQUEST;
#ifdef GIZMO_COPROC_RETURN
    if(cp_client.state!=CP_IDLE) return CP_OCCUPIED;
#endif
    cp_job_t j={.id=++coproc_id,.op=p[0],.len=p[1]};
    for(unsigned i=0;i<j.len;i++) j.args[i]=p[2+i];
    ipc_frame_t f; if(!cp_encode(&j,&f)) return STORAGE_BAD_REQUEST;
    uint8_t wire[IPC_MAX_PAYLOAD+5]; size_t n=ipc_encode(&f,wire,sizeof wire);
    if(!n) return STORAGE_IO;
#ifdef GIZMO_COPROC_RETURN
    if(!cp_client_begin(&cp_client,&j,to_ms_since_boot(get_absolute_time()))) return CP_OCCUPIED;
#endif
    uart_write_blocking(uart1,wire,n);
    ram[STORAGE_RESP_ADDR]=2;
    ram[STORAGE_RESP_ADDR+1]=(uint8_t)j.id;
    ram[STORAGE_RESP_ADDR+2]=(uint8_t)(j.id>>8);
    return STORAGE_OK;
}
#ifdef GIZMO_COPROC_RETURN
static void coproc_poll(void) {
    uint32_t now=to_ms_since_boot(get_absolute_time());
    cp_client_expire(&cp_client,now);
    for(unsigned i=0;i<64 && uart_is_readable(uart1);i++) {
        ipc_frame_t f;
        if(ipc_decoder_feed(&cp_rx,(uint8_t)uart_getc(uart1),&f))
            cp_client_receive(&cp_client,&f,now);
    }
}
static uint8_t coproc_fetch(uint8_t *ram) {
    coproc_poll();
    return cp_client_fetch(&cp_client,to_ms_since_boot(get_absolute_time()),ram+STORAGE_RESP_ADDR);
}
#endif
#endif

static bool console_rx(void *ctx, uint8_t *byte)
{
    (void)ctx;
#ifdef GIZMO_KEYBOARD_HOST
#ifdef GIZMO_NET_MGMT
    if(keyboard_host_pop(byte)){
#ifdef GIZMO_UPDATE_BOOTSEL
        update_cancel(&update_request);
#endif
        /* Local keyboard wins. Discard only still-buffered remote bytes
         * when a remote operation owned the receive path. */
        if(management.running){core.rx_count=0;core.rx_head=0;}
        mgmt_stage_local_input(&management);return true;
    }
    return mgmt_stage_input(&management,byte);
#else
    return keyboard_host_pop(byte);
#endif
#else
    int c = getchar_timeout_us(0);
    if (c == PICO_ERROR_TIMEOUT)
        return false;
    *byte = (uint8_t)c;
    return true;
#endif
}

#ifdef GIZMO_NET_DIAG
/* Read-only diagnostics for the direct-connection link. The list is fixed:
 * nothing here can write storage, flash, reset or run a command. */
static bool diag_command(void *ctx, const char *name, char *out, size_t cap,
                         size_t *len)
{
    (void)ctx;
    int written = -1;
    if (!strcmp(name, "version"))
        written = snprintf(out, cap, "GizmoOS 0.1.0-dev / ABI 1.0 / diag v1");
    else if (!strcmp(name, "help"))
        written = snprintf(out, cap, "version status mount");
    else if (!strcmp(name, "status"))
    {
        uint32_t up = to_ms_since_boot(get_absolute_time()) / 1000u;
        written = snprintf(out, cap, "uptime %u s, %s",
                           (unsigned)up, net_link_status());
    }
    else if (!strcmp(name, "mount"))
    {
#ifdef GIZMO_STORAGE_HOST
        uint32_t sectors = storage_host_sectors();
        if (sectors)
            written = snprintf(out, cap,
                "GizmoOS storage v1.0: %u sectors, read-only",
                (unsigned)sectors);
        else
            written = snprintf(out, cap, "GizmoOS storage v1.0: no USB media");
#else
        written = snprintf(out, cap, "GizmoOS storage v1.0: not built");
#endif
    }
    if (written < 0)
        return false;
    if ((size_t)written >= cap)
        written = (int)cap;
    *len = (size_t)written;
    return true;
}
#endif

/* Serve one register read from the 65C02. */
static uint8_t serve_reg(void *ctx, uint8_t reg)
{
    (void)ctx;
    read_count++;
    uint8_t value = ria_core_reg_serve(&core, reg);
    ria_core_reg_effect(&core, reg);

    /* The final operand fetch precedes the final STA. Wait until the
     * following branch opcode fetch before handing off to the kernel. */
    if (loading)
    {
        action_event_t event = action_load_read(&load, reg, loop,
                                               loop_byte_off, loop_addr_off);
        if (event == ACTION_COMPLETE)
            loading = false;
        else if (event == ACTION_PATCHED)
            for (uint8_t i = 0; i < MEMLOAD_LEN; i++)
                core.regs[0x10 + i] = loop[i];
    }
    return value;
}

static void handle_write(void *ctx, uint8_t reg, uint8_t data)
{
    (void)ctx;
    write_count++;
    if (verifying)
    {
        if (reg != ACTION_VERIFY_MAILBOX)
        {
            boot_fault = true;
            return;
        }
        action_verify_result_t result = action_verify_byte(&verification, data, verify_loop);
        if (result == VERIFY_MISMATCH)
            boot_fault = true;
        else if (result == VERIFY_COMPLETE)
            verifying = false;
        else
        {
            core.regs[0x11] = verify_loop[1];
            core.regs[0x12] = verify_loop[2];
        }
    }
    else if (loading || core.action_active)
        boot_fault = true; /* Loader must not write its own register window. */
    else
        ria_core_reg_write(&core, reg, data);
}

static void bus_step(void)
{
#ifdef GIZMO_PIO_BURST
    ria_bus_pio_burst(1, serve_reg, handle_write, NULL);
#else
    ria_bus_paced_step(serve_reg, handle_write, NULL);
#endif
}

static void hold_reset(void)
{
    ria_bus_assert_reset();
    core.reset_held = true;
}

static void reset_cycles(void)
{
    for (unsigned i = 0; i < 16; ++i)
        bus_step();
}

static void boot_failed(const char *reason)
{
    hold_reset();
    boot_error = reason;
    set_stage("failed",IPC_BOOT_FAILED);
#ifdef GIZMO_KEYBOARD_HOST
    const char *prefix="\r\n[BOOT FAILED] ";
    while(*prefix) console_tx(NULL,(uint8_t)*prefix++);
    while(*reason) console_tx(NULL,(uint8_t)*reason++);
    console_tx(NULL,'\r'); console_tx(NULL,'\n');
#endif
    for (;;) { report_status(); sleep_ms(100); }
}

static void run_boot_phase(bool *active)
{
    uint32_t start = time_us_32();
    while (*active && !boot_fault)
    {
        bus_step();
        report_status();
        if (time_us_32() - start > BOOT_TIMEOUT_US)
            boot_failed("transfer timed out");
    }
    if (boot_fault)
        boot_failed("unexpected boot write or SRAM readback mismatch");
}

static void program_loop(void)
{
    memload_encode(loop, &loop_byte_off, &loop_addr_off);
    if (!action_load_patch(&load, loop, loop_byte_off, loop_addr_off))
        for (;;) sleep_ms(100);
    for (uint8_t i = 0; i < MEMLOAD_LEN; i++)
        core.regs[0x10 + i] = loop[i];
    core.action_active = true;
    ria_core_set_reset_vector(&core, MEMLOAD_BASE);
}

#ifdef GIZMO_NET_MGMT
static bool management_command(void *ctx,const char *name,char *out,size_t cap,size_t *len) {
    (void)ctx;
    int written=-1;
#ifdef GIZMO_UPDATE_BOOTSEL
    uint32_t now=(uint32_t)to_ms_since_boot(get_absolute_time());
    update_expire(&update_request,now);
    bool safe=management.ready&&!management.running&&!core.rx_count;
    if(!strcmp(name,"version"))written=snprintf(out,cap,"GizmoOS link3 / native ABI 1.0");
    else if(!strcmp(name,"update-status"))written=snprintf(out,cap,"ria %s",update_request.state==UPDATE_PENDING?"pending":update_request.state==UPDATE_ARMED?"armed":"idle");
    else if(!strcmp(name,"update-arm")) {
        if(!update_arm(&update_request,now,safe))return false;
        written=snprintf(out,cap,"ria armed 30s");
    } else if(!strcmp(name,"update-confirm")) {
        if(!update_confirm(&update_request,now,safe))return false;
        written=snprintf(out,cap,"ria bootsel in 15s");
    } else if(!strcmp(name,"update-cancel")) {
        update_cancel(&update_request);written=snprintf(out,cap,"cancelled");
    }
#else
    if(!strcmp(name,"version"))written=snprintf(out,cap,"GizmoOS link2 / native ABI 1.0");
#endif
    else if(!strcmp(name,"help"))written=snprintf(out,cap,"version status mount begin put seal launch result out stage shell key");
    else if(!strcmp(name,"status"))written=snprintf(out,cap,"uptime %lu s, shell %s",
        (unsigned long)(to_ms_since_boot(get_absolute_time())/1000u),management.ready?"ready":"busy");
    else if(!strcmp(name,"mount"))written=snprintf(out,cap,"storage %lu sectors, read-only",(unsigned long)storage_host_sectors());
    else {
        if(!strncmp(name,"key:",4)&&core.rx_count)return false;
#ifdef GIZMO_UPDATE_BOOTSEL
        if(update_request.state==UPDATE_PENDING)return false;
#endif
        return mgmt_stage_command(&management,name,out,cap,len);
    }
    if(written<0||(size_t)written>=cap)return false;
    *len=(size_t)written;return true;
}
#endif
static bool reboot_requested;

/* Ctrl+Alt+Del on the USB host keyboard. The diagnostic link and the
 * console have no reboot command; this is the only trigger today. */
static bool take_reboot_request(void)
{
    bool requested = reboot_requested;
    reboot_requested = false;
#ifdef GIZMO_KEYBOARD_HOST
    requested |= keyboard_host_take_reboot();
#endif
    return requested;
}

int main(void)
{
    ria_bus_safe_start(); /* Hold reset before USB setup. */
#ifndef GIZMO_KEYBOARD_HOST
    stdio_init_all();
#endif
    uart_init(uart1,115200);
    gpio_set_function(4,GPIO_FUNC_UART);
#ifdef GIZMO_COPROC_RETURN
    /* Reference manifold uses separate TX4/RX5 on both boards. Never
     * reverse the existing console TX or VGA RX pin. */
    gpio_set_function(5,GPIO_FUNC_UART);
    gpio_pull_up(5);
    ipc_decoder_init(&cp_rx);
#endif
    bool first_boot = true;
#ifdef GIZMO_NET_MGMT
    mgmt_link_init(management_command,NULL);
#endif
reboot_kernel:
    /* A reboot repeats every step below from a clean, reset-held state.
     * Requests are only honoured between service calls, so no storage or
     * flash transfer can be interrupted. */
    if (!first_boot)
    {
#ifdef GIZMO_UPDATE_BOOTSEL
        update_cancel(&update_request);
#endif
        memset(xram, 0, sizeof xram);
#ifdef GIZMO_NET_MGMT
        mgmt_link_poll(false);
        memset(&management,0,sizeof management);
#endif
#ifdef GIZMO_COPROC_RETURN
        memset(&cp_client, 0, sizeof cp_client);
        ipc_decoder_init(&cp_rx);
#endif
    }
    /* USB need not be present to boot; state is replayed when it connects. */
    boot_notice(IPC_BOOT_START);
    sleep_ms(first_boot ? 2000 : 200);
    first_boot = false;
    set_stage("initializing",IPC_BOOT_START);
    if (gizmo_kernel_image_len != KERNEL_IMAGE_LEN ||
        gizmo_kernel_image[VECTOR_OFFSET + 2] != (SRAM_IMAGE_BASE & 0xFF) ||
        gizmo_kernel_image[VECTOR_OFFSET + 3] != (SRAM_IMAGE_BASE >> 8))
    {
        boot_failed("invalid embedded kernel image or reset vector");
    }
    ria_core_init(&core, xram);
#ifdef GIZMO_STORAGE_HOST
    static const storage_media_t storage_media = {
        .sectors = storage_media_sectors,
        .generation = storage_media_generation,
        .read = storage_media_read,
#ifdef GIZMO_STORAGE_WRITE
        .write = storage_media_write,
#endif
        .ctx = NULL
    };
    storage_service_init(&storage, xram, &storage_media);
#endif
    ria_console_t console;
    ria_console_init(&console, console_tx, console_rx, NULL);

    /* Diagnostic bus mode: each PHI2 cycle waits for software service.
     * This avoids a free-running clock outrunning USB or register handling.
     * Hardware timing and bus ownership still require physical qualification. */
#ifdef GIZMO_PIO_BURST
    ria_bus_pio_init();
#else
    ria_bus_paced_init();
#endif
    ria_core_bus_ready(&core);
    core.phi2_khz = 0; /* Variable diagnostic clock, not a fixed frequency. */

    action_load_init(&load, gizmo_kernel_image, SRAM_IMAGE_LEN, SRAM_IMAGE_BASE);
    program_loop();
    set_stage("loading",IPC_BOOT_LOAD);
    reset_cycles();
    loading = true;
    core.reset_held = false;
    ria_bus_release_reset();
    run_boot_phase(&loading);

    /* Read every SRAM byte back via the physical CPU before kernel entry. */
    hold_reset();
    action_verify_init(&verification, gizmo_kernel_image, SRAM_IMAGE_LEN,
                       SRAM_IMAGE_BASE, verify_loop);
    for (uint8_t i = 0; i < ACTION_VERIFY_LEN; ++i)
        core.regs[0x10 + i] = verify_loop[i];
    ria_core_set_reset_vector(&core, MEMLOAD_BASE);
    set_stage("verifying",IPC_BOOT_VERIFY);
    reset_cycles();
    verifying = true;
    core.reset_held = false;
    ria_bus_release_reset();
    run_boot_phase(&verifying);

    hold_reset();
    for (uint8_t i = 0; i < 6; ++i)
        core.regs[0x1A + i] = gizmo_kernel_image[VECTOR_OFFSET + i];
    core.action_active = false;
    ria_core_memory_loaded(&core);
    if (!ria_core_set_reset_vector(&core, SRAM_IMAGE_BASE))
        boot_failed("invalid kernel reset vector");
    reset_cycles();
    if (boot_fault)
        boot_failed("unexpected write during reset");
    if (!ria_core_release_reset(&core))
        boot_failed("kernel release refused");
#ifdef GIZMO_KEYBOARD_HOST
    if (!keyboard_host_init()) boot_failed("USB host init failed");
    uint32_t keyboard_poll = time_us_32();
#endif
    ria_bus_release_reset();
#ifdef GIZMO_NET_DIAG
    /* Networking starts only after the kernel is running, so association
     * never delays boot. Failure is retried and never blocks the bus. */
    if (!net_link_init(diag_command, NULL))
        boot_failed("diagnostic link init failed");
#endif
    set_stage("kernel released",IPC_BOOT_READY);
#ifdef GIZMO_NET_PERSIST
    net_client_autostart();
#endif

    for (;;)
    {
#ifdef GIZMO_PIO_BURST
        ria_bus_pio_burst(32, serve_reg, handle_write, NULL);
#else
        bus_step();
#endif
#ifdef GIZMO_COPROC_RETURN
        coproc_poll();
#endif
        storage_poll();
#ifdef GIZMO_NET_CLIENT
        net_client_poll();
#ifdef GIZMO_NET_MGMT
        mgmt_link_poll(net_client_wifi_up());
#endif
#endif
#ifdef GIZMO_NET_DIAG
        net_link_task();
#endif
#ifdef GIZMO_KEYBOARD_HOST
        uint32_t now = time_us_32();
        if (now-keyboard_poll>=1000u) { keyboard_poll=now; keyboard_host_task(); }
#endif
#ifdef GIZMO_NET_MGMT
        /* No unconsumed remote key may carry over into the next shell line. */
        if(management.running&&management.prompt_pending){core.rx_count=0;core.rx_head=0;}
#endif
        ria_console_task(&core, &console);
#ifdef GIZMO_NET_MGMT
        mgmt_stage_finish_prompt(&management);
#endif
        report_status();
        /* Safe point: every service call above has returned, so a reboot
         * cannot split a storage or flash transfer. BOOT_START was already
         * announced by the next iteration, which invalidates the VGA
         * session and any stale coprocessor reply. */
#ifdef GIZMO_UPDATE_BOOTSEL
        /* Only at the service-loop safe point. Local input or a busy shell
         * cancels the request instead of interrupting an application. */
        if(update_request.state==UPDATE_PENDING &&
           (!management.ready || management.running || core.rx_count))
            update_cancel(&update_request);
        if(update_due(&update_request,(uint32_t)to_ms_since_boot(get_absolute_time()))) {
            hold_reset();
            rom_reset_usb_boot(0,0);
        }
#endif
        if (take_reboot_request())
        {
            hold_reset();
            goto reboot_kernel;
        }
    }

    return 0;
}
