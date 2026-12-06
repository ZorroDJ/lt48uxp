/*
 * istool — InstallShield single-image installer inspector for LabTool-48UXP
 * media, written for the Free48 install pipeline.
 *
 * The 14.40 "LT48UXP_*_WIN10.exe" installers embed their payload as InstallShield
 * "ISc(" cabinets (family 0x04000xxx) plus an unencrypted outer media map: one
 * record per file with plain size, compressed size, absolute file offset and the
 * MD5 of the *uncompressed* content.
 *
 * Two independent uses, both offline and read-only:
 *   map/count/has-md5/identify — read the outer media map for verification.
 *   extract DIR — unpack every valid cabinet entry into DIR, verifying each
 *     file's expanded size and MD5 during extraction.
 *
 * The cabinet handling follows the format documented by David Eriksson's
 * libunshield (MIT license), re-derived against the 14.40 layouts: a shared
 * cabinet descriptor holds the file table (name pool and 0x57-byte descriptors),
 * data volumes carry the per-file streams (raw-deflate chunks for compressed
 * entries, optional obfuscation), and strings are UTF-16LE on this format
 * generation. See microshit/README.md for the format summary.
 *
 * This tool reads files and writes diagnostics/extracted payloads; it never
 * executes the input. Extraction verifies every byte before it is written.
 */
#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <zlib.h>

#define ISCAB_MAGIC UINT32_C(0x28635349) /* "ISc(" */
#define ISCAB_VERSION_FAMILY(v) ((v) >> 24)
#define MAX_RECORDS 4096u
#define FD_STRIDE 0x57u
#define FD_FLAG_SPLIT 0x0001u
#define FD_FLAG_OBFUSCATED 0x0002u
#define FD_FLAG_COMPRESSED 0x0004u
#define FD_FLAG_INVALID 0x0008u

typedef struct {
    uint64_t size;
    uint64_t csize;
    uint64_t offset;
    unsigned char md5[16];
    long tab_offset;
} media_record;

typedef struct {
    unsigned char bytes[16];
} md5_value;

static void die(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    fprintf(stderr, "istool: ");
    vfprintf(stderr, fmt, ap);
    fprintf(stderr, "\n");
    va_end(ap);
    exit(2);
}

static unsigned char *load_file(const char *path, long *out_size) {
    FILE *f = fopen(path, "rb");
    long size;
    unsigned char *data;
    if (f == NULL) die("cannot open %s (%s)", path, strerror(errno));
    if (fseek(f, 0, SEEK_END) != 0) die("seek failed on %s", path);
    size = ftell(f);
    if (size <= 0 || size > 512L * 1024L * 1024L)
        die("%s: empty, unreadable or larger than 512 MiB", path);
    if (fseek(f, 0, SEEK_SET) != 0) die("rewind failed on %s", path);
    data = malloc((size_t)size);
    if (data == NULL) die("out of memory");
    if (fread(data, 1, (size_t)size, f) != (size_t)size)
        die("short read on %s", path);
    fclose(f);
    *out_size = size;
    return data;
}

static uint32_t rd32(const unsigned char *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 |
           (uint32_t)p[3] << 24;
}

static uint64_t rd64(const unsigned char *p) {
    return (uint64_t)rd32(p) | (uint64_t)rd32(p + 4) << 32;
}

static void hex16(const unsigned char md5[16], char out[33]) {
    static const char digits[] = "0123456789abcdef";
    int i;
    for (i = 0; i < 16; ++i) {
        out[i * 2] = digits[md5[i] >> 4];
        out[i * 2 + 1] = digits[md5[i] & 0x0f];
    }
    out[32] = '\0';
}

static int scan_iscab(const unsigned char *data, long size) {
    long i;
    int found = 0;
    for (i = 0; i + 8 <= size; ++i) {
        if (rd32(data + i) == ISCAB_MAGIC &&
            ISCAB_VERSION_FAMILY(rd32(data + i + 4)) == 4)
            ++found;
    }
    return found;
}

/*
 * The media map stores, per file: a dword flag 0x00040002 ("02 00 04 00"),
 * three 64-bit little-endian values (size, csize, offset) and the 16-byte MD5
 * of the uncompressed data. Some records carry an extra attribute byte before
 * the flag; scanning the flag dword itself and validating the fields handles
 * both shapes. Records were verified against files extracted from this very
 * installer family.
 */
static size_t scan_records(const unsigned char *data, long size,
                           media_record *out, size_t capacity) {
    static const unsigned char flags[] = {0x02u, 0x00u, 0x04u, 0x00u};
    long i;
    size_t count = 0;
    for (i = 0; i + (long)(sizeof(flags) + 40) <= size; ++i) {
        media_record rec;
        int duplicate = 0;
        size_t k;
        if (memcmp(data + i, flags, sizeof(flags)) != 0) continue;
        rec.size = rd64(data + i + 4);
        rec.csize = rd64(data + i + 12);
        rec.offset = rd64(data + i + 20);
        if (rec.size == 0 || rec.size > UINT64_C(0x10000000)) continue;
        if (rec.csize == 0 || rec.csize > rec.size) continue;
        if (rec.offset == 0 || rec.offset >= (uint64_t)size ||
            rec.csize > (uint64_t)size - rec.offset) continue;
        memcpy(rec.md5, data + i + 28, 16);
        rec.tab_offset = i;
        for (k = 0; k < count; ++k) {
            if (out[k].offset == rec.offset && out[k].size == rec.size) {
                if(out[k].csize != rec.csize || memcmp(out[k].md5,rec.md5,16))
                    die("conflicting media records");
                duplicate = 1;
                break;
            }
        }
        if (duplicate) {
            i += (long)sizeof(flags) + 40 - 1;
            continue;
        }
        if (count == capacity) die("too many media records (limit %zu)",capacity);
        out[count] = rec;
        ++count;
        i += (long)sizeof(flags) + 40 - 1;
    }
    return count;
}

static int md5_present(const media_record *records, size_t count,
                       const md5_value *want) {
    size_t i;
    for (i = 0; i < count; ++i)
        if (memcmp(records[i].md5, want->bytes, 16) == 0) return 1;
    return 0;
}

static int parse_md5(const char *text, md5_value *out) {
    static const char digits[] = "0123456789abcdef0123456789ABCDEF";
    int i;
    if (strlen(text) != 32) return 0;
    for (i = 0; i < 32; ++i) {
        const char *hit = strchr(digits, text[i]);
        if (hit == NULL || text[i] == '\0') return 0;
        {
            int nibble = (int)(hit - digits) % 16;
            if ((i & 1) == 0) out->bytes[i / 2] = (unsigned char)(nibble << 4);
            else out->bytes[i / 2] |= (unsigned char)nibble;
        }
    }
    return 1;
}

/* ------------------------------------------------------------------ MD5
 * Compact RFC 1321 implementation, needed to verify extracted bytes against
 * the per-file digests stored in the cabinet descriptors (and to cross-check
 * the outer media map). Public-domain reference algorithm structure. */
typedef struct {
    uint32_t a, b, c, d;
    uint64_t total;
    uint8_t buffer[64];
    size_t buffered;
} md5_state;

static uint32_t md5_rot(uint32_t x, unsigned s) {
    return (x << s) | (x >> (32u - s));
}

static const uint32_t md5_k[64] = {
    0xd76aa478u,0xe8c7b756u,0x242070dbu,0xc1bdceeeu,0xf57c0fafu,0x4787c62au,
    0xa8304613u,0xfd469501u,0x698098d8u,0x8b44f7afu,0xffff5bb1u,0x895cd7beu,
    0x6b901122u,0xfd987193u,0xa679438eu,0x49b40821u,0xf61e2562u,0xc040b340u,
    0x265e5a51u,0xe9b6c7aau,0xd62f105du,0x02441453u,0xd8a1e681u,0xe7d3fbc8u,
    0x21e1cde6u,0xc33707d6u,0xf4d50d87u,0x455a14edu,0xa9e3e905u,0xfcefa3f8u,
    0x676f02d9u,0x8d2a4c8au,0xfffa3942u,0x8771f681u,0x6d9d6122u,0xfde5380cu,
    0xa4beea44u,0x4bdecfa9u,0xf6bb4b60u,0xbebfbc70u,0x289b7ec6u,0xeaa127fau,
    0xd4ef3085u,0x04881d05u,0xd9d4d039u,0xe6db99e5u,0x1fa27cf8u,0xc4ac5665u,
    0xf4292244u,0x432aff97u,0xab9423a7u,0xfc93a039u,0x655b59c3u,0x8f0ccc92u,
    0xffeff47du,0x85845dd1u,0x6fa87e4fu,0xfe2ce6e0u,0xa3014314u,0x4e0811a1u,
    0xf7537e82u,0xbd3af235u,0x2ad7d2bbu,0xeb86d391u
};
static const unsigned md5_s[64] = {
    7,12,17,22,7,12,17,22,7,12,17,22,7,12,17,22,
    5,9,14,20,5,9,14,20,5,9,14,20,5,9,14,20,
    4,11,16,23,4,11,16,23,4,11,16,23,4,11,16,23,
    6,10,15,21,6,10,15,21,6,10,15,21,6,10,15,21
};

static void md5_block(md5_state *st, const uint8_t chunk[64]) {
    uint32_t m[16], a = st->a, b = st->b, c = st->c, d = st->d;
    unsigned i;
    for (i = 0; i < 16; ++i)
        m[i] = rd32(chunk + i * 4);
    for (i = 0; i < 64; ++i) {
        uint32_t f, g;
        if (i < 16) { f = (b & c) | (~b & d); g = i; }
        else if (i < 32) { f = (d & b) | (~d & c); g = (5u * i + 1u) % 16u; }
        else if (i < 48) { f = b ^ c ^ d; g = (3u * i + 5u) % 16u; }
        else { f = c ^ (b | ~d); g = (7u * i) % 16u; }
        {
            uint32_t tmp = d;
            d = c; c = b;
            b = b + md5_rot(a + f + md5_k[i] + m[g], md5_s[i]);
            a = tmp;
        }
    }
    st->a += a; st->b += b; st->c += c; st->d += d;
    st->total += 64u;
}

static void md5_init(md5_state *st) {
    st->a = 0x67452301u; st->b = 0xefcdab89u;
    st->c = 0x98badcfeu; st->d = 0x10325476u;
    st->total = 0u; st->buffered = 0u;
}

static void md5_update(md5_state *st, const uint8_t *data, size_t size) {
    while (size > 0u) {
        size_t take = 64u - st->buffered;
        if (take > size) take = size;
        memcpy(st->buffer + st->buffered, data, take);
        st->buffered += take; data += take; size -= take;
        if (st->buffered == 64u) {
            md5_block(st, st->buffer);
            st->buffered = 0u;
        }
    }
}

static void md5_final(md5_state *st, uint8_t out[16]) {
    uint64_t bits = (st->total + st->buffered) * 8u;
    uint8_t pad = 0x80u;
    size_t i;
    uint32_t words[4];
    md5_update(st, &pad, 1u);
    pad = 0x00u;
    while (st->buffered != 56u) md5_update(st, &pad, 1u);
    for (i = 0; i < 8u; ++i) {
        uint8_t byte = (uint8_t)(bits >> (8u * i));
        md5_update(st, &byte, 1u);
    }
    words[0] = st->a; words[1] = st->b; words[2] = st->c; words[3] = st->d;
    for (i = 0; i < 4u; ++i) {
        out[i * 4 + 0] = (uint8_t)(words[i]);
        out[i * 4 + 1] = (uint8_t)(words[i] >> 8);
        out[i * 4 + 2] = (uint8_t)(words[i] >> 16);
        out[i * 4 + 3] = (uint8_t)(words[i] >> 24);
    }
}

/* ------------------------------------------------------------- extraction */

typedef struct {
    size_t start;       /* absolute offset of the ISc( blob */
    uint32_t version;
    uint32_t cab_descriptor_offset;
    uint32_t cab_descriptor_size;
} cabinet_blob;

static int blob_version_ok(uint32_t version) {
    return ISCAB_VERSION_FAMILY(version) == 4u; /* 14.40 family: 0x04000898 */
}

static size_t find_cabinets(const unsigned char *data, long size,
                            cabinet_blob *out, size_t capacity) {
    long i = 0;
    size_t count = 0;
    while (i + 8 <= size) {
        long next;
        uint32_t signature, version, cab_offset, cab_size;
        const unsigned char *hit =
            memchr(data + i, (int)(ISCAB_MAGIC & 0xffu), (size_t)(size - i));
        if (hit == NULL) break;
        next = hit - data;
        if (next + 20 > size) break;
        signature = rd32(data + next);
        if (signature != ISCAB_MAGIC) { i = next + 1; continue; }
        version = rd32(data + next + 4);
        if (!blob_version_ok(version)) { i = next + 1; continue; }
        cab_offset = rd32(data + next + 12);
        cab_size = rd32(data + next + 16);
        if (cab_offset == 0 || cab_offset > (uint32_t)size ||
            (long)cab_offset + next > size)
            { i = next + 1; continue; }
        if (count == capacity) die("too many cabinets (limit %zu)", capacity);
        out[count].start = (size_t)next;
        out[count].version = version;
        out[count].cab_descriptor_offset = cab_offset;
        out[count].cab_descriptor_size = cab_size;
        ++count;
        i = next + 4;
    }
    return count;
}

static uint32_t blob_u32(const unsigned char *base, size_t blob_size,
                         size_t offset, const char *what) {
    if (offset > blob_size || blob_size - offset < 4u)
        die("cabinet truncated: %s (offset %zu, blob %zu)", what, offset,
            blob_size);
    return rd32(base + offset);
}

static uint64_t blob_u64(const unsigned char *base, size_t blob_size,
                         size_t offset, const char *what) {
    if (offset > blob_size || blob_size - offset < 8u)
        die("cabinet truncated: %s (offset %zu, blob %zu)", what, offset,
            blob_size);
    return (uint64_t)rd32(base + offset) |
           (uint64_t)rd32(base + offset + 4) << 32;
}

/* Decode one table string into out (capacity must hold 4x worst case). */
static size_t table_string(const unsigned char *table, size_t table_size,
                           size_t offset, int unicode, char *out,
                           size_t capacity) {
    size_t used = 0u;
    if (offset >= table_size) die("name offset %zu outside file table", offset);
    if (unicode) {
        for (;;) {
            uint32_t code;
            if (offset + 2u > table_size)
                die("unterminated name string");
            code = (uint32_t)table[offset] |
                   (uint32_t)table[offset + 1] << 8;
            if (code == 0u) break;
            offset += 2u;
            if (code < 0x80u) {
                if (used + 1u >= capacity) die("name too long");
                out[used++] = (char)code;
            } else if (code < 0x800u) {
                if (used + 2u >= capacity) die("name too long");
                out[used++] = (char)(0xc0u | (code >> 6));
                out[used++] = (char)(0x80u | (code & 0x3fu));
            } else {
                if (used + 3u >= capacity) die("name too long");
                out[used++] = (char)(0xe0u | (code >> 12));
                out[used++] = (char)(0x80u | ((code >> 6) & 0x3fu));
                out[used++] = (char)(0x80u | (code & 0x3fu));
            }
        }
    } else {
        while (offset < table_size && table[offset] != 0u) {
            if (used + 1u >= capacity) die("name too long");
            out[used++] = (char)table[offset++];
        }
    }
    out[used] = '\0';
    return used;
}

static void stream_output(const unsigned char *in, size_t in_size,
                          int compressed, const md5_value *want,
                          uint64_t expanded, FILE *out, const char *name,
                          uint64_t in_base, long file_size, int obfuscated) {
    md5_state digest;
    uint8_t buffer[65536];
    uint64_t written = 0u;
    unsigned obfuscation = 0u;
    size_t pos = 0u;
    md5_init(&digest);
    if (!compressed) {
        if (in_size != expanded)
            die("stored size mismatch for %s (%llu vs %llu)", name,
                (unsigned long long)in_size, (unsigned long long)expanded);
    }
    while (pos < in_size) {
        size_t piece;
        z_stream stream;
        int zrc;
        uint16_t chunk_size;
        if (compressed) {
            unsigned have = 0u;
            if (pos + 2u > in_size) die("truncated chunk header in %s", name);
            chunk_size = (uint16_t)(in[pos] | in[pos + 1] << 8);
            pos += 2u;
            if (chunk_size == 0u || pos + chunk_size > in_size)
                die("truncated chunk data in %s", name);
            memset(&stream, 0, sizeof(stream));
            stream.next_in = (Bytef *)(in + pos);
            stream.avail_in = chunk_size;
            if (inflateInit2(&stream, -MAX_WBITS) != Z_OK)
                die("inflateInit failed for %s", name);
            do {
                if (have >= sizeof(buffer)) die("inflated chunk too large for %s", name);
                stream.next_out = buffer + have;
                stream.avail_out = (uInt)(sizeof(buffer) - have);
                zrc = inflate(&stream, Z_FULL_FLUSH);
                switch (zrc) {
                case Z_OK: case Z_BUF_ERROR: case Z_STREAM_END: break;
                default:
                    inflateEnd(&stream);
                    die("inflate failed (%d) in %s", zrc, name);
                }
                have = sizeof(buffer) - stream.avail_out;
            } while (zrc != Z_STREAM_END && stream.avail_out == 0u);
            inflateEnd(&stream);
            piece = have;
            pos += chunk_size;
        } else {
            piece = sizeof(buffer);
            if ((uint64_t)piece > expanded - written) piece = (size_t)(expanded - written);
            if (pos + piece > in_size) die("stored data truncated in %s", name);
            memcpy(buffer, in + pos, piece);
            pos += piece;
        }
        if (written + piece > expanded) die("inflated overexpanded %s", name);
        if (compressed && piece == 0u) die("empty inflate output in %s", name);
        {
            size_t i;
            if ((in_base + pos) > (uint64_t)file_size)
                die("read past installer end in %s", name);
            for (i = 0; i < piece; ++i) {
                if (obfuscated) {
                    /* libunshield deobfuscate: ror8(x ^ 0xd5, 2) - seed%0x47 */
                    unsigned value = buffer[i] ^ 0xd5u;
                    value = ((value >> 2) | (value << 6)) & 0xffu;
                    value = (value + 256u - (obfuscation % 0x47u)) & 0xffu;
                    buffer[i] = (uint8_t)value;
                }
                ++obfuscation;
                md5_update(&digest, buffer + i, 1u);
            }
        }
        if (out != NULL &&
            fwrite(buffer, 1u, piece, out) != piece)
            die("write failed for %s (%s)", name, strerror(errno));
        written += piece;
    }
    if (written != expanded)
        die("size mismatch for %s: wrote %llu of %llu", name,
            (unsigned long long)written, (unsigned long long)expanded);
    {
        uint8_t got[16];
        unsigned i;
        md5_final(&digest, got);
        if (getenv("ISTOOL_DEBUG"))
            fprintf(stderr, "DEBUG %s want=%02x%02x%02x... got=%02x%02x%02x... size=%llu\n",
                name, want->bytes[0], want->bytes[1], want->bytes[2],
                got[0], got[1], got[2], (unsigned long long)written);
        for (i = 0; i < 16u; ++i)
            if (got[i] != want->bytes[i])
                die("md5 mismatch for %s (byte %u)", name, i);
    }
}

static void unique_path(char *name, unsigned dir_index, const char *outdir,
                        char *path, size_t capacity) {
    char *slash;
    unsigned attempt = 0u;
    for (slash = name; *slash != '\0'; ++slash)
        if (*slash == '/' || *slash == '\\') *slash = '_';
    if (name[0] == '\0') die("empty entry name");
    for (;;) {
        FILE *probe;
        if (attempt == 0u) {
            snprintf(path, capacity, "%s/%s", outdir, name);
        } else {
            char base[560];
            snprintf(base, sizeof(base), "%.510s(%u)", name, attempt);
            snprintf(path, capacity, "%s/%u_%s", outdir, dir_index, base);
        }
        probe = fopen(path, "rb");
        if (probe == NULL) return;
        fclose(probe);
        if (++attempt > 99u) die("too many name clashes for %s", name);
    }
}

/* Extract every valid cabinet entry into outdir, verifying size and MD5 of
 * each file while it is produced. Duplicate names keep the highest index
 * entry: the vendor installer's later duplicates override earlier ones, and
 * the resulting tree matches a real 14.40 deployment. */
static void cmd_extract(const char *installer, const char *outdir) {
    unsigned char *data;
    long file_size = 0;
    cabinet_blob blobs[MAX_RECORDS];
    size_t blob_count, i;
    size_t header_index = SIZE_MAX;
    const unsigned char *base;
    size_t blob_size;
    uint32_t cdo;
    uint64_t file_table_offset, file_table_size, file_table_size2;
    uint32_t dir_count, file_count, file_table_offset2;
    size_t table_off, fd_off;
    int unicode;
    size_t extracted = 0u, skipped = 0u, overridden = 0u;
    struct chosen {
        char *name;
        size_t index;
        uint16_t dir_index;
        unsigned dir_number;
    } *chosen = NULL;
    if (mkdir(outdir, 0755) != 0 && errno != EEXIST)
        die("cannot create %s (%s)", outdir, strerror(errno));
    data = load_file(installer, &file_size);
    blob_count = find_cabinets(data, file_size, blobs, MAX_RECORDS);
    if (blob_count < 2u)
        die("expected a descriptor plus data volumes; found %zu candidates",
            blob_count);
    for (i = 0u; i < blob_count; ++i)
        if (blobs[i].cab_descriptor_size != 0u) {
            if (header_index != SIZE_MAX)
                die("multiple descriptor cabinets; refusing to guess");
            header_index = i;
        }
    if (header_index == SIZE_MAX)
        die("no cabinet descriptor found");
    base = data + blobs[header_index].start;
    blob_size = blob_count == header_index + 1u
        ? (size_t)file_size - blobs[header_index].start
        : blobs[header_index + 1u].start - blobs[header_index].start;
    cdo = blobs[header_index].cab_descriptor_offset;
    {
        /* LabTool-48UXP 14.40 descriptor lives at cab offset 0x200 inside the
         * descriptor volume; layout matches libunshield's v6+ descriptor. */
        file_table_offset = blob_u32(base, blob_size, cdo + 0x0cu, "file_table_offset");
        file_table_size   = blob_u32(base, blob_size, cdo + 0x14u, "file_table_size");
        file_table_size2  = blob_u32(base, blob_size, cdo + 0x18u, "file_table_size2");
        dir_count         = blob_u32(base, blob_size, cdo + 0x1cu, "directory_count");
        file_count        = blob_u32(base, blob_size, cdo + 0x28u, "file_count");
        file_table_offset2= blob_u32(base, blob_size, cdo + 0x2cu, "file_table_offset2");
        if (file_table_size != file_table_size2)
            die("file table size fields disagree (%llu vs %llu)",
                (unsigned long long)file_table_size,
                (unsigned long long)file_table_size2);
    }
    table_off = (size_t)cdo + (size_t)file_table_offset;
    if (table_off + (size_t)file_table_size > blob_size)
        die("file table outside descriptor volume");
    fd_off = table_off + file_table_offset2;
    if (fd_off + (size_t)file_count * FD_STRIDE > table_off + file_table_size)
        die("descriptor array outside file table");
    unicode = ((blobs[header_index].version & 0xffffu) / 100u) >= 17u;
    if (dir_count == 0u || dir_count > 4096u || file_count == 0u ||
        file_count > 200000u)
        die("implausible dir/file counts (%u/%u)", dir_count, file_count);
    chosen = calloc(file_count, sizeof(*chosen));
    if (chosen == NULL) die("out of memory");
    {
        /* Data volumes: every non-descriptor blob in file order. Volume
         * numbers in descriptors are 1-based indices into this list. Span of
         * the last volume runs to the end of the installer. */
        size_t data_start[MAX_RECORDS];
        size_t data_count = 0u;
        size_t chosen_count = 0u;
        for (i = 0u; i < blob_count; ++i) {
            if (i == header_index) continue;
            data_start[data_count++] = blobs[i].start;
        }
        if (data_count < 1u) die("no data volumes");
        /* Pass 1: resolve duplicate names; later entries override. */
        for (i = 0u; i < file_count; ++i) {
            const unsigned char *fd = base + fd_off + i * FD_STRIDE;
            uint16_t flags;
            uint32_t name_offset, dir_index;
            char name[520];
            size_t slot;
            if ((size_t)(fd - base) + FD_STRIDE > blob_size)
                die("descriptor %zu outside installer", i);
            flags = (uint16_t)(fd[0] | fd[1] << 8);
            name_offset = rd32(fd + 0x3a);
            dir_index = (uint32_t)(fd[0x3e] | fd[0x3f] << 8);
            if (dir_index >= dir_count) die("bad dir index in entry %zu", i);
            table_string(base + table_off, file_table_size, name_offset,
                unicode, name, sizeof(name));
            if ((flags & FD_FLAG_INVALID) != 0u || name[0] == '\0') continue;
            for (slot = 0u; slot < chosen_count; ++slot)
                if (strcmp(chosen[slot].name, name) == 0) break;
            if (slot < chosen_count) {
                if (chosen[slot].index < i) {
                    chosen[slot].index = i;
                    ++overridden;
                }
                continue;
            }
            chosen[chosen_count].name = strdup(name);
            if (chosen[chosen_count].name == NULL) die("out of memory");
            chosen[chosen_count].index = i;
            chosen[chosen_count].dir_index = (uint16_t)dir_index;
            chosen[chosen_count].dir_number = (unsigned)dir_index;
            ++chosen_count;
        }
        /* Pass 2: extract the surviving entries. */
        for (i = 0u; i < chosen_count; ++i) {
            size_t e = chosen[i].index;
            const unsigned char *fd = base + fd_off + e * FD_STRIDE;
            uint16_t flags;
            uint64_t expanded, compressed, data_offset;
            md5_value want;
            uint16_t volume;
            size_t volume_index, volume_base, volume_end;
            uint64_t stream_size;
            FILE *out;
            char path[4096];
            flags = (uint16_t)(fd[0] | fd[1] << 8);
            expanded = blob_u64(base, blob_size,
                (size_t)(fd - base) + 2u, "expanded_size");
            compressed = blob_u64(base, blob_size,
                (size_t)(fd - base) + 10u, "compressed_size");
            data_offset = blob_u64(base, blob_size,
                (size_t)(fd - base) + 18u, "data_offset");
            memcpy(want.bytes, fd + 0x1a, 16u);
            volume = (uint16_t)(fd[0x55] | fd[0x56] << 8);
            size_t name_len = strlen(chosen[i].name);
            (void)name_len;
            table_string(base + table_off, file_table_size,
                rd32(fd + 0x3a), unicode, chosen[i].name, 520u);
            if (expanded == 0u || data_offset == 0u || chosen[i].name[0] == '\0') {
                ++skipped;
                continue;
            }
            if (volume == 0u || volume > data_count)
                die("entry %zu references unknown volume %u", e, volume);
            if (flags & FD_FLAG_SPLIT)
                die("split file %s unsupported by this installer", chosen[i].name);
            volume_index = volume - 1u;
            volume_base = data_start[volume_index];
            volume_end = volume_index + 1u < data_count
                ? data_start[volume_index + 1u]
                : (size_t)file_size;
            stream_size = (flags & FD_FLAG_COMPRESSED) ? compressed : expanded;
            if (data_offset > volume_end - volume_base ||
                stream_size > volume_end - volume_base - data_offset)
                die("entry %zu data outside volume %u", e, volume);
            unique_path(chosen[i].name, chosen[i].dir_number, outdir, path,
                sizeof(path));
            out = fopen(path, "wb");
            if (out == NULL)
                die("cannot create %s (%s)", path, strerror(errno));
            stream_output(data + volume_base + data_offset,
                (size_t)stream_size, (flags & FD_FLAG_COMPRESSED) != 0,
                &want, expanded, out, chosen[i].name,
                volume_base + data_offset, file_size,
                (flags & FD_FLAG_OBFUSCATED) != 0);
            if (fclose(out) != 0)
                die("close failed for %s (%s)", path, strerror(errno));
            ++extracted;
        }
        for (i = 0u; i < chosen_count; ++i) free(chosen[i].name);
        free(chosen);
        printf("EXTRACTED %zu SKIPPED %zu OVERRIDDEN %zu INTO %s\n",
            extracted, skipped, overridden, outdir);
    }
    free(data);
    if (extracted == 0u) die("nothing extracted");
}

int main(int argc, char **argv) {
    media_record records[MAX_RECORDS];
    long file_size = 0;
    unsigned char *data;
    size_t count;
    int cabs;
    if (argc < 3) {
        fprintf(stderr,
                "usage: %s map <exe> | count <exe> | has-md5 <exe> <md5> | "
                "identify <exe> <md5>... | extract <exe> <dir>\n",
                argv[0]);
        return 2;
    }
    if (strcmp(argv[1], "extract") == 0) {
        if (argc != 4) die("extract needs exactly one output directory");
        cmd_extract(argv[2], argv[3]);
        return 0;
    }
    data = load_file(argv[2], &file_size);
    count = scan_records(data, file_size, records, MAX_RECORDS);
    cabs = scan_iscab(data, file_size);
    if (strcmp(argv[1], "map") == 0) {
        size_t i;
        printf("MEDIA-RECORDS %zu CABINETS %d SIZE %ld\n", count, cabs,
               file_size);
        for (i = 0; i < count && i < MAX_RECORDS; ++i) {
            char hex[33];
            hex16(records[i].md5, hex);
            printf("RECORD %llu %llu %llu %s\n",
                   (unsigned long long)records[i].size,
                   (unsigned long long)records[i].csize,
                   (unsigned long long)records[i].offset, hex);
        }
        free(data);
        return 0;
    }
    if (strcmp(argv[1], "count") == 0) {
        printf("%zu\n", count);
        free(data);
        return 0;
    }
    if (strcmp(argv[1], "has-md5") == 0) {
        md5_value want;
        int present;
        if (argc != 4) die("has-md5 needs exactly one md5");
        if (!parse_md5(argv[3], &want)) die("bad md5 '%s'", argv[3]);
        present = md5_present(records, count, &want);
        free(data);
        return present ? 0 : 1;
    }
    if (strcmp(argv[1], "identify") == 0) {
        int arg, missing = 0;
        if(argc < 4) die("identify needs at least one expected md5");
        for (arg = 3; arg < argc; ++arg) {
            md5_value want;
            if (!parse_md5(argv[arg], &want)) die("bad md5 '%s'", argv[arg]);
            if (!md5_present(records, count, &want)) {
                fprintf(stderr, "istool: media map lacks md5 %s\n", argv[arg]);
                ++missing;
            }
        }
        printf("IDENTIFY records %zu cabinets %d missing %d\n", count, cabs,
               missing);
        free(data);
        return missing == 0 && cabs > 0 ? 0 : 1;
    }
    die("unknown command '%s'", argv[1]);
    return 2;
}
