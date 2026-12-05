/* GizmoOS interprocessor protocol (RIA <-> VGA).
 *
 * A small, bounded, byte-stream framing layer for the RIA/VGA UART link. It
 * provides framed messages with a checksum, a resynchronizing stream decoder,
 * and a version-negotiation handshake with a timeout and ACK/NAK. Hardware
 * independent: bytes flow through caller callbacks, so the same code runs on
 * both Picos and in the host test.
 *
 * Frame layout (byte 0 first):
 *   0      sync (0xAA)
 *   1      protocol version
 *   2      type
 *   3      payload length (0..IPC_MAX_PAYLOAD)
 *   4..    payload
 *   last   checksum (sum of bytes 1..3 and payload, mod 256)
 */
#ifndef GIZMO_IPC_H
#define GIZMO_IPC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define IPC_SYNC 0xAA
#define IPC_MAX_PAYLOAD 64
#define IPC_PROTOCOL_VERSION 1
#define IPC_TIMEOUT_TICKS 1000

typedef enum {
    IPC_HELLO = 0x01,
    IPC_HELLO_ACK = 0x02,
    IPC_CONSOLE = 0x03,
    IPC_STATUS = 0x04,
    IPC_ACK = 0x05,
    IPC_NAK = 0x06,
    IPC_COPROC_JOB = 0x07,
    IPC_COPROC_RESULT = 0x08,
    IPC_BOOT_STAGE = 0x09,
} ipc_type_t;

typedef struct {
    uint8_t version;
    uint8_t type;
    uint8_t len;
    uint8_t payload[IPC_MAX_PAYLOAD];
} ipc_frame_t;

/* Boot announcements are independent of coprocessor request IDs.
 * Repeating START recovers a receiver interrupted mid-frame by a reset. */
typedef enum {
    IPC_BOOT_START=1, IPC_BOOT_LOAD, IPC_BOOT_VERIFY, IPC_BOOT_READY,
    IPC_BOOT_FAILED
} ipc_boot_stage_t;
#define IPC_BOOT_START_REPEATS 16u
bool ipc_boot_frame(ipc_frame_t *f,ipc_boot_stage_t stage);
ipc_boot_stage_t ipc_boot_stage(const ipc_frame_t *f);

/* Encode a frame into buf (capacity bytes). Returns the frame size, or 0
 * when the payload is oversized or the buffer is too small. */
size_t ipc_encode(const ipc_frame_t *frame, uint8_t *buf, size_t capacity);

/* Decode a complete frame buffer. Returns true on a valid frame; a bad sync,
 * oversized length or checksum mismatch returns false. */
bool ipc_decode(const uint8_t *buf, size_t len, ipc_frame_t *frame);

/* A resynchronizing decoder for a byte stream. Feed one byte at a time; it
 * skips bytes until a sync appears, then collects and validates the frame. */
typedef struct {
    uint8_t state;      /* 0 wait sync, 1 version, 2 type, 3 len, 4 payload, 5 checksum */
    uint8_t idx;        /* payload bytes collected */
    uint8_t checksum;
    uint8_t expected;
    ipc_frame_t frame;
} ipc_decoder_t;

void ipc_decoder_init(ipc_decoder_t *decoder);

/* Returns true when a complete, valid frame was decoded into *frame. */
bool ipc_decoder_feed(ipc_decoder_t *decoder, uint8_t byte, ipc_frame_t *frame);

/* Link handshake state. `now` is a monotonically increasing tick supplied by
 * the caller (milliseconds on the Picos, a counter in the host test). */
typedef enum {
    IPC_LINK_IDLE,      /* no handshake in progress */
    IPC_LINK_WAIT_ACK,  /* HELLO sent, awaiting HELLO_ACK */
    IPC_LINK_UP,        /* versions agreed */
    IPC_LINK_FAILED,    /* version mismatch or timeout */
} ipc_link_state_t;

typedef struct {
    ipc_link_state_t state;
    uint8_t local_version;
    uint8_t peer_version;
    uint32_t deadline;
} ipc_link_t;

void ipc_link_init(ipc_link_t *link);

/* Build the HELLO frame and arm the handshake deadline at now + timeout.
 * Returns false if the link is already up. */
bool ipc_link_hello(ipc_link_t *link, ipc_frame_t *frame, uint32_t now);

/* Handle a received frame during negotiation. *out and *send_out describe the
 * reply to transmit, if any. Returns true when the link reaches IPC_LINK_UP. */
bool ipc_link_handle(ipc_link_t *link, const ipc_frame_t *in,
                     ipc_frame_t *out, bool *send_out);

/* True when a WAIT_ACK handshake has exceeded its deadline. */
bool ipc_link_timed_out(const ipc_link_t *link, uint32_t now);

#endif /* GIZMO_IPC_H */
