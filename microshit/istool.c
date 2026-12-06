/*
 * istool — InstallShield single-image installer inspector for LabTool-48UXP
 * media, written for the Free48 install pipeline.
 *
 * The 14.40 "LT48UXP_*_WIN10.exe" installers embed their payload as InstallShield
 * "ISc(" cabinets (version 0x04000898) plus an unencrypted outer media map: one
 * record per file with plain size, compressed size, absolute file offset and the
 * MD5 of the *uncompressed* content. This tool reads that outer map so the
 * install script can pin, verify and audit every file it stages — without
 * running the installer and without any external unpacker.
 *
 * Only the inventory is decoded here. The cabinet payload streams use a
 * payload codec is not implemented here. Supply a tree extracted from the
 * installer separately; istool inspects media records for verification.
 * See install/README.md.
 *
 * Commands:
 *   istool map <exe>                  print all media-map records
 *   istool count <exe>                print record count
 *   istool has-md5 <exe> <md5hex>     exit 0 when that content md5 is mapped
 *   istool identify <exe> <md5hex>... exit 0 when every md5 is mapped
 *
 * This tool reads files and writes diagnostics; it never executes the input.
 */
#include <errno.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ISCAB_MAGIC UINT32_C(0x28635349) /* "ISc(" */
#define ISCAB_VERSION UINT32_C(0x04000898)
#define MAX_RECORDS 4096u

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
            rd32(data + i + 4) == ISCAB_VERSION)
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

int main(int argc, char **argv) {
    media_record records[MAX_RECORDS];
    long file_size = 0;
    unsigned char *data;
    size_t count;
    int cabs;
    if (argc < 3) {
        fprintf(stderr,
                "usage: %s map <exe> | count <exe> | has-md5 <exe> <md5> | "
                "identify <exe> <md5>...\n",
                argv[0]);
        return 2;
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
