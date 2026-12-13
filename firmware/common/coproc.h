#ifndef GIZMO_COPROC_H
#define GIZMO_COPROC_H
#include "ipc.h"
#define CP_ARENA_SIZE 65536u
#define CP_SUBMIT 0x20u
#define CP_FETCH 0x21u
#define CP_TIMEOUT_MS 1000u
enum { CP_WAIT=13, CP_TIMEOUT=14, CP_OCCUPIED=15, CP_EMPTY=16 };
#define CP_ARGS_MAX (IPC_MAX_PAYLOAD-3u)
enum { CP_CAPS=1, CP_MUL32, CP_DOT16, CP_FMUL, CP_SHA256, CP_CRC32, CP_RAM_WRITE, CP_RAM_READ,
       CP_LIFESTEP, CP_LIFE_CAPS };
enum { CP_OK=0, CP_BAD_ARGS=1, CP_UNKNOWN=2 };

/* Version 1 Life step. The board lives in the worker arena, packed row-major
 * with cell (x,y) at bit (x&7) of byte y*stride + (x>>3), LSB first.
 * Arguments (11 bytes): version, width, height, flags, rule, src u16 LE,
 * dst u16 LE, stride u16 LE. Flags bit0 selects a toroidal boundary; all
 * other bits must be zero. Rule 0 is B3/S23 (Conway), rule 1 is B36/S23
 * (HighLife). The source and destination ranges must be disjoint.
 * Result: population of the new generation u32 LE, then changed-cell
 * count u32 LE. Nothing is written unless every argument is valid. */
#define CP_LIFE_VERSION 1u
#define CP_LIFE_ARGS 11u
#define CP_LIFE_MAX_DIM 128u
#define CP_LIFE_FLAG_WRAP 0x01u
#define CP_LIFE_RULE_CONWAY 0u
#define CP_LIFE_RULE_HIGHLIFE 1u
#define CP_LIFE_CAPS_VERSION 1u
#define CP_LIFE_CAP_WRAP 0x01u
#define CP_LIFE_CAP_HIGHLIFE 0x02u
#define CP_LIFE_CAP_STRIDE 0x04u
typedef struct { uint16_t id; uint8_t op,len,args[CP_ARGS_MAX]; } cp_job_t;
typedef struct { uint16_t id; uint8_t op,status,len,data[32]; } cp_result_t;
typedef struct { uint8_t ram[CP_ARENA_SIZE]; } cp_worker_t;
bool cp_decode(const ipc_frame_t *f,cp_job_t *j);
bool cp_encode(const cp_job_t *j,ipc_frame_t *f);
bool cp_result_encode(const cp_result_t *r,ipc_frame_t *f);
bool cp_result_decode(const ipc_frame_t *f,cp_result_t *r);
/* One outstanding job, retained until fetched. No automatic retry. */
typedef enum { CP_IDLE, CP_INFLIGHT, CP_COMPLETE, CP_EXPIRED } cp_state_t;
typedef struct {
    cp_state_t state;
    uint16_t id;
    uint8_t op;
    uint32_t started;
    cp_result_t result;
} cp_client_t;
bool cp_client_begin(cp_client_t *c,const cp_job_t *j,uint32_t now);
void cp_client_expire(cp_client_t *c,uint32_t now);
bool cp_client_receive(cp_client_t *c,const ipc_frame_t *f,uint32_t now);
/* response is length-prefixed: id lo, id hi, op, worker status, result. */
uint8_t cp_client_fetch(cp_client_t *c,uint32_t now,uint8_t response[256]);
void cp_execute(cp_worker_t *w,const cp_job_t *j,cp_result_t *r);
#endif
