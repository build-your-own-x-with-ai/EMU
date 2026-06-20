#ifndef EMU_GDB_SERVER_H
#define EMU_GDB_SERVER_H

#include "emu/cpu.h"
#include <stdint.h>
#include <stdbool.h>

/* GDB remote protocol server for debugging */
typedef struct gdb_server gdb_server_t;

/* Breakpoint types */
#define GDB_BP_SOFTWARE  0
#define GDB_BP_HARDWARE  1

/* Create a GDB server */
gdb_server_t* gdb_server_create(emu_cpu_t *cpu, uint16_t port);

/* Destroy GDB server */
void gdb_server_destroy(gdb_server_t *server);

/* Start listening for GDB connections */
int gdb_server_start(gdb_server_t *server);

/* Stop the server */
void gdb_server_stop(gdb_server_t *server);

/* Process one GDB command (non-blocking) */
/* Returns: 1 if should continue execution, 0 if should stop, -1 on error */
int gdb_server_process(gdb_server_t *server);

/* Check if debugger is connected */
bool gdb_server_is_connected(gdb_server_t *server);

/* Notify server that execution stopped (breakpoint, signal, etc) */
void gdb_server_notify_stop(gdb_server_t *server, int signal);

#endif
