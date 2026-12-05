#ifndef GIZMO_COPROC_H
#define GIZMO_COPROC_H
#include "ipc.h"
#define CP_ARENA_SIZE 65536u
#define CP_SUBMIT 0x20u
#define CP_ARGS_MAX (IPC_MAX_PAYLOAD-3u)
enum { CP_CAPS=1, CP_MUL32, CP_DOT16, CP_FMUL, CP_SHA256, CP_CRC32, CP_RAM_WRITE, CP_RAM_READ };
enum { CP_OK=0, CP_BAD_ARGS=1, CP_UNKNOWN=2 };
typedef struct { uint16_t id; uint8_t op,len,args[CP_ARGS_MAX]; } cp_job_t;
typedef struct { uint16_t id; uint8_t op,status,len,data[32]; } cp_result_t;
typedef struct { uint8_t ram[CP_ARENA_SIZE]; } cp_worker_t;
bool cp_decode(const ipc_frame_t *f,cp_job_t *j);
bool cp_encode(const cp_job_t *j,ipc_frame_t *f);
void cp_execute(cp_worker_t *w,const cp_job_t *j,cp_result_t *r);
#endif
