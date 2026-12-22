/* Lumel 2.0 runtime core, part B: decimal, bigint and datetime. */

/* ---------- decimal (exact scale numbers for money) ---------- */
static LmValue lm2_dec_new(long long coeff, int scale) {
    Lm2Dec* d = (Lm2Dec*)malloc(sizeof(Lm2Dec));
    if (!d) lm_die("lumel ran out of memory.");
    d->coeff = coeff;
    d->scale = scale < 0 ? 0 : scale;
    return lm2_val(LM2_DEC, d);
}
static long long lm2_pow10i(int n) {
    long long r = 1;
    while (n-- > 0) r *= 10;
    return r;
}
static LmValue lm2_dec_parse_text(const char* s) {
    int sign = 1, scale = 0, seen_dot = 0, digits = 0;
    long long coeff = 0;
    if (!s) lm_die("decimal needs text or a number.");
    while (*s == ' ' || *s == '\t') s++;
    if (*s == '-') { sign = -1; s++; } else if (*s == '+') s++;
    if (!*s) lm_die("that text is not a decimal number.");
    for (; *s; s++) {
        if (*s == '.') {
            if (seen_dot) lm_die("that text is not a decimal number.");
            seen_dot = 1;
            continue;
        }
        if (*s < '0' || *s > '9') lm_die("that text is not a decimal number.");
        if (digits >= 17) lm_die("decimal number has too many digits.");
        if (seen_dot) scale++;
        coeff = coeff * 10 + (*s - '0');
        digits++;
    }
    if (digits == 0) lm_die("that text is not a decimal number.");
    if (scale > 9) lm_die("decimal has too many digits after the point.");
    return lm2_dec_new(sign * coeff, scale);
}
static LmValue lm2_dec_from_num(double x) {
    char buf[64];
    if (x == (double)(long long)x && fabs(x) < 9e15) return lm2_dec_new((long long)x, 0);
    snprintf(buf, sizeof(buf), "%.10f", x);
    {
        size_t n = strlen(buf);
        while (n > 0 && buf[n - 1] == '0') buf[--n] = 0;
        if (n > 0 && buf[n - 1] == '.') buf[--n] = 0;
    }
    return lm2_dec_parse_text(buf);
}
static LmValue lm2_to_dec(LmValue v) {
    if (v.kind == LM2_DEC) return v;
    if (v.kind == 1) return lm2_dec_from_num(v.num);
    if (v.kind == LM2_BIG) {
        Lm2Big* b = (Lm2Big*)LM2P(v);
        if (b->len > 2) lm_die("bigint is too large for decimal.");
        {
            long long c = b->len > 0 ? (long long)b->limbs[0] : 0;
            if (b->len > 1) c += (long long)b->limbs[1] * 1000000000LL;
            return lm2_dec_new(b->sign < 0 ? -c : c, 0);
        }
    }
    lm_die("decimal math needs numbers or decimals.");
    return lm_null();
}
static void lm2_dec_align(Lm2Dec* a, Lm2Dec* b, long long* x, long long* y, int* scale) {
    int s = a->scale > b->scale ? a->scale : b->scale;
    int pa = s - a->scale, pb = s - b->scale;
    if (pa > 9 || pb > 9) lm_die("decimal scale is too large.");
    *x = a->coeff * lm2_pow10i(pa);
    *y = b->coeff * lm2_pow10i(pb);
    *scale = s;
}
static LmValue lm2_dec_add(LmValue av, LmValue bv, int sign_b) {
    LmValue a = lm2_to_dec(av);
    LmValue b = lm2_to_dec(bv);
    Lm2Dec* da = (Lm2Dec*)LM2P(a);
    Lm2Dec* db = (Lm2Dec*)LM2P(b);
    long long x, y;
    int s;
    lm2_dec_align(da, db, &x, &y, &s);
    return lm2_dec_new(sign_b < 0 ? x - y : x + y, s);
}
static LmValue lm2_dec_mul(LmValue av, LmValue bv) {
    LmValue a = lm2_to_dec(av);
    LmValue b = lm2_to_dec(bv);
    Lm2Dec* da = (Lm2Dec*)LM2P(a);
    Lm2Dec* db = (Lm2Dec*)LM2P(b);
    long double p = (long double)da->coeff * (long double)db->coeff;
    if (p > 9.0e18L || p < -9.0e18L) lm_die("decimal overflow.");
    return lm2_dec_new((long long)p, da->scale + db->scale);
}
static LmValue lm2_dec_div(LmValue av, LmValue bv) {
    LmValue a = lm2_to_dec(av);
    LmValue b = lm2_to_dec(bv);
    Lm2Dec* da = (Lm2Dec*)LM2P(a);
    Lm2Dec* db = (Lm2Dec*)LM2P(b);
    long double r;
    long long coeff;
    int scale = 6;
    if (db->coeff == 0) lm_die("you divided by zero.");
    r = ((long double)da->coeff / (long double)db->coeff) * powl(10.0L, (long double)(scale + db->scale - da->scale));
    if (r > 9.0e18L || r < -9.0e18L) lm_die("decimal overflow.");
    coeff = (long long)(r >= 0 ? r + 0.5L : r - 0.5L);
    while (scale > 0 && coeff % 10 == 0) { coeff /= 10; scale--; }
    return lm2_dec_new(coeff, scale);
}
static void lm2_dec_text(const Lm2Dec* d, LmBuf* b) {
    char buf[64];
    long long c = d->coeff;
    int scale = d->scale;
    char digits[32];
    int n = 0, i;
    unsigned long long mag;
    if (c < 0) { lm_buf_adds(b, "-"); mag = (unsigned long long)(-(c + 1)) + 1ULL; }
    else mag = (unsigned long long)c;
    do { digits[n++] = (char)('0' + (mag % 10)); mag /= 10; } while (mag > 0);
    while (n <= scale) digits[n++] = '0';
    for (i = n - 1; i >= 0; i--) {
        if (scale > 0 && i == scale - 1) lm_buf_adds(b, ".");
        buf[0] = digits[i];
        lm_buf_add(b, buf, 1);
    }
}

/* ---------- bigint (huge whole numbers, base 1,000,000,000) ---------- */
#define LM2_BASE 1000000000U

static Lm2Big* lm2_big_alloc(int len) {
    Lm2Big* b = (Lm2Big*)calloc(1, sizeof(Lm2Big));
    if (!b) lm_die("lumel ran out of memory.");
    b->limbs = (unsigned int*)calloc((size_t)(len > 0 ? len : 1), sizeof(unsigned int));
    if (!b->limbs) lm_die("lumel ran out of memory.");
    b->sign = 0;
    b->len = len;
    return b;
}
static void lm2_big_norm(Lm2Big* b) {
    while (b->len > 0 && b->limbs[b->len - 1] == 0) b->len--;
    if (b->len == 0) b->sign = 0;
}
static LmValue lm2_big_from_ll(long long x) {
    Lm2Big* b = lm2_big_alloc(3);
    unsigned long long m;
    int n = 0;
    if (x == 0) { b->len = 0; b->sign = 0; return lm2_val(LM2_BIG, b); }
    b->sign = x < 0 ? -1 : 1;
    m = x < 0 ? (unsigned long long)(-(x + 1)) + 1ULL : (unsigned long long)x;
    while (m > 0) { b->limbs[n++] = (unsigned int)(m % LM2_BASE); m /= LM2_BASE; }
    b->len = n;
    return lm2_val(LM2_BIG, b);
}
static LmValue lm2_big_parse_text(const char* s) {
    int sign = 1, any = 0;
    Lm2Big* b = lm2_big_alloc(0);
    if (!s) lm_die("bigint needs text or a number.");
    while (*s == ' ' || *s == '\t') s++;
    if (*s == '-') { sign = -1; s++; } else if (*s == '+') s++;
    for (; *s; s++) {
        unsigned int carry, i;
        if (*s < '0' || *s > '9') lm_die("that text is not a bigint.");
        any = 1;
        carry = (unsigned int)(*s - '0');
        for (i = 0; i < (unsigned int)b->len; i++) {
            unsigned long long cur = (unsigned long long)b->limbs[i] * 10ULL + carry;
            b->limbs[i] = (unsigned int)(cur % LM2_BASE);
            carry = (unsigned int)(cur / LM2_BASE);
        }
        if (carry) {
            b->limbs = (unsigned int*)realloc(b->limbs, sizeof(unsigned int) * (size_t)(b->len + 1));
            if (!b->limbs) lm_die("lumel ran out of memory.");
            b->limbs[b->len++] = carry;
        }
    }
    if (!any) lm_die("that text is not a bigint.");
    b->sign = b->len > 0 ? sign : 0;
    return lm2_val(LM2_BIG, b);
}
static LmValue lm2_to_big(LmValue v) {
    if (v.kind == LM2_BIG) return v;
    if (v.kind == LM2_DEC) {
        Lm2Dec* d = (Lm2Dec*)LM2P(v);
        int i;
        long long c = d->coeff;
        for (i = 0; i < d->scale; i++) {
            if (c % 10 != 0) lm_die("bigint needs a whole number.");
            c /= 10;
        }
        return lm2_big_from_ll(c);
    }
    if (v.kind == 1) {
        double x = v.num;
        if (x != (double)(long long)x || fabs(x) >= 9e15) lm_die("bigint needs a whole number.");
        return lm2_big_from_ll((long long)x);
    }
    lm_die("bigint math needs numbers or bigints.");
    return lm_null();
}
static Lm2Big* lm2_big_copy(Lm2Big* a) {
    Lm2Big* b = lm2_big_alloc(a->len);
    b->sign = a->sign;
    b->len = a->len;
    if (a->len) memcpy(b->limbs, a->limbs, sizeof(unsigned int) * (size_t)a->len);
    return b;
}
static int lm2_big_cmp_abs(Lm2Big* a, Lm2Big* b) {
    int i;
    if (a->len != b->len) return a->len > b->len ? 1 : -1;
    for (i = a->len - 1; i >= 0; i--) {
        if (a->limbs[i] != b->limbs[i]) return a->limbs[i] > b->limbs[i] ? 1 : -1;
    }
    return 0;
}
static int lm2_big_cmp(Lm2Big* a, Lm2Big* b) {
    if (a->sign != b->sign) return a->sign > b->sign ? 1 : -1;
    if (a->sign == 0) return 0;
    return a->sign > 0 ? lm2_big_cmp_abs(a, b) : -lm2_big_cmp_abs(a, b);
}
static Lm2Big* lm2_big_add_abs(Lm2Big* a, Lm2Big* b) {
    int n = a->len > b->len ? a->len : b->len;
    Lm2Big* r = lm2_big_alloc(n + 1);
    unsigned long long carry = 0;
    int i;
    for (i = 0; i < n; i++) {
        unsigned long long cur = carry;
        if (i < a->len) cur += a->limbs[i];
        if (i < b->len) cur += b->limbs[i];
        r->limbs[i] = (unsigned int)(cur % LM2_BASE);
        carry = cur / LM2_BASE;
    }
    r->len = n;
    if (carry) r->limbs[r->len++] = (unsigned int)carry;
    r->sign = r->len > 0 ? 1 : 0;
    lm2_big_norm(r);
    return r;
}
static Lm2Big* lm2_big_sub_abs(Lm2Big* a, Lm2Big* b) {
    Lm2Big* r = lm2_big_alloc(a->len);
    long long borrow = 0;
    int i;
    for (i = 0; i < a->len; i++) {
        long long cur = (long long)a->limbs[i] - borrow - (i < b->len ? (long long)b->limbs[i] : 0);
        if (cur < 0) { cur += LM2_BASE; borrow = 1; } else borrow = 0;
        r->limbs[i] = (unsigned int)cur;
    }
    r->len = a->len;
    r->sign = 1;
    lm2_big_norm(r);
    return r;
}
static LmValue lm2_big_add_raw(LmValue av, LmValue bv, int negate_b) {
    LmValue a = lm2_to_big(av);
    LmValue b = lm2_to_big(bv);
    Lm2Big* x = (Lm2Big*)LM2P(a);
    Lm2Big* y = (Lm2Big*)LM2P(b);
    int sb = negate_b ? -y->sign : y->sign;
    Lm2Big* r;
    if (x->sign == 0) {
        r = lm2_big_copy(y);
        r->sign = sb;
        return lm2_val(LM2_BIG, r);
    }
    if (sb == 0) return lm2_val(LM2_BIG, lm2_big_copy(x));
    if (x->sign == sb) {
        r = lm2_big_add_abs(x, y);
        r->sign = x->sign;
        return lm2_val(LM2_BIG, r);
    }
    {
        int c = lm2_big_cmp_abs(x, y);
        if (c == 0) return lm2_big_from_ll(0);
        if (c > 0) { r = lm2_big_sub_abs(x, y); r->sign = x->sign; }
        else { r = lm2_big_sub_abs(y, x); r->sign = sb; }
        return lm2_val(LM2_BIG, r);
    }
}
static LmValue lm2_big_mul(LmValue av, LmValue bv) {
    LmValue a = lm2_to_big(av);
    LmValue b = lm2_to_big(bv);
    Lm2Big* x = (Lm2Big*)LM2P(a);
    Lm2Big* y = (Lm2Big*)LM2P(b);
    Lm2Big* r;
    int i, j;
    if (x->sign == 0 || y->sign == 0) return lm2_big_from_ll(0);
    r = lm2_big_alloc(x->len + y->len + 1);
    r->len = x->len + y->len + 1;
    r->sign = x->sign * y->sign;
    for (i = 0; i < x->len; i++) {
        unsigned long long carry = 0;
        for (j = 0; j < y->len; j++) {
            unsigned long long cur = (unsigned long long)r->limbs[i + j] + (unsigned long long)x->limbs[i] * y->limbs[j] + carry;
            r->limbs[i + j] = (unsigned int)(cur % LM2_BASE);
            carry = cur / LM2_BASE;
        }
        j = i + y->len;
        while (carry) {
            unsigned long long cur = (unsigned long long)r->limbs[j] + carry;
            r->limbs[j] = (unsigned int)(cur % LM2_BASE);
            carry = cur / LM2_BASE;
            j++;
        }
    }
    lm2_big_norm(r);
    return lm2_val(LM2_BIG, r);
}
static Lm2Big* lm2_big_mul_small_abs(Lm2Big* a, unsigned int m) {
    Lm2Big* r = lm2_big_alloc(a->len + 3);
    unsigned long long carry = 0;
    int i;
    for (i = 0; i < a->len; i++) {
        unsigned long long cur = (unsigned long long)a->limbs[i] * (unsigned long long)m + carry;
        r->limbs[i] = (unsigned int)(cur % LM2_BASE);
        carry = cur / LM2_BASE;
    }
    r->len = a->len;
    while (carry) {
        r->limbs[r->len++] = (unsigned int)(carry % LM2_BASE);
        carry /= LM2_BASE;
    }
    r->sign = r->len ? 1 : 0;
    lm2_big_norm(r);
    return r;
}
static void lm2_big_divmod(LmValue av, LmValue bv, LmValue* qout, LmValue* rout) {
    LmValue a = lm2_to_big(av);
    LmValue b = lm2_to_big(bv);
    Lm2Big* x = (Lm2Big*)LM2P(a);
    Lm2Big* y = (Lm2Big*)LM2P(b);
    Lm2Big* q;
    Lm2Big* rem;
    int i, k;
    if (y->sign == 0) lm_die("you divided by zero.");
    q = lm2_big_alloc(x->len + 1);
    q->len = x->len;
    rem = lm2_big_alloc(y->len + 3);
    rem->len = 0;
    rem->sign = 0;
    for (i = x->len - 1; i >= 0; i--) {
        unsigned int lo = 0, hi = LM2_BASE - 1, digit = 0;
        for (k = rem->len; k > 0; k--) rem->limbs[k] = rem->limbs[k - 1];
        rem->limbs[0] = x->limbs[i];
        if (rem->len > 0) rem->len++;
        else if (x->limbs[i] != 0) rem->len = 1;
        rem->sign = rem->len ? 1 : 0;
        while (lo <= hi) {
            unsigned int mid = lo + (hi - lo) / 2;
            Lm2Big* prod = lm2_big_mul_small_abs(y, mid);
            int c = lm2_big_cmp_abs(prod, rem);
            free(prod->limbs);
            free(prod);
            if (c <= 0) {
                digit = mid;
                if (mid == LM2_BASE - 1) break;
                lo = mid + 1;
            } else {
                if (mid == 0) break;
                hi = mid - 1;
            }
        }
        if (digit > 0) {
            Lm2Big* prod = lm2_big_mul_small_abs(y, digit);
            Lm2Big* sub = lm2_big_sub_abs(rem, prod);
            free(prod->limbs);
            free(prod);
            if (sub->len) memcpy(rem->limbs, sub->limbs, sizeof(unsigned int) * (size_t)sub->len);
            rem->len = sub->len;
            rem->sign = rem->len ? 1 : 0;
            free(sub->limbs);
            free(sub);
        }
        q->limbs[i] = digit;
    }
    q->sign = x->sign * y->sign;
    lm2_big_norm(q);
    if (qout) *qout = lm2_val(LM2_BIG, q);
    if (rout) {
        Lm2Big* r = lm2_big_alloc(rem->len);
        if (rem->len) memcpy(r->limbs, rem->limbs, sizeof(unsigned int) * (size_t)rem->len);
        r->len = rem->len;
        r->sign = rem->len ? x->sign : 0;
        *rout = lm2_val(LM2_BIG, r);
    }
    free(rem->limbs);
    free(rem);
}
static void lm2_big_text(const Lm2Big* b, LmBuf* out) {
    char buf[32];
    int i;
    if (b->sign < 0) lm_buf_adds(out, "-");
    if (b->len == 0) { lm_buf_adds(out, "0"); return; }
    snprintf(buf, sizeof(buf), "%u", b->limbs[b->len - 1]);
    lm_buf_adds(out, buf);
    for (i = b->len - 2; i >= 0; i--) {
        snprintf(buf, sizeof(buf), "%09u", b->limbs[i]);
        lm_buf_adds(out, buf);
    }
}

/* ---------- datetime (UTC seconds) ---------- */
static long long lm2_days_from_civil(long long y, unsigned m, unsigned d) {
    long long era, yoe, doy, doe;
    y -= m <= 2;
    era = (y >= 0 ? y : y - 399) / 400;
    yoe = (unsigned long long)(y - era * 400);
    doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}
static void lm2_civil_from_days(long long z, long long* y, unsigned* m, unsigned* d) {
    long long era, doe, yoe, doy, mp, yr;
    unsigned q;
    z += 719468;
    era = (z >= 0 ? z : z - 146096) / 146097;
    doe = (unsigned long long)(z - era * 146097);
    yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    yr = yoe + era * 400;
    doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    mp = (5 * doy + 2) / 153;
    *d = (unsigned)(doy - (153 * mp + 2) / 5 + 1);
    q = (unsigned)(mp < 10 ? mp + 3 : mp - 9);
    *m = q;
    *y = yr + (*m <= 2);
}
static LmValue lm2_dt_new(long long epoch) {
    Lm2Date* t = (Lm2Date*)malloc(sizeof(Lm2Date));
    if (!t) lm_die("lumel ran out of memory.");
    t->epoch = epoch;
    return lm2_val(LM2_DT, t);
}
static LmValue lm2_dt_from_parts(long long y, unsigned mo, unsigned d, unsigned h, unsigned mi, unsigned s) {
    if (mo < 1 || mo > 12 || d < 1 || d > 31 || h > 23 || mi > 59 || s > 60) lm_die("that date or time is not valid.");
    return lm2_dt_new(lm2_days_from_civil(y, mo, d) * 86400 + (long long)h * 3600 + (long long)mi * 60 + (long long)s);
}
static LmValue lm2_dt_parse_text(const char* text) {
    long long y = 0;
    int mo = 1, d = 1, h = 0, mi = 0, s = 0, n = 0;
    size_t len;
    if (!text) lm_die("datetime needs text or parts.");
    while (*text == ' ') text++;
    if (sscanf(text, "%lld-%d-%d%n", &y, &mo, &d, &n) < 3) lm_die("datetime text must look like 2026-12-19 or 2026-12-19T10:30:00.");
    len = strlen(text);
    if ((size_t)n < len) {
        const char* p = text + n;
        if (*p != 'T' && *p != 't' && *p != ' ') lm_die("datetime text has an unknown part.");
        p++;
        if (sscanf(p, "%d:%d:%d", &h, &mi, &s) < 2) lm_die("datetime text has a bad time.");
    }
    return lm2_dt_from_parts(y, (unsigned)mo, (unsigned)d, (unsigned)h, (unsigned)mi, (unsigned)s);
}
static void lm2_dt_fields(const Lm2Date* t, long long* y, unsigned* mo, unsigned* d, unsigned* h, unsigned* mi, unsigned* s) {
    long long days, rem;
    days = t->epoch / 86400;
    rem = t->epoch - days * 86400;
    if (rem < 0) { rem += 86400; days--; }
    lm2_civil_from_days(days, y, mo, d);
    *h = (unsigned)(rem / 3600);
    *mi = (unsigned)((rem % 3600) / 60);
    *s = (unsigned)(rem % 60);
}
static void lm2_dt_text(const Lm2Date* t, LmBuf* out) {
    char buf[64];
    long long y;
    unsigned mo, d, h, mi, s;
    lm2_dt_fields(t, &y, &mo, &d, &h, &mi, &s);
    snprintf(buf, sizeof(buf), "%04lld-%02u-%02uT%02u:%02u:%02uZ", y, mo, d, h, mi, s);
    lm_buf_adds(out, buf);
}
