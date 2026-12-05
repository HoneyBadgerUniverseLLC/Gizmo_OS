#ifndef GIZMO_COPROC_H
#define GIZMO_COPROC_H
#include "ipc.h"
#define CP_ARENA_SIZE 65536u
#define CP_SUBMIT 0x20u
#define CP_FETCH 0x21u
#define CP_TIMEOUT_MS 1000u
enum { CP_WAIT=13, CP_TIMEOUT=14, CP_OCCUPIED=15, CP_EMPTY=16 };
#define CP_ARGS_MAX (IPC_MAX_PAYLOAD-3u)
enum { CP_CAPS=1, CP_MUL32, CP_DOT16, CP_FMUL, CP_SHA256, CP_CRC32, CP_RAM_WRITE, CP_RAM_READ };
enum { CP_OK=0, CP_BAD_ARGS=1, CP_UNKNOWN=2 };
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
