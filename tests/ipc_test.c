/* Host test for the RIA<->VGA interprocessor protocol. */
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../firmware/common/ipc.h"

static void test_round_trip(void)
{
    ipc_frame_t in = {.version = IPC_PROTOCOL_VERSION, .type = IPC_CONSOLE, .len = 5};
    memcpy(in.payload, "hello", 5);

    uint8_t buf[128];
    size_t n = ipc_encode(&in, buf, sizeof buf);
    assert(n == 4 + 5 + 1);

    ipc_frame_t out;
    assert(ipc_decode(buf, n, &out));
    assert(out.version == in.version);
    assert(out.type == in.type);
    assert(out.len == 5);
    assert(memcmp(out.payload, "hello", 5) == 0);

    printf("PASS test_round_trip\n");
}

static void test_oversize_rejected(void)
{
    ipc_frame_t in = {.version = IPC_PROTOCOL_VERSION, .type = IPC_STATUS, .len = 0};
    uint8_t buf[128];
    assert(ipc_encode(&in, buf, sizeof buf) != 0); /* empty is fine */

    in.len = IPC_MAX_PAYLOAD + 1;
    assert(ipc_encode(&in, buf, sizeof buf) == 0); /* too big */

    printf("PASS test_oversize_rejected\n");
}

static void test_checksum_detects_corruption(void)
{
    ipc_frame_t in = {.version = IPC_PROTOCOL_VERSION, .type = IPC_CONSOLE, .len = 3};
    memcpy(in.payload, "abc", 3);
    uint8_t buf[128];
    size_t n = ipc_encode(&in, buf, sizeof buf);

    buf[5] ^= 0xFF; /* corrupt a payload byte */
    ipc_frame_t out;
    assert(!ipc_decode(buf, n, &out));

    printf("PASS test_checksum_detects_corruption\n");
}

static void test_stream_resync(void)
{
    ipc_decoder_t dec;
    ipc_decoder_init(&dec);

    ipc_frame_t in = {.version = IPC_PROTOCOL_VERSION, .type = IPC_STATUS, .len = 2};
    in.payload[0] = 0x11;
    in.payload[1] = 0x22;
    uint8_t buf[128];
    size_t n = ipc_encode(&in, buf, sizeof buf);

    ipc_frame_t out;
    /* Garbage before the frame must be skipped. */
    uint8_t garbage[] = {0x00, 0xFF, 0x01, 0x02};
    for (size_t i = 0; i < sizeof garbage; i++)
        assert(!ipc_decoder_feed(&dec, garbage[i], &out));
    for (size_t i = 0; i < n; i++)
    {
        bool done = ipc_decoder_feed(&dec, buf[i], &out);
        if (done)
        {
            assert(out.type == IPC_STATUS && out.len == 2);
            assert(out.payload[0] == 0x11 && out.payload[1] == 0x22);
            printf("PASS test_stream_resync\n");
            return;
        }
    }
    assert(!"frame not decoded");
}

static void test_handshake_both_sides(void)
{
    ipc_link_t ria, vga;
    ipc_link_init(&ria);
    ipc_link_init(&vga);

    /* RIA initiates. */
    ipc_frame_t hello;
    assert(ipc_link_hello(&ria, &hello, 100));
    assert(ria.state == IPC_LINK_WAIT_ACK);

    /* VGA answers. */
    ipc_frame_t reply;
    bool send;
    assert(ipc_link_handle(&vga, &hello, &reply, &send));
    assert(send);
    assert(vga.state == IPC_LINK_UP);
    assert(reply.type == IPC_HELLO_ACK);

    /* RIA receives the answer and goes up. */
    assert(ipc_link_handle(&ria, &reply, &reply, &send));
    assert(!send);
    assert(ria.state == IPC_LINK_UP);
    assert(ria.peer_version == IPC_PROTOCOL_VERSION);

    printf("PASS test_handshake_both_sides\n");
}

static void test_version_mismatch_fails(void)
{
    ipc_link_t ria, vga;
    ipc_link_init(&ria);
    ipc_link_init(&vga);

    ipc_frame_t hello;
    ipc_link_hello(&ria, &hello, 100);

    /* A peer speaking an unsupported version. */
    ipc_frame_t bad = hello;
    bad.version = 0x7F;

    ipc_frame_t reply;
    bool send;
    assert(!ipc_link_handle(&vga, &bad, &reply, &send));
    assert(send);
    assert(reply.type == IPC_NAK);
    assert(vga.state == IPC_LINK_FAILED);

    printf("PASS test_version_mismatch_fails\n");
}

static void test_timeout(void)
{
    ipc_link_t ria;
    ipc_link_init(&ria);

    ipc_frame_t hello;
    ipc_link_hello(&ria, &hello, 1000);
    assert(!ipc_link_timed_out(&ria, 1999));
    assert(ipc_link_timed_out(&ria, 2000));
    assert(ipc_link_timed_out(&ria, 2001));

    printf("PASS test_timeout\n");
}

static void test_boot_reset_recovery(void) {
    ipc_frame_t old={.version=IPC_PROTOCOL_VERSION,.type=IPC_COPROC_JOB,.len=IPC_MAX_PAYLOAD};
    memset(old.payload,0x42,sizeof old.payload);
    uint8_t wire[IPC_MAX_PAYLOAD+5],boot[IPC_MAX_PAYLOAD+5];
    size_t n=ipc_encode(&old,wire,sizeof wire);
    ipc_frame_t start,out;
    assert(ipc_boot_frame(&start,IPC_BOOT_START));
    size_t b=ipc_encode(&start,boot,sizeof boot);
    for(size_t cut=0;cut<n;cut++){
        ipc_decoder_t d;ipc_decoder_init(&d);
        for(size_t i=0;i<cut;i++)ipc_decoder_feed(&d,wire[i],&out);
        bool recovered=false;
        for(unsigned r=0;r<IPC_BOOT_START_REPEATS;r++)
            for(size_t i=0;i<b;i++)
                if(ipc_decoder_feed(&d,boot[i],&out)&&ipc_boot_stage(&out)==IPC_BOOT_START)
                    recovered=true;
        assert(recovered);
    }
    start.payload[0]=0;assert(!ipc_boot_stage(&start));
    assert(!ipc_boot_frame(&start,0));
    puts("PASS boot announcement after interrupted maximum-size IPC frame");
}

int main(void)
{
    test_boot_reset_recovery();
    test_round_trip();
    test_oversize_rejected();
    test_checksum_detects_corruption();
    test_stream_resync();
    test_handshake_both_sides();
    test_version_mismatch_fails();
    test_timeout();
    puts("IPC protocol tests passed");
    return 0;
}
