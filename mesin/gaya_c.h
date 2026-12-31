/* Penerjemah logika bergaya C ke Lua, dipakai logika.c. Nomor baris hasilnya sama
 * dengan aslinya, jadi galat Lua langsung menunjuk baris yang ditulis pengguna.
 *
 * Yang ditiru dari C: 0 = salah, pembagian bulat, larik dari 0, jenis berukuran tetap,
 * struct disalin saat diberi nilai. Yang tidak ada: penunjuk ke variabel biasa, goto,
 * union, makro dengan isian, dan #if. Pembantunya ada di gaya_c.lua. */
#include <ctype.h>
#include <setjmp.h>
#include <stdarg.h>

#define GC_DALAM 60
#define GC_MAKS_ARENA (3 * 1024 * 1024)

typedef struct { char k; int8_t bit; bool ch, ptr, tetap; int8_t dim; const char * nm; const char * ukuran; } gc_jenis; /* k: i f b s v ? u(struct atau alias) */
typedef struct { char k; bool awal; int baris; const char * s; int n; } gc_tanda;     /* k: a angka, d desimal, h huruf, s teks, i nama, p tanda, 0 habis */
typedef struct gc_simbol { struct gc_simbol * lanjut; const char * nama, * lua; gc_jenis j; bool fungsi, badan; int isian; } gc_simbol;
typedef struct gc_isi { struct gc_isi * lanjut; const char * nama; gc_jenis j; } gc_isi;
typedef struct gc_struct { struct gc_struct * lanjut; const char * nama; gc_isi * isi; gc_jenis j; bool alias; } gc_struct;
typedef struct gc_makro { struct gc_makro * lanjut; const char * nama; gc_tanda * t; int n; bool pakai; } gc_makro;
typedef struct { const char * s; gc_jenis j; char lv; const char * a, * b; gc_jenis ja; const gc_simbol * sim; bool panggil, daftar; } gc_nilai; /* lv: v nama, x larik, d anggota, h huruf teks */
typedef struct { char * s; size_t n, maks; } gc_teks;
typedef struct gc_blok { struct gc_blok * lanjut; } gc_blok;
typedef struct gc_lompat { struct gc_lompat * atas; bool ulang; int no; } gc_lompat;
typedef struct {
    jmp_buf keluar;
    const char * nama;
    char galat[200];
    gc_blok * blok; char * p; size_t sisa, total;
    gc_tanda * t; int n, maks, i;
    gc_makro * makro;
    gc_struct * jenis;
    gc_simbol * sim;
    gc_teks * o;
    gc_teks kepala;
    gc_lompat * lompat;
    const gc_jenis * hasil;    /* jenis hasil fungsi yang sedang dibaca */
    int lapis, dalam, nomor, statis;
} gc;

__attribute__((noreturn)) static void gc_salah(gc * g, int baris, const char * f, ...)
{
    char b[140];
    va_list a;
    va_start(a, f);
    vsnprintf(b, sizeof(b), f, a);
    va_end(a);
    snprintf(g->galat, sizeof(g->galat), "%.44s:%d: %s", g->nama, baris, b);
    longjmp(g->keluar, 1);
}

static void * gc_ambil(gc * g, size_t n)
{
    n = (n + 7) & ~(size_t)7;
    if(n > g->sisa) {
        size_t b = n > 16384 ? n : 16384;
        gc_blok * k = g->total + b > GC_MAKS_ARENA ? NULL : logika_realloc(NULL, b + 8);
        if(!k) gc_salah(g, g->n ? g->t[g->i < g->n ? g->i : g->n - 1].baris : 1, "berkas ini terlalu besar atau memori habis; pecah menjadi beberapa berkas");
        k->lanjut = g->blok; g->blok = k;
        g->p = (char *)k + 8; g->sisa = b; g->total += b;
    }
    char * p = g->p;
    g->p += n; g->sisa -= n;
    memset(p, 0, n);
    return p;
}

static const char * gc_f(gc * g, const char * f, ...)
{
    va_list a, b;
    va_start(a, f);
    va_copy(b, a);
    int n = vsnprintf(NULL, 0, f, a);
    char * s = gc_ambil(g, n + 1);
    vsnprintf(s, n + 1, f, b);
    va_end(b); va_end(a);
    return s;
}

static void gc_tambah(gc * g, gc_teks * o, const char * s, size_t n)
{
    if(o->n + n + 1 > o->maks) {
        size_t m = (o->maks ? o->maks * 2 : 256) + n;
        char * b = gc_ambil(g, m);
        if(o->n) memcpy(b, o->s, o->n);
        o->s = b; o->maks = m;
    }
    memcpy(o->s + o->n, s, n);
    o->n += n;
    o->s[o->n] = 0;
}
#define gc_ke(g, o, ...) do { const char * gc_s = gc_f(g, __VA_ARGS__); gc_tambah(g, o, gc_s, strlen(gc_s)); } while(0)
#define gc_out(g, ...) gc_ke(g, (g)->o, __VA_ARGS__)
/* Tanda baris; diganti baris baru sungguhan di akhir. */
static const char * gc_baris(gc * g, int n) { return gc_f(g, "\1%d\2", n); }
static char * gc_potong(gc * g, const char * s, int n) { char * b = gc_ambil(g, n + 1); memcpy(b, s, n); return b; }

/* ---------- tanda baca ---------- */
static void gc_taruh(gc * g, gc_tanda t)
{
    if(g->n == g->maks) {
        int m = g->maks ? g->maks * 2 : 512;
        gc_tanda * b = gc_ambil(g, m * sizeof(*b));
        if(g->n) memcpy(b, g->t, g->n * sizeof(*b));
        g->t = b; g->maks = m;
    }
    t.awal = !g->n || g->t[g->n - 1].baris != t.baris;
    g->t[g->n++] = t;
}

static void gc_taruh_makro(gc * g, gc_tanda t, int dalam)
{
    if(t.k == 'i') for(gc_makro * m = g->makro; m; m = m->lanjut) {
        if(m->pakai || strcmp(m->nama, t.s)) continue;
        if(dalam > 12) gc_salah(g, t.baris, "#define %s terlalu berlapis", t.s);
        m->pakai = true;
        for(int i = 0; i < m->n; i++) { gc_tanda b = m->t[i]; b.baris = t.baris; gc_taruh_makro(g, b, dalam + 1); }
        m->pakai = false;
        return;
    }
    gc_taruh(g, t);
}

static int gc_lolos(gc * g, const char ** p, int baris)
{
    const char * s = *p;
    int c = (unsigned char)*s++;
    if(c != '\\') { *p = s; return c; }
    c = (unsigned char)*s++;
    if(c >= '0' && c <= '7') { int v = c - '0'; for(int i = 0; i < 2 && *s >= '0' && *s <= '7'; i++) v = v * 8 + *s++ - '0'; c = v & 255; }
    else if(c == 'x') {
        int v = 0, n = 0;
        while(n < 2 && isxdigit((unsigned char)*s)) { int d = *s++; v = v * 16 + (d <= '9' ? d - '0' : (d | 32) - 'a' + 10); n++; }
        if(!n) gc_salah(g, baris, "\\x harus diikuti angka heksa");
        c = v;
    }
    else {
        const char * dari = "ntrabfve\\'\"?", * ke = "\n\t\r\a\b\f\v\33\\'\"?", * k = c ? strchr(dari, c) : NULL;
        if(!k) gc_salah(g, baris, "tanda \\%c tidak dikenal", c ? c : ' ');
        c = (unsigned char)ke[k - dari];
    }
    *p = s;
    return c;
}

static void gc_baca(gc * g, const char * s)
{
    int baris = 1;
    bool baru = true;          /* belum ada isi di baris ini, jadi # berarti perintah */
    gc_makro * def = NULL; gc_tanda * dt = NULL; int dn = 0;
    static const char * const PANJANG[] = {"<<=", ">>=", "...", "==", "!=", "<=", ">=", "&&", "||", "<<", ">>", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "++", "--", "->", "::"};
    for(;;) {
        if(def && (*s == 0 || *s == '\n')) {
            def->t = dt; def->n = dn;
            def->lanjut = g->makro; g->makro = def; def = NULL;
        }
        if(!*s) break;
        if(*s == '\n') { baris++; s++; baru = true; continue; }
        if(*s == '\\' && s[1] == '\n') { baris++; s += 2; continue; }
        if(isspace((unsigned char)*s)) { s++; continue; }
        if(s[0] == '/' && s[1] == '/') { while(*s && *s != '\n') s++; continue; }
        if(s[0] == '/' && s[1] == '*') {
            int b = baris;
            s += 2;
            while(*s && !(s[0] == '*' && s[1] == '/')) { if(*s == '\n') baris++; s++; }
            if(!*s) gc_salah(g, b, "komentar /* belum ditutup dengan */");
            s += 2;
            continue;
        }
        if(*s == '#' && baru) {
            s++;
            while(*s == ' ' || *s == '\t') s++;
            const char * a = s;
            while(isalpha((unsigned char)*s)) s++;
            int n = (int)(s - a);
            if((n == 7 && !strncmp(a, "include", 7)) || (n == 6 && !strncmp(a, "pragma", 6))) { while(*s && *s != '\n') s++; continue; }
            if(n != 6 || strncmp(a, "define", 6)) gc_salah(g, baris, "#%.*s belum didukung; yang bisa hanya #define NAMA nilai", n, a);
            while(*s == ' ' || *s == '\t') s++;
            a = s;
            while(isalnum((unsigned char)*s) || *s == '_') s++;
            if(a == s) gc_salah(g, baris, "#define butuh nama");
            if(*s == '(') gc_salah(g, baris, "#define dengan isian belum didukung; buat fungsi biasa");
            def = gc_ambil(g, sizeof(*def));
            def->nama = gc_potong(g, a, (int)(s - a));
            dt = NULL; dn = 0;
            continue;
        }
        baru = false;
        gc_tanda t = {0};
        t.baris = baris;
        unsigned char c = (unsigned char)*s;
        if(isalpha(c) || c == '_') {
            const char * a = s;
            while(isalnum((unsigned char)*s) || *s == '_') s++;
            t.k = 'i'; t.s = gc_potong(g, a, (int)(s - a));
        }
        else if(isdigit(c) || (c == '.' && isdigit((unsigned char)s[1]))) {
            const char * a = s;
            bool heksa = c == '0' && (s[1] | 32) == 'x', biner = c == '0' && (s[1] | 32) == 'b', des = false;
            unsigned long long v = 0;
            if(heksa || biner) {
                const char * m = s += 2;
                while(heksa ? isxdigit((unsigned char)*s) : *s == '0' || *s == '1') { int d = *s++; v = v * (heksa ? 16 : 2) + (d <= '9' ? d - '0' : (d | 32) - 'a' + 10); }
                if(m == s) gc_salah(g, baris, "angka tidak lengkap");
            }
            else {
                while(isdigit((unsigned char)*s)) s++;
                if(*s == '.') { des = true; s++; while(isdigit((unsigned char)*s)) s++; }
                if((*s | 32) == 'e' && (isdigit((unsigned char)s[1]) || ((s[1] == '+' || s[1] == '-') && isdigit((unsigned char)s[2])))) { des = true; s += 2; while(isdigit((unsigned char)*s)) s++; }
                if(!des) v = strtoull(a, NULL, c == '0' ? 8 : 10);
            }
            t.k = des ? 'd' : 'a';
            t.s = des ? gc_f(g, "%s%.*s%s", *a == '.' ? "0" : "", (int)(s - a), a, s[-1] == '.' ? "0" : "") : gc_f(g, "%lld", (long long)v);
            if(!des && (*s | 32) == 'f' && !heksa) { t.k = 'd'; t.s = gc_f(g, "%s.0", t.s); }
            while(*s && strchr("uUlLfF", *s)) s++;
            if(isalnum((unsigned char)*s) || *s == '_') gc_salah(g, baris, "angka dan huruf menempel di dekat '%.*s'", (int)(s - a) + 1, a);
        }
        else if(c == '"') {
            gc_teks b = {0};
            gc_tambah(g, &b, "", 0);
            s++;
            while(*s != '"') {
                if(!*s || *s == '\n') gc_salah(g, baris, "tanda kutip belum ditutup");
                char h = (char)gc_lolos(g, &s, baris);
                gc_tambah(g, &b, &h, 1);
            }
            s++;
            t.k = 's'; t.s = b.s; t.n = (int)b.n;
        }
        else if(c == '\'') {
            s++;
            if(*s == '\'' || !*s || *s == '\n') gc_salah(g, baris, "'...' harus berisi satu huruf");
            int h = gc_lolos(g, &s, baris);
            if(*s != '\'') gc_salah(g, baris, "'...' hanya untuk satu huruf; teks memakai tanda kutip ganda \"...\"");
            s++;
            t.k = 'h'; t.s = gc_f(g, "%d", h);
        }
        else {
            t.k = 'p';
            for(size_t i = 0; i < sizeof(PANJANG) / sizeof(PANJANG[0]) && !t.s; i++) if(!strncmp(s, PANJANG[i], strlen(PANJANG[i]))) t.s = PANJANG[i];
            if(!t.s) {
                if(c >= 128 || !strchr("+-*/%=<>!&|^~?:;,.(){}[]", c)) gc_salah(g, baris, c >= 128 || c < 32 ? "huruf ini hanya boleh di dalam teks \"...\" atau komentar" : "tanda '%c' tidak dikenal", c);
                t.s = gc_potong(g, s, 1);
            }
            s += strlen(t.s);
        }
        if(def) {
            if(!(dn & 15)) { gc_tanda * b = gc_ambil(g, (dn + 16) * sizeof(*b)); if(dn) memcpy(b, dt, dn * sizeof(*b)); dt = b; }
            dt[dn++] = t;
        }
        else gc_taruh_makro(g, t, 0);
    }
    gc_tanda h = {0};
    h.baris = g->n ? g->t[g->n - 1].baris : 1;
    gc_taruh(g, h);
}

static const gc_tanda * gc_kini(gc * g) { return &g->t[g->i]; }
static const gc_tanda * gc_nanti(gc * g, int n) { return &g->t[g->i + n < g->n ? g->i + n : g->n - 1]; }
static bool gc_apa(const gc_tanda * t, const char * s) { return (t->k == 'p' || t->k == 'i') && !strcmp(t->s, s); }
static bool gc_ada(gc * g, const char * s) { return gc_apa(gc_kini(g), s); }
static bool gc_makan(gc * g, const char * s) { if(!gc_ada(g, s)) return false; g->i++; return true; }
static const char * gc_rupa(const gc_tanda * t) { return t->k ? t->k == 's' ? "teks" : t->s : "akhir berkas"; }
static void gc_harus(gc * g, const char * s)
{
    if(gc_makan(g, s)) return;
    const gc_tanda * t = gc_kini(g), * l = g->i ? t - 1 : t;
    if(*s == ';' || *s == ')' || *s == ']') gc_salah(g, l->baris, "kurang '%s' sesudah '%s'", s, gc_rupa(l));
    gc_salah(g, t->baris, "kurang '%s' sebelum '%s'", s, gc_rupa(t));
}
static const char * gc_nama(gc * g, const char * untuk)
{
    const gc_tanda * t = gc_kini(g);
    static const char * const PESAN[] = {"if", "else", "for", "while", "do", "switch", "case", "default", "break", "continue", "return", "struct", "enum", "typedef", "static", "const", "goto", "sizeof", "true", "false", "NULL", "int", "float", "bool", "char", "void", "long", "short", "double", "unsigned", "signed", "auto"};
    if(t->k != 'i') gc_salah(g, t->baris, "kurang nama %s sebelum '%s'", untuk, gc_rupa(t));
    for(size_t i = 0; i < sizeof(PESAN) / sizeof(PESAN[0]); i++) if(!strcmp(PESAN[i], t->s)) gc_salah(g, t->baris, "'%s' adalah kata milik bahasa, tidak bisa menjadi nama %s", t->s, untuk);
    g->i++;
    return t->s;
}
/* Nama yang di Lua menjadi kata kunci diberi akhiran. */
static const char * gc_lua(gc * g, const char * s)
{
    if(*s == '_') return gc_f(g, "%s_", s); /* awalan _ dipakai penerjemah */
    static const char * const K[] = {"and", "elseif", "end", "function", "in", "local", "nil", "not", "or", "repeat", "then", "until"};
    for(size_t i = 0; i < sizeof(K) / sizeof(K[0]); i++) if(!strcmp(K[i], s)) return gc_f(g, "%s_", s);
    return s;
}
static const char * gc_kutip(gc * g, const char * s, int n)
{
    gc_teks b = {0};
    gc_tambah(g, &b, "\"", 1);
    for(int i = 0; i < n; i++) {
        unsigned char c = (unsigned char)s[i];
        if(c < 32 || c == '"' || c == '\\' || c == 127) gc_ke(g, &b, "\\%03d", c); else gc_tambah(g, &b, s + i, 1);
    }
    gc_tambah(g, &b, "\"", 1);
    return b.s;
}
static void gc_masuk(gc * g, int baris) { if(++g->dalam > GC_DALAM) gc_salah(g, baris, "terlalu banyak lapisan kurung; pecah menjadi beberapa fungsi"); }

/* ---------- simbol dan jenis ---------- */
static gc_simbol * gc_cari(gc * g, const char * s) { for(gc_simbol * m = g->sim; m; m = m->lanjut) if(!strcmp(m->nama, s)) return m; return NULL; }
static gc_simbol * gc_daftar(gc * g, const char * s, const char * lua, gc_jenis j)
{
    gc_simbol * m = gc_ambil(g, sizeof(*m));
    m->nama = s; m->lua = lua ? lua : gc_lua(g, s); m->j = j;
    m->lanjut = g->sim; g->sim = m;
    return m;
}
static gc_struct * gc_struct_cari(gc * g, const char * s) { for(gc_struct * m = g->jenis; m; m = m->lanjut) if(!strcmp(m->nama, s)) return m; return NULL; }
static gc_jenis gc_j(char k) { gc_jenis j = {0}; j.k = k; return j; }

static const struct { const char * n; char k; int8_t bit; } GC_JENIS[] = {
    {"int", 'i', 0}, {"long", 'i', 0}, {"short", 'i', -16}, {"char", 'i', -8}, {"signed", 'i', 0}, {"unsigned", 'i', 32}, {"float", 'f', 0}, {"double", 'f', 0}, {"bool", 'b', 0}, {"boolean", 'b', 0},
    {"void", 'v', 0}, {"String", 's', 0}, {"auto", '?', 0}, {"byte", 'i', 8}, {"word", 'i', 16}, {"size_t", 'i', 0}, {"int8_t", 'i', -8}, {"uint8_t", 'i', 8}, {"int16_t", 'i', -16}, {"uint16_t", 'i', 16},
    {"int32_t", 'i', 0}, {"uint32_t", 'i', 32}, {"int64_t", 'i', 64}, {"uint64_t", 'i', 64}, {"_Bool", 'b', 0}};
static int gc_dasar(const char * s) { for(size_t i = 0; i < sizeof(GC_JENIS) / sizeof(GC_JENIS[0]); i++) if(!strcmp(GC_JENIS[i].n, s)) return (int)i; return -1; }
static bool gc_kata_jenis(gc * g, const gc_tanda * t)
{
    static const char * const AWAL[] = {"const", "static", "volatile", "extern", "struct", "enum", "inline", "register"};
    if(t->k != 'i') return false;
    for(size_t i = 0; i < sizeof(AWAL) / sizeof(AWAL[0]); i++) if(!strcmp(AWAL[i], t->s)) return true;
    return gc_dasar(t->s) >= 0 || (gc_struct_cari(g, t->s) && !gc_cari(g, t->s));
}
/* Awal deklarasi? Jenis dari berkas lain dikenali dari bentuknya: Nama nama, atau Nama * nama. */
static bool gc_deklarasi(gc * g)
{
    const gc_tanda * t = gc_kini(g), * u = gc_nanti(g, 1);
    if(gc_kata_jenis(g, t)) return !(gc_apa(u, "(") || gc_apa(u, "."));
    if(t->k != 'i' || gc_cari(g, t->s)) return false;
    static const char * const LUA[] = {"local", "function", "then", "end", "elseif", "repeat", "until"};
    for(size_t i = 0; i < sizeof(LUA) / sizeof(LUA[0]); i++) if(!strcmp(LUA[i], t->s)) gc_salah(g, t->baris, "'%s' adalah gaya Lua; berkas .c memakai gaya C dengan { }", t->s);
    static const char * const BUKAN[] = {"return", "else", "case", "goto", "do", "typedef", "sizeof", "default"};
    for(size_t i = 0; i < sizeof(BUKAN) / sizeof(BUKAN[0]); i++) if(!strcmp(BUKAN[i], t->s)) return false;
    if(u->k == 'i') return true;
    return gc_apa(u, "*") && gc_nanti(g, 2)->k == 'i' && (gc_apa(gc_nanti(g, 3), "=") || gc_apa(gc_nanti(g, 3), ";") || gc_apa(gc_nanti(g, 3), ","));
}

/* Lambang jenis untuk gaya_c.lua. */
static const char * gc_lambang(gc * g, gc_jenis j)
{
    if(j.ptr && j.k != 's') return "*";
    switch(j.k) {
        case 'i': return j.bit == 0 ? "i" : gc_f(g, "%c%d", j.bit < 0 || j.bit == 64 ? 'i' : 'u', j.bit < 0 ? -j.bit : j.bit);
        case 'f': return "f";
        case 'b': return "b";
        case 's': return "s";
        case 'u': return gc_f(g, "=%s", j.nm);
        default: return "?";
    }
}

static void gc_isi_struct(gc * g, const char * nama);
static void gc_isi_enum(gc * g);
static gc_jenis gc_baca_jenis(gc * g, bool * statis, bool * luar)
{
    gc_jenis j = gc_j(0);
    bool tanpa_tanda = false, ada = false;
    int panjang = 0;
    for(;;) {
        const gc_tanda * t = gc_kini(g);
        if(t->k != 'i') break;
        if(!strcmp(t->s, "const")) { j.tetap = true; g->i++; continue; }
        if(!strcmp(t->s, "static")) { if(statis) *statis = true; g->i++; continue; }
        if(!strcmp(t->s, "extern")) { if(luar) *luar = true; g->i++; continue; }
        if(!strcmp(t->s, "volatile") || !strcmp(t->s, "inline") || !strcmp(t->s, "register")) { g->i++; continue; }
        if(ada && j.k != 'i') break;
        if(!strcmp(t->s, "struct") || !strcmp(t->s, "enum")) {
            if(ada) break;
            bool e = *t->s == 'e';
            g->i++;
            const char * n = gc_kini(g)->k == 'i' ? gc_nama(g, "jenis") : gc_f(g, "_jenis%d", ++g->nomor);
            if(gc_ada(g, "{")) {
                if(e) {
                    gc_isi_enum(g);
                    gc_struct * s = gc_ambil(g, sizeof(*s));
                    s->nama = n; s->alias = true; s->j = gc_j('i'); s->lanjut = g->jenis; g->jenis = s;
                    gc_out(g, "_C.alias(%s,\"i\");", gc_kutip(g, n, (int)strlen(n)));
                }
                else gc_isi_struct(g, n);
            }
            const gc_struct * s = gc_struct_cari(g, n);
            bool k = j.tetap;
            if(s && s->alias) j = s->j; else { j.k = 'u'; j.nm = n; }
            j.tetap = k; ada = true;
            continue;
        }
        int d = gc_dasar(t->s);
        if(d < 0) {
            if(ada) break;
            const gc_struct * s = gc_struct_cari(g, t->s);
            bool k = j.tetap;
            if(s && s->alias) j = s->j; else { j.k = 'u'; j.nm = t->s; }
            j.tetap = k; ada = true; g->i++;
            continue;
        }
        if(ada && GC_JENIS[d].k != 'i' && !(GC_JENIS[d].k == 'f' && panjang)) break;
        g->i++;
        if(!strcmp(t->s, "unsigned")) { tanpa_tanda = true; if(!ada) { j.k = 'i'; j.bit = 32; } else j.bit = j.bit < 0 ? -j.bit : 32; ada = true; continue; }
        if(!strcmp(t->s, "long") && ++panjang == 2) { j.bit = 64; continue; }
        if(ada && j.k == 'i' && GC_JENIS[d].bit == 0 && GC_JENIS[d].k == 'i') continue;
        j.k = GC_JENIS[d].k; j.bit = GC_JENIS[d].bit; j.ch = !strcmp(t->s, "char");
        if(tanpa_tanda) { j.bit = j.bit < 0 ? -j.bit : 32; j.ch = false; }
        ada = true;
    }
    if(!ada) gc_salah(g, gc_kini(g)->baris, "kurang jenis (int, float, bool, String, ...) sebelum '%s'", gc_rupa(gc_kini(g)));
    return j;
}
static gc_jenis gc_bintang(gc * g, gc_jenis j)
{
    while(gc_ada(g, "*") || gc_ada(g, "&") || gc_ada(g, "const")) {
        if(gc_makan(g, "const")) continue;
        bool acuan = gc_ada(g, "&");
        if(acuan && j.k != 'u' && j.k != '?' && !j.tetap) gc_salah(g, gc_kini(g)->baris, "& hanya untuk struct; kembalikan nilainya dengan return");
        g->i++;
        if(acuan && j.k != 'u') continue;
        if(j.k == 'i' && j.ch) j = gc_j('s');
        else if(j.k == 'v') j = gc_j('?');
        else if(j.k == 'u') { j.ptr = true; j.tetap = false; }
        else if(j.k != 's') j.dim++;
    }
    return j;
}

/* ---------- ungkapan ---------- */
static gc_nilai * gc_ungkapan(gc * g);
static gc_nilai * gc_tunggal(gc * g);
static void gc_badan(gc * g, const gc_jenis * hasil);
static void gc_pernyataan(gc * g);

static gc_nilai * gc_v(gc * g, char k, const char * s) { gc_nilai * v = gc_ambil(g, sizeof(*v)); v->s = s; v->j = gc_j(k); return v; }
static char gc_macam(const gc_nilai * v) { return v->j.dim || v->j.ptr || v->j.k == 'u' ? 'o' : v->j.k; } /* o: larik, struct, atau penunjuk */

static const char * gc_benar(gc * g, const gc_nilai * v) { return v->j.k == 'b' && !v->j.dim ? v->s : gc_f(g, "_T(%s)", v->s); }
static const char * gc_teksnya(gc * g, const gc_nilai * v)
{
    if(gc_macam(v) == 's') return v->s;
    return gc_f(g, v->j.ch && gc_macam(v) == 'i' ? "_h(%s)" : "_S(%s)", v->s);
}
static const char * gc_angka(gc * g, const gc_nilai * v, const char * op)
{
    char m = gc_macam(v);
    if(m == 's') gc_salah(g, gc_kini(g)->baris, "teks tidak bisa dihitung dengan '%s'; pakai .toInt() atau .toFloat()", op);
    if(m == 'o') gc_salah(g, gc_kini(g)->baris, "larik atau struct tidak bisa dihitung dengan '%s'", op);
    return m == 'b' ? gc_f(g, "_N(%s)", v->s) : v->s;
}
static const char * gc_bulat(gc * g, const gc_nilai * v, const char * op) { const char * s = gc_angka(g, v, op); return v->j.k == 'i' || v->j.k == 'b' ? s : gc_f(g, "_I(%s)", s); }

/* Nilai v sebagai jenis j. */
static const char * gc_jadi(gc * g, const gc_nilai * v, gc_jenis j)
{
    char m = gc_macam(v);
    int b = gc_kini(g)->baris;
    if(j.dim) {
        if(v->daftar) gc_salah(g, b, "isi larik { } hanya bisa diberikan saat larik dibuat");
        return v->s;
    }
    if(j.ptr && j.k != 's') return v->s;
    if(j.k == 'u') return gc_f(g, "_V(\"=%s\",%s)", j.nm, v->s);
    if(j.k == 'v' || j.k == '?') return v->s;
    if(v->daftar) gc_salah(g, b, "{ } hanya untuk larik atau struct");
    if(m == 'o' && j.k != 'b' && !v->j.ptr) { if(v->j.dim || gc_struct_cari(g, v->j.nm)) gc_salah(g, b, "larik atau struct tidak bisa dijadikan %s", j.k == 's' ? "teks" : "angka"); }
    switch(j.k) {
        case 'i':
            if(m == 's') gc_salah(g, b, "teks tidak bisa disimpan sebagai angka; pakai .toInt()");
            if(j.bit && j.bit != 64) return m == 'i' && v->j.bit == j.bit ? v->s : gc_f(g, "_K(%s,%d)", v->s, j.bit);
            return m == 'i' ? v->s : gc_f(g, "_I(%s)", v->s);
        case 'f':
            if(m == 's') gc_salah(g, b, "teks tidak bisa disimpan sebagai angka; pakai .toFloat()");
            return m == 'f' ? v->s : m == 'i' ? gc_f(g, "(%s+0.0)", v->s) : gc_f(g, "_F(%s)", v->s);
        case 'b': return gc_benar(g, v);
        default: return gc_teksnya(g, v);
    }
}

static const struct { const char * n, * lua; char j; } GC_SIAP[] = {
    {"nilai", NULL, 'f'}, {"nyala", NULL, 'b'}, {"teks", NULL, 's'}, {"waktu", NULL, 'i'}, {"ingat", NULL, 'f'}, {"jalankan", NULL, 'i'}, {"setiap", NULL, 'i'}, {"nanti", NULL, 'i'},
    {"atur", NULL, 'v'}, {"tulis", NULL, 'v'}, {"isi_sel", NULL, 'v'}, {"tampil", NULL, 'v'}, {"warna", NULL, 'v'}, {"gaya", NULL, 'v'}, {"letak", NULL, 'v'}, {"buka", NULL, 'v'}, {"saat", NULL, 'v'}, {"saat_galat", NULL, 'v'}, {"tunggu", NULL, 'v'},
    {"henti", NULL, 'v'}, {"simpan", NULL, 'v'}, {"serial_buka", NULL, 'v'}, {"terima", NULL, 'v'}, {"catat", NULL, 'v'}, {"serial_kirim", NULL, 'v'}, {"print", NULL, 'v'},
    {"millis", "waktu", 'i'}, {"delay", "tunggu", 'v'}, {"printf", "_C.printf", 'v'}, {"format", "_C.format", 's'}, {"panjang", "_C.panjang", 'i'},
    {"abs", "_C.abs", '?'}, {"min", "_C.min", '?'}, {"max", "_C.max", '?'}, {"constrain", "_C.constrain", '?'}, {"map", "_C.map", 'i'}, {"random", "_C.random", 'i'}, {"round", "_C.round", 'i'},
    {"floor", "_C.floor", 'f'}, {"ceil", "_C.ceil", 'f'}, {"pow", "_C.pow", 'f'}, {"fabs", "_C.abs", 'f'}, {"sin", "_C.sin", 'f'}, {"cos", "_C.cos", 'f'}, {"tan", "_C.tan", 'f'}, {"asin", "_C.asin", 'f'}, {"acos", "_C.acos", 'f'},
    {"atan", "_C.atan", 'f'}, {"atan2", "_C.atan2", 'f'}, {"sqrt", "_C.sqrt", 'f'}, {"exp", "_C.exp", 'f'}, {"log", "_C.log", 'f'}, {"fmod", "_C.fmod", 'f'},
    {"strlen", "_C.strlen", 'i'}, {"strcmp", "_C.strcmp", 'i'}, {"atoi", "_C.atoi", 'i'}, {"atof", "_C.atof", 'f'}};
static const struct { const char * n; char j; } GC_CARA[] = {{"length", 'i'}, {"isEmpty", 'b'}, {"c_str", 's'}, {"toInt", 'i'}, {"toFloat", 'f'}, {"charAt", 'h'}, {"substring", 's'}, {"indexOf", 'i'}, {"startsWith", 'b'}, {"endsWith", 'b'}, {"equals", 'b'}};

/* Isi di antara kurung sampai penutup; mengembalikan daftar dipisah koma. */
static const char * gc_isian(gc * g, const char * tutup, int * n, bool teks)
{
    gc_teks b = {0};
    gc_tambah(g, &b, "", 0);
    *n = 0;
    while(!gc_ada(g, tutup)) {
        if(*n) { gc_harus(g, ","); gc_tambah(g, &b, ",", 1); }
        gc_nilai * v = gc_ungkapan(g);
        if(gc_macam(v) == 'v') gc_salah(g, gc_kini(g)->baris, "fungsi ini tidak menghasilkan nilai");
        gc_ke(g, &b, "%s", teks && gc_macam(v) == 'f' ? gc_teksnya(g, v) : v->s); /* 5.0 ditulis 5 */
        ++*n;
    }
    gc_harus(g, tutup);
    return b.s;
}

/* { 1, 2 } atau { .nama = nilai } */
static gc_nilai * gc_kurawal(gc * g)
{
    gc_teks b = {0};
    int n = 0;
    bool bernama = false;
    gc_harus(g, "{");
    gc_masuk(g, gc_kini(g)->baris);
    while(!gc_ada(g, "}")) {
        if(n) { gc_harus(g, ","); if(gc_ada(g, "}")) break; gc_tambah(g, &b, ",", 1); }
        const gc_tanda * t = gc_kini(g);
        if(t->awal) gc_ke(g, &b, "%s", gc_baris(g, t->baris));
        bool ini = gc_makan(g, ".");
        if(n && ini != bernama) gc_salah(g, t->baris, "di dalam { } pilih salah satu: semua memakai .nama = atau tidak sama sekali");
        bernama = ini;
        if(ini) { const char * s = gc_nama(g, "anggota"); gc_harus(g, "="); gc_ke(g, &b, "%s=", gc_lua(g, s)); }
        else if(!n) gc_ke(g, &b, "[0]=");
        gc_nilai * v = gc_ada(g, "{") ? gc_kurawal(g) : gc_ungkapan(g);
        gc_ke(g, &b, "%s", !ini || v->daftar ? v->s : gc_f(g, "(%s)", v->s));
        /* Hasil fungsi di ujung bisa lebih dari satu di Lua. */
        n++;
    }
    gc_harus(g, "}");
    g->dalam--;
    gc_nilai * v = gc_v(g, '?', bernama ? gc_f(g, "{%s}", b.s) : gc_f(g, "{_n=%d%s%s}", n, n ? "," : "", n ? b.s : ""));
    v->daftar = true;
    return v;
}

typedef struct { gc_simbol * m; gc_jenis j; } gc_param;
static const char * gc_fungsi(gc * g, const gc_jenis * hasil, int * jumlah)
{
    /* Kini di '(' atau langsung di '{' untuk [] { }. Hasil: "(a,b) ... end" */
    gc_simbol * lama = g->sim;
    gc_teks o = {0}, * luar = g->o, p = {0};
    gc_lompat * lompat = g->lompat;
    const gc_jenis * h0 = g->hasil;
    int n = 0;
    gc_tambah(g, &p, "", 0);
    g->o = &o; g->lompat = NULL; g->lapis++;
    gc_masuk(g, gc_kini(g)->baris);
    gc_tambah(g, &o, "", 0);
    if(gc_makan(g, "(")) {
        if(gc_ada(g, "void") && gc_apa(gc_nanti(g, 1), ")")) g->i++;
        while(!gc_ada(g, ")")) {
            if(n++) gc_harus(g, ",");
            gc_jenis j = gc_bintang(g, gc_baca_jenis(g, NULL, NULL));
            const char * s = gc_nama(g, "isian fungsi");
            while(gc_makan(g, "[")) { while(!gc_ada(g, "]")) { if(!gc_kini(g)->k) break; g->i++; } gc_harus(g, "]"); if(j.k == 'i' && j.ch) j = gc_j('s'); else j.dim++; }
            const char * l = gc_daftar(g, s, NULL, j)->lua;
            gc_ke(g, &p, "%s%s", n > 1 ? "," : "", l);
            gc_nilai * v = gc_v(g, '?', l);
            const char * k = j.dim ? l : gc_jadi(g, v, j);
            if(strcmp(k, l)) gc_ke(g, &o, " %s=%s;", l, k);
        }
        gc_harus(g, ")");
    }
    gc_badan(g, hasil);
    g->dalam--; g->lapis--;
    g->sim = lama; g->o = luar; g->lompat = lompat; g->hasil = h0;
    if(jumlah) *jumlah = n;
    return gc_f(g, "(%s)%s end", p.s, o.s);
}

static gc_nilai * gc_hitung(gc * g, const char * op, gc_nilai * a, gc_nilai * b, int baris)
{
    char x = gc_macam(a), y = gc_macam(b);
    if(x == 'v' || y == 'v') gc_salah(g, baris, "fungsi yang tidak menghasilkan nilai dipakai dengan '%s'", op);
    bool f = x == 'f' || y == 'f', tahu = x != '?' && y != '?', bulat = (x == 'i' || x == 'b') && (y == 'i' || y == 'b');
    char o = *op;
    if(!strcmp(op, "&&")) return gc_v(g, 'b', gc_f(g, "(%s and %s)", gc_benar(g, a), gc_benar(g, b)));
    if(!strcmp(op, "||")) return gc_v(g, 'b', gc_f(g, "(%s or %s)", gc_benar(g, a), gc_benar(g, b)));
    if(!strcmp(op, "<<") || !strcmp(op, ">>") || !strcmp(op, "&") || !strcmp(op, "|") || !strcmp(op, "^")) {
        if(f) gc_salah(g, baris, "'%s' hanya untuk bilangan bulat", op);
        const char * p = gc_bulat(g, a, op), * q = gc_bulat(g, b, op);
        gc_nilai * v = gc_v(g, 'i', !strcmp(op, ">>") && !(a->j.k == 'i' && a->j.bit > 0) ? gc_f(g, "_H(%s,%s)", p, q) : gc_f(g, "(%s %s %s)", p, o == '^' ? "~" : op, q));
        v->j.bit = 64;
        return v;
    }
    if(!strcmp(op, "==") || !strcmp(op, "!=") || o == '<' || o == '>') {
        bool sama = o == '=' || o == '!';
        const char * p = a->s, * q = b->s;
        if((x == 's') != (y == 's') && tahu && x != 'o' && y != 'o') gc_salah(g, baris, "teks dibandingkan dengan angka; huruf tunggal memakai 'A', teks memakai \"A\"");
        if(x == '?' && (y == 'i' || y == 'f')) p = gc_f(g, "_N(%s)", p);
        if(y == '?' && (x == 'i' || x == 'f')) q = gc_f(g, "_N(%s)", q);
        if((x == 'b' || y == 'b') && !(x == 'b' && y == 'b' && sama)) { p = gc_f(g, "_N(%s)", p); q = gc_f(g, "_N(%s)", q); }
        if(!sama && (x == 'o' || y == 'o')) gc_salah(g, baris, "larik atau struct tidak bisa dibandingkan dengan '%s'", op);
        return gc_v(g, 'b', gc_f(g, "(%s %s %s)", p, o == '!' ? "~=" : op, q));
    }
    if(o == '+') {
        if(x == 's' || y == 's') return gc_v(g, 's', gc_f(g, "(%s .. %s)", gc_teksnya(g, a), gc_teksnya(g, b)));
        if(!tahu && x != 'f' && y != 'f') return gc_v(g, '?', gc_f(g, "_P(%s,%s)", gc_angka(g, a, op), gc_angka(g, b, op)));
        if(!tahu) return gc_v(g, '?', gc_f(g, "_P(%s,%s)", a->s, b->s));
    }
    const char * p = gc_angka(g, a, op), * q = gc_angka(g, b, op);
    if(o == '%') {
        if(f) gc_salah(g, baris, "'%%' hanya untuk bilangan bulat; untuk desimal pakai fmod(a, b)");
        return gc_v(g, 'i', gc_f(g, "_M(%s,%s)", p, q));
    }
    if(o == '/') {
        if(bulat) return gc_v(g, 'i', gc_f(g, "_D(%s,%s)", p, q));
        if(!f) return gc_v(g, '?', gc_f(g, "_B(%s,%s)", p, q));
    }
    gc_nilai * v = gc_v(g, f ? 'f' : bulat ? 'i' : '?', gc_f(g, "(%s %c %s)", p, o, q));
    if(bulat) v->j.bit = 64;
    return v;
}

/* Beri nilai. isi: ungkapan yang memakai _v bila `lama` (nilai sekarang) diperlukan.
 * hasil: 0 pernyataan, 1 nilai baru, 2 nilai sebelum diubah. */
static gc_nilai * gc_beri(gc * g, gc_nilai * k, const char * op, gc_nilai * b, int hasil, int baris)
{
    if(!k->lv) gc_salah(g, baris, "bagian kiri '%s' harus variabel, larik[nomor], atau struct.anggota", op);
    if(k->sim && k->lv == 'v') {
        if(k->sim->fungsi) gc_salah(g, baris, "'%s' adalah fungsi, tidak bisa diberi nilai", k->sim->nama);
        if(k->sim->j.tetap && !k->sim->j.dim) gc_salah(g, baris, "'%s' dibuat dengan const, tidak bisa diubah", k->sim->nama);
    }
    if(k->j.dim && !k->j.ptr && k->lv == 'v' && k->j.ukuran) gc_salah(g, baris, "larik tidak bisa diganti sekaligus; ubah isinya satu per satu");
    gc_nilai lama = *k;
    char o2[3] = {0};
    bool majemuk = strcmp(op, "=") != 0;
    if(majemuk) memcpy(o2, op, strlen(op) - 1 > 2 ? 2 : strlen(op) - 1);
    lama.s = "_v"; lama.lv = 0;
    const char * isi = gc_jadi(g, majemuk ? gc_hitung(g, o2, &lama, b, baris) : b, k->j);
    const char * awal = "", * baca = k->s, * taruh;
    if(k->lv == 'v') taruh = k->sim || !k->a ? gc_f(g, "%s=%s", k->s, isi) : gc_f(g, "%s=_O(%s,%s)", k->s, k->s, isi);
    else if(k->lv == 'x') {
        if(!majemuk) { gc_nilai * v = gc_v(g, 0, gc_f(g, "_W(%s,%s,%s)", k->a, k->b, isi)); v->j = k->j; v->panggil = true; return v; }
        awal = gc_f(g, "local _a,_i=%s,%s;", k->a, k->b); baca = "_G(_a,_i)"; taruh = gc_f(g, "_W(_a,_i,%s)", isi);
    }
    else if(k->lv == 'h') { /* huruf di dalam teks */
        awal = gc_f(g, "local _i=%s;", k->b); baca = gc_f(g, "_X(%s,_i)", k->a); taruh = gc_f(g, "%s=_Z(%s,_i,%s)", k->a, k->a, isi);
    }
    else if(!majemuk && !hasil) taruh = gc_f(g, "%s.%s=%s", k->a, k->b, isi);
    else { awal = gc_f(g, "local _a=%s;", k->a); baca = gc_f(g, "_a.%s", k->b); taruh = gc_f(g, "_a.%s=%s", k->b, isi); }
    const char * tahap = gc_f(g, "%s%s%s", awal, majemuk ? gc_f(g, "local _v=%s;", baca) : "", taruh);
    gc_nilai * v = gc_v(g, 0, NULL);
    v->j = k->j; v->panggil = true;
    if(!hasil) v->s = *awal || majemuk ? gc_f(g, "do %s end", tahap) : tahap;
    else v->s = gc_f(g, "(function() %s;return %s end)()", tahap, hasil == 2 ? "_v" : baca);
    return v;
}

static gc_nilai * gc_nama_nilai(gc * g, const gc_tanda * t)
{
    static const struct { const char * n, * s; char k; } TETAP[] = {{"true", "true", 'b'}, {"false", "false", 'b'}, {"HIGH", "true", 'b'}, {"LOW", "false", 'b'}, {"NULL", "nil", '?'}, {"nullptr", "nil", '?'}, {"PI", "3.141592653589793", 'f'}, {"M_PI", "3.141592653589793", 'f'}};
    gc_simbol * m = gc_cari(g, t->s);
    if(m) {
        if(m->fungsi && !m->badan && !g->lapis) gc_salah(g, t->baris, "fungsi '%s' baru dibuat di bawah; taruh baris ini sesudahnya atau di dalam setup()", t->s);
        gc_nilai * v = gc_v(g, 0, m->lua);
        v->j = m->fungsi ? gc_j('?') : m->j; v->lv = 'v'; v->sim = m;
        return v;
    }
    for(size_t i = 0; i < sizeof(TETAP) / sizeof(TETAP[0]); i++) if(!strcmp(TETAP[i].n, t->s)) return gc_v(g, TETAP[i].k, TETAP[i].s);
    for(size_t i = 0; i < sizeof(GC_SIAP) / sizeof(GC_SIAP[0]); i++) if(!strcmp(GC_SIAP[i].n, t->s)) { gc_nilai * v = gc_v(g, '?', GC_SIAP[i].lua ? GC_SIAP[i].lua : t->s); v->b = &GC_SIAP[i].j; return v; }
    static const char * const KATA[] = {"if", "else", "for", "while", "do", "switch", "case", "default", "break", "continue", "return", "struct", "enum", "typedef", "goto", "union", "class", "function", "local", "then", "end"};
    for(size_t i = 0; i < sizeof(KATA) / sizeof(KATA[0]); i++) if(!strcmp(KATA[i], t->s)) gc_salah(g, t->baris, i > 17 ? "'%s' adalah gaya Lua; berkas .c memakai gaya C dengan { }" : "'%s' tidak pada tempatnya", t->s);
    /* Mungkin dibuat di berkas lain; Lua melapor saat berjalan bila ternyata tidak ada. */
    gc_nilai * v = gc_v(g, '?', gc_lua(g, t->s));
    v->lv = 'v'; v->a = v->s;
    return v;
}

static gc_nilai * gc_dasar_nilai(gc * g)
{
    const gc_tanda * t = gc_kini(g);
    gc_nilai * v = NULL;
    if(t->k == 'a' || t->k == 'h') { g->i++; v = gc_v(g, 'i', t->s); v->j.ch = t->k == 'h'; if(t->k == 'a' && strlen(t->s) > 9) v->j.bit = 64; }
    else if(t->k == 'd') { g->i++; v = gc_v(g, 'f', t->s); }
    else if(t->k == 's') {
        gc_teks b = {0};
        while(gc_kini(g)->k == 's') { gc_tambah(g, &b, gc_kini(g)->s, gc_kini(g)->n); g->i++; }
        v = gc_v(g, 's', gc_kutip(g, b.s, (int)b.n));
    }
    else if(gc_makan(g, "(")) {
        gc_masuk(g, t->baris);
        v = gc_ungkapan(g);
        gc_harus(g, ")");
        g->dalam--;
        gc_nilai * k = gc_ambil(g, sizeof(*k));
        *k = *v;
        if(!k->lv) { k->s = gc_f(g, "(%s)", v->s); k->b = NULL; }
        k->panggil = false;
        v = k;
    }
    else if(gc_ada(g, "{")) v = gc_kurawal(g);
    else if(gc_makan(g, "[")) { /* [] (int v) { ... }; [i] menyimpan nilai i saat ini */
        gc_teks c = {0};
        gc_tambah(g, &c, "", 0);
        while(!gc_ada(g, "]")) {
            const gc_tanda * u = gc_kini(g);
            bool acuan = gc_makan(g, "&");
            if(gc_ada(g, "=")) gc_salah(g, u->baris, "[=] belum didukung; tulis nama variabelnya, misalnya [i]");
            if(!(acuan && (gc_ada(g, "]") || gc_ada(g, ",")))) {
                if(gc_kini(g)->k != 'i') gc_salah(g, u->baris, "fungsi tanpa nama ditulis [](int v) { ... }");
                const gc_simbol * m = gc_cari(g, gc_nama(g, "variabel"));
                if(!m) gc_salah(g, u->baris, "'%s' belum dibuat", gc_kini(g)[-1].s);
                if(!acuan) gc_ke(g, &c, "%s%s", c.n ? "," : "", m->lua);
            }
            if(!gc_makan(g, ",")) break;
        }
        gc_harus(g, "]");
        if(!gc_ada(g, "(") && !gc_ada(g, "{")) gc_salah(g, gc_kini(g)->baris, "fungsi tanpa nama ditulis [](int v) { ... }");
        const char * f = gc_f(g, "function%s", gc_fungsi(g, NULL, NULL));
        v = gc_v(g, '?', c.n ? gc_f(g, "(function(%s) return %s end)(%s)", c.s, f, c.s) : f);
    }
    else if(t->k == 'i') {
        int d = gc_dasar(t->s);
        g->i++;
        if(!strcmp(t->s, "sizeof")) {
            gc_harus(g, "(");
            if(gc_kata_jenis(g, gc_kini(g))) { gc_jenis j = gc_bintang(g, gc_baca_jenis(g, NULL, NULL)); v = gc_v(g, 'i', gc_f(g, "_C.besar(\"%s\")", gc_lambang(g, j))); }
            else {
                gc_nilai * a = gc_ungkapan(g);
                char m = gc_macam(a);
                v = gc_v(g, 'i', m == 's' && a->j.ukuran ? a->j.ukuran : m == 'o' || m == '?' ? gc_f(g, "_C.total(%s)", a->s) : gc_f(g, "_C.besar(\"%s\")", gc_lambang(g, a->j)));
            }
            gc_harus(g, ")");
        }
        else if(!strcmp(t->s, "Serial") && !gc_cari(g, "Serial") && gc_ada(g, ".")) {
            g->i++;
            const char * n = gc_nama(g, "perintah Serial");
            const char * l = !strcmp(n, "print") || !strcmp(n, "println") ? "catat" : !strcmp(n, "printf") ? "_C.printf" : !strcmp(n, "begin") ? "_C.kosong" : NULL;
            if(!l) gc_salah(g, t->baris, "Serial.%s belum ada; untuk data mentah pakai serial_buka() dan serial_kirim()", n);
            static const char KOSONG_J = 'v';
            v = gc_v(g, '?', l); v->b = &KOSONG_J;
        }
        else if(d >= 0 && gc_makan(g, "(")) { /* int(x), String(x, 2) */
            gc_nilai * a = gc_ada(g, ")") ? gc_v(g, '?', "nil") : gc_ungkapan(g);
            gc_jenis j = gc_j(GC_JENIS[d].k);
            j.bit = GC_JENIS[d].bit;
            if(j.k == 's' && gc_makan(g, ",")) v = gc_v(g, 's', gc_f(g, "_S(%s,%s)", a->s, gc_ungkapan(g)->s));
            else { v = gc_v(g, j.k, gc_f(g, "(%s)", gc_jadi(g, a, j))); v->j = j; }
            gc_harus(g, ")");
        }
        else if(d >= 0) gc_salah(g, t->baris, "'%s' tidak pada tempatnya; variabel dibuat di awal pernyataan", t->s);
        else v = gc_nama_nilai(g, t);
    }
    else gc_salah(g, t->baris, t->k ? "'%s' tidak pada tempatnya" : "%s: masih ada yang belum selesai", gc_rupa(t));
    if(t->awal && !v->daftar) { gc_nilai * k = gc_ambil(g, sizeof(*k)); *k = *v; k->s = gc_f(g, "%s%s", gc_baris(g, t->baris), v->s); v = k; }
    return v;
}

static gc_nilai * gc_akhiran(gc * g)
{
    gc_nilai * v = gc_dasar_nilai(g);
    for(;;) {
        const gc_tanda * t = gc_kini(g);
        if(gc_makan(g, "(")) {
            int n;
            gc_masuk(g, t->baris);
            const gc_simbol * m = v->sim;
            const char * nm = v->s;
            if((v->j.k != '?' || v->daftar) && !(m && m->fungsi)) gc_salah(g, t->baris, "'%s' bukan fungsi", m ? m->nama : "ini");
            /* sprintf(teks, ...) dan snprintf(teks, ukuran, ...) mengisi teksnya. */
            bool sn = !m && v->a && !strcmp(v->a, "snprintf"), sp = !m && v->a && !strcmp(v->a, "sprintf");
            if(sn || sp) {
                gc_nilai * k = gc_ungkapan(g);
                if(gc_macam(k) != 's' || !k->lv) gc_salah(g, t->baris, "isian pertama harus char nama[ukuran] atau String");
                gc_harus(g, ",");
                const char * u = NULL;
                if(sn) { u = gc_ungkapan(g)->s; gc_harus(g, ","); }
                const char * a = gc_isian(g, ")", &n, false);
                gc_nilai * b = gc_v(g, 's', u ? gc_f(g, "_C.format(%s):sub(1,(%s)-1)", a, u) : gc_f(g, "_C.format(%s)", a));
                v = gc_beri(g, k, "=", b, 0, t->baris);
                v->j = gc_j('v');
                g->dalam--;
                continue;
            }
            const char * a = gc_isian(g, ")", &n, !m && (!strcmp(nm, "tulis") || !strcmp(nm, "catat")));
            if(m && m->fungsi && m->isian >= 0 && n != m->isian) gc_salah(g, t->baris, "%s() butuh %d isian, diberi %d", m->nama, m->isian, n);
            char k = v->b && !v->lv && !m ? *v->b : '?';
            gc_nilai * h = gc_v(g, k, !m && !strcmp(nm, "serial_kirim") && n > 1 ? gc_f(g, "serial_kirim(_C.byte(%s))", a) : gc_f(g, "%s(%s)", nm, a));
            if(m && m->fungsi) h->j = m->j;
            h->j.tetap = false;
            h->panggil = true;
            v = h;
            g->dalam--;
        }
        else if(gc_makan(g, "[")) {
            gc_masuk(g, t->baris);
            gc_nilai * i = gc_ungkapan(g), * h;
            gc_harus(g, "]");
            g->dalam--;
            char m = gc_macam(v);
            if(m == 's') {
                h = gc_v(g, 'i', gc_f(g, "_X(%s,%s)", v->s, i->s));
                h->j.ch = true; h->j.bit = -8;
                if(v->lv == 'v' || v->lv == 'd') { h->lv = 'h'; h->a = v->s; h->b = i->s; h->sim = v->sim; }
            }
            else {
                if(!v->j.dim && m != '?') gc_salah(g, t->baris, "[ ] hanya untuk larik atau teks");
                if(gc_macam(i) == 'f') gc_salah(g, t->baris, "nomor larik harus bilangan bulat; pakai (int)");
                h = gc_v(g, '?', gc_f(g, "_G(%s,%s)", v->s, gc_angka(g, i, "[ ]")));
                if(v->j.dim) { h->j = v->j; h->j.dim--; h->j.ukuran = NULL; }
                h->lv = 'x'; h->a = v->s; h->b = gc_angka(g, i, "[ ]");
            }
            v = h;
        }
        else if(gc_ada(g, ".") || gc_ada(g, "->")) {
            g->i++;
            const char * n = gc_nama(g, "anggota");
            char m = gc_macam(v);
            const char * vs = v->panggil || v->lv ? v->s : gc_f(g, "(%s)", v->s);
            char k = 0;
            for(size_t i = 0; i < sizeof(GC_CARA) / sizeof(GC_CARA[0]); i++) if(!strcmp(GC_CARA[i].n, n)) k = GC_CARA[i].j;
            /* Selain milik String, nama( ... ) sesudah titik adalah fungsi yang disimpan di struct. */
            if(gc_ada(g, "(") && (m == 's' || (k && m != 'o'))) {
                if(!k) gc_salah(g, t->baris, ".%s() tidak ada pada String", n);
                g->i++;
                int c;
                const char * a = gc_isian(g, ")", &c, false);
                v = gc_v(g, k == 'h' ? 'i' : k, gc_f(g, "_C.Q(%s,\"%s\"%s%s)", vs, n, c ? "," : "", a));
                v->j.ch = k == 'h';
                v->panggil = true;
                continue;
            }
            if(m != 'o' && m != '?') gc_salah(g, t->baris, "'.%s' hanya untuk struct", n);
            if(v->j.dim) gc_salah(g, t->baris, "ini larik; pilih isinya dulu dengan [nomor]");
            gc_nilai * h = gc_v(g, '?', NULL);
            const gc_struct * s = v->j.k == 'u' ? gc_struct_cari(g, v->j.nm) : NULL;
            const char * l = gc_lua(g, n);
            if(s && !s->alias) {
                gc_isi * k = s->isi;
                while(k && strcmp(k->nama, n)) k = k->lanjut;
                if(!k) gc_salah(g, t->baris, "struct %s tidak punya '%s'", s->nama, n);
                h->j = k->j;
                h->s = gc_f(g, "%s.%s", vs, l);
            }
            else h->s = gc_f(g, "_J(%s,\"%s\")", vs, l);
            h->lv = 'd'; h->a = vs; h->b = l;
            v = h;
        }
        else if(gc_ada(g, "++") || gc_ada(g, "--")) {
            g->i++;
            v = gc_beri(g, v, gc_apa(t, "++") ? "+=" : "-=", gc_v(g, 'i', "1"), 2, t->baris);
            v->b = "++";
        }
        else return v;
    }
}

static gc_nilai * gc_tunggal(gc * g)
{
    const gc_tanda * t = gc_kini(g);
    if(t->k != 'p') return gc_akhiran(g);
    gc_nilai * v;
    gc_masuk(g, t->baris);
    if(gc_makan(g, "!")) v = gc_v(g, 'b', gc_f(g, "(not %s)", gc_benar(g, gc_tunggal(g))));
    else if(gc_ada(g, "-") || gc_ada(g, "+")) {
        g->i++;
        gc_nilai * a = gc_tunggal(g);
        char m = gc_macam(a);
        v = gc_v(g, m == 'b' ? 'i' : m, *t->s == '-' ? gc_f(g, "(- %s)", gc_angka(g, a, "-")) : a->s);
        if(m == 'i') v->j.bit = a->j.bit == 64 ? 64 : 0;
    }
    else if(gc_makan(g, "~")) { v = gc_v(g, 'i', gc_f(g, "(~ %s)", gc_bulat(g, gc_tunggal(g), "~"))); v->j.bit = 64; }
    else if(gc_ada(g, "++") || gc_ada(g, "--")) { g->i++; v = gc_beri(g, gc_tunggal(g), *t->s == '+' ? "+=" : "-=", gc_v(g, 'i', "1"), 1, t->baris); v->b = "++"; }
    else if(gc_makan(g, "&")) {
        v = gc_tunggal(g);
        if(!(v->sim && v->sim->fungsi) && gc_macam(v) != 'o' && gc_macam(v) != '?') gc_salah(g, t->baris, "alamat (&) hanya untuk struct; penunjuk ke variabel biasa belum didukung");
        gc_nilai * k = gc_ambil(g, sizeof(*k));
        *k = *v; k->lv = 0; if(k->j.k == 'u') k->j.ptr = true;
        v = k;
    }
    else if(gc_makan(g, "*")) {
        gc_nilai * a = gc_tunggal(g);
        if(a->j.dim) { v = gc_v(g, 0, gc_f(g, "_G(%s,0)", a->s)); v->j = a->j; v->j.dim--; v->lv = 'x'; v->a = a->s; v->b = "0"; }
        else if(a->j.ptr) { v = gc_ambil(g, sizeof(*v)); *v = *a; v->j.ptr = false; v->lv = 0; }
        else gc_salah(g, t->baris, "'*' di sini hanya untuk penunjuk");
    }
    else if(gc_ada(g, "(") && gc_kata_jenis(g, gc_nanti(g, 1)) && !gc_apa(gc_nanti(g, 2), "(") && !gc_apa(gc_nanti(g, 2), ".")) {
        g->i++;
        gc_jenis j = gc_bintang(g, gc_baca_jenis(g, NULL, NULL));
        gc_harus(g, ")");
        gc_nilai * a = gc_tunggal(g);
        v = gc_v(g, j.k == 'v' ? '?' : j.k, gc_f(g, "(%s)", gc_jadi(g, a, j)));
        v->j = j; v->j.tetap = false;
    }
    else v = gc_akhiran(g);
    g->dalam--;
    return v;
}

static int gc_tingkat(const gc_tanda * t)
{
    static const char * const T[] = {"||", "&&", "|", "^", "&", "== !=", "< > <= >=", "<< >>", "+ -", "* / %"};
    if(t->k != 'p') return 0;
    size_t n = strlen(t->s);
    for(int i = 0; i < 10; i++) for(const char * p = T[i]; *p;) {
        size_t m = strcspn(p, " ");
        if(m == n && !strncmp(p, t->s, n)) return i + 1;
        p += m + (p[m] == ' ');
    }
    return 0;
}

static gc_nilai * gc_biner(gc * g, int min)
{
    gc_nilai * a = gc_tunggal(g);
    for(;;) {
        const gc_tanda * t = gc_kini(g);
        int k = gc_tingkat(t);
        if(!k || k < min) return a;
        g->i++;
        a = gc_hitung(g, t->s, a, gc_biner(g, k + 1), t->baris);
    }
}

static bool gc_op_beri(const gc_tanda * t) { return t->k == 'p' && t->s[strlen(t->s) - 1] == '=' && strcmp(t->s, "==") && strcmp(t->s, "!=") && strcmp(t->s, "<=") && strcmp(t->s, ">="); }

static gc_nilai * gc_ungkapan(gc * g)
{
    const gc_tanda * t = gc_kini(g);
    gc_masuk(g, t->baris);
    gc_nilai * a = gc_biner(g, 1);
    t = gc_kini(g);
    if(gc_makan(g, "?")) {
        gc_nilai * b = gc_ungkapan(g);
        gc_harus(g, ":");
        gc_nilai * c = gc_ungkapan(g);
        char x = gc_macam(b), y = gc_macam(c);
        const char * p = b->s, * q = c->s;
        gc_jenis j = x == y && x != 'o' ? b->j : gc_j('?');
        if((x == 'i' && y == 'f') || (x == 'f' && y == 'i')) { j = gc_j('f'); p = gc_jadi(g, b, j); q = gc_jadi(g, c, j); }
        if(x == 'i' && y == 'i' && b->j.bit != c->j.bit) j.bit = 64;
        gc_nilai * v = gc_v(g, 0, x == 'i' || x == 'f' || x == 's' ? gc_f(g, "(%s and %s or %s)", gc_benar(g, a), p, q)
                                   : gc_f(g, "(function() if %s then return (%s) end return (%s) end)()", gc_benar(g, a), p, q));
        v->j = j; v->j.ukuran = NULL; v->j.tetap = false;
        a = v;
    }
    else if(gc_op_beri(t)) { g->i++; gc_nilai * b = gc_ungkapan(g); a = gc_beri(g, a, t->s, b, 1, t->baris); a->b = "="; }
    g->dalam--;
    return a;
}

/* Ungkapan yang berdiri sendiri: bentuknya di Lua berbeda dari yang menghasilkan nilai. */
static const char * gc_sendiri(gc * g)
{
    const gc_tanda * t = gc_kini(g);
    int i = g->i;
    if(gc_ada(g, "++") || gc_ada(g, "--")) { g->i++; gc_nilai * v = gc_tunggal(g); return gc_beri(g, v, *t->s == '+' ? "+=" : "-=", gc_v(g, 'i', "1"), 0, t->baris)->s; }
    /* Bagian kiri lebih dulu; bila ternyata bukan pemberian nilai, dibaca ulang sebagai ungkapan. */
    int nomor = g->nomor;
    if(t->k == 'i' && gc_dasar(t->s) < 0) {
        /* cari ++, --, atau = di tingkat terluar tanpa membaca isi fungsi dua kali */
        int d = 0, k = i;
        for(; g->t[k].k; k++) {
            const gc_tanda * u = &g->t[k];
            if(u->k != 'p') { continue; }
            if(strchr("([{", *u->s) && !u->s[1]) d++;
            else if(strchr(")]}", *u->s) && !u->s[1]) { if(!d) break; d--; }
            else if(!d && (*u->s == ';' || *u->s == ',' || gc_op_beri(u) || !strcmp(u->s, "++") || !strcmp(u->s, "--"))) break;
        }
        const gc_tanda * u = &g->t[k];
        bool pp = u->k == 'p' && (!strcmp(u->s, "++") || !strcmp(u->s, "--")), akhir = pp && (gc_apa(&g->t[k + 1], ";") || gc_apa(&g->t[k + 1], ")") || gc_apa(&g->t[k + 1], ","));
        if(akhir || (u->k && gc_op_beri(u))) {
            /* sembunyikan operatornya supaya gc_biner berhenti di situ */
            gc_tanda asli = *u;
            g->t[k].k = 0;
            gc_nilai * a = gc_biner(g, 1);
            g->t[k] = asli;
            if(g->i != k) gc_salah(g, asli.baris, "bagian kiri '%s' harus variabel, larik[nomor], atau struct.anggota", asli.s);
            g->i++;
            if(akhir) return gc_beri(g, a, *asli.s == '+' ? "+=" : "-=", gc_v(g, 'i', "1"), 0, asli.baris)->s;
            gc_nilai * b = gc_ungkapan(g);
            return gc_beri(g, a, asli.s, b, 0, asli.baris)->s;
        }
    }
    g->i = i; g->nomor = nomor;
    gc_nilai * v = gc_ungkapan(g);
    return v->panggil ? v->s : gc_f(g, "local _=%s", v->s);
}

/* ---------- pernyataan ---------- */
static void gc_tandai(gc * g) { gc_out(g, "%s", gc_baris(g, gc_kini(g)->baris)); }

/* Ukuran larik sesudah nama. */
static gc_jenis gc_larik(gc * g, gc_jenis j, const char ** dim)
{
    gc_teks b = {0};
    int n = 0;
    while(gc_makan(g, "[")) {
        const char * u = "0";
        if(!gc_ada(g, "]")) { gc_nilai * v = gc_ungkapan(g); u = gc_bulat(g, v, "[ ]"); }
        else if(n) gc_salah(g, gc_kini(g)->baris, "hanya ukuran pertama yang boleh kosong");
        gc_harus(g, "]");
        if(j.k == 'i' && j.ch && !gc_ada(g, "[")) { j.k = 's'; j.bit = 0; j.ch = false; j.ukuran = strcmp(u, "0") ? u : NULL; break; }
        gc_ke(g, &b, "%s%s", n++ ? "," : "", u);
        j.dim++;
    }
    *dim = n ? b.s : NULL;
    if(n) j.ukuran = "";
    return j;
}

static const char * gc_nilai_awal(gc * g, gc_jenis j, const char * dim)
{
    gc_nilai * v = NULL;
    if(gc_makan(g, "=")) v = gc_ada(g, "{") ? gc_kurawal(g) : gc_ungkapan(g);
    else if(gc_ada(g, "{")) v = gc_kurawal(g);
    if(v && gc_macam(v) == 'v') gc_salah(g, gc_kini(g)->baris, "fungsi ini tidak menghasilkan nilai");
    if(dim) {
        if(v && !v->daftar) gc_salah(g, gc_kini(g)->baris, "isi larik ditulis dalam { }");
        return gc_f(g, "_R({%s},\"%s\"%s%s)", dim, gc_lambang(g, j), v ? "," : "", v ? v->s : "");
    }
    if(v) return gc_jadi(g, v, j);
    if(j.ptr || j.dim || j.k == '?') return "nil";
    return j.k == 'i' ? "0" : j.k == 'f' ? "0.0" : j.k == 'b' ? "false" : j.k == 's' ? "\"\"" : gc_f(g, "_V(\"%s\")", gc_lambang(g, j));
}

static void gc_variabel(gc * g, gc_jenis dasar, bool statis, bool luar)
{
    do {
        gc_jenis j = gc_bintang(g, dasar);
        int baris = gc_kini(g)->baris;
        const char * n = gc_nama(g, "variabel"), * dim;
        if(j.k == 'v') gc_salah(g, baris, "variabel tidak bisa berjenis void");
        j = gc_larik(g, j, &dim);
        if(luar) { gc_daftar(g, n, NULL, j); continue; }
        if(dasar.k == '?' && !gc_ada(g, "=")) gc_salah(g, baris, "auto harus langsung diberi nilai");
        if(dasar.k == '?' && !dim) { /* auto: ikut jenis nilainya */
            g->i++;
            gc_nilai * v = gc_ungkapan(g);
            if(gc_macam(v) == 'v') gc_salah(g, baris, "fungsi ini tidak menghasilkan nilai");
            j = v->j; j.tetap = dasar.tetap; j.ukuran = NULL;
            if(j.k == 'i' && !j.ch) j.bit = 0;
            const char * s = j.k == 'u' ? gc_jadi(g, v, j) : v->s;
            if(!g->lapis && !statis) { gc_simbol * m = gc_daftar(g, n, NULL, j); gc_out(g, "_C.ada[\"%s\"]=true;%s=%s;", m->lua, m->lua, s); }
            else if(statis && g->lapis) gc_salah(g, baris, "static auto belum didukung; tulis jenisnya");
            else { const char * l = gc_lua(g, n); gc_out(g, "local %s=%s;", l, s); gc_daftar(g, n, l, j); }
            continue;
        }
        const char * s = gc_nilai_awal(g, j, dim), * l = gc_lua(g, n);
        if(statis && g->lapis) {
            l = gc_f(g, "_s%d", ++g->statis);
            gc_ke(g, &g->kepala, "local %s;", l);
            gc_out(g, "if %s==nil then %s=%s end;", l, l, s);
        }
        else if(g->lapis || statis) gc_out(g, "local %s=%s;", l, s);
        else gc_out(g, j.ptr ? "_C.ada[\"%s\"]=true;%s=%s;" : "%.0s%s=%s;", l, l, s);
        gc_daftar(g, n, l, j);
    } while(gc_makan(g, ","));
    gc_harus(g, ";");
}

static void gc_isi_enum(gc * g)
{
    const char * lalu = NULL;
    int tambah = 0;
    gc_harus(g, "{");
    while(!gc_ada(g, "}")) {
        const char * n = gc_nama(g, "pilihan enum"), * l = gc_lua(g, n);
        if(gc_makan(g, "=")) { gc_nilai * v = gc_ungkapan(g); lalu = gc_bulat(g, v, "enum"); tambah = 0; }
        gc_out(g, "%s%s=%s;", g->lapis ? "local " : "", l, lalu ? gc_f(g, "%s+%d", lalu, tambah) : gc_f(g, "%d", tambah));
        tambah++;
        gc_jenis j = gc_j('i');
        j.tetap = true;
        gc_daftar(g, n, l, j);
        if(!gc_makan(g, ",")) break;
    }
    gc_harus(g, "}");
}

static void gc_isi_struct(gc * g, const char * nama)
{
    gc_teks b = {0};
    gc_struct * s = gc_ambil(g, sizeof(*s));
    gc_isi ** ujung = &s->isi;
    s->nama = nama; s->lanjut = g->jenis; g->jenis = s;
    gc_tambah(g, &b, "", 0);
    gc_harus(g, "{");
    while(!gc_makan(g, "}")) {
        gc_jenis d = gc_baca_jenis(g, NULL, NULL);
        do {
            gc_jenis j = gc_bintang(g, d);
            int baris = gc_kini(g)->baris;
            const char * n = gc_nama(g, "anggota"), * dim;
            if(gc_ada(g, "(")) gc_salah(g, baris, "fungsi di dalam struct belum didukung");
            if(gc_ada(g, "=")) gc_salah(g, baris, "nilai awal ditulis saat variabelnya dibuat, bukan di struct");
            j = gc_larik(g, j, &dim);
            if(j.k == 'u' && !j.ptr && !strcmp(j.nm, nama)) gc_salah(g, baris, "struct tidak bisa memuat dirinya sendiri; pakai penunjuk *");
            gc_isi * k = gc_ambil(g, sizeof(*k));
            k->nama = n; k->j = j; *ujung = k; ujung = &k->lanjut;
            gc_ke(g, &b, "{\"%s\",\"%s\",{%s}},", gc_lua(g, n), gc_lambang(g, j), dim ? dim : "");
        } while(gc_makan(g, ","));
        gc_harus(g, ";");
    }
    gc_out(g, "_C.struct(\"%s\",{%s});", nama, b.s);
}

static void gc_typedef(gc * g)
{
    bool e = gc_apa(gc_nanti(g, 0), "enum"), badan = false;
    const char * nama = NULL;
    if((gc_ada(g, "struct") || e) && (gc_apa(gc_nanti(g, 1), "{") || gc_apa(gc_nanti(g, 2), "{"))) {
        /* nama typedef ada sesudah kurung tutup */
        int d = 0, k = g->i;
        for(; g->t[k].k; k++) { if(gc_apa(&g->t[k], "{")) d++; else if(gc_apa(&g->t[k], "}") && !--d) break; }
        if(!g->t[k].k) gc_salah(g, gc_kini(g)->baris, "kurung { belum ditutup");
        if(g->t[k + 1].k == 'i') nama = g->t[k + 1].s;
        badan = true;
    }
    if(badan && nama && !e) {
        g->i++;
        const char * lain = gc_ada(g, "{") ? NULL : gc_nama(g, "struct");
        gc_isi_struct(g, nama);
        if(lain && strcmp(lain, nama)) {
            gc_struct * s = gc_ambil(g, sizeof(*s));
            s->nama = lain; s->alias = true; s->j = gc_j('u'); s->j.nm = nama; s->lanjut = g->jenis; g->jenis = s;
            gc_out(g, "_C.alias(\"%s\",\"=%s\");", lain, nama);
        }
        g->i++;
    }
    else {
        gc_jenis j = gc_bintang(g, gc_baca_jenis(g, NULL, NULL));
        gc_struct * s = gc_ambil(g, sizeof(*s));
        s->nama = gc_nama(g, "jenis"); s->alias = true; s->j = j; s->lanjut = g->jenis; g->jenis = s;
        gc_out(g, "_C.alias(\"%s\",\"%s\");", s->nama, gc_lambang(g, j));
    }
    gc_harus(g, ";");
}

static void gc_blok_isi(gc * g)
{
    gc_simbol * m = g->sim;
    gc_struct * j = g->jenis;
    int b = gc_kini(g)->baris;
    gc_harus(g, "{");
    while(!gc_ada(g, "}")) {
        if(!gc_kini(g)->k) gc_salah(g, b, "kurung { di baris ini belum ditutup dengan }");
        gc_pernyataan(g);
    }
    g->i++;
    g->sim = m; g->jenis = j;
}
static void gc_badan(gc * g, const gc_jenis * hasil) { g->hasil = hasil; gc_blok_isi(g); }

/* Isi if, for, dan while: satu pernyataan atau blok, dengan ruang nama sendiri. */
static void gc_anak(gc * g)
{
    gc_simbol * m = g->sim;
    g->lapis++;
    gc_pernyataan(g);
    g->lapis--;
    g->sim = m;
}
static void gc_ulang_isi(gc * g, gc_lompat * l)
{
    l->atas = g->lompat; l->ulang = true; l->no = ++g->nomor; g->lompat = l;
    gc_out(g, " do ");
    gc_anak(g);
    gc_out(g, " end ::_l%d::", l->no);
    g->lompat = l->atas;
}
static const char * gc_syarat(gc * g)
{
    int b = gc_kini(g)->baris;
    gc_harus(g, "(");
    gc_nilai * v = gc_ungkapan(g);
    if(!v->lv && v->b && !strcmp(v->b, "=")) gc_salah(g, b, "'=' memberi nilai; untuk membandingkan pakai '=='");
    gc_harus(g, ")");
    return gc_benar(g, v);
}

static void gc_switch(gc * g)
{
    int b = gc_kini(g)->baris;
    gc_harus(g, "(");
    gc_nilai * v = gc_ungkapan(g);
    gc_harus(g, ")");
    gc_teks o = {0}, * luar = g->o, pilih = {0};
    gc_lompat l = {g->lompat, false, ++g->nomor};
    gc_simbol * m = g->sim;
    gc_nilai s = *v;
    int k = 0;
    bool buka = false, bawaan = false;
    s.s = "_s"; s.lv = 0;
    gc_tambah(g, &o, "", 0); gc_tambah(g, &pilih, "", 0);
    g->lompat = &l; g->o = &o; g->lapis++;
    gc_harus(g, "{");
    while(!gc_ada(g, "}")) {
        const gc_tanda * t = gc_kini(g);
        if(!t->k) gc_salah(g, b, "kurung { milik switch belum ditutup dengan }");
        bool c = gc_makan(g, "case");
        if(c || (gc_ada(g, "default") && gc_apa(gc_nanti(g, 1), ":"))) {
            if(c) { gc_nilai * n = gc_biner(g, 1); gc_ke(g, &pilih, "if %s then goto _k%d_%d end;", gc_hitung(g, "==", &s, n, t->baris)->s, l.no, k); }
            else { g->i++; bawaan = true; }
            gc_harus(g, ":");
            if(buka) gc_tambah(g, &o, " end", 4);
            g->sim = m;
            gc_ke(g, &o, " ::_k%d_%s:: do ", l.no, c ? gc_f(g, "%d", k++) : "d");
            buka = true;
            continue;
        }
        if(!buka) gc_salah(g, t->baris, "isi switch harus diawali case");
        gc_pernyataan(g);
    }
    g->i++;
    g->lapis--; g->o = luar; g->lompat = l.atas; g->sim = m;
    gc_out(g, "do local _s=%s;%sgoto _k%d_%s;%s%s ::_l%d:: end;", v->s, pilih.s, l.no, bawaan ? "d" : "x", o.s, buka ? " end" : "", l.no);
    if(!bawaan) { /* label x sama dengan akhir switch */
        char cari[24], ganti[24];
        snprintf(cari, sizeof(cari), "goto _k%d_x;", l.no);
        snprintf(ganti, sizeof(ganti), "goto _l%d;", l.no);
        char * p = strstr(g->o->s, cari);
        size_t n = strlen(ganti);
        memcpy(p, ganti, n);
        memset(p + n, ' ', strlen(cari) - n);
    }
}

static void gc_pernyataan(gc * g)
{
    const gc_tanda * t = gc_kini(g);
    gc_masuk(g, t->baris);
    gc_tandai(g);
    if(gc_ada(g, "{")) { gc_out(g, "do "); g->lapis++; gc_blok_isi(g); g->lapis--; gc_out(g, " end;"); }
    else if(gc_makan(g, ";")) {}
    else if(gc_makan(g, "if")) {
        gc_out(g, "if %s then ", gc_syarat(g));
        gc_anak(g);
        while(gc_makan(g, "else")) {
            if(gc_makan(g, "if")) { gc_out(g, " elseif %s then ", gc_syarat(g)); gc_anak(g); continue; }
            gc_out(g, " else ");
            gc_anak(g);
            break;
        }
        gc_out(g, " end;");
    }
    else if(gc_makan(g, "while")) { gc_lompat l; gc_out(g, "while %s do", gc_syarat(g)); gc_ulang_isi(g, &l); gc_out(g, " end;"); }
    else if(gc_makan(g, "do")) {
        gc_lompat l;
        gc_out(g, "repeat");
        gc_ulang_isi(g, &l);
        gc_harus(g, "while");
        gc_tandai(g);
        gc_out(g, " until not (%s);", gc_syarat(g));
        gc_harus(g, ";");
    }
    else if(gc_makan(g, "for")) {
        gc_lompat l;
        gc_simbol * m = g->sim;
        gc_harus(g, "(");
        g->lapis++;
        int k = g->i, d = 0;
        for(; g->t[k].k; k++) { if(gc_apa(&g->t[k], "(")) d++; else if(gc_apa(&g->t[k], ")") && !d--) break; else if(!d && (gc_apa(&g->t[k], ";") || gc_apa(&g->t[k], ":") || gc_apa(&g->t[k], "?"))) break; }
        if(gc_apa(&g->t[k], ":")) { /* for (auto x : larik) */
            gc_jenis j = gc_bintang(g, gc_baca_jenis(g, NULL, NULL));
            const char * n = gc_nama(g, "variabel");
            gc_harus(g, ":");
            gc_nilai * a = gc_ungkapan(g);
            gc_harus(g, ")");
            if(j.k == '?' && a->j.dim) { j = a->j; j.dim--; j.ukuran = NULL; }
            gc_out(g, "for _,%s in _C.tiap(%s) do", gc_lua(g, n), a->s);
            gc_daftar(g, n, NULL, j);
            gc_ulang_isi(g, &l);
            gc_out(g, " end;");
        }
        else {
            gc_teks b = {0};
            gc_out(g, "do ");
            if(gc_deklarasi(g)) { bool st = false; gc_jenis j = gc_baca_jenis(g, &st, NULL); gc_variabel(g, j, false, false); }
            else { while(!gc_ada(g, ";")) { gc_out(g, "%s;", gc_sendiri(g)); if(!gc_makan(g, ",")) break; } gc_harus(g, ";"); }
            const char * s = gc_ada(g, ";") ? "true" : gc_benar(g, gc_ungkapan(g));
            gc_harus(g, ";");
            gc_tambah(g, &b, "", 0);
            while(!gc_ada(g, ")")) { gc_ke(g, &b, "%s;", gc_sendiri(g)); if(!gc_makan(g, ",")) break; }
            gc_harus(g, ")");
            gc_out(g, "while %s do", s);
            gc_ulang_isi(g, &l);
            gc_out(g, " %s end end;", b.s);
        }
        g->lapis--;
        g->sim = m;
    }
    else if(gc_makan(g, "switch")) gc_switch(g);
    else if(gc_makan(g, "break")) {
        if(!g->lompat) gc_salah(g, t->baris, "break hanya di dalam perulangan atau switch");
        if(g->lompat->ulang) gc_out(g, "break;"); else gc_out(g, "goto _l%d;", g->lompat->no);
        gc_harus(g, ";");
    }
    else if(gc_makan(g, "continue")) {
        gc_lompat * l = g->lompat;
        while(l && !l->ulang) l = l->atas;
        if(!l) gc_salah(g, t->baris, "continue hanya di dalam perulangan");
        gc_out(g, "goto _l%d;", l->no);
        gc_harus(g, ";");
    }
    else if(gc_makan(g, "return")) {
        if(!g->lapis) gc_salah(g, t->baris, "return hanya di dalam fungsi");
        if(gc_ada(g, ";")) { if(g->hasil && g->hasil->k != 'v') gc_salah(g, t->baris, "fungsi ini harus mengembalikan nilai"); gc_out(g, "do return end;"); }
        else {
            if(g->hasil && g->hasil->k == 'v') gc_salah(g, t->baris, "fungsi void tidak mengembalikan nilai");
            gc_nilai * v = gc_ungkapan(g);
            gc_out(g, "do return (%s) end;", g->hasil ? gc_jadi(g, v, *g->hasil) : v->s);
        }
        gc_harus(g, ";");
    }
    else if(gc_ada(g, "goto") || (t->k == 'i' && gc_apa(gc_nanti(g, 1), ":") && !gc_ada(g, "default"))) gc_salah(g, t->baris, "goto dan label belum didukung");
    else if(gc_ada(g, "else")) gc_salah(g, t->baris, "else tanpa if; periksa kurung { } di atasnya");
    else if(gc_ada(g, "case") || gc_ada(g, "default")) gc_salah(g, t->baris, "%s hanya di dalam switch", t->s);
    else if(gc_makan(g, "typedef")) gc_typedef(g);
    else if(gc_deklarasi(g)) {
        bool st = false, luar = false;
        gc_jenis j = gc_baca_jenis(g, &st, &luar);
        if(!gc_makan(g, ";")) gc_variabel(g, j, st, luar);
    }
    else { gc_out(g, "%s;", gc_sendiri(g)); gc_harus(g, ";"); }
    g->dalam--;
}

/* Catat dulu semua fungsi berkas ini, supaya urutannya bebas dan jumlah isiannya bisa diperiksa. */
static void gc_pindai(gc * g)
{
    int d = 0;
    for(int k = 0; g->t[k].k; k++) {
        const gc_tanda * t = &g->t[k];
        if(gc_apa(t, "{") || gc_apa(t, "(") || gc_apa(t, "[")) { d++; continue; }
        if(gc_apa(t, "}") || gc_apa(t, ")") || gc_apa(t, "]")) { if(d) d--; continue; }
        if(d || t->k != 'i' || !k || !gc_apa(&g->t[k + 1], "(")) continue;
        const gc_tanda * l = t - 1;
        if(!(l->k == 'i' || gc_apa(l, "*"))) continue;
        if(gc_apa(l, "else") || gc_apa(l, "do") || gc_apa(l, "return") || gc_apa(t, "if") || gc_apa(t, "while") || gc_apa(t, "for") || gc_apa(t, "switch")) continue;
        int n = 0, e = 0, u = k + 1;
        for(; g->t[u].k; u++) {
            if(gc_apa(&g->t[u], "(") || gc_apa(&g->t[u], "[")) e++;
            else if(gc_apa(&g->t[u], ")") || gc_apa(&g->t[u], "]")) { if(!--e) break; }
            else if(gc_apa(&g->t[u], ",") && e == 1) n++;
        }
        if(u > k + 2 && !(u == k + 3 && gc_apa(&g->t[k + 2], "void"))) n++;
        if(!gc_apa(&g->t[u + 1], "{")) continue;
        bool statis = false;
        int a = k;
        while(a && !(g->t[a - 1].k == 'p' && strchr(";}", *g->t[a - 1].s))) { a--; if(gc_apa(&g->t[a], "static")) statis = true; }
        const gc_simbol * lama = gc_cari(g, t->s);
        if(lama) gc_salah(g, t->baris, "fungsi '%s' sudah ada", t->s);
        gc_simbol * m = gc_daftar(g, t->s, NULL, gc_j('?'));
        m->fungsi = true; m->isian = n;
        if(statis || !strcmp(t->s, "setup") || !strcmp(t->s, "loop") || !strcmp(t->s, "main")) gc_ke(g, &g->kepala, "local %s;", m->lua);
        /* jenis hasilnya */
        int simpan = g->i;
        gc_teks buang = {0}, * o = g->o;
        g->i = a; g->o = &buang;
        if(gc_kata_jenis(g, &g->t[a]) && !gc_apa(&g->t[a], "struct") && !gc_apa(&g->t[a], "enum")) { m->j = gc_bintang(g, gc_baca_jenis(g, NULL, NULL)); if(m->j.k == 'u' && !gc_struct_cari(g, m->j.nm)) m->j = gc_j('?'); }
        g->i = simpan; g->o = o;
    }
}

static void gc_berkas(gc * g)
{
    gc_pindai(g);
    while(gc_kini(g)->k) {
        const gc_tanda * t = gc_kini(g);
        if(gc_apa(t, "}")) gc_salah(g, t->baris, "ada '}' berlebih");
        if(!gc_ada(g, "typedef") && gc_deklarasi(g)) {
            bool st = false, luar = false;
            gc_tandai(g);
            gc_jenis d = gc_baca_jenis(g, &st, &luar);
            if(gc_makan(g, ";")) continue;
            int k = g->i;
            gc_jenis j = gc_bintang(g, d);
            const gc_tanda * n = gc_kini(g);
            if(n->k == 'i' && gc_apa(gc_nanti(g, 1), "(")) {
                gc_simbol * m = gc_cari(g, n->s);
                g->i++;
                int e = 0, u = g->i;
                for(; g->t[u].k; u++) { if(gc_apa(&g->t[u], "(")) e++; else if(gc_apa(&g->t[u], ")") && !--e) break; }
                if(gc_apa(&g->t[u + 1], ";")) { g->i = u + 2; continue; } /* prototipe */
                if(!gc_apa(&g->t[u + 1], "{") || !m) gc_salah(g, n->baris, "sesudah %s(...) harus ada { isi fungsi }", n->s);
                m->j = j;
                gc_out(g, "%s=function%s;", m->lua, gc_fungsi(g, &j, NULL));
                m->badan = true;
                gc_makan(g, ";");
                continue;
            }
            g->i = k;
            gc_variabel(g, d, st, luar);
            continue;
        }
        gc_pernyataan(g);
    }
    /* Lewat jalankan(): baru mulai sesudah semua berkas dibaca, dan boleh memakai delay(). */
    const gc_simbol * m = gc_cari(g, "setup"), * l = gc_cari(g, "loop"), * u = gc_cari(g, "main");
    bool ms = m && m->badan, ml = l && l->badan;
    if(ms || ml) gc_out(g, "jalankan(function() %s%s end);", ms ? "setup();" : "", ml ? "while true do loop() tunggu(1) end" : "");
    if(u && u->badan) gc_out(g, "jalankan(function() main() end);");
}

/* Hasil dari logika_realloc, atau NULL dengan pesan di galat. */
static char * gaya_c_ke_lua(const char * nama, const char * isi, char * galat, size_t n_galat)
{
    gc * g = logika_realloc(NULL, sizeof(gc));
    char * h = NULL;
    if(!g) { snprintf(galat, n_galat, "%.44s:1: memori habis", nama); return NULL; }
    memset(g, 0, sizeof(*g));
    g->nama = nama;
    gc_teks * o = NULL;
    if(!setjmp(g->keluar)) {
        o = gc_ambil(g, sizeof(*o));
        g->o = o;
        gc_tambah(g, o, "", 0); gc_tambah(g, &g->kepala, "", 0);
        gc_baca(g, isi);
        gc_berkas(g);
        static const char AWAL[] = "local _T,_N,_I,_F,_S,_h,_K,_P,_D,_B,_M,_H,_X,_G,_W,_Z,_O,_J,_V,_R=_C.T,_C.N,_C.I,_C.F,_C.S,_C.h,_C.K,_C.P,_C.D,_C.B,_C.M,_C.H,_C.X,_C.G,_C.W,_C.Z,_C.O,_C.J,_C.V,_C.R;";
        h = logika_realloc(NULL, sizeof(AWAL) + g->kepala.n + o->n + g->t[g->n - 1].baris + 1);
        if(!h) gc_salah(g, 1, "memori habis");
        char * p = h;
        memcpy(p, AWAL, sizeof(AWAL) - 1); p += sizeof(AWAL) - 1;
        memcpy(p, g->kepala.s, g->kepala.n); p += g->kepala.n;
        int baris = 1;
        for(const char * s = o->s; *s; s++) {
            if(*s != 1) { *p++ = *s; continue; }
            int b = 0;
            while(*++s != 2) b = b * 10 + *s - '0';
            while(baris < b) { *p++ = '\n'; baris++; }
        }
        *p = 0;
    }
    else { snprintf(galat, n_galat, "%s", g->galat); h = NULL; }
    while(g->blok) { gc_blok * b = g->blok->lanjut; free(g->blok); g->blok = b; }
    free(g);
    return h;
}
