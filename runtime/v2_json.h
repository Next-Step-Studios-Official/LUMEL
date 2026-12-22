/* Lumel 2.0 runtime: strict JSON decoder.
 *
 * Exposes builtin json_decode_native(text). The stdlib/json.lml module wraps it
 * as json_decode(text) and json_try_decode(text). The parser accepts one JSON
 * value with optional surrounding whitespace and rejects trailing data, bad
 * escapes, control characters inside strings, lone surrogates, invalid numbers
 * and nesting deeper than 256 levels. Errors go through lm_die with a byte
 * position, so try/catch can catch them.
 */
#ifndef LM2_JSON_H
#define LM2_JSON_H

typedef struct LmJsonParser {
    const char* s;
    size_t len;
    size_t pos;
    int depth;
} LmJsonParser;

static void lmj_fail(LmJsonParser* p, const char* msg) {
    char buf[320];
    snprintf(buf, sizeof(buf), "json_decode: %s at byte %lu.", msg, (unsigned long)(p->pos + 1));
    lm_die(buf);
}

static void lmj_skip_ws(LmJsonParser* p) {
    while (p->pos < p->len) {
        char c = p->s[p->pos];
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') p->pos++;
        else break;
    }
}

static void lmj_utf8_add(LmBuf* b, unsigned long cp) {
    char out[4];
    size_t n;
    if (cp <= 0x7FUL) {
        out[0] = (char)cp;
        n = 1;
    } else if (cp <= 0x7FFUL) {
        out[0] = (char)(0xC0UL | (cp >> 6));
        out[1] = (char)(0x80UL | (cp & 0x3FUL));
        n = 2;
    } else if (cp <= 0xFFFFUL) {
        out[0] = (char)(0xE0UL | (cp >> 12));
        out[1] = (char)(0x80UL | ((cp >> 6) & 0x3FUL));
        out[2] = (char)(0x80UL | (cp & 0x3FUL));
        n = 3;
    } else {
        out[0] = (char)(0xF0UL | (cp >> 18));
        out[1] = (char)(0x80UL | ((cp >> 12) & 0x3FUL));
        out[2] = (char)(0x80UL | ((cp >> 6) & 0x3FUL));
        out[3] = (char)(0x80UL | (cp & 0x3FUL));
        n = 4;
    }
    lm_buf_add(b, out, n);
}

static int lmj_hex_digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
    if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
    return -1;
}

static unsigned long lmj_hex4(LmJsonParser* p) {
    unsigned long v = 0;
    int i;
    for (i = 0; i < 4; i++) {
        int d;
        if (p->pos >= p->len) lmj_fail(p, "a \\u escape is cut short");
        d = lmj_hex_digit(p->s[p->pos]);
        if (d < 0) lmj_fail(p, "invalid hex digit in a \\u escape");
        v = (v << 4) | (unsigned long)d;
        p->pos++;
    }
    return v;
}

static LmValue lmj_parse_string(LmJsonParser* p) {
    LmBuf b;
    lm_buf_init(&b);
    p->pos++; /* opening quote */
    while (p->pos < p->len) {
        unsigned char c = (unsigned char)p->s[p->pos++];
        if (c == '"') {
            LmValue v;
            if (!b.d) return lm_text("");
            v = lm_null();
            v.kind = 4;
            v.s = b.d;
            return v;
        }
        if (c < 0x20u) lmj_fail(p, "an unescaped control character is inside a string");
        if (c != '\\') {
            char ch = (char)c;
            lm_buf_add(&b, &ch, 1);
            continue;
        }
        if (p->pos >= p->len) lmj_fail(p, "a string escape is cut short");
        c = (unsigned char)p->s[p->pos++];
        switch (c) {
            case '"': { char ch = '"'; lm_buf_add(&b, &ch, 1); break; }
            case '\\': { char ch = '\\'; lm_buf_add(&b, &ch, 1); break; }
            case '/': { char ch = '/'; lm_buf_add(&b, &ch, 1); break; }
            case 'b': { char ch = '\b'; lm_buf_add(&b, &ch, 1); break; }
            case 'f': { char ch = '\f'; lm_buf_add(&b, &ch, 1); break; }
            case 'n': { char ch = '\n'; lm_buf_add(&b, &ch, 1); break; }
            case 'r': { char ch = '\r'; lm_buf_add(&b, &ch, 1); break; }
            case 't': { char ch = '\t'; lm_buf_add(&b, &ch, 1); break; }
            case 'u': {
                unsigned long cp = lmj_hex4(p);
                if (cp >= 0xD800UL && cp <= 0xDBFFUL) {
                    unsigned long lo;
                    if (p->pos + 1 >= p->len || p->s[p->pos] != '\\' || p->s[p->pos + 1] != 'u') {
                        lmj_fail(p, "a high surrogate is not followed by a low surrogate");
                    }
                    p->pos += 2;
                    lo = lmj_hex4(p);
                    if (lo < 0xDC00UL || lo > 0xDFFFUL) {
                        lmj_fail(p, "a high surrogate is not followed by a low surrogate");
                    }
                    cp = 0x10000UL + ((cp - 0xD800UL) << 10) + (lo - 0xDC00UL);
                } else if (cp >= 0xDC00UL && cp <= 0xDFFFUL) {
                    lmj_fail(p, "a low surrogate has no high surrogate");
                }
                if (cp == 0) lmj_fail(p, "NUL characters are not supported in Lumel text");
                lmj_utf8_add(&b, cp);
                break;
            }
            default:
                lmj_fail(p, "unknown string escape");
        }
    }
    lmj_fail(p, "a string is not closed");
    return lm_text("");
}

static LmValue lmj_parse_number(LmJsonParser* p) {
    size_t start = p->pos;
    size_t n;
    char* text;
    char* end = NULL;
    double value;
    if (p->s[p->pos] == '-') p->pos++;
    if (p->pos >= p->len) lmj_fail(p, "a number is cut short");
    if (p->s[p->pos] == '0') {
        p->pos++;
        if (p->pos < p->len && p->s[p->pos] >= '0' && p->s[p->pos] <= '9') {
            lmj_fail(p, "a number must not have leading zeros");
        }
    } else if (p->s[p->pos] >= '1' && p->s[p->pos] <= '9') {
        while (p->pos < p->len && p->s[p->pos] >= '0' && p->s[p->pos] <= '9') p->pos++;
    } else {
        lmj_fail(p, "invalid number");
    }
    if (p->pos < p->len && p->s[p->pos] == '.') {
        p->pos++;
        if (p->pos >= p->len || p->s[p->pos] < '0' || p->s[p->pos] > '9') lmj_fail(p, "a number needs digits after the point");
        while (p->pos < p->len && p->s[p->pos] >= '0' && p->s[p->pos] <= '9') p->pos++;
    }
    if (p->pos < p->len && (p->s[p->pos] == 'e' || p->s[p->pos] == 'E')) {
        p->pos++;
        if (p->pos < p->len && (p->s[p->pos] == '+' || p->s[p->pos] == '-')) p->pos++;
        if (p->pos >= p->len || p->s[p->pos] < '0' || p->s[p->pos] > '9') lmj_fail(p, "an exponent needs digits");
        while (p->pos < p->len && p->s[p->pos] >= '0' && p->s[p->pos] <= '9') p->pos++;
    }
    n = p->pos - start;
    text = (char*)malloc(n + 1);
    if (!text) lm_die("lumel ran out of memory.");
    memcpy(text, p->s + start, n);
    text[n] = 0;
    value = strtod(text, &end);
    if (!end || end != text + n) lmj_fail(p, "invalid number");
    if (value == HUGE_VAL || value == -HUGE_VAL) lmj_fail(p, "number is out of range");
    return lm_num(value);
}

static LmValue lmj_parse_value(LmJsonParser* p);

static LmValue lmj_parse_object(LmJsonParser* p) {
    LmValue rec = lm2_record_from(0, NULL, NULL);
    p->pos++; /* '{' */
    lmj_skip_ws(p);
    if (p->pos < p->len && p->s[p->pos] == '}') { p->pos++; return rec; }
    for (;;) {
        LmValue key, val;
        lmj_skip_ws(p);
        if (p->pos >= p->len) lmj_fail(p, "an object is not closed");
        if (p->s[p->pos] != '"') lmj_fail(p, "an object key must be a string");
        key = lmj_parse_string(p);
        lmj_skip_ws(p);
        if (p->pos >= p->len || p->s[p->pos] != ':') lmj_fail(p, "an object key needs a ':' after it");
        p->pos++;
        val = lmj_parse_value(p);
        lm2_rec_put_key(rec, key.s, val);
        lmj_skip_ws(p);
        if (p->pos >= p->len) lmj_fail(p, "an object is not closed");
        if (p->s[p->pos] == '}') { p->pos++; return rec; }
        if (p->s[p->pos] != ',') lmj_fail(p, "expected ',' or '}' in an object");
        p->pos++;
    }
}

static LmValue lmj_parse_array(LmJsonParser* p) {
    LmValue list = lm_list_new();
    p->pos++; /* '[' */
    lmj_skip_ws(p);
    if (p->pos < p->len && p->s[p->pos] == ']') { p->pos++; return list; }
    for (;;) {
        LmValue val = lmj_parse_value(p);
        list = lm_append(list, val);
        lmj_skip_ws(p);
        if (p->pos >= p->len) lmj_fail(p, "an array is not closed");
        if (p->s[p->pos] == ']') { p->pos++; return list; }
        if (p->s[p->pos] != ',') lmj_fail(p, "expected ',' or ']' in an array");
        p->pos++;
    }
}

static LmValue lmj_parse_value(LmJsonParser* p) {
    char c;
    lmj_skip_ws(p);
    if (p->pos >= p->len) lmj_fail(p, "unexpected end of text");
    if (p->depth >= 256) lmj_fail(p, "JSON is nested too deeply");
    c = p->s[p->pos];
    if (c == '{') {
        LmValue v;
        p->depth++;
        v = lmj_parse_object(p);
        p->depth--;
        return v;
    }
    if (c == '[') {
        LmValue v;
        p->depth++;
        v = lmj_parse_array(p);
        p->depth--;
        return v;
    }
    if (c == '"') return lmj_parse_string(p);
    if (c == '-' || (c >= '0' && c <= '9')) return lmj_parse_number(p);
    if (c == 't') {
        if (p->pos + 4 <= p->len && memcmp(p->s + p->pos, "true", 4) == 0) {
            p->pos += 4;
            return lm_bool(1);
        }
        lmj_fail(p, "invalid literal (expected true)");
    }
    if (c == 'f') {
        if (p->pos + 5 <= p->len && memcmp(p->s + p->pos, "false", 5) == 0) {
            p->pos += 5;
            return lm_bool(0);
        }
        lmj_fail(p, "invalid literal (expected false)");
    }
    if (c == 'n') {
        if (p->pos + 4 <= p->len && memcmp(p->s + p->pos, "null", 4) == 0) {
            p->pos += 4;
            return lm_null();
        }
        lmj_fail(p, "invalid literal (expected null)");
    }
    lmj_fail(p, "unexpected character");
    return lm_null();
}

static LmValue lmj_decode(const char* text) {
    LmJsonParser p;
    LmValue v;
    p.s = text ? text : "";
    p.len = strlen(p.s);
    p.pos = 0;
    p.depth = 0;
    lmj_skip_ws(&p);
    if (p.pos >= p.len) lmj_fail(&p, "the JSON text is empty");
    v = lmj_parse_value(&p);
    lmj_skip_ws(&p);
    if (p.pos != p.len) lmj_fail(&p, "extra text after the JSON value");
    return v;
}

static LmValue lm2_json_builtin(const char* name, int argc, LmValue* argv, int* handled) {
    *handled = 0;
    if (!strcmp(name, "json_decode_native")) {
        *handled = 1;
        if (argc != 1) lm_die("json_decode needs one text value.");
        if (argv[0].kind != 4) lm_die("json_decode needs one text value.");
        return lmj_decode(argv[0].s);
    }
    return lm_null();
}

#endif
