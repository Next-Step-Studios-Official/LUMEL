#include "lumel2.h"
#include <stdint.h>

/* Compiler-side raw DEFLATE unpacker for embedded vendor files (SQLite).
 * The runtime has its own ZIP reader in runtime/v2_zip.h; this copy keeps the
 * compiler independent from generated program code. */

#define INF_HUFF_MAXBITS 15

typedef struct InfHuff {
    uint16_t count[INF_HUFF_MAXBITS + 1];
    uint16_t symbol[288];
} InfHuff;

typedef struct InfBits {
    const unsigned char* data;
    size_t len;
    size_t pos;
    uint32_t buf;
    int nbits;
} InfBits;

static void inf_die(const char* msg) {
    fprintf(stderr, "lumel: embedded vendor data is corrupt: %s\n", msg);
    exit(1);
}

static uint32_t inf_getbits(InfBits* b, int n) {
    uint32_t mask, v;
    if (n <= 0) return 0;
    while (b->nbits < n) {
        if (b->pos >= b->len) inf_die("compressed data is cut short.");
        b->buf |= (uint32_t)b->data[b->pos++] << b->nbits;
        b->nbits += 8;
    }
    mask = (n == 32) ? 0xFFFFFFFFu : ((1u << n) - 1u);
    v = b->buf & mask;
    b->buf >>= n;
    b->nbits -= n;
    return v;
}

static void inf_align_bits(InfBits* b) {
    int drop = b->nbits & 7;
    b->buf >>= drop;
    b->nbits -= drop;
}

static int inf_huff_build(InfHuff* h, const unsigned char* lengths, int n) {
    int len, sym, left;
    int start[INF_HUFF_MAXBITS + 1];
    int next[INF_HUFF_MAXBITS + 1];
    memset(h, 0, sizeof(*h));
    for (sym = 0; sym < n; sym++) {
        if (lengths[sym] > INF_HUFF_MAXBITS) return 1;
        h->count[lengths[sym]]++;
    }
    if (h->count[0] == n) return 0;
    left = 1;
    for (len = 1; len <= INF_HUFF_MAXBITS; len++) {
        left <<= 1;
        left -= h->count[len];
        if (left < 0) return 1;
    }
    start[1] = 0;
    for (len = 2; len <= INF_HUFF_MAXBITS; len++) start[len] = start[len - 1] + h->count[len - 1];
    for (len = 1; len <= INF_HUFF_MAXBITS; len++) next[len] = start[len];
    for (sym = 0; sym < n; sym++) {
        len = lengths[sym];
        if (len) h->symbol[next[len]++] = (uint16_t)sym;
    }
    return 0;
}

static int inf_huff_decode(InfBits* b, const InfHuff* h) {
    int code = 0, first = 0, index = 0, len;
    for (len = 1; len <= INF_HUFF_MAXBITS; len++) {
        int count;
        code |= (int)inf_getbits(b, 1);
        count = (int)h->count[len];
        if (code - count < first) return (int)h->symbol[index + (code - first)];
        index += count;
        first += count;
        first <<= 1;
        code <<= 1;
    }
    return -1;
}

static void inf_fixed_trees(InfHuff* lit, InfHuff* dist) {
    unsigned char ll[288];
    unsigned char dl[32];
    int i;
    for (i = 0; i < 144; i++) ll[i] = 8;
    for (i = 144; i < 256; i++) ll[i] = 9;
    for (i = 256; i < 280; i++) ll[i] = 7;
    for (i = 280; i < 288; i++) ll[i] = 8;
    for (i = 0; i < 32; i++) dl[i] = 5;
    if (inf_huff_build(lit, ll, 288) || inf_huff_build(dist, dl, 32)) {
        inf_die("bad fixed Huffman trees.");
    }
}

static void inf_dynamic_trees(InfBits* b, InfHuff* lit, InfHuff* dist) {
    static const unsigned char order[19] = {
        16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15
    };
    unsigned char cl_lengths[19];
    unsigned char lengths[318];
    InfHuff cl;
    int hlit, hdist, hclen, i, total, idx = 0;
    memset(cl_lengths, 0, sizeof(cl_lengths));
    memset(lengths, 0, sizeof(lengths));
    hlit = (int)inf_getbits(b, 5) + 257;
    hdist = (int)inf_getbits(b, 5) + 1;
    hclen = (int)inf_getbits(b, 4) + 4;
    if (hlit > 286 || hdist > 32) inf_die("invalid dynamic Huffman header.");
    for (i = 0; i < hclen; i++) cl_lengths[order[i]] = (unsigned char)inf_getbits(b, 3);
    if (inf_huff_build(&cl, cl_lengths, 19)) inf_die("invalid code-length Huffman tree.");
    total = hlit + hdist;
    while (idx < total) {
        int sym = inf_huff_decode(b, &cl);
        if (sym < 0) inf_die("invalid code-length symbol.");
        if (sym < 16) {
            lengths[idx++] = (unsigned char)sym;
        } else if (sym == 16) {
            int repeat;
            if (idx == 0) inf_die("Huffman repeat has no previous length.");
            repeat = (int)inf_getbits(b, 2) + 3;
            if (idx + repeat > total) inf_die("Huffman code lengths overflow.");
            while (repeat-- > 0) lengths[idx] = lengths[idx - 1], idx++;
        } else if (sym == 17) {
            int repeat = (int)inf_getbits(b, 3) + 3;
            if (idx + repeat > total) inf_die("Huffman code lengths overflow.");
            while (repeat-- > 0) lengths[idx++] = 0;
        } else if (sym == 18) {
            int repeat = (int)inf_getbits(b, 7) + 11;
            if (idx + repeat > total) inf_die("Huffman code lengths overflow.");
            while (repeat-- > 0) lengths[idx++] = 0;
        } else {
            inf_die("invalid code-length symbol.");
        }
    }
    if (lengths[256] == 0) inf_die("dynamic tree has no end-of-block code.");
    if (inf_huff_build(lit, lengths, hlit)) inf_die("invalid literal/length tree.");
    if (inf_huff_build(dist, lengths + hlit, hdist)) inf_die("invalid distance tree.");
}

unsigned char* lm2_inflate_raw(const unsigned char* src, size_t srclen, size_t outcap, size_t* outlen) {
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
    InfBits bits;
    unsigned char* out = (unsigned char*)xmalloc(outcap ? outcap : 1);
    size_t outpos = 0;
    uint32_t bfinal;
    bits.data = src;
    bits.len = srclen;
    bits.pos = 0;
    bits.buf = 0;
    bits.nbits = 0;
    do {
        uint32_t btype;
        InfHuff lit, dist;
        bfinal = inf_getbits(&bits, 1);
        btype = inf_getbits(&bits, 2);
        if (btype == 0) {
            uint32_t len, nlen;
            size_t i;
            inf_align_bits(&bits);
            len = inf_getbits(&bits, 16);
            nlen = inf_getbits(&bits, 16);
            if ((len ^ 0xFFFFu) != nlen) inf_die("stored block has a bad length.");
            if (outpos + (size_t)len > outcap) inf_die("data expands past its declared size.");
            for (i = 0; i < (size_t)len; i++) out[outpos++] = (unsigned char)inf_getbits(&bits, 8);
        } else if (btype == 1 || btype == 2) {
            if (btype == 1) inf_fixed_trees(&lit, &dist);
            else inf_dynamic_trees(&bits, &lit, &dist);
            for (;;) {
                int sym = inf_huff_decode(&bits, &lit);
                if (sym < 0) inf_die("invalid literal/length code.");
                if (sym < 256) {
                    if (outpos >= outcap) inf_die("data expands past its declared size.");
                    out[outpos++] = (unsigned char)sym;
                } else if (sym == 256) {
                    break;
                } else if (sym <= 285) {
                    int li = sym - 257;
                    size_t length = (size_t)len_base[li] + (size_t)inf_getbits(&bits, len_extra[li]);
                    int dsym = inf_huff_decode(&bits, &dist);
                    size_t distance, i;
                    if (dsym < 0 || dsym >= 30) inf_die("invalid distance code.");
                    distance = (size_t)dist_base[dsym] + (size_t)inf_getbits(&bits, dist_extra[dsym]);
                    if (distance == 0 || distance > outpos) inf_die("distance points before the data.");
                    if (outpos + length > outcap) inf_die("data expands past its declared size.");
                    for (i = 0; i < length; i++) {
                        out[outpos] = out[outpos - distance];
                        outpos++;
                    }
                } else {
                    inf_die("invalid literal/length symbol.");
                }
            }
        } else {
            inf_die("invalid DEFLATE block type.");
        }
    } while (!bfinal);
    if (outpos != outcap) inf_die("data length does not match its descriptor.");
    if (outlen) *outlen = outpos;
    return out;
}

unsigned char* lm2_b64_decode(const char* s, size_t* outlen) {
    static signed char table[256];
    static int ready = 0;
    size_t n = strlen(s), alloc, k = 0;
    unsigned char* out;
    uint32_t acc = 0;
    int bits = 0;
    size_t i;
    if (!ready) {
        int j;
        for (j = 0; j < 256; j++) table[j] = -1;
        for (j = 0; j < 26; j++) table['A' + j] = (signed char)j;
        for (j = 0; j < 26; j++) table['a' + j] = (signed char)(26 + j);
        for (j = 0; j < 10; j++) table['0' + j] = (signed char)(52 + j);
        table[(unsigned char)'+'] = 62;
        table[(unsigned char)'/'] = 63;
        ready = 1;
    }
    alloc = (n / 4 + 1) * 3;
    out = (unsigned char*)xmalloc(alloc);
    for (i = 0; i < n; i++) {
        unsigned char c = (unsigned char)s[i];
        int v;
        if (c == '=') break;
        v = table[c];
        if (v < 0) {
            if (c == '\n' || c == '\r' || c == ' ' || c == '\t') continue;
            inf_die("bad base64 in embedded vendor data.");
        }
        acc = (acc << 6) | (uint32_t)v;
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out[k++] = (unsigned char)((acc >> bits) & 0xFFu);
        }
    }
    if (outlen) *outlen = k;
    return out;
}
