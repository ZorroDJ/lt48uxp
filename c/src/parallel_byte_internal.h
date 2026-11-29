#ifndef LT48_PARALLEL_BYTE_INTERNAL_H
#define LT48_PARALLEL_BYTE_INTERNAL_H

#include <labtool48/labtool48.h>

typedef struct lt48_parallel_byte_io {
    lt48_status (*read_status)(void *context, uint8_t *value);
    lt48_status (*write_control)(void *context, uint8_t value);
    lt48_status (*write_data)(void *context, uint8_t value);
    lt48_status (*read_data)(void *context, uint8_t *value);
    lt48_status (*set_direction)(void *context, int input);
    void (*close)(void *context);
} lt48_parallel_byte_io;

lt48_status lt48_parallel_open_mock_internal(
    const lt48_parallel_byte_io *io, void *context, lt48_parallel_port **out_port
);
/* Source-bound owner bridge: byte stream on the qualified 4.65 LTKP1
 * command strobe. These functions are private, not a generic chip API. */
lt48_status lt48_parallel_monitor_send_internal(
    lt48_parallel_port *port, uint8_t value, unsigned timeout_ms
);
lt48_status lt48_parallel_monitor_receive_internal(
    lt48_parallel_port *port, uint8_t *value, unsigned timeout_ms
);
/* Bus sample only: unlike monitor_receive, emits no command-0 grant. */
lt48_status lt48_parallel_monitor_sample_internal(
    lt48_parallel_port *port, uint8_t *value, unsigned timeout_ms
);
lt48_status lt48_parallel_owner_wait_ready_internal(
    lt48_parallel_port *port, int byte_mode, unsigned timeout_ms
);
lt48_status lt48_parallel_monitor_receive_command_internal(
    lt48_parallel_port *port, uint8_t command, uint8_t *value,
    unsigned timeout_ms
);
/* LTKP1 KP_Call 0x2E: latch the source command byte on Data, TTL 05->04,
 * then status nibble phases 0C->04. */
lt48_status lt48_parallel_monitor_receive_ttl_internal(
    lt48_parallel_port *port, uint8_t command, int first, uint8_t *value,
    unsigned timeout_ms
);
lt48_status lt48_parallel_monitor_payload_internal(
    lt48_parallel_port *port, uint8_t value, unsigned timeout_ms
);
lt48_status lt48_parallel_send_command_internal(
    lt48_parallel_port *port, uint8_t command,
    const unsigned char *args, size_t size, unsigned timeout_ms
);
lt48_status lt48_parallel_receive_internal(
    lt48_parallel_port *port, unsigned char *data, size_t size,
    unsigned timeout_ms
);
void lt48_parallel_progress_publish_internal(
    lt48_parallel_port *port, lt48_execution_stage stage,
    size_t completed, size_t total, unsigned phase,
    size_t phase_index, size_t phase_count
);
/* Byte/SPP owner bridge for the XP/UXP parallel interface (9.50 LTKPB). */
lt48_status lt48_parallel_byte_send_command_internal(
    lt48_parallel_port *port, uint8_t value, unsigned timeout_ms
);
lt48_status lt48_parallel_byte_send_data_internal(
    lt48_parallel_port *port, uint8_t value, unsigned timeout_ms
);
lt48_status lt48_parallel_byte_receive_internal(
    lt48_parallel_port *port, uint8_t *value, unsigned timeout_ms
);
lt48_status lt48_parallel_byte_driver_fpga(
    lt48_parallel_port *port, const unsigned char *image,
    size_t size, unsigned timeout_ms
);

#endif
