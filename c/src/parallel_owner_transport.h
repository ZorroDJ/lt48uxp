#ifndef LT48_PARALLEL_OWNER_TRANSPORT_H
#define LT48_PARALLEL_OWNER_TRANSPORT_H

#include <labtool48/labtool48.h>

typedef struct lt48_parallel_owner_transport lt48_parallel_owner_transport;

lt48_status lt48_parallel_owner_transport_open(
    lt48_parallel_port *port, unsigned timeout_ms,
    lt48_parallel_owner_transport **out_transport
);
lt48_status lt48_parallel_owner_transport_open_mode(
    lt48_parallel_port *port, int byte_mode, unsigned timeout_ms,
    lt48_parallel_owner_transport **out_transport
);
const lt48_protocol_transport *lt48_parallel_owner_transport_api(void);
lt48_status lt48_parallel_owner_transport_bulk(
    void *context, uint8_t endpoint, unsigned char *data,
    size_t size, unsigned timeout_ms, size_t *out_transferred
);
void lt48_parallel_owner_transport_close(lt48_parallel_owner_transport *transport);

#endif
