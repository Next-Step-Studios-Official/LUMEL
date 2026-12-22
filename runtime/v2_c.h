/* Lumel 2.0 runtime core, part C: values, display, equality, fields and operators. */
static LmValue lm2_builtin(const char* name, int argc, LmValue* argv);

/* ---------- text building for interpolated strings ---------- */
static LmValue lm2_text_const(const char* s) {
    LmValue v = lm_null();
    v.kind = 4;
    v.s = (char*)(s ? s : "");
    return v;
}
static LmValue lm2_concat(int n, LmValue* parts) {
    LmBuf b;
    LmValue r = lm_null();
    int i;
    lm_buf_init(&b);
    for (i = 0; i < n; i++) lm_display(&b, parts[i]);
    r.kind = 4;
    if (b.d) r.s = b.d;
    else r.s = lm_copy_str("");
    return r;
}

/* Record updates used by the 2.0 builtins: text keys are immutable managed
 * strings, so the record can keep the key text directly instead of copying
 * it twice. */
static int lm2_rec_find_c(LmRec* r, const char* key) {
    int i;
    for (i = 0; i < r->len; i++) if (strcmp(r->keys[i], key) == 0) return i;
    return -1;
}
static LmValue lm2_rec_put_key(LmValue rec, char* key, LmValue val) {
    LmRec* r;
    int i;
    if (rec.kind != 6) lm_die("put needs a record, a key text, and a value.");
    r = rec.rec;
    i = lm2_rec_find_c(r, key);
    if (i >= 0) { r->vals[i] = val; return rec; }
    if (r->len >= r->cap) {
        int nc = r->cap ? r->cap * 2 : 4;
        if (r->inline_vals) {
            LmValue* nv = (LmValue*)malloc(sizeof(LmValue) * (size_t)nc);
            if (!nv) lm_die("lumel ran out of memory.");
            if (r->len > 0) memcpy(nv, r->vals, sizeof(LmValue) * (size_t)r->len);
            r->vals = nv;
            r->inline_vals = 0;
        } else {
            r->vals = (LmValue*)realloc(r->vals, sizeof(LmValue) * (size_t)nc);
            if (!r->vals) lm_die("lumel ran out of memory.");
        }
        r->cap = nc;
    }
    if (r->len >= r->kcap) {
        /* The compact key block holds pointer slots followed by key text.
         * Moving it would leave the old text behind, so copy each key out. */
        int nk = r->kcap ? r->kcap * 2 : 4;
        int j;
        char** arr = (char**)malloc(sizeof(char*) * (size_t)nk);
        if (!arr) lm_die("lumel ran out of memory.");
        for (j = 0; j < r->len; j++) arr[j] = lm_copy_str(r->keys[j]);
        r->keys = arr;
        r->kcap = nk;
    }
    r->keys[r->len] = key;
    r->vals[r->len] = val;
    r->len++;
    return rec;
}
static LmValue lm2_rec_put_text(LmValue rec, LmValue key, LmValue val) {
    if (key.kind != 4) lm_die("put needs a record, a key text, and a value.");
    return lm2_rec_put_key(rec, key.s, val);
}
static LmValue lm2_rec_put_cstr(LmValue rec, const char* key, LmValue val) {
    return lm2_rec_put_key(rec, lm_copy_str(key), val);
}
/* Literal field name from generated code: the C string lives for the whole run
 * and free() is a no-op under the collector, so the record can use it directly. */
static LmValue lm2_builtin_put_c(LmValue rec, const char* key, LmValue val) {
    return lm2_rec_put_key(rec, (char*)key, val);
}

static int lm2_display_hook(LmBuf* b, LmValue v) {
    int i;
    if (v.kind == LM2_FN) { lm_buf_adds(b, "<task "); lm_buf_adds(b, ((Lm2Fn*)LM2P(v))->name); lm_buf_adds(b, ">"); return 1; }
    if (v.kind == LM2_CELL) { lm_display(b, ((Lm2Cell*)LM2P(v))->v); return 1; }
    if (v.kind == LM2_SET) {
        Lm2Set* s = (Lm2Set*)LM2P(v);
        lm_buf_adds(b, "{");
        for (i = 0; i < s->len; i++) { if (i) lm_buf_adds(b, ", "); lm_display(b, s->items[i]); }
        lm_buf_adds(b, "}");
        return 1;
    }
    if (v.kind == LM2_TUPLE) {
        Lm2Tuple* t = (Lm2Tuple*)LM2P(v);
        lm_buf_adds(b, "(");
        for (i = 0; i < t->len; i++) { if (i) lm_buf_adds(b, ", "); lm_display(b, t->items[i]); }
        lm_buf_adds(b, ")");
        return 1;
    }
    if (v.kind == LM2_BYTES) { char nb[64]; snprintf(nb, sizeof(nb), "bytes(%lu)", (unsigned long)((Lm2Bytes*)LM2P(v))->len); lm_buf_adds(b, nb); return 1; }
    if (v.kind == LM2_DEC) { lm2_dec_text((Lm2Dec*)LM2P(v), b); return 1; }
    if (v.kind == LM2_BIG) { lm2_big_text((Lm2Big*)LM2P(v), b); return 1; }
    if (v.kind == LM2_DT) { lm2_dt_text((Lm2Date*)LM2P(v), b); return 1; }
    if (v.kind == LM2_ERR) {
        Lm2Err* e = (Lm2Err*)LM2P(v);
        lm_buf_adds(b, "error(\""); lm_buf_adds(b, e->msg); lm_buf_adds(b, "\")");
        return 1;
    }
    if (v.kind == LM2_OK) { lm_buf_adds(b, "ok("); lm_display(b, ((Lm2Ok*)LM2P(v))->v); lm_buf_adds(b, ")"); return 1; }
    if (v.kind == LM2_STRUCT) {
        Lm2Struct* s = (Lm2Struct*)LM2P(v);
        lm_buf_adds(b, s->type); lm_buf_adds(b, " { ");
        if (s->fields.kind == 6) {
            LmRec* r = s->fields.rec;
            for (i = 0; i < r->len; i++) { if (i) lm_buf_adds(b, ", "); lm_buf_adds(b, r->keys[i]); lm_buf_adds(b, ": "); lm_display(b, r->vals[i]); }
        }
        lm_buf_adds(b, " }");
        return 1;
    }
    if (v.kind == LM2_ENUM) {
        Lm2Enum* e = (Lm2Enum*)LM2P(v);
        lm_buf_adds(b, e->type); lm_buf_adds(b, "."); lm_buf_adds(b, e->variant);
        if (e->argc > 0) {
            lm_buf_adds(b, "(");
            for (i = 0; i < e->argc; i++) { if (i) lm_buf_adds(b, ", "); lm_display(b, e->args[i]); }
            lm_buf_adds(b, ")");
        }
        return 1;
    }
    if (v.kind == LM2_CHAN) { lm_buf_adds(b, "<channel>"); return 1; }
    if (v.kind == LM2_TASK) { lm_buf_adds(b, "<task>"); return 1; }
    if (v.kind == LM2_MISSING) { lm_buf_adds(b, "<missing>"); return 1; }
    return 0;
}

static int lm2_truth_hook(LmValue v) {
    if (v.kind == LM2_SET) return ((Lm2Set*)LM2P(v))->len > 0;
    if (v.kind == LM2_TUPLE) return ((Lm2Tuple*)LM2P(v))->len > 0;
    if (v.kind == LM2_BYTES) return ((Lm2Bytes*)LM2P(v))->len > 0;
    if (v.kind == LM2_OK) return lm_truth(((Lm2Ok*)LM2P(v))->v);
    if (v.kind == LM2_ERR || v.kind == LM2_MISSING) return 0;
    return 1;
}

static int lm2_equal_depth(LmValue a, LmValue b, int d) {
    int i;
    if (d > 32) return a.kind == b.kind && LM2P(a) == LM2P(b);
    if (a.kind >= 7 || b.kind >= 7) {
        if ((a.kind == LM2_DEC || a.kind == 1) && (b.kind == LM2_DEC || b.kind == 1)) {
            LmValue x = lm2_to_dec(a), y = lm2_to_dec(b);
            Lm2Dec* dx = (Lm2Dec*)LM2P(x); Lm2Dec* dy = (Lm2Dec*)LM2P(y);
            long long cx, cy; int s;
            lm2_dec_align(dx, dy, &cx, &cy, &s);
            return cx == cy;
        }
        if ((a.kind == LM2_BIG || a.kind == 1) && (b.kind == LM2_BIG || b.kind == 1)) {
            LmValue x = lm2_to_big(a), y = lm2_to_big(b);
            return lm2_big_cmp((Lm2Big*)LM2P(x), (Lm2Big*)LM2P(y)) == 0;
        }
        if (a.kind != b.kind) return 0;
        if (a.kind == LM2_TUPLE) {
            Lm2Tuple* x = (Lm2Tuple*)LM2P(a); Lm2Tuple* y = (Lm2Tuple*)LM2P(b);
            if (x->len != y->len) return 0;
            for (i = 0; i < x->len; i++) if (!lm2_equal_depth(x->items[i], y->items[i], d + 1)) return 0;
            return 1;
        }
        if (a.kind == LM2_SET) {
            Lm2Set* x = (Lm2Set*)LM2P(a); Lm2Set* y = (Lm2Set*)LM2P(b);
            if (x->len != y->len) return 0;
            for (i = 0; i < x->len; i++) if (!lm2_set_has(b, x->items[i])) return 0;
            return 1;
        }
        if (a.kind == LM2_BYTES) {
            Lm2Bytes* x = (Lm2Bytes*)LM2P(a); Lm2Bytes* y = (Lm2Bytes*)LM2P(b);
            return x->len == y->len && (x->len == 0 || memcmp(x->data, y->data, x->len) == 0);
        }
        if (a.kind == LM2_DEC) {
            Lm2Dec* x = (Lm2Dec*)LM2P(a); Lm2Dec* y = (Lm2Dec*)LM2P(b);
            long long cx, cy; int s;
            lm2_dec_align(x, y, &cx, &cy, &s);
            return cx == cy;
        }
        if (a.kind == LM2_BIG) return lm2_big_cmp((Lm2Big*)LM2P(a), (Lm2Big*)LM2P(b)) == 0;
        if (a.kind == LM2_DT) return ((Lm2Date*)LM2P(a))->epoch == ((Lm2Date*)LM2P(b))->epoch;
        if (a.kind == LM2_OK) return lm2_equal_depth(((Lm2Ok*)LM2P(a))->v, ((Lm2Ok*)LM2P(b))->v, d + 1);
        if (a.kind == LM2_STRUCT) {
            Lm2Struct* x = (Lm2Struct*)LM2P(a); Lm2Struct* y = (Lm2Struct*)LM2P(b);
            LmRec* rx; LmRec* ry;
            if (strcmp(x->type, y->type) != 0) return 0;
            if (x->fields.kind != 6 || y->fields.kind != 6) return 0;
            rx = x->fields.rec; ry = y->fields.rec;
            if (rx->len != ry->len) return 0;
            for (i = 0; i < rx->len; i++) {
                int j, found = -1;
                for (j = 0; j < ry->len; j++) if (strcmp(rx->keys[i], ry->keys[j]) == 0) { found = j; break; }
                if (found < 0 || !lm2_equal_depth(rx->vals[i], ry->vals[found], d + 1)) return 0;
            }
            return 1;
        }
        if (a.kind == LM2_ENUM) {
            Lm2Enum* x = (Lm2Enum*)LM2P(a); Lm2Enum* y = (Lm2Enum*)LM2P(b);
            if (strcmp(x->type, y->type) != 0 || strcmp(x->variant, y->variant) != 0 || x->argc != y->argc) return 0;
            for (i = 0; i < x->argc; i++) if (!lm2_equal_depth(x->args[i], y->args[i], d + 1)) return 0;
            return 1;
        }
        if (a.kind == LM2_ERR) {
            Lm2Err* x = (Lm2Err*)LM2P(a); Lm2Err* y = (Lm2Err*)LM2P(b);
            return x == y;
        }
        return LM2P(a) == LM2P(b);
    }
    return lm_equal(a, b);
}
static int lm2_equal(LmValue a, LmValue b) { return lm2_equal_depth(a, b, 0); }
static int lm2_equal_hook(LmValue a, LmValue b) { return lm2_equal(a, b); }

static int lm2_compare(LmValue a, LmValue b) {
    if ((a.kind == LM2_DEC || a.kind == 1) && (b.kind == LM2_DEC || b.kind == 1)) {
        LmValue x = lm2_to_dec(a), y = lm2_to_dec(b);
        long long cx, cy; int s;
        lm2_dec_align((Lm2Dec*)LM2P(x), (Lm2Dec*)LM2P(y), &cx, &cy, &s);
        return (cx > cy) - (cx < cy);
    }
    if ((a.kind == LM2_BIG || a.kind == 1) && (b.kind == LM2_BIG || b.kind == 1)) {
        LmValue x = lm2_to_big(a), y = lm2_to_big(b);
        return lm2_big_cmp((Lm2Big*)LM2P(x), (Lm2Big*)LM2P(y));
    }
    if (a.kind == LM2_DT && b.kind == LM2_DT) {
        long long x = ((Lm2Date*)LM2P(a))->epoch, y = ((Lm2Date*)LM2P(b))->epoch;
        return (x > y) - (x < y);
    }
    if ((a.kind == 1 && b.kind == 1) || (a.kind == 4 && b.kind == 4)) return lm_cmp(a, b);
    lm_die("comparison needs two numbers, texts, decimals, bigints or datetimes.");
    return 0;
}
static int lm2_cmp_hook(LmValue a, LmValue b) { return lm2_compare(a, b); }

static LmValue lm2_type(LmValue v) {
    if (v.kind == 1) return lm_text("number");
    if (v.kind == 2) return lm_text("boolean");
    if (v.kind == 3) return lm_text("nothing");
    if (v.kind == 4) return lm_text("text");
    if (v.kind == 5) return lm_text("list");
    if (v.kind == 6) return lm_text("record");
    if (v.kind == LM2_FN) return lm_text("task");
    if (v.kind == LM2_SET) return lm_text("set");
    if (v.kind == LM2_TUPLE) return lm_text("tuple");
    if (v.kind == LM2_BYTES) return lm_text("bytes");
    if (v.kind == LM2_DEC) return lm_text("decimal");
    if (v.kind == LM2_BIG) return lm_text("bigint");
    if (v.kind == LM2_DT) return lm_text("datetime");
    if (v.kind == LM2_ERR) return lm_text("error");
    if (v.kind == LM2_OK) return lm_text("result");
    if (v.kind == LM2_STRUCT) return lm_text(((Lm2Struct*)LM2P(v))->type);
    if (v.kind == LM2_ENUM) return lm_text(((Lm2Enum*)LM2P(v))->type);
    if (v.kind == LM2_CHAN) return lm_text("channel");
    if (v.kind == LM2_TASK) return lm_text("task");
    if (v.kind == LM2_CELL) return lm_text("cell");
    return lm_text("nothing");
}

static int lm2_count_hook(LmValue v) {
    if (v.kind == LM2_SET) return ((Lm2Set*)LM2P(v))->len;
    if (v.kind == LM2_TUPLE) return ((Lm2Tuple*)LM2P(v))->len;
    if (v.kind == LM2_BYTES) return (int)((Lm2Bytes*)LM2P(v))->len;
    lm_die("count needs a list, text, record, set, tuple or bytes.");
    return 0;
}

static LmValue lm2_index_hook(LmValue base, LmValue idxv) {
    int idx = (int)lm_as_num(idxv);
    if (base.kind == LM2_TUPLE) {
        Lm2Tuple* t = (Lm2Tuple*)LM2P(base);
        if (idx < 1 || idx > t->len) lm_die("tuple position is outside the tuple.");
        return t->items[idx - 1];
    }
    if (base.kind == LM2_SET) {
        Lm2Set* s = (Lm2Set*)LM2P(base);
        if (idx < 1 || idx > s->len) lm_die("set position is outside the set.");
        return s->items[idx - 1];
    }
    if (base.kind == LM2_BYTES) {
        Lm2Bytes* b = (Lm2Bytes*)LM2P(base);
        if (idx < 1 || idx > (int)b->len) lm_die("bytes position is outside the bytes.");
        return lm_num((double)b->data[idx - 1]);
    }
    lm_die("index with [...] needs a list, tuple, set, bytes or record.");
    return lm_null();
}
static LmValue lm2_index(LmValue base, LmValue idxv) {
    if (base.kind == 4) {
        if (idxv.kind != 1) lm_die("text position must be a number.");
        return lm_bi_text_at(base, idxv);
    }
    if (base.kind >= 7) return lm2_index_hook(base, idxv);
    return lm_index(base, idxv);
}

static LmValue lm2_field(LmValue base, const char* key) {
    if (base.kind == 6) return lm_field(base, key);
    if (base.kind == LM2_STRUCT) {
        Lm2Struct* s = (Lm2Struct*)LM2P(base);
        int i;
        for (i = 0; i < s->fields.rec->len; i++) if (strcmp(s->fields.rec->keys[i], key) == 0) return s->fields.rec->vals[i];
        lm_die("the struct has no such field.");
        return lm_null();
    }
    if (base.kind == LM2_ERR) {
        Lm2Err* e = (Lm2Err*)LM2P(base);
        if (strcmp(key, "message") == 0) return lm_text(e->msg);
        if (strcmp(key, "code") == 0) return lm_text(e->code);
        if (strcmp(key, "data") == 0) return e->data;
        if (strcmp(key, "line") == 0) return lm_num((double)e->line);
        if (strcmp(key, "file") == 0) return lm_text(e->file ? e->file : "");
        lm_die("an error has message, code and data.");
        return lm_null();
    }
    if (base.kind == LM2_OK) {
        if (strcmp(key, "value") == 0) return ((Lm2Ok*)LM2P(base))->v;
        lm_die("a result value has one field: value.");
        return lm_null();
    }
    if (base.kind == LM2_DT) {
        long long y; unsigned mo, d, h, mi, s;
        lm2_dt_fields((Lm2Date*)LM2P(base), &y, &mo, &d, &h, &mi, &s);
        if (strcmp(key, "year") == 0) return lm_num((double)y);
        if (strcmp(key, "month") == 0) return lm_num((double)mo);
        if (strcmp(key, "day") == 0) return lm_num((double)d);
        if (strcmp(key, "hour") == 0) return lm_num((double)h);
        if (strcmp(key, "minute") == 0) return lm_num((double)mi);
        if (strcmp(key, "second") == 0) return lm_num((double)s);
        lm_die("a datetime has year, month, day, hour, minute and second.");
        return lm_null();
    }
    if (base.kind == LM2_ENUM) {
        Lm2Enum* e = (Lm2Enum*)LM2P(base);
        if (strcmp(key, "variant") == 0) return lm_text(e->variant);
        lm_die("an enum value has one field: variant.");
        return lm_null();
    }
    lm_die("field access needs a record, struct, error, result or datetime.");
    return lm_null();
}
static LmValue lm2_set_field(LmValue base, const char* key, LmValue val) {
    if (base.kind == 6) return lm2_rec_put_cstr(base, key, val);
    if (base.kind == LM2_STRUCT) {
        Lm2Struct* s = (Lm2Struct*)LM2P(base);
        lm2_rec_put_cstr(s->fields, key, val);
        return base;
    }
    lm_die("field assignment needs a record or a struct.");
    return base;
}
static LmValue lm2_set_index(LmValue base, LmValue idxv, LmValue val) {
    if (base.kind == 5) {
        int idx = (int)lm_as_num(idxv);
        if (idx < 1 || idx > base.list->len) lm_die("list position is outside the list.");
        base.list->items[idx - 1] = val;
        return base;
    }
    if (base.kind == 6) {
        if (idxv.kind != 4) lm_die("record index needs a field name.");
        return lm2_rec_put_text(base, idxv, val);
    }
    lm_die("item assignment needs a list or a record.");
    return base;
}

static LmValue lm2_add(LmValue a, LmValue b) {
    if ((a.kind == 1 && b.kind == 1) || (a.kind == 4 && b.kind == 4)) return lm_add(a, b);
    if ((a.kind == LM2_DEC || a.kind == 1) && (b.kind == LM2_DEC || b.kind == 1)) return lm2_dec_add(a, b, 1);
    if ((a.kind == LM2_BIG || a.kind == 1) && (b.kind == LM2_BIG || b.kind == 1)) return lm2_big_add_raw(a, b, 0);
    if (a.kind == 5 && b.kind == 5) {
        LmValue out = lm_list_new();
        int i;
        for (i = 0; i < a.list->len; i++) out = lm_append(out, a.list->items[i]);
        for (i = 0; i < b.list->len; i++) out = lm_append(out, b.list->items[i]);
        return out;
    }
    if (a.kind == LM2_SET && b.kind == LM2_SET) {
        LmValue out = lm2_set_new();
        Lm2Set* x = (Lm2Set*)LM2P(a); Lm2Set* y = (Lm2Set*)LM2P(b);
        int i;
        for (i = 0; i < x->len; i++) lm2_set_add(out, x->items[i]);
        for (i = 0; i < y->len; i++) lm2_set_add(out, y->items[i]);
        return out;
    }
    if (a.kind == LM2_BYTES && b.kind == LM2_BYTES) {
        Lm2Bytes* x = (Lm2Bytes*)LM2P(a); Lm2Bytes* y = (Lm2Bytes*)LM2P(b);
        Lm2Bytes* out = (Lm2Bytes*)LM2P(lm2_bytes_new(NULL, x->len + y->len));
        if (x->len) memcpy(out->data, x->data, x->len);
        if (y->len) memcpy(out->data + x->len, y->data, y->len);
        return lm2_val(LM2_BYTES, out);
    }
    if (a.kind == LM2_TUPLE && b.kind == LM2_TUPLE) {
        Lm2Tuple* x = (Lm2Tuple*)LM2P(a); Lm2Tuple* y = (Lm2Tuple*)LM2P(b);
        LmValue* tmp = (LmValue*)malloc(sizeof(LmValue) * (size_t)(x->len + y->len));
        LmValue out;
        if (x->len + y->len && !tmp) lm_die("lumel ran out of memory.");
        if (x->len) memcpy(tmp, x->items, sizeof(LmValue) * (size_t)x->len);
        if (y->len) memcpy(tmp + x->len, y->items, sizeof(LmValue) * (size_t)y->len);
        out = lm2_tuple_from(x->len + y->len, tmp);
        free(tmp);
        return out;
    }
    lm_die("+ needs two numbers, two texts, two lists, two sets, two tuples or two bytes.");
    return lm_null();
}
static LmValue lm2_sub(LmValue a, LmValue b) {
    if (a.kind == 1 && b.kind == 1) return lm_sub(a, b);
    if ((a.kind == LM2_DEC || a.kind == 1) && (b.kind == LM2_DEC || b.kind == 1)) return lm2_dec_add(a, b, -1);
    if ((a.kind == LM2_BIG || a.kind == 1) && (b.kind == LM2_BIG || b.kind == 1)) return lm2_big_add_raw(a, b, 1);
    lm_die("- needs two numbers, two decimals or two bigints.");
    return lm_null();
}
static LmValue lm2_mul(LmValue a, LmValue b) {
    if (a.kind == 1 && b.kind == 1) return lm_mul(a, b);
    if ((a.kind == LM2_DEC || a.kind == 1) && (b.kind == LM2_DEC || b.kind == 1)) return lm2_dec_mul(a, b);
    if ((a.kind == LM2_BIG || a.kind == 1) && (b.kind == LM2_BIG || b.kind == 1)) return lm2_big_mul(a, b);
    lm_die("* needs two numbers, two decimals or two bigints.");
    return lm_null();
}
static LmValue lm2_div(LmValue a, LmValue b) {
    if (a.kind == 1 && b.kind == 1) return lm_div(a, b);
    if ((a.kind == LM2_DEC || a.kind == 1) && (b.kind == LM2_DEC || b.kind == 1)) return lm2_dec_div(a, b);
    if ((a.kind == LM2_BIG || a.kind == 1) && (b.kind == LM2_BIG || b.kind == 1)) {
        LmValue q;
        lm2_big_divmod(a, b, &q, NULL);
        return q;
    }
    lm_die("/ needs two numbers, two decimals or two bigints.");
    return lm_null();
}
static LmValue lm2_mod(LmValue a, LmValue b) {
    if (a.kind == 1 && b.kind == 1) return lm_mod(a, b);
    if ((a.kind == LM2_BIG || a.kind == 1) && (b.kind == LM2_BIG || b.kind == 1)) {
        LmValue r;
        lm2_big_divmod(a, b, NULL, &r);
        return r;
    }
    lm_die("% needs two numbers or two bigints.");
    return lm_null();
}
static LmValue lm2_neg(LmValue a) {
    if (a.kind == 1) return lm_neg(a);
    if (a.kind == LM2_DEC) { Lm2Dec* d = (Lm2Dec*)LM2P(a); return lm2_dec_new(-d->coeff, d->scale); }
    if (a.kind == LM2_BIG) { Lm2Big* b = (Lm2Big*)LM2P(a); Lm2Big* c = lm2_big_copy(b); c->sign = -c->sign; return lm2_val(LM2_BIG, c); }
    lm_die("unary - needs a number, decimal or bigint.");
    return lm_null();
}
static LmValue lm2_not(LmValue a) { return lm_bool(!lm_truth(a)); }

static const char* lm2_prim_method(const char* tname, const char* name) {
    if (strcmp(tname, "text") == 0) {
        if (!strcmp(name, "upper") || !strcmp(name, "lower") || !strcmp(name, "trim") || !strcmp(name, "split") || !strcmp(name, "contains") || !strcmp(name, "starts_with") || !strcmp(name, "ends_with") || !strcmp(name, "replace") || !strcmp(name, "reverse")) return name;
    }
    if (strcmp(tname, "list") == 0) {
        if (!strcmp(name, "append") || !strcmp(name, "remove") || !strcmp(name, "find") || !strcmp(name, "sort")) return name;
        if (!strcmp(name, "push")) return "append";
    }
    if (strcmp(tname, "record") == 0) {
        if (!strcmp(name, "has") || !strcmp(name, "get") || !strcmp(name, "put") || !strcmp(name, "drop") || !strcmp(name, "keys")) return name;
    }
    if (strcmp(tname, "set") == 0) {
        if (!strcmp(name, "add")) return "append";
        if (!strcmp(name, "has") || !strcmp(name, "contains")) return "contains";
    }
    return NULL;
}
static LmValue lm2_call_method(LmValue obj, const char* name, int argc, LmValue* argv) {
    if (obj.kind == LM2_STRUCT) {
        Lm2Struct* s = (Lm2Struct*)LM2P(obj);
        LmValue fv = lm2_find_method(s->type, name);
        if (fv.kind == LM2_FN) {
            LmValue* all = (LmValue*)malloc(sizeof(LmValue) * (size_t)(argc + 1));
            LmValue r;
            if (!all) lm_die("lumel ran out of memory.");
            all[0] = obj;
            if (argc) memcpy(all + 1, argv, sizeof(LmValue) * (size_t)argc);
            r = lm2_call(fv, argc + 1, all);
            free(all);
            return r;
        }
        lm_die("this struct has no such method.");
    }
    if (obj.kind == 6) {
        int i;
        for (i = 0; i < obj.rec->len; i++) {
            if (strcmp(obj.rec->keys[i], name) == 0 && obj.rec->vals[i].kind == LM2_FN) return lm2_call(obj.rec->vals[i], argc, argv);
        }
    }
    {
        LmValue t = lm2_type(obj);
        const char* bname = lm2_prim_method(t.s, name);
        if (bname) {
            LmValue* all = (LmValue*)malloc(sizeof(LmValue) * (size_t)(argc + 1));
            LmValue r;
            if (!all) lm_die("lumel ran out of memory.");
            all[0] = obj;
            if (argc) memcpy(all + 1, argv, sizeof(LmValue) * (size_t)argc);
            r = lm2_builtin(bname, argc + 1, all);
            free(all);
            return r;
        }
        /* A free task can act as a method on a value of its first argument type. */
        {
            LmValue fv = lm2_find_method(t.s, name);
            if (fv.kind == LM2_FN) {
                LmValue* all = (LmValue*)malloc(sizeof(LmValue) * (size_t)(argc + 1));
                LmValue r;
                if (!all) lm_die("lumel ran out of memory.");
                all[0] = obj;
                if (argc) memcpy(all + 1, argv, sizeof(LmValue) * (size_t)argc);
                r = lm2_call(fv, argc + 1, all);
                free(all);
                return r;
            }
        }
    }
    lm_die("this value has no such method.");
    return lm_null();
}
