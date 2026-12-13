#ifndef GIZMO_MGMT_STAGE_H
#define GIZMO_MGMT_STAGE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#define MGMT_STAGE_CAP 8192u
#define MGMT_READ 0x60u
#define MGMT_READY 0x61u
typedef struct {
    uint8_t image[MGMT_STAGE_CAP], output[1024];
    uint16_t expected, used, output_len;
    uint8_t input_pos;
    uint8_t input_len, input[64];
    bool sealed, ready, running, done, interrupted, truncated, prompt_pending, ram_launch;
} mgmt_stage_t;
bool mgmt_stage_command(mgmt_stage_t *, const char *, char *, size_t, size_t *);
uint8_t mgmt_stage_service(mgmt_stage_t *, uint8_t *, uint8_t);
bool mgmt_stage_input(mgmt_stage_t *, uint8_t *);
void mgmt_stage_local_input(mgmt_stage_t *);
void mgmt_stage_finish_prompt(mgmt_stage_t *);
void mgmt_stage_output(mgmt_stage_t *, uint8_t);
#endif
