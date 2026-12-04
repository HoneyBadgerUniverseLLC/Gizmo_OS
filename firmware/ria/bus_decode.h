/* GizmoOS RIA bus decode: pure functions that unpack the 32-bit pin capture
 * the write/read PIO machines push to the core. GPIO n is bit n of the word.
 * This logic is host-tested unchanged; the PIO programs produce the word.
 */
#ifndef GIZMO_RIA_BUS_DECODE_H
#define GIZMO_RIA_BUS_DECODE_H

#include <stdbool.h>
#include <stdint.h>

#define PIN_CS 6
#define PIN_RWB 7
#define PIN_DATA_BASE 8
#define PIN_ADDR_BASE 16
#define PIN_ADDR_COUNT 5

typedef struct {
    bool cs;       /* chip select: 65C02 is addressing the RIA window */
    bool rwb;      /* read/!write: high = read, low = write */
    uint8_t data;  /* D0-D7, valid on a write */
    uint8_t reg;   /* A0-A4 register select within the window */
} ria_bus_sample_t;

/* Decode a captured pin word. */
ria_bus_sample_t ria_bus_decode(uint32_t pins);

/* True when the sample is a write to the RIA window (cs && !rwb). */
bool ria_bus_is_write(const ria_bus_sample_t *sample);

/* True when the sample is a read of the RIA window (cs && rwb). */
bool ria_bus_is_read(const ria_bus_sample_t *sample);

/* Pack a data byte into the D0-D7 bit positions. */
uint32_t ria_bus_pack_data(uint8_t data);

#endif /* GIZMO_RIA_BUS_DECODE_H */
