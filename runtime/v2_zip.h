/* Lumel 2.0 runtime: standard ZIP archives (stored and DEFLATE).
 *
 * This header is embedded after v2_a.h..v2_e.h by the 2.0 compiler. It exposes
 * one builtin dispatcher, lm2_zip_builtin, for these builtins:
 *   zip_create, zip_list, zip_read_text, zip_read_bytes, zip_extract.
 *
 * Written in plain C11 with no zlib or external commands. Reading supports
 * method 0 (stored) and method 8 (DEFLATE: stored, fixed and dynamic Huffman
 * blocks). Writing uses method 0. ZIP64, encryption and multi-disk archives
 * are rejected with clear errors.
 */
#ifndef LM2_ZIP_H
#define LM2_ZIP_H
#include <errno.h>

#define ZIP_MAX_ARCHIVE_BYTES   (512u * 1024u * 1024u)
#define ZIP_MAX_ENTRY_UNCOMP    (256u * 1024u * 1024u)
#define ZIP_MAX_EXTRACT_TOTAL   (512u * 1024u * 1024u)
#define ZIP_MAX_ENTRIES         200000u

static void zip_die(const char* fmt, ...) {
    char msg[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);
    msg[sizeof(msg) - 1] = 0;
    lm_die(msg);
}

static uint16_t zip_rd16(const unsigned char* p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}
static uint32_t zip_rd32(const unsigned char* p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static void zip_wr16(unsigned char* p, uint16_t v) {
    p[0] = (unsigned char)(v & 0xFFu);
    p[1] = (unsigned char)((v >> 8) & 0xFFu);
}
static void zip_wr32(unsigned char* p, uint32_t v) {
    p[0] = (unsigned char)(v & 0xFFu);
    p[1] = (unsigned char)((v >> 8) & 0xFFu);
    p[2] = (unsigned char)((v >> 16) & 0xFFu);
    p[3] = (unsigned char)((v >> 24) & 0xFFu);
}
static int zip_range_ok(size_t size, uint64_t off, uint64_t len) {
    return off <= (uint64_t)size && len <= (uint64_t)size - off;
}

static uint32_t zip_crc32(const unsigned char* data, size_t len) {
    uint32_t crc = 0xFFFFFFFFu;
    size_t i;
    int k;
    for (i = 0; i < len; i++) {
        crc ^= (uint32_t)data[i];
        for (k = 0; k < 8; k++) {
            if (crc & 1u) crc = (crc >> 1) ^ 0xEDB88320u;
            else crc >>= 1;
        }
    }
    return crc ^ 0xFFFFFFFFu;
}

static int zip_mkdir_one(const char* path) {
#ifdef _WIN32
    char buf[4096];
    size_t i, n = strlen(path);
    if (n >= sizeof(buf)) return -1;
    memcpy(buf, path, n + 1);
    for (i = 0; i < n; i++) if (buf[i] == '/') buf[i] = '\\';
    return _mkdir(buf);
#else
    return mkdir(path, 0755);
#endif
}

static void zip_mkdir_p(const char* path) {
    size_t n = strlen(path), i;
    char* tmp;
    if (n == 0) zip_die("zip: folder path is empty.");
    tmp = lm2_dup(path);
    n = strlen(tmp);
    for (i = 1; i < n; i++) {
        if (tmp[i] == '/' || tmp[i] == '\\') {
            char save = tmp[i];
            size_t plen;
            tmp[i] = 0;
            plen = strlen(tmp);
            if (plen > 0 &&
                !(plen == 1 && (tmp[0] == '/' || tmp[0] == '\\')) &&
                !(plen >= 2 && tmp[1] == ':' && (plen == 2 || (plen == 3 && (tmp[2] == '/' || tmp[2] == '\\'))))) {
                if (zip_mkdir_one(tmp) != 0 && errno != EEXIST) {
                    zip_die("zip: could not create folder '%s'.", tmp);
                }
            }
            tmp[i] = save;
        }
    }
    if (zip_mkdir_one(tmp) != 0 && errno != EEXIST) {
        zip_die("zip: could not create folder '%s'.", tmp);
    }
}

/* ---------- entry-name safety and normalization ---------- */

static char* zip_norm_name(const char* raw, int* is_dir_out) {
    size_t len, i = 0, outlen = 0;
    int trailing_dir = 0;
    char* out;
    if (!raw || raw[0] == '\0') zip_die("zip: an entry name is empty.");
    len = strlen(raw);
    if (raw[0] == '/' || raw[0] == '\\') zip_die("zip: entry name '%s' must be a relative path.", raw);
    if (len >= 2 && raw[1] == ':' && isalpha((unsigned char)raw[0])) {
        zip_die("zip: entry name '%s' must not start with a drive letter.", raw);
    }
    if (raw[len - 1] == '/' || raw[len - 1] == '\\') trailing_dir = 1;
    out = (char*)malloc(len + 2);
    if (!out) lm_die("lumel ran out of memory.");
    while (i < len) {
        size_t start, seglen;
        while (i < len && (raw[i] == '/' || raw[i] == '\\')) i++;
        if (i >= len) break;
        start = i;
        while (i < len && raw[i] != '/' && raw[i] != '\\') i++;
        seglen = i - start;
        if (seglen == 1 && raw[start] == '.') continue;
        if (seglen == 2 && raw[start] == '.' && raw[start + 1] == '.') {
            zip_die("zip: entry name '%s' contains '..' and is not safe.", raw);
        }
#ifdef _WIN32
        {
            size_t k;
            for (k = 0; k < seglen; k++) {
                if (raw[start + k] == ':') zip_die("zip: entry name '%s' contains ':' and is not safe on Windows.", raw);
            }
        }
#endif
        if (outlen > 0) out[outlen++] = '/';
        memcpy(out + outlen, raw + start, seglen);
        outlen += seglen;
        if (outlen > 65535u) zip_die("zip: entry name is too long (limit 65535 bytes).");
    }
    if (outlen == 0) zip_die("zip: entry name '%s' has no file or folder name.", raw);
    if (trailing_dir) out[outlen++] = '/';
    out[outlen] = 0;
    if (outlen > 65535u) zip_die("zip: entry name is too long (limit 65535 bytes).");
    *is_dir_out = trailing_dir;
    return out;
}

/* ---------- shared reader ---------- */

typedef struct ZipEntry {
    char* name;
    uint16_t flags;
    uint16_t method;
    uint32_t crc;
    uint32_t comp_size;
    uint32_t uncomp_size;
    uint32_t local_offset;
} ZipEntry;

typedef struct ZipFile {
    unsigned char* data;
    size_t size;
    ZipEntry* entries;
    uint32_t count;
} ZipFile;

static void zip_load(const char* path, ZipFile* z) {
    FILE* f;
    long len;
    size_t i, minpos;
    long eocd = -1;
    uint32_t count, cd_size, cd_off;
    uint64_t pos;
    memset(z, 0, sizeof(*z));
    f = fopen(path, "rb");
    if (!f) zip_die("zip: could not open '%s'.", path);
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); zip_die("zip: could not read '%s'.", path); }
    len = ftell(f);
    if (len < 0) { fclose(f); zip_die("zip: could not read '%s'.", path); }
    if ((unsigned long)len > ZIP_MAX_ARCHIVE_BYTES) {
        fclose(f);
        zip_die("zip: archive '%s' is larger than the 512 MB reader limit.", path);
    }
    if (fseek(f, 0, SEEK_SET) != 0) { fclose(f); zip_die("zip: could not read '%s'.", path); }
    z->size = (size_t)len;
    z->data = (unsigned char*)malloc(z->size ? z->size : 1);
    if (!z->data) { fclose(f); lm_die("lumel ran out of memory."); }
    if (z->size > 0 && fread(z->data, 1, z->size, f) != z->size) {
        fclose(f);
        zip_die("zip: could not read the whole archive '%s'.", path);
    }
    fclose(f);
    if (z->size < 22) zip_die("zip: '%s' is not a ZIP archive (too short).", path);
    minpos = z->size > (size_t)(22 + 65535) ? z->size - (size_t)(22 + 65535) : 0;
    for (i = z->size - 22;; i--) {
        if (zip_rd32(z->data + i) == 0x06054b50u) {
            uint16_t comment_len = zip_rd16(z->data + i + 20);
            if ((uint64_t)i + 22u + (uint64_t)comment_len == (uint64_t)z->size) {
                eocd = (long)i;
                break;
            }
        }
        if (i == minpos) break;
    }
    if (eocd < 0) zip_die("zip: '%s' has no end-of-central-directory record.", path);
    {
        const unsigned char* e = z->data + eocd;
        uint16_t disk_no = zip_rd16(e + 4);
        uint16_t cd_disk = zip_rd16(e + 6);
        uint16_t disk_entries = zip_rd16(e + 8);
        uint16_t total_entries = zip_rd16(e + 10);
        cd_size = zip_rd32(e + 12);
        cd_off = zip_rd32(e + 16);
        if (disk_no != 0 || cd_disk != 0 || disk_entries != total_entries) {
            zip_die("zip: multi-disk archives are not supported ('%s').", path);
        }
        if (total_entries == 0xFFFFu || cd_size == 0xFFFFFFFFu || cd_off == 0xFFFFFFFFu) {
            zip_die("zip: ZIP64 archives are not supported ('%s').", path);
        }
        count = total_entries;
    }
    if (count > ZIP_MAX_ENTRIES) zip_die("zip: '%s' has too many entries (limit %u).", path, ZIP_MAX_ENTRIES);
    if (!zip_range_ok(z->size, (uint64_t)cd_off, (uint64_t)cd_size)) {
        zip_die("zip: the central directory in '%s' is outside the file.", path);
    }
    z->count = count;
    z->entries = count ? (ZipEntry*)calloc(count, sizeof(ZipEntry)) : NULL;
    if (count && !z->entries) lm_die("lumel ran out of memory.");
    pos = cd_off;
    for (i = 0; i < count; i++) {
        ZipEntry* ent = &z->entries[i];
        const unsigned char* c;
        uint16_t name_len, extra_len, comment_len, disk_start;
        uint64_t cd_end = (uint64_t)cd_off + (uint64_t)cd_size;
        if (!zip_range_ok(z->size, pos, 46) || pos + 46 > cd_end) {
            zip_die("zip: the central directory in '%s' is cut short.", path);
        }
        c = z->data + (size_t)pos;
        if (zip_rd32(c) != 0x02014b50u) {
            zip_die("zip: a central directory entry in '%s' has a bad signature.", path);
        }
        ent->flags = zip_rd16(c + 8);
        ent->method = zip_rd16(c + 10);
        ent->crc = zip_rd32(c + 16);
        ent->comp_size = zip_rd32(c + 20);
        ent->uncomp_size = zip_rd32(c + 24);
        name_len = zip_rd16(c + 28);
        extra_len = zip_rd16(c + 30);
        comment_len = zip_rd16(c + 32);
        disk_start = zip_rd16(c + 34);
        ent->local_offset = zip_rd32(c + 42);
        if (ent->flags & 0x0001u || ent->flags & 0x0040u) {
            zip_die("zip: encrypted entries are not supported ('%s').", path);
        }
        if (ent->flags & 0x2000u) {
            zip_die("zip: patched-data entries are not supported ('%s').", path);
        }
        if (ent->comp_size == 0xFFFFFFFFu || ent->uncomp_size == 0xFFFFFFFFu ||
            ent->local_offset == 0xFFFFFFFFu || disk_start == 0xFFFFu) {
            zip_die("zip: ZIP64 entries are not supported ('%s').", path);
        }
        if (disk_start != 0) zip_die("zip: multi-disk entries are not supported ('%s').", path);
        pos += 46;
        if (name_len == 0 || !zip_range_ok(z->size, pos, name_len) || pos + name_len + extra_len + comment_len > cd_end) {
            zip_die("zip: a central directory entry in '%s' is cut short.", path);
        }
        ent->name = (char*)malloc((size_t)name_len + 1);
        if (!ent->name) lm_die("lumel ran out of memory.");
        memcpy(ent->name, z->data + (size_t)pos, name_len);
        ent->name[name_len] = 0;
        if (memchr(ent->name, 0, name_len) != NULL) {
            zip_die("zip: an entry name in '%s' contains a NUL byte.", path);
        }
        pos += (uint64_t)name_len + (uint64_t)extra_len + (uint64_t)comment_len;
    }
    if (pos > (uint64_t)cd_off + (uint64_t)cd_size) {
        zip_die("zip: the central directory in '%s' is malformed.", path);
    }
}

/* ---------- DEFLATE inflate (RFC 1951) ---------- */

#define ZIP_HUFF_MAXBITS 15

typedef struct ZipHuff {
    uint16_t count[ZIP_HUFF_MAXBITS + 1];
    uint16_t symbol[288];
} ZipHuff;

typedef struct ZipBits {
    const unsigned char* data;
    size_t len;
    size_t pos;
    uint32_t buf;
    int nbits;
} ZipBits;

static uint32_t zip_getbits(ZipBits* b, int n) {
    uint32_t mask, v;
    if (n <= 0) return 0;
    while (b->nbits < n) {
        if (b->pos >= b->len) zip_die("zip: compressed data is cut short.");
        b->buf |= (uint32_t)b->data[b->pos++] << b->nbits;
        b->nbits += 8;
    }
    mask = (n == 32) ? 0xFFFFFFFFu : ((1u << n) - 1u);
    v = b->buf & mask;
    b->buf >>= n;
    b->nbits -= n;
    return v;
}

static void zip_align_bits(ZipBits* b) {
    int drop = b->nbits & 7;
    b->buf >>= drop;
    b->nbits -= drop;
}

static int zip_huff_build(ZipHuff* h, const unsigned char* lengths, int n) {
    int len, sym, left;
    int start[ZIP_HUFF_MAXBITS + 1];
    int next[ZIP_HUFF_MAXBITS + 1];
    memset(h, 0, sizeof(*h));
    for (sym = 0; sym < n; sym++) {
        if (lengths[sym] > ZIP_HUFF_MAXBITS) return 1;
        h->count[lengths[sym]]++;
    }
    if (h->count[0] == n) return 0; /* an empty tree; using it is an error */
    left = 1;
    for (len = 1; len <= ZIP_HUFF_MAXBITS; len++) {
        left <<= 1;
        left -= h->count[len];
        if (left < 0) return 1; /* over-subscribed */
    }
    start[1] = 0;
    for (len = 2; len <= ZIP_HUFF_MAXBITS; len++) {
        start[len] = start[len - 1] + h->count[len - 1];
    }
    for (len = 1; len <= ZIP_HUFF_MAXBITS; len++) next[len] = start[len];
    for (sym = 0; sym < n; sym++) {
        len = lengths[sym];
        if (len) h->symbol[next[len]++] = (uint16_t)sym;
    }
    return 0;
}

static int zip_huff_decode(ZipBits* b, const ZipHuff* h) {
    int code = 0, first = 0, index = 0, len;
    for (len = 1; len <= ZIP_HUFF_MAXBITS; len++) {
        int count;
        code |= (int)zip_getbits(b, 1);
        count = (int)h->count[len];
        if (code - count < first) return (int)h->symbol[index + (code - first)];
        index += count;
        first += count;
        first <<= 1;
        code <<= 1;
    }
    return -1;
}

static void zip_fixed_trees(ZipHuff* lit, ZipHuff* dist) {
    unsigned char ll[288];
    unsigned char dl[32];
    int i;
    for (i = 0; i < 144; i++) ll[i] = 8;
    for (i = 144; i < 256; i++) ll[i] = 9;
    for (i = 256; i < 280; i++) ll[i] = 7;
    for (i = 280; i < 288; i++) ll[i] = 8;
    for (i = 0; i < 32; i++) dl[i] = 5;
    if (zip_huff_build(lit, ll, 288) || zip_huff_build(dist, dl, 32)) {
        zip_die("zip: internal error building fixed Huffman trees.");
    }
}

static void zip_dynamic_trees(ZipBits* b, ZipHuff* lit, ZipHuff* dist) {
    static const unsigned char order[19] = {
        16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15
    };
    unsigned char cl_lengths[19];
    unsigned char lengths[318];
    ZipHuff cl;
    int hlit, hdist, hclen, i, total, idx = 0;
    memset(cl_lengths, 0, sizeof(cl_lengths));
    memset(lengths, 0, sizeof(lengths));
    hlit = (int)zip_getbits(b, 5) + 257;
    hdist = (int)zip_getbits(b, 5) + 1;
    hclen = (int)zip_getbits(b, 4) + 4;
    if (hlit > 286 || hdist > 32) zip_die("zip: invalid dynamic Huffman header.");
    for (i = 0; i < hclen; i++) cl_lengths[order[i]] = (unsigned char)zip_getbits(b, 3);
    if (zip_huff_build(&cl, cl_lengths, 19)) zip_die("zip: invalid code-length Huffman tree.");
    total = hlit + hdist;
    while (idx < total) {
        int sym = zip_huff_decode(b, &cl);
        if (sym < 0) zip_die("zip: invalid code-length symbol.");
        if (sym < 16) {
            lengths[idx++] = (unsigned char)sym;
        } else if (sym == 16) {
            int repeat;
            if (idx == 0) zip_die("zip: Huffman repeat has no previous length.");
            repeat = (int)zip_getbits(b, 2) + 3;
            if (idx + repeat > total) zip_die("zip: Huffman code lengths overflow the table.");
            while (repeat-- > 0) lengths[idx] = lengths[idx - 1], idx++;
        } else if (sym == 17) {
            int repeat = (int)zip_getbits(b, 3) + 3;
            if (idx + repeat > total) zip_die("zip: Huffman code lengths overflow the table.");
            while (repeat-- > 0) lengths[idx++] = 0;
        } else if (sym == 18) {
            int repeat = (int)zip_getbits(b, 7) + 11;
            if (idx + repeat > total) zip_die("zip: Huffman code lengths overflow the table.");
            while (repeat-- > 0) lengths[idx++] = 0;
        } else {
            zip_die("zip: invalid code-length symbol.");
        }
    }
    if (lengths[256] == 0) zip_die("zip: dynamic Huffman tree has no end-of-block code.");
    if (zip_huff_build(lit, lengths, hlit)) zip_die("zip: invalid literal/length Huffman tree.");
    if (zip_huff_build(dist, lengths + hlit, hdist)) zip_die("zip: invalid distance Huffman tree.");
}

static size_t zip_inflate(const unsigned char* src, size_t srclen, unsigned char* out, size_t outcap) {
    static const uint16_t len_base[29] = {
        3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51,
        59, 67, 83, 99, 115, 131, 163, 195, 227, 258
    };
    static const unsigned char len_extra[29] = {
        0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3,
        4, 4, 4, 4, 5, 5, 5, 5, 0
    };
    static const uint16_t dist_base[30] = {
        1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257,
        385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289,
        16385, 24577
    };
    static const unsigned char dist_extra[30] = {
        0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8,
        9, 9, 10, 10, 11, 11, 12, 12, 13, 13
    };
    ZipBits bits;
    size_t outpos = 0;
    uint32_t bfinal;
    bits.data = src;
    bits.len = srclen;
    bits.pos = 0;
    bits.buf = 0;
    bits.nbits = 0;
    do {
        uint32_t btype;
        ZipHuff lit, dist;
        bfinal = zip_getbits(&bits, 1);
        btype = zip_getbits(&bits, 2);
        if (btype == 0) {
            uint32_t len, nlen;
            size_t i;
            zip_align_bits(&bits);
            len = zip_getbits(&bits, 16);
            nlen = zip_getbits(&bits, 16);
            if ((len ^ 0xFFFFu) != nlen) zip_die("zip: stored DEFLATE block has a bad length.");
            if ((uint64_t)outpos + (uint64_t)len > (uint64_t)outcap) {
                zip_die("zip: DEFLATE data expands past its declared size.");
            }
            for (i = 0; i < (size_t)len; i++) out[outpos++] = (unsigned char)zip_getbits(&bits, 8);
        } else if (btype == 1 || btype == 2) {
            if (btype == 1) zip_fixed_trees(&lit, &dist);
            else zip_dynamic_trees(&bits, &lit, &dist);
            for (;;) {
                int sym = zip_huff_decode(&bits, &lit);
                if (sym < 0) zip_die("zip: invalid literal/length Huffman code.");
                if (sym < 256) {
                    if (outpos >= outcap) zip_die("zip: DEFLATE data expands past its declared size.");
                    out[outpos++] = (unsigned char)sym;
                } else if (sym == 256) {
                    break;
                } else if (sym <= 285) {
                    int li = sym - 257;
                    size_t length = (size_t)len_base[li] + (size_t)zip_getbits(&bits, len_extra[li]);
                    int dsym = zip_huff_decode(&bits, &dist);
                    size_t distance, i;
                    if (dsym < 0 || dsym >= 30) zip_die("zip: invalid distance Huffman code.");
                    distance = (size_t)dist_base[dsym] + (size_t)zip_getbits(&bits, dist_extra[dsym]);
                    if (distance == 0 || distance > outpos) zip_die("zip: distance points before the start of the data.");
                    if (outpos + length > outcap) zip_die("zip: DEFLATE data expands past its declared size.");
                    for (i = 0; i < length; i++) {
                        out[outpos] = out[outpos - distance];
                        outpos++;
                    }
                } else {
                    zip_die("zip: invalid literal/length symbol.");
                }
            }
        } else {
            zip_die("zip: invalid DEFLATE block type.");
        }
    } while (!bfinal);
    return outpos;
}

static unsigned char* zip_entry_bytes(ZipFile* z, const ZipEntry* ent, const char* path, size_t* len_out) {
    const unsigned char* lh;
    uint16_t lflags, lmethod, lname_len, lextra_len;
    uint64_t dataoff;
    unsigned char* out;
    size_t outlen;
    if (ent->uncomp_size > ZIP_MAX_ENTRY_UNCOMP) {
        zip_die("zip: entry '%s' is larger than the 256 MB entry limit.", ent->name);
    }
    if (!zip_range_ok(z->size, (uint64_t)ent->local_offset, 30)) {
        zip_die("zip: bad local header offset for entry '%s' in '%s'.", ent->name, path);
    }
    lh = z->data + ent->local_offset;
    if (zip_rd32(lh) != 0x04034b50u) zip_die("zip: entry '%s' has a bad local header.", ent->name);
    lflags = zip_rd16(lh + 6);
    lmethod = zip_rd16(lh + 8);
    lname_len = zip_rd16(lh + 26);
    lextra_len = zip_rd16(lh + 28);
    if ((lflags & 0x0001u) || (lflags & 0x0040u) || (ent->flags & 0x0001u) || (ent->flags & 0x0040u)) {
        zip_die("zip: encrypted entries are not supported ('%s').", ent->name);
    }
    if (lmethod != ent->method) zip_die("zip: entry '%s' has conflicting compression methods.", ent->name);
    if (!zip_range_ok(z->size, (uint64_t)ent->local_offset + 30u, lname_len)) {
        zip_die("zip: entry '%s' has a cut-short local header.", ent->name);
    }
    if ((size_t)lname_len != strlen(ent->name) ||
        memcmp(z->data + ent->local_offset + 30, ent->name, lname_len) != 0) {
        zip_die("zip: entry '%s' has a different name in its local header.", ent->name);
    }
    dataoff = (uint64_t)ent->local_offset + 30u + (uint64_t)lname_len + (uint64_t)lextra_len;
    if (!zip_range_ok(z->size, dataoff, ent->comp_size)) {
        zip_die("zip: entry '%s' data is cut short.", ent->name);
    }
    out = (unsigned char*)malloc((size_t)ent->uncomp_size + 1);
    if (!out) lm_die("lumel ran out of memory.");
    outlen = 0;
    if (ent->method == 0) {
        if (ent->comp_size != ent->uncomp_size) zip_die("zip: stored entry '%s' has wrong sizes.", ent->name);
        if (ent->uncomp_size) memcpy(out, z->data + (size_t)dataoff, ent->uncomp_size);
        outlen = ent->uncomp_size;
    } else if (ent->method == 8) {
        outlen = zip_inflate(z->data + (size_t)dataoff, ent->comp_size, out, ent->uncomp_size);
        if (outlen != (size_t)ent->uncomp_size) {
            zip_die("zip: compressed entry '%s' inflated to the wrong size.", ent->name);
        }
    } else {
        zip_die("zip: entry '%s' uses unsupported compression method %u.", ent->name, (unsigned)ent->method);
    }
    out[outlen] = 0;
    if (zip_crc32(out, outlen) != ent->crc) {
        zip_die("zip: CRC check failed for entry '%s'.", ent->name);
    }
    *len_out = outlen;
    return out;
}

/* ---------- builtins ---------- */

typedef struct ZipWriteEntry {
    char* name;
    const unsigned char* data;
    uint32_t size;
    uint32_t crc;
    uint32_t offset;
    int is_dir;
} ZipWriteEntry;

static int zip_field(LmValue rec, const char* key, LmValue* out) {
    int i;
    if (rec.kind != 6) return 0;
    for (i = 0; i < rec.rec->len; i++) {
        if (strcmp(rec.rec->keys[i], key) == 0) { *out = rec.rec->vals[i]; return 1; }
    }
    return 0;
}

static LmValue zip_cmd_create(const char* path, LmValue entries) {
    ZipWriteEntry* list;
    uint32_t n, i, j;
    uint64_t off = 0, cd_size = 0;
    FILE* f;
    int failed = 0;
    if (entries.kind != 5) zip_die("zip_create needs a path and a list of entry records.");
    n = (uint32_t)entries.list->len;
    if (n > 65535u) zip_die("zip_create can write at most 65535 entries in a standard ZIP file.");
    list = n ? (ZipWriteEntry*)calloc(n, sizeof(ZipWriteEntry)) : NULL;
    if (n && !list) lm_die("lumel ran out of memory.");
    for (i = 0; i < n; i++) {
        LmValue rec = entries.list->items[i];
        LmValue vname, vtext, vdata;
        int is_dir = 0, has_text, has_data;
        size_t slen = 0;
        if (rec.kind != 6) zip_die("zip_create entry %u must be a record.", (unsigned)(i + 1));
        if (!zip_field(rec, "name", &vname) || vname.kind != 4) {
            zip_die("zip_create entry %u needs a text 'name' field.", (unsigned)(i + 1));
        }
        list[i].name = zip_norm_name(vname.s, &is_dir);
        list[i].is_dir = is_dir;
        has_text = zip_field(rec, "text", &vtext);
        has_data = zip_field(rec, "data", &vdata);
        if (has_text && has_data) zip_die("zip_create entry '%s' has both text and data.", list[i].name);
        if (has_text) {
            if (vtext.kind != 4) zip_die("zip_create entry '%s' text must be text.", list[i].name);
            slen = strlen(vtext.s);
            list[i].data = (const unsigned char*)vtext.s;
        } else if (has_data) {
            Lm2Bytes* b;
            if (vdata.kind != LM2_BYTES) zip_die("zip_create entry '%s' data must be bytes.", list[i].name);
            b = (Lm2Bytes*)LM2P(vdata);
            slen = b->len;
            list[i].data = b->data;
        } else if (!is_dir) {
            zip_die("zip_create entry '%s' needs a text or data field.", list[i].name);
        } else {
            slen = 0;
            list[i].data = (const unsigned char*)"";
        }
        if (slen > 0xFFFFFFFEu) zip_die("zip_create entry '%s' is too large for a standard ZIP file.", list[i].name);
        list[i].size = (uint32_t)slen;
        list[i].crc = zip_crc32(list[i].data, slen);
        for (j = 0; j < i; j++) {
            if (strcmp(list[j].name, list[i].name) == 0) {
                zip_die("zip_create found the duplicate entry name '%s'.", list[i].name);
            }
        }
        list[i].offset = (uint32_t)off;
        off += 30u + (uint64_t)strlen(list[i].name) + (uint64_t)list[i].size;
        if (off > 0xFFFFFFFEu) zip_die("zip_create output is too large for a standard ZIP file (ZIP64 is not written).");
        cd_size += 46u + (uint64_t)strlen(list[i].name);
    }
    if (off + cd_size > 0xFFFFFFFEu) {
        zip_die("zip_create output is too large for a standard ZIP file (ZIP64 is not written).");
    }
    f = fopen(path, "wb");
    if (!f) zip_die("zip_create could not create '%s'.", path);
    for (i = 0; i < n && !failed; i++) {
        unsigned char h[30];
        size_t nlen = strlen(list[i].name);
        memset(h, 0, sizeof(h));
        zip_wr32(h, 0x04034b50u);
        zip_wr16(h + 4, 20);
        zip_wr16(h + 6, 0x0800u);
        zip_wr16(h + 8, 0);
        zip_wr16(h + 10, 0);
        zip_wr16(h + 12, 0x5C21u);
        zip_wr32(h + 14, list[i].crc);
        zip_wr32(h + 18, list[i].size);
        zip_wr32(h + 22, list[i].size);
        zip_wr16(h + 26, (uint16_t)nlen);
        zip_wr16(h + 28, 0);
        if (fwrite(h, 1, sizeof(h), f) != sizeof(h) ||
            fwrite(list[i].name, 1, nlen, f) != nlen ||
            (list[i].size && fwrite(list[i].data, 1, list[i].size, f) != list[i].size)) {
            failed = 1;
        }
    }
    for (i = 0; i < n && !failed; i++) {
        unsigned char c[46];
        size_t nlen = strlen(list[i].name);
        memset(c, 0, sizeof(c));
        zip_wr32(c, 0x02014b50u);
        zip_wr16(c + 4, 20);
        zip_wr16(c + 6, 20);
        zip_wr16(c + 8, 0x0800u);
        zip_wr16(c + 10, 0);
        zip_wr16(c + 12, 0);
        zip_wr16(c + 14, 0x5C21u);
        zip_wr32(c + 16, list[i].crc);
        zip_wr32(c + 20, list[i].size);
        zip_wr32(c + 24, list[i].size);
        zip_wr16(c + 28, (uint16_t)nlen);
        zip_wr16(c + 30, 0);
        zip_wr16(c + 32, 0);
        zip_wr16(c + 34, 0);
        zip_wr16(c + 36, 0);
        zip_wr32(c + 38, list[i].is_dir ? 0x10u : 0u);
        zip_wr32(c + 42, list[i].offset);
        if (fwrite(c, 1, sizeof(c), f) != sizeof(c) || fwrite(list[i].name, 1, nlen, f) != nlen) failed = 1;
    }
    if (!failed) {
        unsigned char e[22];
        memset(e, 0, sizeof(e));
        zip_wr32(e, 0x06054b50u);
        zip_wr16(e + 8, (uint16_t)n);
        zip_wr16(e + 10, (uint16_t)n);
        zip_wr32(e + 12, (uint32_t)cd_size);
        zip_wr32(e + 16, (uint32_t)off);
        if (fwrite(e, 1, sizeof(e), f) != sizeof(e)) failed = 1;
    }
    if (fclose(f) != 0) failed = 1;
    if (failed) {
        remove(path);
        zip_die("zip_create could not write '%s'.", path);
    }
    return lm_bool(1);
}

static LmValue zip_cmd_list(const char* path) {
    ZipFile z;
    LmValue out = lm_list_new();
    uint32_t i;
    zip_load(path, &z);
    for (i = 0; i < z.count; i++) {
        ZipEntry* e = &z.entries[i];
        static const char* keys[4] = { "name", "size", "compressed", "method" };
        LmValue vals[4];
        vals[0] = lm_text(e->name);
        vals[1] = lm_num((double)e->uncomp_size);
        vals[2] = lm_num((double)e->comp_size);
        vals[3] = lm_num((double)e->method);
        lm_append(out, lm2_record_from(4, keys, vals));
    }
    return out;
}

static long zip_find_entry(ZipFile* z, const char* name) {
    uint32_t i;
    for (i = 0; i < z->count; i++) {
        if (strcmp(z->entries[i].name, name) == 0) return (long)i;
    }
    return -1;
}

static LmValue zip_cmd_read(const char* path, const char* name, int as_text) {
    ZipFile z;
    long idx;
    size_t len = 0;
    unsigned char* data;
    zip_load(path, &z);
    idx = zip_find_entry(&z, name);
    if (idx < 0) zip_die("zip: no entry named '%s' in '%s'.", name, path);
    data = zip_entry_bytes(&z, &z.entries[idx], path, &len);
    if (as_text) {
        LmValue v = lm_null();
        v.kind = 4;
        v.s = (char*)data;
        return v;
    }
    return lm2_bytes_new(data, len);
}

static LmValue zip_cmd_extract(const char* path, const char* dir) {
    ZipFile z;
    uint32_t i;
    uint64_t total = 0;
    unsigned count = 0;
    size_t dlen = strlen(dir);
    if (dlen == 0) zip_die("zip_extract needs a folder path.");
    zip_load(path, &z);
    zip_mkdir_p(dir);
    while (dlen > 0 && (dir[dlen - 1] == '/' || dir[dlen - 1] == '\\')) dlen--;
    if (dlen == 0) zip_die("zip_extract needs a folder path other than the filesystem root.");
    for (i = 0; i < z.count; i++) {
        ZipEntry* e = &z.entries[i];
        int is_dir = 0;
        char* rel = zip_norm_name(e->name, &is_dir);
        size_t rlen = strlen(rel);
        char* full;
        if (rlen == 0) zip_die("zip: entry '%s' has an empty name.", e->name);
        full = (char*)malloc(dlen + 1 + rlen + 1);
        if (!full) lm_die("lumel ran out of memory.");
        memcpy(full, dir, dlen);
        full[dlen] = '/';
        memcpy(full + dlen + 1, rel, rlen + 1);
        if (is_dir) {
            size_t k = dlen + 1 + rlen;
            while (k > 0 && (full[k - 1] == '/' || full[k - 1] == '\\')) full[--k] = 0;
            if (k > 0) {
                if (e->uncomp_size != 0) zip_die("zip: folder entry '%s' has file data.", e->name);
                zip_mkdir_p(full);
            }
            continue;
        }
        {
            unsigned char* bytes;
            size_t len = 0;
            FILE* f;
            char* slash;
            bytes = zip_entry_bytes(&z, e, path, &len);
            total += (uint64_t)len;
            if (total > ZIP_MAX_EXTRACT_TOTAL) {
                zip_die("zip: extraction is larger than the 512 MB total limit.");
            }
            slash = strrchr(full, '/');
#ifdef _WIN32
            {
                char* bs = strrchr(full, '\\');
                if (bs && (!slash || bs > slash)) slash = bs;
            }
#endif
            if (slash) {
                char save = *slash;
                *slash = 0;
                if (slash > full) zip_mkdir_p(full);
                *slash = save;
            }
            f = fopen(full, "wb");
            if (!f) zip_die("zip_extract could not create '%s'.", full);
            if (len && fwrite(bytes, 1, len, f) != len) {
                fclose(f);
                remove(full);
                zip_die("zip_extract could not write '%s'.", full);
            }
            if (fclose(f) != 0) {
                remove(full);
                zip_die("zip_extract could not finish '%s'.", full);
            }
            count++;
        }
    }
    return lm_num((double)count);
}

static LmValue lm2_zip_builtin(const char* name, int argc, LmValue* argv, int* handled) {
    *handled = 0;
    if (!strcmp(name, "zip_create")) {
        *handled = 1;
        if (argc != 2) zip_die("zip_create needs a path and a list of entries.");
        if (argv[0].kind != 4) zip_die("zip_create path must be text.");
        return zip_cmd_create(argv[0].s, argv[1]);
    }
    if (!strcmp(name, "zip_list")) {
        *handled = 1;
        if (argc != 1) zip_die("zip_list needs one archive path.");
        if (argv[0].kind != 4) zip_die("zip_list path must be text.");
        return zip_cmd_list(argv[0].s);
    }
    if (!strcmp(name, "zip_read_text")) {
        *handled = 1;
        if (argc != 2) zip_die("zip_read_text needs an archive path and an entry name.");
        if (argv[0].kind != 4 || argv[1].kind != 4) zip_die("zip_read_text needs two text values.");
        return zip_cmd_read(argv[0].s, argv[1].s, 1);
    }
    if (!strcmp(name, "zip_read_bytes")) {
        *handled = 1;
        if (argc != 2) zip_die("zip_read_bytes needs an archive path and an entry name.");
        if (argv[0].kind != 4 || argv[1].kind != 4) zip_die("zip_read_bytes needs two text values.");
        return zip_cmd_read(argv[0].s, argv[1].s, 0);
    }
    if (!strcmp(name, "zip_extract")) {
        *handled = 1;
        if (argc != 2) zip_die("zip_extract needs an archive path and a folder path.");
        if (argv[0].kind != 4 || argv[1].kind != 4) zip_die("zip_extract needs two text values.");
        return zip_cmd_extract(argv[0].s, argv[1].s);
    }
    return lm_null();
}

#endif
