/* Lumel 2.0 runtime core, part D: frames, errors, try/catch and trace. */
#ifdef _MSC_VER
#define LM2_TLS __declspec(thread)
#else
#define LM2_TLS _Thread_local
#endif

struct Lm2Frame { Lm2Frame* prev; const char* fn; const char* file; int line; };
struct Lm2Try { jmp_buf jb; Lm2Try* prev; Lm2Frame* frame; const char* file; int line; int col; };
typedef struct Lm2Thread {
    Lm2Frame* frame;
    Lm2Try* try_top;
    LmValue thrown;
    const char* file;
    int line;
    int col;
} Lm2Thread;

static LM2_TLS Lm2Thread* lm2_ts = NULL;

static Lm2Thread* lm2_state(void) {
    if (!lm2_ts) {
        lm2_ts = (Lm2Thread*)calloc(1, sizeof(Lm2Thread));
        if (!lm2_ts) lm_die("lumel ran out of memory.");
        lm2_ts->file = "";
        lm2_ts->thrown = lm_null();
    }
    return lm2_ts;
}

static void lm2_set_loc(const char* file, int line, int col) {
    Lm2Thread* t = lm2_state();
    t->file = file;
    t->line = line;
    t->col = col;
}

static void lm2_frame_enter(Lm2Frame* fr, const char* fn, const char* file, int line) {
    Lm2Thread* t = lm2_state();
    fr->prev = t->frame;
    fr->fn = fn;
    fr->file = t->file;
    fr->line = t->line;
    t->frame = fr;
    (void)file; (void)line;
}
static void lm2_frame_leave(Lm2Frame* fr) {
    Lm2Thread* t = lm2_state();
    if (t->frame == fr) t->frame = fr->prev;
}

static void lm2_try_push(Lm2Try* tr) {
    Lm2Thread* t = lm2_state();
    tr->prev = t->try_top;
    tr->frame = t->frame;
    tr->file = t->file;
    tr->line = t->line;
    tr->col = t->col;
    t->try_top = tr;
}
static void lm2_try_pop(void) {
    Lm2Thread* t = lm2_state();
    if (t->try_top) t->try_top = t->try_top->prev;
}

static char* lm2_trace_text(Lm2Thread* t) {
    LmBuf b;
    Lm2Frame* f;
    char line[512];
    lm_buf_init(&b);
    lm_buf_adds(&b, "");
    for (f = t->frame; f; f = f->prev) {
        snprintf(line, sizeof(line), "  at %s (%s:%d)\n", f->fn, f->file && f->file[0] ? f->file : "?", f->line);
        lm_buf_adds(&b, line);
    }
    return lm2_dup(b.d ? b.d : "");
}

static void lm2_throw_error(LmValue v) {
    Lm2Thread* t = lm2_state();
    Lm2Err* e;
    if (v.kind != LM2_ERR) {
        v = lm2_error_new(lm_to_text_buf(v), "error", lm_null());
    }
    e = (Lm2Err*)LM2P(v);
    if (!e->file) {
        e->file = lm2_dup(t->file ? t->file : "");
        e->line = t->line;
        e->col = t->col;
    }
    if (!e->trace) e->trace = lm2_trace_text(t);
    t->thrown = v;
    if (t->try_top) {
        Lm2Try* tr = t->try_top;
        t->try_top = tr->prev;
        t->frame = tr->frame;
        t->file = tr->file;
        t->line = tr->line;
        t->col = tr->col;
        longjmp(tr->jb, 1);
    }
    {
        const char* file = e->file && e->file[0] ? e->file : "";
        if (file[0]) fprintf(stderr, "%s:%d:%d: %s\n", file, e->line, e->col, e->msg);
        else fprintf(stderr, "lumel: %s\n", e->msg);
        if (e->trace && e->trace[0]) fputs(e->trace, stderr);
        fflush(stderr);
#ifdef LM_PAUSE_ON_EXIT
        printf("\nPress Enter to close.\n");
        fflush(stdout);
        { int c; while ((c = getchar()) != '\n' && c != EOF) {} }
#endif
        exit(1);
    }
}

static void lm2_rethrow(LmValue v) { lm2_throw_error(v); }
static LmValue lm2_take_thrown(void) {
    Lm2Thread* t = lm2_state();
    LmValue v = t->thrown;
    t->thrown = lm_null();
    return v;
}
static void lm2_throw_value(LmValue v) {
    if (v.kind == LM2_ERR) lm2_throw_error(v);
    lm2_throw_error(lm2_error_new(lm_to_text_buf(v), "thrown", lm_null()));
}
static LmValue lm2_try_unwrap(LmValue v) {
    if (v.kind == LM2_ERR) lm2_throw_error(v);
    if (v.kind == LM2_OK) return ((Lm2Ok*)LM2P(v))->v;
    return v;
}
static void lm2_runtime_error(const char* msg) {
    lm2_throw_error(lm2_error_new(msg, "runtime", lm_null()));
}
static double lm2_num_div(double a, double b) {
    if (b == 0.0) lm2_runtime_error("you divided by zero.");
    return a / b;
}
static double lm2_num_mod(double a, double b) {
    if (b == 0.0) lm2_runtime_error("you used % with zero.");
    return fmod(a, b);
}
static void lm2_on_fatal(const char* msg) {
    lm2_throw_error(lm2_error_new(msg, "runtime", lm_null()));
}
