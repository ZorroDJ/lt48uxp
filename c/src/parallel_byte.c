#include "parallel_byte_internal.h"
#include "internal.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef __linux__
#include <fcntl.h>
#include <linux/parport.h>
#include <linux/ppdev.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

struct lt48_parallel_port {
    lt48_parallel_byte_io io;
    void *context;
    int legacy_identified;
    int byte_identified;
    lt48_transport_progress_fn progress;
    void *progress_context;
};

lt48_status lt48_parallel_set_progress_observer(
    lt48_parallel_port *port, lt48_transport_progress_fn progress, void *context
) {
    if (port == NULL || (progress == NULL && context != NULL))
        return LT48_INVALID_ARGUMENT;
    port->progress = progress;
    port->progress_context = context;
    return LT48_OK;
}

void lt48_parallel_progress_publish_internal(
    lt48_parallel_port *port, lt48_execution_stage stage,
    size_t completed, size_t total, unsigned phase,
    size_t phase_index, size_t phase_count
) {
    if (port != NULL && port->progress != NULL)
        port->progress(port->progress_context, stage, completed, total,
                       phase, phase_index, phase_count);
}

static lt48_status wait_status(lt48_parallel_port *port, uint8_t mask,
                               unsigned timeout_ms) {
    struct timespec now;
    struct timespec pause = {0, 50000};
    uint64_t deadline;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) return LT48_FILE_ERROR;
    deadline = (uint64_t)now.tv_sec * 1000000000u +
               (uint64_t)now.tv_nsec + (uint64_t)timeout_ms * 1000000u;
    for (;;) {
        uint8_t status = 0u;
        lt48_status result = port->io.read_status(port->context, &status);
        if (result != LT48_OK) return result;
        if ((status & mask) == mask) return LT48_OK;
        if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) return LT48_FILE_ERROR;
        if ((uint64_t)now.tv_sec * 1000000000u +
            (uint64_t)now.tv_nsec >= deadline) return LT48_TIMEOUT;
        (void)nanosleep(&pause, NULL);
    }
}

static lt48_status wait_ready(lt48_parallel_port *port, unsigned timeout_ms) {
    return wait_status(port, 0xa0u, timeout_ms);
}

static lt48_status nibble_send(lt48_parallel_port *port, uint8_t value,
                               int command, unsigned timeout_ms) {
    lt48_status status = wait_status(port, 0x80u, timeout_ms);
    if (status != LT48_OK) return status;
    if (status == LT48_OK)
        status = port->io.write_control(port->context, command ? 0u : 4u);
    if (status == LT48_OK) status = port->io.write_data(port->context, value);
    if (status == LT48_OK)
        status = port->io.write_control(port->context, command ? 1u : 5u);
    lt48_status cleanup = port->io.write_control(port->context,
                                                  command ? 0u : 4u);
    if (status == LT48_OK && cleanup != LT48_OK)
        status = LT48_CLEANUP_FAILED;
    if (status != LT48_OK) return status;
    return wait_status(port, 0x80u, timeout_ms);
}

/* Sample the currently presented byte. In particular, do not issue the
 * command-0 grant used by monitor responses: that is a separate bus cycle. */
static lt48_status nibble_sample(lt48_parallel_port *port,
    uint8_t *value, unsigned timeout_ms) {
    uint8_t upper = 0u;
    uint8_t lower = 0u;
    lt48_status status = wait_status(port, 0x80u, timeout_ms);
    if (status != LT48_OK) return status;
    if (status == LT48_OK) status = port->io.write_control(port->context, 0x0cu);
    if (status == LT48_OK) status = port->io.read_status(port->context, &upper);
    lt48_status cleanup = port->io.write_control(port->context, 4u);
    if (status == LT48_OK && cleanup != LT48_OK)
        status = LT48_CLEANUP_FAILED;
    if (status == LT48_OK) status = port->io.read_status(port->context, &lower);
    if (status == LT48_OK)
        *value = (uint8_t)(((upper & 0x78u) << 1) | ((lower >> 3) & 0x0fu));
    return status;
}

static lt48_status nibble_read_command(lt48_parallel_port *port,
    uint8_t command, uint8_t *value, unsigned timeout_ms) {
    lt48_status status = wait_status(port, 0x80u, timeout_ms);
    if (status == LT48_OK) status = port->io.write_control(port->context, 0u);
    if (status == LT48_OK) status = port->io.write_data(port->context, command);
    if (status == LT48_OK) status = port->io.write_control(port->context, 1u);
    if (status == LT48_OK) status = port->io.write_control(port->context, 0u);
    return status == LT48_OK ? nibble_sample(port, value, timeout_ms) : status;
}

static lt48_status nibble_read(lt48_parallel_port *port, uint8_t *value,
                               unsigned timeout_ms) {
    return nibble_read_command(port, 0u, value, timeout_ms);
}

static lt48_status nibble_read_ttl(lt48_parallel_port *port,
                                   uint8_t command, int first, uint8_t *value,
                                   unsigned timeout_ms) {
    uint8_t upper=0u,lower=0u;
    lt48_status status=wait_status(port,0x80u,timeout_ms);
    if(status!=LT48_OK)return status;
    status=port->io.write_control(port->context,4u);
    if(status==LT48_OK)status=port->io.write_data(port->context,command);
    if(status==LT48_OK && !first)status=port->io.write_control(port->context,5u);
    if(status==LT48_OK && !first)status=port->io.write_control(port->context,4u);
    if(status==LT48_OK)status=wait_status(port,0x80u,timeout_ms);
    if(status==LT48_OK)status=port->io.write_control(port->context,0x0cu);
    if(status==LT48_OK)status=port->io.read_status(port->context,&upper);
    lt48_status cleanup=port->io.write_control(port->context,4u);
    if(status==LT48_OK && cleanup!=LT48_OK)status=LT48_CLEANUP_FAILED;
    if(status==LT48_OK)status=port->io.read_status(port->context,&lower);
    if(status==LT48_OK)
        *value=(uint8_t)(((upper&0x78u)<<1)|((lower>>3)&0x0fu));
    return status;
}

static lt48_status probe_status_nibble(lt48_parallel_port *port,
                                       unsigned timeout_ms,
                                       lt48_reader_identity *identity) {
    static const uint8_t echo_tokens[] = {0x5au, 0xa5u};
    uint8_t value = 0u;
    uint8_t length = 0u;
    unsigned char banner[40] = {0};
    lt48_status status = port->io.set_direction(port->context, 0);
    if (status != LT48_OK) return status;
    for (size_t i = 0u; i < sizeof(echo_tokens); ++i) {
        status = nibble_send(port, 0x4cu, 1, timeout_ms);
        if (status == LT48_OK)
            status = nibble_send(port, echo_tokens[i], 0, timeout_ms);
        if (status == LT48_OK) status = nibble_read(port, &value, timeout_ms);
        if (status != LT48_OK) return status;
        if (getenv("LT48_PARALLEL_PROBE_TRACE"))
            fprintf(stderr, "nibble echo %02x -> %02x\n",
                    echo_tokens[i], value);
        if (value != echo_tokens[i]) return LT48_PROTOCOL_ERROR;
    }
    status = nibble_send(port, 0x51u, 1, timeout_ms);
    if (status == LT48_OK) status = nibble_send(port, 0xaau, 0, timeout_ms);
    if (status == LT48_OK) status = nibble_send(port, 0x55u, 0, timeout_ms);
    if (status == LT48_OK) status = nibble_read(port, &length, timeout_ms);
    if (status != LT48_OK) return status;
    if (getenv("LT48_PARALLEL_PROBE_TRACE"))
        fprintf(stderr, "nibble banner length=%02x\n", length);
    if (length < 20u || length >= sizeof(banner)) return LT48_FORMAT_ERROR;
    for (size_t i = 0u; i < length; ++i) {
        status = nibble_read(port, banner + i, timeout_ms);
        if (status != LT48_OK) return status;
    }
    if (getenv("LT48_PARALLEL_PROBE_TRACE")) {
        fprintf(stderr, "nibble banner:");
        for (size_t i = 0u; i < length; ++i)
            fprintf(stderr, " %02x", banner[i]);
        fprintf(stderr, "\n");
    }
    return lt48_parse_monitor_banner_internal(banner, length, identity);
}

static lt48_status drive_byte(lt48_parallel_port *port, uint8_t value,
                              uint8_t strobe) {
    lt48_status status = port->io.set_direction(port->context, 0);
    if (status == LT48_OK) status = port->io.write_control(port->context, 0x04u);
    if (status == LT48_OK) status = port->io.write_data(port->context, value);
    if (status == LT48_OK) status = port->io.write_control(port->context, strobe);
    lt48_status cleanup = port->io.write_control(port->context, 0x04u);
    if (status == LT48_OK && cleanup != LT48_OK) status = LT48_CLEANUP_FAILED;
    return status;
}

static lt48_status write_byte(lt48_parallel_port *port, uint8_t value,
                              uint8_t strobe, unsigned timeout_ms) {
    lt48_status status = wait_ready(port, timeout_ms);
    if (status == LT48_OK) status = drive_byte(port, value, strobe);
    if (status != LT48_OK) return status;
    return wait_ready(port, timeout_ms);
}

static lt48_status read_byte(lt48_parallel_port *port, uint8_t *value,
                             unsigned timeout_ms) {
    lt48_status status = wait_ready(port, timeout_ms);
    if (status != LT48_OK) return status;
    status = port->io.set_direction(port->context, 1);
    if (status == LT48_OK) status = port->io.write_control(port->context, 0x04u);
    if (status == LT48_OK) status = port->io.write_control(port->context, 0x06u);
    if (status == LT48_OK) status = port->io.read_data(port->context, value);
    lt48_status cleanup = port->io.write_control(port->context, 0x04u);
    if (status == LT48_OK && cleanup != LT48_OK) status = LT48_CLEANUP_FAILED;
    cleanup = port->io.set_direction(port->context, 0);
    if (status == LT48_OK && cleanup != LT48_OK) status = LT48_CLEANUP_FAILED;
    if (status != LT48_OK) return status;
    return wait_ready(port, timeout_ms);
}

lt48_status lt48_parallel_open_mock_internal(
    const lt48_parallel_byte_io *io, void *context, lt48_parallel_port **out_port
) {
    lt48_parallel_port *port;
    lt48_status status;
    if (io == NULL || context == NULL || out_port == NULL ||
        io->read_status == NULL || io->write_control == NULL ||
        io->write_data == NULL || io->read_data == NULL ||
        io->set_direction == NULL || io->close == NULL)
        return LT48_INVALID_ARGUMENT;
    *out_port = NULL;
    port = calloc(1u, sizeof(*port));
    if (port == NULL) {
        io->close(context);
        return LT48_NO_MEMORY;
    }
    port->io = *io;
    port->context = context;
    status = io->set_direction(context, 0);
    if (status == LT48_OK) status = io->write_control(context, 0x04u);
    if (status != LT48_OK) {
        io->close(context);
        free(port);
        return status;
    }
    *out_port = port;
    return LT48_OK;
}

void lt48_parallel_close(lt48_parallel_port *port) {
    if (port == NULL) return;
    (void)port->io.write_control(port->context, 0x04u);
    (void)port->io.set_direction(port->context, 0);
    port->io.close(port->context);
    free(port);
}

lt48_status lt48_parallel_get_status(lt48_parallel_port *port,
                                     uint8_t *out_status) {
    if (port == NULL || out_status == NULL) return LT48_INVALID_ARGUMENT;
    return port->io.read_status(port->context, out_status);
}

lt48_status lt48_parallel_send_command_internal(
    lt48_parallel_port *port, uint8_t command,
    const unsigned char *args, size_t size, unsigned timeout_ms
) {
    lt48_status status;
    if (port == NULL || (size != 0u && args == NULL) ||
        timeout_ms == 0u || timeout_ms > 60000u)
        return LT48_INVALID_ARGUMENT;
    status = write_byte(port, command, 0x0du, timeout_ms);
    for (size_t i = 0u; i < size && status == LT48_OK; ++i)
        status = write_byte(port, args[i], 0x07u, timeout_ms);
    return status;
}

lt48_status lt48_parallel_receive_internal(
    lt48_parallel_port *port, unsigned char *data, size_t size,
    unsigned timeout_ms
) {
    lt48_status status = LT48_OK;
    if (port == NULL || (size != 0u && data == NULL) ||
        timeout_ms == 0u || timeout_ms > 60000u)
        return LT48_INVALID_ARGUMENT;
    for (size_t i = 0u; i < size && status == LT48_OK; ++i)
        status = read_byte(port, data + i, timeout_ms);
    return status;
}

/* Byte/SPP transport used by the XP/UXP parallel interface (9.50 LTKPB). */
lt48_status lt48_parallel_byte_send_command_internal(
    lt48_parallel_port *port, uint8_t value, unsigned timeout_ms
) {
    if (port == NULL || timeout_ms == 0u || timeout_ms > 60000u)
        return LT48_INVALID_ARGUMENT;
    if (!port->byte_identified) return LT48_SAFETY_REJECTED;
    return write_byte(port, value, 0x0du, timeout_ms);
}

lt48_status lt48_parallel_byte_send_data_internal(
    lt48_parallel_port *port, uint8_t value, unsigned timeout_ms
) {
    if (port == NULL || timeout_ms == 0u || timeout_ms > 60000u)
        return LT48_INVALID_ARGUMENT;
    if (!port->byte_identified) return LT48_SAFETY_REJECTED;
    return write_byte(port, value, 0x07u, timeout_ms);
}

lt48_status lt48_parallel_byte_receive_internal(
    lt48_parallel_port *port, uint8_t *value, unsigned timeout_ms
) {
    if (port == NULL || value == NULL || timeout_ms == 0u ||
        timeout_ms > 60000u)
        return LT48_INVALID_ARGUMENT;
    if (!port->byte_identified) return LT48_SAFETY_REJECTED;
    return read_byte(port, value, timeout_ms);
}

lt48_status lt48_parallel_probe_with_flags(
    lt48_parallel_port *port, unsigned timeout_ms, unsigned flags,
    lt48_reader_identity *out_identity
) {
    unsigned char banner[65] = {0};
    static const unsigned char signature[] = {0xaau, 0x55u};
    uint8_t length = 0u;
    uint8_t initial_status = 0u;
    lt48_status status;
    if (port == NULL || out_identity == NULL || timeout_ms == 0u ||
        timeout_ms > 60000u ||
        (flags & ~(LT48_PARALLEL_PROBE_LEGACY_BOOTSTRAP |
                   LT48_PARALLEL_PROBE_STATUS_NIBBLE)) != 0u ||
        flags == (LT48_PARALLEL_PROBE_LEGACY_BOOTSTRAP |
                  LT48_PARALLEL_PROBE_STATUS_NIBBLE))
        return LT48_INVALID_ARGUMENT;
    memset(out_identity, 0, sizeof(*out_identity));
    out_identity->serial_status = LT48_UNSUPPORTED;
    port->legacy_identified = 0;
    port->byte_identified = 0;
    if ((flags & LT48_PARALLEL_PROBE_STATUS_NIBBLE) != 0u) {
        status = probe_status_nibble(port, timeout_ms, out_identity);
        if (status == LT48_OK &&
            strcmp(out_identity->model, "LabTool-48") == 0 &&
            strcmp(out_identity->firmware_version, "2.20") == 0)
            port->legacy_identified = 1;
        return status;
    }
    status = lt48_parallel_get_status(port, &initial_status);
    if (status != LT48_OK) return status;
    if (getenv("LT48_PARALLEL_PROBE_TRACE"))
        fprintf(stderr, "byte probe initial status=%02x\n", initial_status);
    if ((flags & LT48_PARALLEL_PROBE_LEGACY_BOOTSTRAP) != 0u) {
        status = drive_byte(port, 0x00u, 0x0du);
        if (status == LT48_OK) status = drive_byte(port, 0x4cu, 0x07u);
        if (status == LT48_OK) status = wait_ready(port, timeout_ms);
    } else if ((initial_status & 0xa0u) != 0xa0u)
        status = wait_ready(port, timeout_ms);
    if (status != LT48_OK) return status;
    status = lt48_parallel_send_command_internal(
        port, 0x51u, signature, sizeof(signature), timeout_ms);
    /* The original 9.50 host sends a zero data byte before every read. */
    if (status == LT48_OK)
        status = write_byte(port, 0x00u, 0x07u, timeout_ms);
    if (status == LT48_OK)
        status = lt48_parallel_receive_internal(port, &length, 1u, timeout_ms);
    if (status != LT48_OK) return status;
    if (getenv("LT48_PARALLEL_PROBE_TRACE"))
        fprintf(stderr, "byte probe banner length=%02x\n", length);
    if (length < 20u || length >= sizeof(banner)) return LT48_FORMAT_ERROR;
    for (size_t i = 0u; i < length && status == LT48_OK; ++i) {
        status = write_byte(port, 0x00u, 0x07u, timeout_ms);
        if (status == LT48_OK)
            status = lt48_parallel_receive_internal(port, banner + i, 1u,
                                                    timeout_ms);
    }
    if (status != LT48_OK) return status;
    if (getenv("LT48_PARALLEL_PROBE_TRACE")) {
        fprintf(stderr, "byte probe banner:");
        for (size_t i = 0u; i < length; ++i)
            fprintf(stderr, " %02x", banner[i]);
        fprintf(stderr, "\n");
    }
    status = lt48_parse_monitor_banner_internal(banner, length, out_identity);
    if (status == LT48_OK) port->byte_identified = 1;
    return status;
}

static lt48_status monitor_ram_transfer(
    lt48_parallel_port *port, uint16_t address, const unsigned char *input,
    unsigned char *output, size_t size, unsigned timeout_ms
) {
    uint16_t length_minus_one;
    uint8_t header[7];
    lt48_status status;
    if (port == NULL || (input == NULL && output == NULL) ||
        (input != NULL && output != NULL) || size == 0u || size > 4096u ||
        address < 0x4000u || (uint32_t)address + size > 0xc000u ||
        timeout_ms == 0u || timeout_ms > 60000u)
        return LT48_INVALID_ARGUMENT;
    if (!port->legacy_identified) return LT48_SAFETY_REJECTED;
    length_minus_one = (uint16_t)(size - 1u);
    header[0] = input == NULL ? 0x3au : 0x39u;
    header[1] = 0xaau;
    header[2] = 0x55u;
    header[3] = (uint8_t)address;
    header[4] = (uint8_t)(address >> 8);
    header[5] = (uint8_t)length_minus_one;
    header[6] = (uint8_t)(length_minus_one >> 8);
    status = port->io.set_direction(port->context, 0);
    for (size_t i = 0u; i < sizeof(header) && status == LT48_OK; ++i)
        status = nibble_send(port, header[i], 1, timeout_ms);
    for (size_t i = 0u; i < size && status == LT48_OK; ++i)
        status = input == NULL ? nibble_read(port, output + i, timeout_ms) :
               nibble_send(port, input[i], 1, timeout_ms);
    if (status != LT48_OK) port->legacy_identified = 0;
    return status;
}

lt48_status lt48_parallel_monitor_ram_read(
    lt48_parallel_port *port, uint16_t address, unsigned char *out_data,
    size_t size, unsigned timeout_ms
) {
    return monitor_ram_transfer(port, address, NULL, out_data, size, timeout_ms);
}

lt48_status lt48_parallel_monitor_ram_write(
    lt48_parallel_port *port, uint16_t address, const unsigned char *data,
    size_t size, unsigned timeout_ms
) {
    return monitor_ram_transfer(port, address, data, NULL, size, timeout_ms);
}

lt48_status lt48_parallel_monitor_driver_fpga(
    lt48_parallel_port *port, const unsigned char *image,
    size_t size, unsigned timeout_ms
) {
    static const unsigned char d127_sha[32] = {
        0x8c,0x82,0x2c,0x44,0x9f,0x06,0x22,0x7d,
        0x5f,0x96,0x27,0xb4,0x55,0x59,0x30,0xfb,
        0x14,0xe7,0x28,0x40,0x66,0x21,0xaf,0x49,
        0xfb,0xc7,0x67,0xad,0x5a,0xc5,0xdb,0x42
    };
    static const unsigned char idle_sha[32] = {
        0x16,0x05,0xd6,0x10,0xbc,0x48,0xdc,0x5a,
        0x38,0x78,0xd0,0x63,0x3e,0xaa,0xf3,0x47,
        0x3b,0xc0,0x1c,0xed,0xbf,0xcf,0x1c,0xff,
        0x04,0x09,0xd3,0x3a,0xd0,0x8f,0x0b,0xab
    };
    static const unsigned char prefix[] = {0x38u,0xaau,0x55u};
    unsigned char digest[32];
    lt48_status status;
    if (port == NULL || image == NULL || size != 2778u ||
        timeout_ms == 0u || timeout_ms > 60000u)
        return LT48_INVALID_ARGUMENT;
    if (!port->legacy_identified) return LT48_SAFETY_REJECTED;
    lt48_sha256(image, size, digest);
    if (memcmp(digest, d127_sha, sizeof(digest)) != 0 &&
        memcmp(digest, idle_sha, sizeof(digest)) != 0)
        return LT48_SAFETY_REJECTED;
    status = port->io.set_direction(port->context, 0);
    for (size_t i = 0u; status == LT48_OK && i < sizeof(prefix); ++i)
        status = nibble_send(port, prefix[i], 1, timeout_ms);
    for (size_t i = 0u; status == LT48_OK && i < size; ++i)
        status = nibble_send(port, image[i], 1, timeout_ms);
    if (status != LT48_OK) port->legacy_identified = 0;
    return status;
}

lt48_status lt48_parallel_byte_driver_fpga(
    lt48_parallel_port *port, const unsigned char *image,
    size_t size, unsigned timeout_ms
) {
    static const unsigned char d127_sha[32] = {
        0x8c,0x82,0x2c,0x44,0x9f,0x06,0x22,0x7d,
        0x5f,0x96,0x27,0xb4,0x55,0x59,0x30,0xfb,
        0x14,0xe7,0x28,0x40,0x66,0x21,0xaf,0x49,
        0xfb,0xc7,0x67,0xad,0x5a,0xc5,0xdb,0x42
    };
    static const unsigned char idle_sha[32] = {
        0x16,0x05,0xd6,0x10,0xbc,0x48,0xdc,0x5a,
        0x38,0x78,0xd0,0x63,0x3e,0xaa,0xf3,0x47,
        0x3b,0xc0,0x1c,0xed,0xbf,0xcf,0x1c,0xff,
        0x04,0x09,0xd3,0x3a,0xd0,0x8f,0x0b,0xab
    };
    static const unsigned char args[] = {0xaau,0x55u};
    unsigned char digest[32];
    lt48_status status;
    if (port == NULL || image == NULL || size != 2778u ||
        timeout_ms == 0u || timeout_ms > 60000u)
        return LT48_INVALID_ARGUMENT;
    if (!port->byte_identified) return LT48_SAFETY_REJECTED;
    lt48_sha256(image, size, digest);
    if (memcmp(digest, d127_sha, sizeof(digest)) != 0 &&
        memcmp(digest, idle_sha, sizeof(digest)) != 0)
        return LT48_SAFETY_REJECTED;
    status = port->io.set_direction(port->context, 0);
    if (status == LT48_OK)
        status = lt48_parallel_send_command_internal(
            port, 0x38u, args, sizeof(args), timeout_ms);
    for (size_t i = 0u; status == LT48_OK && i < size; ++i)
        status = lt48_parallel_byte_send_data_internal(
            port, image[i], timeout_ms);
    if (status != LT48_OK) port->byte_identified = 0;
    return status;
}

lt48_status lt48_parallel_monitor_send_internal(
    lt48_parallel_port *port, uint8_t value, unsigned timeout_ms
) {
    if (port == NULL || timeout_ms == 0u || timeout_ms > 60000u)
        return LT48_INVALID_ARGUMENT;
    if (!port->legacy_identified) return LT48_SAFETY_REJECTED;
    lt48_status status = nibble_send(port, value, 1, timeout_ms);
    if (status != LT48_OK) port->legacy_identified = 0;
    return status;
}

lt48_status lt48_parallel_monitor_receive_internal(
    lt48_parallel_port *port, uint8_t *value, unsigned timeout_ms
) {
    if (port == NULL || value == NULL || timeout_ms == 0u ||
        timeout_ms > 60000u) return LT48_INVALID_ARGUMENT;
    if (!port->legacy_identified) return LT48_SAFETY_REJECTED;
    lt48_status status = nibble_read(port, value, timeout_ms);
    if (status != LT48_OK) port->legacy_identified = 0;
    return status;
}

lt48_status lt48_parallel_monitor_sample_internal(
    lt48_parallel_port *port, uint8_t *value, unsigned timeout_ms
) {
    if (port == NULL || value == NULL || timeout_ms == 0u || timeout_ms > 60000u)
        return LT48_INVALID_ARGUMENT;
    if (!port->legacy_identified) return LT48_SAFETY_REJECTED;
    lt48_status status = nibble_sample(port, value, timeout_ms);
    if (status != LT48_OK) port->legacy_identified = 0;
    return status;
}

lt48_status lt48_parallel_owner_wait_ready_internal(
    lt48_parallel_port *port, int byte_mode, unsigned timeout_ms
) {
    if (port == NULL || timeout_ms == 0u || timeout_ms > 60000u)
        return LT48_INVALID_ARGUMENT;
    if (byte_mode ? !port->byte_identified : !port->legacy_identified)
        return LT48_SAFETY_REJECTED;
    return byte_mode ? wait_ready(port, timeout_ms) :
                       wait_status(port, 0x80u, timeout_ms);
}

lt48_status lt48_parallel_monitor_receive_command_internal(
    lt48_parallel_port *port, uint8_t command, uint8_t *value,
    unsigned timeout_ms
) {
    if (port == NULL || value == NULL || timeout_ms == 0u ||
        timeout_ms > 60000u) return LT48_INVALID_ARGUMENT;
    if (!port->legacy_identified) return LT48_SAFETY_REJECTED;
    lt48_status status = nibble_read_command(port, command, value, timeout_ms);
    if (status != LT48_OK) port->legacy_identified = 0;
    return status;
}

lt48_status lt48_parallel_monitor_receive_ttl_internal(
    lt48_parallel_port *port, uint8_t command, int first, uint8_t *value,
    unsigned timeout_ms
) {
    if(port==NULL || value==NULL || (first!=0 && first!=1) ||
       timeout_ms==0u || timeout_ms>60000u)
        return LT48_INVALID_ARGUMENT;
    if(!port->legacy_identified)return LT48_SAFETY_REJECTED;
    lt48_status status=nibble_read_ttl(port,command,first,value,timeout_ms);
    if(status!=LT48_OK)port->legacy_identified=0;
    return status;
}

lt48_status lt48_parallel_monitor_payload_internal(
    lt48_parallel_port *port, uint8_t value, unsigned timeout_ms
) {
    if (port == NULL || timeout_ms == 0u || timeout_ms > 60000u)
        return LT48_INVALID_ARGUMENT;
    if (!port->legacy_identified) return LT48_SAFETY_REJECTED;
    lt48_status status = nibble_send(port, value, 0, timeout_ms);
    if (status != LT48_OK) port->legacy_identified = 0;
    return status;
}

lt48_status lt48_parallel_monitor_execution_probe(
    lt48_parallel_port *port, unsigned timeout_ms, uint8_t *out_reply
) {
    static const unsigned char code[] = {
        0x90u,0xc8u,0x00u,0x74u,0xa5u,
        0x20u,0xb2u,0xfdu,0xf0u,0x22u
    };
    static const unsigned char jump[] = {
        0x3bu,0xaau,0x55u,0x00u,0xb0u
    };
    unsigned char saved[sizeof(code)];
    uint8_t reply = 0u;
    lt48_status status, cleanup;
    if (port == NULL || out_reply == NULL || timeout_ms == 0u ||
        timeout_ms > 60000u) return LT48_INVALID_ARGUMENT;
    *out_reply = 0u;
    if (!port->legacy_identified) return LT48_SAFETY_REJECTED;
    status = lt48_parallel_monitor_ram_read(port, 0xb000u, saved,
                                             sizeof(saved), timeout_ms);
    if (status != LT48_OK) return status;
    status = lt48_parallel_monitor_ram_write(port, 0xb000u, code,
                                              sizeof(code), timeout_ms);
    for (size_t i = 0u; i < sizeof(jump) && status == LT48_OK; ++i)
        status = nibble_send(port, jump[i], 1, timeout_ms);
    if (status == LT48_OK) status = nibble_read(port, &reply, timeout_ms);
    if (status == LT48_OK) {
        *out_reply = reply;
        if (reply != 0xa5u) status = LT48_PROTOCOL_ERROR;
    } else {
        /* An uncertain transfer clears authorization. Do not send further
         * bytes blindly if the monitor stopped acknowledging the pulse. */
        port->legacy_identified = 0;
    }
    cleanup = port->legacy_identified ? lt48_parallel_monitor_ram_write(
        port, 0xb000u, saved, sizeof(saved), timeout_ms) :
        LT48_CLEANUP_FAILED;
    if (cleanup != LT48_OK) return LT48_CLEANUP_FAILED;
    return status;
}

lt48_status lt48_parallel_probe(lt48_parallel_port *port, unsigned timeout_ms,
                                lt48_reader_identity *out_identity) {
    return lt48_parallel_probe_with_flags(port, timeout_ms, 0u, out_identity);
}

#ifdef __linux__
typedef struct ppdev_context {
    int fd;
} ppdev_context;

static lt48_status errno_status(int error) {
    switch (error) {
    case EBUSY: case EAGAIN: return LT48_BUSY;
    case EACCES: case EPERM: return LT48_PERMISSION_DENIED;
    case ENOENT: case ENODEV: case ENXIO: return LT48_NOT_FOUND;
    case ENOTTY: case EOPNOTSUPP: return LT48_UNSUPPORTED;
    case ETIMEDOUT: return LT48_TIMEOUT;
    default: return LT48_FILE_ERROR;
    }
}

static lt48_status read_status(void *context, uint8_t *value) {
    return ioctl(((ppdev_context *)context)->fd, PPRSTATUS, value) == 0 ?
           LT48_OK : errno_status(errno);
}

static lt48_status write_control(void *context, uint8_t value) {
    return ioctl(((ppdev_context *)context)->fd, PPWCONTROL, &value) == 0 ?
           LT48_OK : errno_status(errno);
}

static lt48_status write_data(void *context, uint8_t value) {
    return ioctl(((ppdev_context *)context)->fd, PPWDATA, &value) == 0 ?
           LT48_OK : errno_status(errno);
}

static lt48_status read_data(void *context, uint8_t *value) {
    return ioctl(((ppdev_context *)context)->fd, PPRDATA, value) == 0 ?
           LT48_OK : errno_status(errno);
}

static lt48_status set_direction(void *context, int input) {
    return ioctl(((ppdev_context *)context)->fd, PPDATADIR, &input) == 0 ?
           LT48_OK : errno_status(errno);
}

static void close_ppdev(void *context) {
    ppdev_context *backend = context;
    (void)ioctl(backend->fd, PPRELEASE);
    (void)close(backend->fd);
    free(backend);
}

lt48_status lt48_parallel_open(const char *path, lt48_parallel_port **out_port) {
    static const lt48_parallel_byte_io io = {
        read_status, write_control, write_data, read_data,
        set_direction, close_ppdev
    };
    ppdev_context *backend;
    struct stat info;
    unsigned modes = 0u;
    int mode = IEEE1284_MODE_BYTE;
    int delegated = 0;
    lt48_status status;
    if (path == NULL || out_port == NULL || path[0] == '\0')
        return LT48_INVALID_ARGUMENT;
    *out_port = NULL;
    backend = calloc(1u, sizeof(*backend));
    if (backend == NULL) return LT48_NO_MEMORY;
    backend->fd = open(path, O_RDWR | O_CLOEXEC | O_NONBLOCK);
    if (backend->fd < 0) {
        status = errno_status(errno);
        free(backend);
        return status;
    }
    if (fstat(backend->fd, &info) != 0 || !S_ISCHR(info.st_mode)) {
        (void)close(backend->fd);
        free(backend);
        return LT48_UNSUPPORTED;
    }
    if (ioctl(backend->fd, PPCLAIM) != 0) {
        status = errno_status(errno);
        (void)close(backend->fd);
        free(backend);
        return status;
    }
    if (ioctl(backend->fd, PPGETMODES, &modes) != 0)
        status = errno_status(errno);
    else if ((modes & (PARPORT_MODE_PCSPP | PARPORT_MODE_TRISTATE)) !=
             (PARPORT_MODE_PCSPP | PARPORT_MODE_TRISTATE))
        status = LT48_UNSUPPORTED;
    else if (ioctl(backend->fd, PPSETMODE, &mode) != 0)
        status = errno_status(errno);
    else {
        delegated = 1;
        status = lt48_parallel_open_mock_internal(&io, backend, out_port);
    }
    if (status != LT48_OK && !delegated)
        close_ppdev(backend);
    return status;
}
#else
lt48_status lt48_parallel_open(const char *path, lt48_parallel_port **out_port) {
    (void)path;
    if (out_port != NULL) *out_port = NULL;
    return LT48_UNSUPPORTED;
}
#endif
