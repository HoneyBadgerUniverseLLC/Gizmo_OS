/* GizmoOS interprocessor protocol implementation. See ipc.h. */
#include "ipc.h"

#include <string.h>

bool ipc_boot_frame(ipc_frame_t *f,ipc_boot_stage_t stage) {
    if(stage<IPC_BOOT_START||stage>IPC_BOOT_FAILED)return false;
    *f=(ipc_frame_t){.version=IPC_PROTOCOL_VERSION,.type=IPC_BOOT_STAGE,
                     .len=1,.payload={(uint8_t)stage}};
    return true;
}
ipc_boot_stage_t ipc_boot_stage(const ipc_frame_t *f) {
    if(f->version!=IPC_PROTOCOL_VERSION||f->type!=IPC_BOOT_STAGE||f->len!=1||
       f->payload[0]<IPC_BOOT_START||f->payload[0]>IPC_BOOT_FAILED)return 0;
    return (ipc_boot_stage_t)f->payload[0];
}

static uint8_t frame_checksum(const ipc_frame_t *frame)
{
    uint8_t sum = frame->version + frame->type + frame->len;
    for (uint8_t i = 0; i < frame->len; i++)
        sum = (uint8_t)(sum + frame->payload[i]);
    return sum;
}

size_t ipc_encode(const ipc_frame_t *frame, uint8_t *buf, size_t capacity)
{
    if (frame->len > IPC_MAX_PAYLOAD)
        return 0;
    size_t size = 4 + frame->len + 1;
    if (capacity < size)
        return 0;

    buf[0] = IPC_SYNC;
    buf[1] = frame->version;
    buf[2] = frame->type;
    buf[3] = frame->len;
    if (frame->len)
        memcpy(&buf[4], frame->payload, frame->len);
    buf[4 + frame->len] = frame_checksum(frame);
    return size;
}

bool ipc_decode(const uint8_t *buf, size_t len, ipc_frame_t *frame)
{
    if (len < 5 || buf[0] != IPC_SYNC || buf[3] > IPC_MAX_PAYLOAD)
        return false;
    if (len != (size_t)4 + buf[3] + 1)
        return false;

    ipc_frame_t candidate;
    candidate.version = buf[1];
    candidate.type = buf[2];
    candidate.len = buf[3];
    if (candidate.len)
        memcpy(candidate.payload, &buf[4], candidate.len);
    if (buf[4 + candidate.len] != frame_checksum(&candidate))
        return false;

    *frame = candidate;
    return true;
}

void ipc_decoder_init(ipc_decoder_t *decoder)
{
    memset(decoder, 0, sizeof *decoder);
}

bool ipc_decoder_feed(ipc_decoder_t *decoder, uint8_t byte, ipc_frame_t *frame)
{
    switch (decoder->state)
    {
    case 0: /* wait sync */
        if (byte == IPC_SYNC)
        {
            decoder->state = 1;
            decoder->checksum = 0;
        }
        return false;

    case 1: /* version */
        decoder->frame.version = byte;
        decoder->checksum = (uint8_t)(decoder->checksum + byte);
        decoder->state = 2;
        return false;

    case 2: /* type */
        decoder->frame.type = byte;
        decoder->checksum = (uint8_t)(decoder->checksum + byte);
        decoder->state = 3;
        return false;

    case 3: /* len */
        if (byte > IPC_MAX_PAYLOAD)
        {
            decoder->state = 0; /* resync */
            return false;
        }
        decoder->frame.len = byte;
        decoder->idx = 0;
        decoder->checksum = (uint8_t)(decoder->checksum + byte);
        decoder->state = (byte == 0) ? 5 : 4;
        return false;

    case 4: /* payload */
        decoder->frame.payload[decoder->idx++] = byte;
        decoder->checksum = (uint8_t)(decoder->checksum + byte);
        if (decoder->idx == decoder->frame.len)
            decoder->state = 5;
        return false;

    case 5: /* checksum */
        decoder->expected = byte;
        decoder->state = 0;
        if (decoder->expected != decoder->checksum)
            return false;
        *frame = decoder->frame;
        return true;

    default:
        decoder->state = 0;
        return false;
    }
}

void ipc_link_init(ipc_link_t *link)
{
    memset(link, 0, sizeof *link);
    link->state = IPC_LINK_IDLE;
    link->local_version = IPC_PROTOCOL_VERSION;
}

bool ipc_link_hello(ipc_link_t *link, ipc_frame_t *frame, uint32_t now)
{
    if (link->state != IPC_LINK_IDLE)
        return false;
    frame->version = link->local_version;
    frame->type = IPC_HELLO;
    frame->len = 0;
    link->deadline = now + IPC_TIMEOUT_TICKS;
    link->state = IPC_LINK_WAIT_ACK;
    return true;
}

bool ipc_link_handle(ipc_link_t *link, const ipc_frame_t *in,
                     ipc_frame_t *out, bool *send_out)
{
    *send_out = false;

    switch (link->state)
    {
    case IPC_LINK_IDLE:
    case IPC_LINK_WAIT_ACK:
        if (in->type == IPC_HELLO)
        {
            /* We are the responder: agree on the lower version. */
            if (in->version == 0 || in->version > IPC_PROTOCOL_VERSION)
            {
                out->version = link->local_version;
                out->type = IPC_NAK;
                out->len = 0;
                *send_out = true;
                link->state = IPC_LINK_FAILED;
                return false;
            }
            link->peer_version = in->version;
            out->version = in->version < link->local_version
                               ? in->version : link->local_version;
            out->type = IPC_HELLO_ACK;
            out->len = 0;
            *send_out = true;
            link->state = IPC_LINK_UP;
            return true;
        }
        if (in->type == IPC_HELLO_ACK)
        {
            /* We are the initiator: the peer accepted our version. */
            if (in->version == 0 || in->version > link->local_version)
            {
                link->state = IPC_LINK_FAILED;
                return false;
            }
            link->peer_version = in->version;
            link->state = IPC_LINK_UP;
            return true;
        }
        if (in->type == IPC_NAK)
        {
            link->state = IPC_LINK_FAILED;
            return false;
        }
        return false;

    case IPC_LINK_UP:
        return true;

    case IPC_LINK_FAILED:
    default:
        return false;
    }
}

bool ipc_link_timed_out(const ipc_link_t *link, uint32_t now)
{
    return link->state == IPC_LINK_WAIT_ACK && now >= link->deadline;
}
