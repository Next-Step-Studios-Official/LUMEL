/* Lumel 2.0 runtime core, part E: channels, tasks, builtins and setup. */
#ifdef _WIN32
typedef struct { CRITICAL_SECTION cs; } Lm2Mu;
typedef struct { CONDITION_VARIABLE cv; } Lm2Cv;
static void lm2_mu_init(Lm2Mu* m) { InitializeCriticalSection(&m->cs); }
static void lm2_mu_lock(Lm2Mu* m) { EnterCriticalSection(&m->cs); }
static void lm2_mu_unlock(Lm2Mu* m) { LeaveCriticalSection(&m->cs); }
static void lm2_cv_init(Lm2Cv* c) { InitializeConditionVariable(&c->cv); }
static void lm2_cv_wait(Lm2Cv* c, Lm2Mu* m) { SleepConditionVariableCS(&c->cv, &m->cs, INFINITE); }
static void lm2_cv_signal(Lm2Cv* c) { WakeConditionVariable(&c->cv); }
static void lm2_cv_bcast(Lm2Cv* c) { WakeAllConditionVariable(&c->cv); }
#else
typedef struct { pthread_mutex_t mu; } Lm2Mu;
typedef struct { pthread_cond_t cv; } Lm2Cv;
static void lm2_mu_init(Lm2Mu* m) { pthread_mutex_init(&m->mu, NULL); }
static void lm2_mu_lock(Lm2Mu* m) { pthread_mutex_lock(&m->mu); }
static void lm2_mu_unlock(Lm2Mu* m) { pthread_mutex_unlock(&m->mu); }
static void lm2_cv_init(Lm2Cv* c) { pthread_cond_init(&c->cv, NULL); }
static void lm2_cv_wait(Lm2Cv* c, Lm2Mu* m) { pthread_cond_wait(&c->cv, &m->mu); }
static void lm2_cv_signal(Lm2Cv* c) { pthread_cond_signal(&c->cv); }
static void lm2_cv_bcast(Lm2Cv* c) { pthread_cond_broadcast(&c->cv); }
#endif

struct Lm2Chan {
    Lm2Mu mu;
    Lm2Cv cv;
    int cap;
    int len;
    int head;
    int closed;
    int has_item;
    LmValue item;
    LmValue* buf;
};
struct Lm2Task {
    LmValue fn;
    LmValue result;
    LmValue error;
    int has_error;
    int joined;
#ifdef _WIN32
    HANDLE th;
#else
    pthread_t th;
#endif
};

static LmValue lm2_chan_new(int cap) {
    Lm2Chan* c = (Lm2Chan*)calloc(1, sizeof(Lm2Chan));
    if (!c) lm_die("lumel ran out of memory.");
    if (cap < 0) cap = 0;
    c->cap = cap;
    if (cap > 0) {
        c->buf = (LmValue*)malloc(sizeof(LmValue) * (size_t)cap);
        if (!c->buf) lm_die("lumel ran out of memory.");
    }
    lm2_mu_init(&c->mu);
    lm2_cv_init(&c->cv);
    return lm2_val(LM2_CHAN, c);
}
static void lm2_send(LmValue cv, LmValue item) {
    Lm2Chan* c;
    if (cv.kind != LM2_CHAN) lm_die("send needs a channel and a value.");
    c = (Lm2Chan*)LM2P(cv);
    lm2_mu_lock(&c->mu);
    if (c->closed) { lm2_mu_unlock(&c->mu); lm2_runtime_error("cannot send on a closed channel."); }
    if (c->cap == 0) {
        while (c->has_item && !c->closed) lm2_cv_wait(&c->cv, &c->mu);
        if (c->closed) { lm2_mu_unlock(&c->mu); lm2_runtime_error("cannot send on a closed channel."); }
        c->item = item;
        c->has_item = 1;
        lm2_cv_bcast(&c->cv);
    } else {
        while (c->len == c->cap && !c->closed) lm2_cv_wait(&c->cv, &c->mu);
        if (c->closed) { lm2_mu_unlock(&c->mu); lm2_runtime_error("cannot send on a closed channel."); }
        c->buf[(c->head + c->len) % c->cap] = item;
        c->len++;
        lm2_cv_bcast(&c->cv);
    }
    lm2_mu_unlock(&c->mu);
}
static LmValue lm2_receive(LmValue cv) {
    Lm2Chan* c;
    LmValue v;
    if (cv.kind != LM2_CHAN) lm_die("receive needs a channel.");
    c = (Lm2Chan*)LM2P(cv);
    lm2_mu_lock(&c->mu);
    if (c->cap == 0) {
        while (!c->has_item && !c->closed) lm2_cv_wait(&c->cv, &c->mu);
        if (c->has_item) { v = c->item; c->has_item = 0; c->item = lm_null(); }
        else v = lm_null();
    } else {
        while (c->len == 0 && !c->closed) lm2_cv_wait(&c->cv, &c->mu);
        if (c->len > 0) { v = c->buf[c->head]; c->head = (c->head + 1) % c->cap; c->len--; }
        else v = lm_null();
    }
    lm2_cv_bcast(&c->cv);
    lm2_mu_unlock(&c->mu);
    return v;
}
static void lm2_chan_close(LmValue cv) {
    Lm2Chan* c;
    if (cv.kind != LM2_CHAN) lm_die("close_channel needs a channel.");
    c = (Lm2Chan*)LM2P(cv);
    lm2_mu_lock(&c->mu);
    c->closed = 1;
    lm2_cv_bcast(&c->cv);
    lm2_mu_unlock(&c->mu);
}

typedef struct Lm2TaskStart { Lm2Task* task; LmValue fn; int argc; LmValue* argv; } Lm2TaskStart;
#ifdef _WIN32
static DWORD WINAPI lm2_task_thread(LPVOID p) {
#else
static void* lm2_task_thread(void* p) {
#endif
    Lm2TaskStart* st = (Lm2TaskStart*)p;
    {
        Lm2Try tr;
        lm2_state();
        if (setjmp(tr.jb) == 0) {
            LmValue r;
            lm2_try_push(&tr);
            r = lm2_call(st->fn, st->argc, st->argv);
            lm2_try_pop();
            st->task->result = r;
        } else {
            st->task->error = lm2_take_thrown();
            st->task->has_error = 1;
        }
        free(st->argv);
        free(st);
        lm2_gc_thread_end();
    }
#ifdef _WIN32
    return 0;
#else
    return NULL;
#endif
}
static LmValue lm2_spawn(LmValue fnv, int argc, LmValue* argv) {
    Lm2Task* t;
    Lm2TaskStart* st;
    if (fnv.kind != LM2_FN) lm_die("spawn needs a task.");
    t = (Lm2Task*)calloc(1, sizeof(Lm2Task));
    if (!t) lm_die("lumel ran out of memory.");
    t->fn = fnv;
    t->result = lm_null();
    t->error = lm_null();
    st = (Lm2TaskStart*)malloc(sizeof(Lm2TaskStart));
    if (!st) lm_die("lumel ran out of memory.");
    st->task = t;
    st->fn = fnv;
    st->argc = argc;
    st->argv = argc ? (LmValue*)malloc(sizeof(LmValue) * (size_t)argc) : NULL;
    if (argc && !st->argv) lm_die("lumel ran out of memory.");
    if (argc) memcpy(st->argv, argv, sizeof(LmValue) * (size_t)argc);
    lm2_gc_thread_start();
#ifdef _WIN32
    t->th = CreateThread(NULL, 0, lm2_task_thread, st, 0, NULL);
    if (!t->th) { lm2_gc_thread_end(); lm_die("could not start a task thread."); }
#else
    if (pthread_create(&t->th, NULL, lm2_task_thread, st) != 0) { lm2_gc_thread_end(); lm_die("could not start a task thread."); }
#endif
    return lm2_val(LM2_TASK, t);
}
static LmValue lm2_await(LmValue tv) {
    Lm2Task* t;
    if (tv.kind != LM2_TASK) lm_die("await needs a spawned task.");
    t = (Lm2Task*)LM2P(tv);
    if (!t->joined) {
#ifdef _WIN32
        WaitForSingleObject(t->th, INFINITE);
        CloseHandle(t->th);
#else
        pthread_join(t->th, NULL);
#endif
        t->joined = 1;
    }
    lm2_gc_after_join();
    if (t->has_error) lm2_throw_error(t->error);
    return t->result;
}

static void lm2_want(const char* fn, int argc, int min_args, int max_args) {
    if (argc < min_args || (max_args >= 0 && argc > max_args)) {
        char buf[128];
        snprintf(buf, sizeof(buf), "%s got the wrong number of values.", fn);
        lm_die(buf);
    }
}
#define LM2_A(i) ((i) < argc ? argv[(i)] : lm_null())

static LmValue lm2_show_value(LmValue v) {
    char* s = lm_to_text_buf(v);
    printf("%s\n", s);
    fflush(stdout);
    free(s);
    { int c; while ((c = getchar()) != '\n' && c != EOF) {} }
    return lm_null();
}

static LmValue lm2_bigint_to_bytes(LmValue listv) {
    if (listv.kind != 5) lm_die("bytes needs text, a list of numbers, a number or bytes.");
    {
        int i;
        Lm2Bytes* b = (Lm2Bytes*)LM2P(lm2_bytes_new(NULL, (size_t)listv.list->len));
        for (i = 0; i < listv.list->len; i++) {
            int x = (int)lm_as_num(listv.list->items[i]);
            b->data[i] = (unsigned char)(x & 255);
        }
        return lm2_val(LM2_BYTES, b);
    }
}

static LmValue lm2_zip_builtin(const char* name, int argc, LmValue* argv, int* handled);
static LmValue lm2_json_builtin(const char* name, int argc, LmValue* argv, int* handled);
static LmValue lm2_sqlite_builtin(const char* name, int argc, LmValue* argv, int* handled);

static LmValue lm2_builtin(const char* name, int argc, LmValue* argv) {
    {
        int handled = 0;
        LmValue r = lm2_zip_builtin(name, argc, argv, &handled);
        if (handled) return r;
        handled = 0;
        r = lm2_json_builtin(name, argc, argv, &handled);
        if (handled) return r;
        handled = 0;
        r = lm2_sqlite_builtin(name, argc, argv, &handled);
        if (handled) return r;
    }
    if (!strcmp(name, "type")) { lm2_want(name, argc, 1, 1); return lm2_type(LM2_A(0)); }
    if (!strcmp(name, "show")) { lm2_want(name, argc, 1, 1); return lm2_show_value(LM2_A(0)); }
    if (!strcmp(name, "fixed")) {
        char buf[128];
        int places;
        lm2_want(name, argc, 2, 2);
        places = (int)lm_as_num(LM2_A(1));
        if (places < 0) places = 0;
        if (places > 12) places = 12;
        snprintf(buf, sizeof(buf), "%.*f", places, lm_as_num(LM2_A(0)));
        return lm_text(buf);
    }
    if (!strcmp(name, "append")) {
        lm2_want(name, argc, 2, 2);
        if (LM2_A(0).kind == LM2_SET) return lm2_set_add(LM2_A(0), LM2_A(1));
        return lm_bi_append(LM2_A(0), LM2_A(1));
    }
    if (!strcmp(name, "contains")) {
        lm2_want(name, argc, 2, 2);
        if (LM2_A(0).kind == LM2_SET) return lm_bool(lm2_set_has(LM2_A(0), LM2_A(1)));
        if (LM2_A(0).kind == LM2_BYTES && LM2_A(1).kind == LM2_BYTES) {
            Lm2Bytes* x = (Lm2Bytes*)LM2P(LM2_A(0)); Lm2Bytes* y = (Lm2Bytes*)LM2P(LM2_A(1));
            size_t i;
            if (y->len == 0) return lm_bool(1);
            if (y->len > x->len) return lm_bool(0);
            for (i = 0; i + y->len <= x->len; i++) if (memcmp(x->data + i, y->data, y->len) == 0) return lm_bool(1);
            return lm_bool(0);
        }
        return lm_bi_contains(LM2_A(0), LM2_A(1));
    }
    if (!strcmp(name, "number")) {
        lm2_want(name, argc, 1, 1);
        if (LM2_A(0).kind == LM2_DEC) { Lm2Dec* d = (Lm2Dec*)LM2P(LM2_A(0)); return lm_num((double)d->coeff / pow(10.0, (double)d->scale)); }
        if (LM2_A(0).kind == LM2_BIG) {
            Lm2Big* b = (Lm2Big*)LM2P(LM2_A(0));
            double x = 0;
            int i;
            for (i = b->len - 1; i >= 0; i--) x = x * 1000000000.0 + (double)b->limbs[i];
            return lm_num(b->sign < 0 ? -x : x);
        }
        return lm_bi_number(LM2_A(0));
    }
    if (!strcmp(name, "error")) {
        lm2_want(name, argc, 1, 3);
        return lm2_error_new(lm_to_text_buf(LM2_A(0)), argc > 1 ? lm_to_text_buf(LM2_A(1)) : "error", argc > 2 ? LM2_A(2) : lm_null());
    }
    if (!strcmp(name, "ok")) { lm2_want(name, argc, 1, 1); return lm2_ok_new(LM2_A(0)); }
    if (!strcmp(name, "is_error")) { lm2_want(name, argc, 1, 1); return lm_bool(LM2_A(0).kind == LM2_ERR); }
    if (!strcmp(name, "is_ok")) { lm2_want(name, argc, 1, 1); return lm_bool(LM2_A(0).kind == LM2_OK); }
    if (!strcmp(name, "decimal")) {
        lm2_want(name, argc, 1, 1);
        if (LM2_A(0).kind == LM2_DEC) return LM2_A(0);
        if (LM2_A(0).kind == 4) return lm2_dec_parse_text(LM2_A(0).s);
        if (LM2_A(0).kind == 1) return lm2_dec_from_num(LM2_A(0).num);
        if (LM2_A(0).kind == LM2_BIG) return lm2_to_dec(LM2_A(0));
        lm_die("decimal needs text, a number, a bigint or a decimal.");
    }
    if (!strcmp(name, "bigint")) {
        lm2_want(name, argc, 1, 1);
        if (LM2_A(0).kind == LM2_BIG) return LM2_A(0);
        if (LM2_A(0).kind == 4) return lm2_big_parse_text(LM2_A(0).s);
        if (LM2_A(0).kind == 1 || LM2_A(0).kind == LM2_DEC) return lm2_to_big(LM2_A(0));
        lm_die("bigint needs text, a number or a bigint.");
    }
    if (!strcmp(name, "set_of")) {
        lm2_want(name, argc, 1, 1);
        if (LM2_A(0).kind == LM2_SET) return LM2_A(0);
        if (LM2_A(0).kind == 5) {
            LmValue s = lm2_set_new();
            int i;
            for (i = 0; i < LM2_A(0).list->len; i++) lm2_set_add(s, LM2_A(0).list->items[i]);
            return s;
        }
        if (LM2_A(0).kind == 4) {
            LmValue s = lm2_set_new();
            size_t i;
            for (i = 0; i < strlen(LM2_A(0).s); i++) { char ch[2]; ch[0] = LM2_A(0).s[i]; ch[1] = 0; lm2_set_add(s, lm_text(ch)); }
            return s;
        }
        lm_die("set_of needs a list, text or set.");
    }
    if (!strcmp(name, "bytes")) {
        lm2_want(name, argc, 1, 1);
        if (LM2_A(0).kind == 4) return lm2_bytes_text(LM2_A(0).s);
        if (LM2_A(0).kind == LM2_BYTES) return LM2_A(0);
        if (LM2_A(0).kind == 5) return lm2_bigint_to_bytes(LM2_A(0));
        if (LM2_A(0).kind == 1) {
            int n = (int)LM2_A(0).num;
            if (n < 0) n = 0;
            return lm2_bytes_new(NULL, (size_t)n);
        }
        lm_die("bytes needs text, a list of numbers, a number or bytes.");
    }
    if (!strcmp(name, "datetime")) {
        lm2_want(name, argc, 0, 6);
        if (argc == 0) return lm2_dt_new((long long)time(NULL));
        if (argc == 1) {
            if (LM2_A(0).kind == 4) return lm2_dt_parse_text(LM2_A(0).s);
            if (LM2_A(0).kind == 1) return lm2_dt_new((long long)LM2_A(0).num);
            lm_die("datetime needs text, a number or date parts.");
        }
        return lm2_dt_from_parts((long long)lm_as_num(LM2_A(0)), (unsigned)lm_as_num(LM2_A(1)), (unsigned)lm_as_num(LM2_A(2)),
            argc > 3 ? (unsigned)lm_as_num(LM2_A(3)) : 0, argc > 4 ? (unsigned)lm_as_num(LM2_A(4)) : 0, argc > 5 ? (unsigned)lm_as_num(LM2_A(5)) : 0);
    }
    if (!strcmp(name, "channel")) {
        lm2_want(name, argc, 0, 1);
        return lm2_chan_new(argc > 0 ? (int)lm_as_num(LM2_A(0)) : 0);
    }
    if (!strcmp(name, "send")) { lm2_want(name, argc, 2, 2); lm2_send(LM2_A(0), LM2_A(1)); return lm_null(); }
    if (!strcmp(name, "receive")) { lm2_want(name, argc, 1, 1); return lm2_receive(LM2_A(0)); }
    if (!strcmp(name, "close_channel")) { lm2_want(name, argc, 1, 1); lm2_chan_close(LM2_A(0)); return lm_null(); }
    if (!strcmp(name, "memory_used")) { lm2_want(name, argc, 0, 0); return lm_num(lm2_gc_used_bytes()); }
    if (!strcmp(name, "memory_peak")) { lm2_want(name, argc, 0, 0); return lm_num(lm2_gc_peak_bytes()); }
    if (!strcmp(name, "memory_allocations")) { lm2_want(name, argc, 0, 0); return lm_num(lm2_gc_alloc_count()); }
    if (!strcmp(name, "memory_collections")) { lm2_want(name, argc, 0, 0); return lm_num(lm2_gc_collection_count()); }
    if (!strcmp(name, "memory_os_peak_kb")) { lm2_want(name, argc, 0, 0); return lm_num(lm2_gc_os_peak_kb()); }
    if (!strcmp(name, "memory_collect")) { lm2_want(name, argc, 0, 0); return lm_bool(lm2_gc_collect()); }
    /* Old Lumel 1.4 builtins, reused through the shared runtime. */
    if (!strcmp(name, "say")) { lm2_want(name, argc, 1, 1); return lm_bi_say(LM2_A(0)); }
    if (!strcmp(name, "err")) { lm2_want(name, argc, 1, 1); return lm_bi_err(LM2_A(0)); }
    if (!strcmp(name, "exit")) { lm2_want(name, argc, 1, 1); return lm_bi_exit(LM2_A(0)); }
    if (!strcmp(name, "text")) { lm2_want(name, argc, 1, 1); return lm_bi_text(LM2_A(0)); }
    if (!strcmp(name, "sha256")) { lm2_want(name, argc, 1, 1); return lm_bi_sha256(LM2_A(0)); }
    if (!strcmp(name, "count")) { lm2_want(name, argc, 1, 1); return lm_bi_count(LM2_A(0)); }
    if (!strcmp(name, "text_at")) { lm2_want(name, argc, 2, 2); return lm_bi_text_at(LM2_A(0), LM2_A(1)); }
    if (!strcmp(name, "text_find")) { lm2_want(name, argc, 3, 3); return lm_bi_text_find(LM2_A(0), LM2_A(1), LM2_A(2)); }
    if (!strcmp(name, "text_part")) { lm2_want(name, argc, 3, 3); return lm_bi_text_part(LM2_A(0), LM2_A(1), LM2_A(2)); }
    if (!strcmp(name, "remove")) { lm2_want(name, argc, 2, 2); return lm_bi_remove(LM2_A(0), LM2_A(1)); }
    if (!strcmp(name, "find")) { lm2_want(name, argc, 2, 2); return lm_bi_find(LM2_A(0), LM2_A(1)); }
    if (!strcmp(name, "sort")) { lm2_want(name, argc, 1, 1); return lm_bi_sort(LM2_A(0)); }
    if (!strcmp(name, "index")) { lm2_want(name, argc, 2, 2); return lm_bi_index(LM2_A(0), LM2_A(1)); }
    if (!strcmp(name, "put")) {
        lm2_want(name, argc, 3, 3);
        if (LM2_A(0).kind == 6 && LM2_A(1).kind == 4) return lm2_rec_put_text(LM2_A(0), LM2_A(1), LM2_A(2));
        return lm_bi_put(LM2_A(0), LM2_A(1), LM2_A(2));
    }
    if (!strcmp(name, "get")) { lm2_want(name, argc, 3, 3); return lm_bi_get(LM2_A(0), LM2_A(1), LM2_A(2)); }
    if (!strcmp(name, "has")) {
        lm2_want(name, argc, 2, 2);
        if (LM2_A(0).kind == LM2_SET) return lm_bool(lm2_set_has(LM2_A(0), LM2_A(1)));
        return lm_bi_has(LM2_A(0), LM2_A(1));
    }
    if (!strcmp(name, "drop")) { lm2_want(name, argc, 2, 2); return lm_bi_drop(LM2_A(0), LM2_A(1)); }
    if (!strcmp(name, "keys")) { lm2_want(name, argc, 1, 1); return lm_bi_keys(LM2_A(0)); }
    if (!strcmp(name, "split")) { lm2_want(name, argc, 2, 2); return lm_bi_split(LM2_A(0), LM2_A(1)); }
    if (!strcmp(name, "join")) { lm2_want(name, argc, 2, 2); return lm_bi_join(LM2_A(0), LM2_A(1)); }
    if (!strcmp(name, "trim")) { lm2_want(name, argc, 1, 1); return lm_bi_trim(LM2_A(0)); }
    if (!strcmp(name, "lower")) { lm2_want(name, argc, 1, 1); return lm_bi_lower(LM2_A(0)); }
    if (!strcmp(name, "upper")) { lm2_want(name, argc, 1, 1); return lm_bi_upper(LM2_A(0)); }
    if (!strcmp(name, "starts_with")) { lm2_want(name, argc, 2, 2); return lm_bi_starts_with(LM2_A(0), LM2_A(1)); }
    if (!strcmp(name, "ends_with")) { lm2_want(name, argc, 2, 2); return lm_bi_ends_with(LM2_A(0), LM2_A(1)); }
    if (!strcmp(name, "replace")) { lm2_want(name, argc, 3, 3); return lm_bi_replace(LM2_A(0), LM2_A(1), LM2_A(2)); }
    if (!strcmp(name, "reverse")) { lm2_want(name, argc, 1, 1); return lm_bi_reverse(LM2_A(0)); }
    if (!strcmp(name, "slice")) { lm2_want(name, argc, 3, 3); return lm_bi_slice(LM2_A(0), LM2_A(1), LM2_A(2)); }
    if (!strcmp(name, "read_path")) { lm2_want(name, argc, 1, 1); return lm_bi_read_path(LM2_A(0)); }
    if (!strcmp(name, "write_path")) { lm2_want(name, argc, 2, 2); return lm_bi_write_path(LM2_A(0), LM2_A(1)); }
    if (!strcmp(name, "file_exists")) { lm2_want(name, argc, 1, 1); return lm_bi_file_exists(LM2_A(0)); }
    if (!strcmp(name, "remove_file")) { lm2_want(name, argc, 1, 1); return lm_bi_remove_file(LM2_A(0)); }
    if (!strcmp(name, "make_dir")) { lm2_want(name, argc, 1, 1); return lm_bi_make_dir(LM2_A(0)); }
    if (!strcmp(name, "list_dir")) { lm2_want(name, argc, 1, 1); return lm_bi_list_dir(LM2_A(0)); }
    if (!strcmp(name, "path_join")) { lm2_want(name, argc, 2, 2); return lm_bi_path_join(LM2_A(0), LM2_A(1)); }
    if (!strcmp(name, "file_name")) { lm2_want(name, argc, 1, 1); return lm_bi_file_name(LM2_A(0)); }
    if (!strcmp(name, "dir_name")) { lm2_want(name, argc, 1, 1); return lm_bi_dir_name(LM2_A(0)); }
    if (!strcmp(name, "temp_dir")) { lm2_want(name, argc, 0, 0); return lm_bi_temp_dir(); }
    if (!strcmp(name, "temp_path")) { lm2_want(name, argc, 1, 1); return lm_bi_temp_path(LM2_A(0)); }
    if (!strcmp(name, "args")) { lm2_want(name, argc, 0, 0); return lm_bi_args(); }
    if (!strcmp(name, "exe_path")) { lm2_want(name, argc, 0, 0); return lm_bi_exe_path(); }
    if (!strcmp(name, "env")) { lm2_want(name, argc, 1, 1); return lm_bi_env(LM2_A(0)); }
    if (!strcmp(name, "input")) { lm2_want(name, argc, 0, 1); return lm_bi_input(argc > 0 ? LM2_A(0) : lm_text("")); }
    if (!strcmp(name, "clock_ms")) { lm2_want(name, argc, 0, 0); return lm_bi_clock_ms(); }
    if (!strcmp(name, "sleep_ms")) { lm2_want(name, argc, 1, 1); return lm_bi_sleep_ms(LM2_A(0)); }
    if (!strcmp(name, "random")) { lm2_want(name, argc, 0, 0); return lm_bi_random(); }
    if (!strcmp(name, "seed_random")) { lm2_want(name, argc, 1, 1); return lm_bi_seed_random(LM2_A(0)); }
    if (!strcmp(name, "abs")) { lm2_want(name, argc, 1, 1); return lm_bi_abs(LM2_A(0)); }
    if (!strcmp(name, "sqrt")) { lm2_want(name, argc, 1, 1); return lm_bi_sqrt(LM2_A(0)); }
    if (!strcmp(name, "power")) { lm2_want(name, argc, 2, 2); return lm_bi_power(LM2_A(0), LM2_A(1)); }
    if (!strcmp(name, "ceil")) { lm2_want(name, argc, 1, 1); return lm_bi_ceil(LM2_A(0)); }
    if (!strcmp(name, "floor")) { lm2_want(name, argc, 1, 1); return lm_bi_floor(LM2_A(0)); }
    if (!strcmp(name, "round")) { lm2_want(name, argc, 1, 1); return lm_bi_round(LM2_A(0)); }
    if (!strcmp(name, "min")) { lm2_want(name, argc, 2, 2); return lm_bi_min(LM2_A(0), LM2_A(1)); }
    if (!strcmp(name, "max")) { lm2_want(name, argc, 2, 2); return lm_bi_max(LM2_A(0), LM2_A(1)); }
    if (!strcmp(name, "sin")) { lm2_want(name, argc, 1, 1); return lm_bi_sin(LM2_A(0)); }
    if (!strcmp(name, "cos")) { lm2_want(name, argc, 1, 1); return lm_bi_cos(LM2_A(0)); }
    if (!strcmp(name, "tan")) { lm2_want(name, argc, 1, 1); return lm_bi_tan(LM2_A(0)); }
    if (!strcmp(name, "log")) { lm2_want(name, argc, 1, 1); return lm_bi_log(LM2_A(0)); }
    if (!strcmp(name, "exp")) { lm2_want(name, argc, 1, 1); return lm_bi_exp(LM2_A(0)); }
    if (!strcmp(name, "copy_file")) { lm2_want(name, argc, 2, 2); return lm_bi_copy_file(LM2_A(0), LM2_A(1)); }
    if (!strcmp(name, "file_size")) { lm2_want(name, argc, 1, 1); return lm_bi_file_size(LM2_A(0)); }
    if (!strcmp(name, "read_lines")) { lm2_want(name, argc, 1, 1); return lm_bi_read_lines(LM2_A(0)); }
    if (!strcmp(name, "write_lines")) { lm2_want(name, argc, 2, 2); return lm_bi_write_lines(LM2_A(0), LM2_A(1)); }
    if (!strcmp(name, "url_decode")) { lm2_want(name, argc, 1, 1); return lm_bi_url_decode(LM2_A(0)); }
    if (!strcmp(name, "url_encode")) { lm2_want(name, argc, 1, 1); return lm_bi_url_encode(LM2_A(0)); }
    if (!strcmp(name, "base64_encode")) { lm2_want(name, argc, 1, 1); return lm_bi_base64_encode(LM2_A(0)); }
    if (!strcmp(name, "base64_decode")) { lm2_want(name, argc, 1, 1); return lm_bi_base64_decode(LM2_A(0)); }
    if (!strcmp(name, "chmod_exec")) { lm2_want(name, argc, 1, 1); return lm_bi_chmod_exec(LM2_A(0)); }
    if (!strcmp(name, "open_url")) { lm2_want(name, argc, 1, 1); return lm_bi_open_url(LM2_A(0)); }
    if (!strcmp(name, "run_tool")) { lm2_want(name, argc, 3, 3); return lm_bi_run_tool(LM2_A(0), LM2_A(1), LM2_A(2)); }
    if (!strcmp(name, "c_compile")) { lm2_want(name, argc, 2, 2); return lm_bi_c_compile(LM2_A(0), LM2_A(1)); }
    if (!strcmp(name, "http_listen")) { lm2_want(name, argc, 1, 1); return lm_bi_http_listen(LM2_A(0)); }
    if (!strcmp(name, "http_accept")) { lm2_want(name, argc, 1, 1); return lm_bi_http_accept(LM2_A(0)); }
    if (!strcmp(name, "http_respond")) { lm2_want(name, argc, 4, 4); return lm_bi_http_respond(LM2_A(0), LM2_A(1), LM2_A(2), LM2_A(3)); }
    if (!strcmp(name, "http_redirect")) { lm2_want(name, argc, 2, 2); return lm_bi_http_redirect(LM2_A(0), LM2_A(1)); }
    if (!strcmp(name, "http_get")) { lm2_want(name, argc, 1, 1); return lm_bi_http_get(LM2_A(0)); }
    if (!strcmp(name, "window_show")) { lm2_want(name, argc, 1, 1); return lm_bi_window_show(LM2_A(0)); }
    if (!strcmp(name, "window_title")) { lm2_want(name, argc, 1, 1); return lm_bi_window_title(LM2_A(0)); }
    if (!strcmp(name, "window_audio")) { lm2_want(name, argc, 2, 2); return lm_bi_window_audio(LM2_A(0), LM2_A(1)); }
    if (!strcmp(name, "window_stop_audio")) { lm2_want(name, argc, 0, 0); return lm_bi_window_stop_audio(); }
    if (!strcmp(name, "window_save")) { lm2_want(name, argc, 2, 2); return lm_bi_window_save(LM2_A(0), LM2_A(1)); }
    if (!strcmp(name, "window_toast")) { lm2_want(name, argc, 1, 1); return lm_bi_window_toast(LM2_A(0)); }
    if (!strcmp(name, "window_exit")) { lm2_want(name, argc, 0, 0); return lm_bi_window_exit(); }
    if (!strcmp(name, "window_next")) { lm2_want(name, argc, 0, 0); return lm_bi_window_next(); }
    {
        char buf[160];
        snprintf(buf, sizeof(buf), "unknown builtin: %s", name);
        lm_die(buf);
    }
    return lm_null();
}

static void lm2_setup(void) {
    lm2_state();
    lm2_gc_add_root(&lm2_ts, sizeof(lm2_ts));
    lm2_gc_add_root(lm2_m_fns, sizeof(lm2_m_fns));
    lm2_gc_add_root(lm2_m_types, sizeof(lm2_m_types));
    lm2_gc_add_root(lm2_m_names, sizeof(lm2_m_names));
    lm_fatal_hook = lm2_on_fatal;
    lm_hook_truth = lm2_truth_hook;
    lm_hook_equal = lm2_equal_hook;
    lm_hook_cmp = lm2_cmp_hook;
    lm_hook_display = lm2_display_hook;
    lm_hook_count = lm2_count_hook;
    lm_hook_index = lm2_index_hook;
}
