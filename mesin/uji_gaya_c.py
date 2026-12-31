#!/usr/bin/env python3
"""Uji logika bergaya C (gaya_c.h).

SAMA   : program C biasa; hasilnya harus sama dengan hasil compiler C sungguhan.
HASIL  : bagian yang hanya ada di sini (String, fungsi tanpa nama, setup/loop).
SALAH  : tulisan keliru; pesannya harus menunjuk baris dan sebabnya.

    python mesin/uji_gaya_c.py
"""
import re
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

DIR = Path(__file__).resolve().parent
AKAR = DIR.parent
sys.path.insert(0, str(AKAR / "web"))
sys.path.insert(0, str(DIR))
from gabung import gabung  # noqa: E402
from server import EMCC, NODE, SIM, env_emcc, pustaka  # noqa: E402

KEPALA = """#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
"""
SAMA = {
    "hitung": r'''
int main() {
  int a = 7, b = -2; float f = 7; unsigned char u = 250; int8_t s = 120; uint16_t w = 65530; uint32_t t = 5;
  printf("%d %d %d %d\n", a / b, a % b, -a / 2, -a % 3);
  printf("%.2f %.2f %.3f\n", f / 2, 1 / 2 + 0.5, (float)a / b);
  u += 10; s += 10; w += 10; t -= 6; printf("%d %d %d %u\n", u, s, w, t);
  printf("%d %d %d %d\n", a & 3, a | 8, a ^ 5, ~a);
  printf("%d %d %d\n", 1 << 4, -16 >> 2, 0xF0 >> 4);
  printf("%d %d\n", (int)3.99, (int)-3.99);
  printf("%d %d %d\n", 2 + 3 * 4 - 1, (2 + 3) * 4, 100 / 10 / 5);
  printf("%d %d %d\n", a > 3 && b < 0, !a, !(b == 0));
  printf("%d\n", 1 + 2 == 3 && 4 > 3 || 0);
  printf("%d %d\n", 5 & 6 == 6, a - -b);
  int x = 5; x *= 3; x -= 1; x /= 4; x %= 2; x <<= 5; x |= 3; x ^= 1; x &= 0xFE; x >>= 1; printf("%d\n", x);
  f += 1; f /= 3; int y = f; printf("%.3f %d\n", f, y); y += 1.9; printf("%d\n", y);
  printf("%d %d %s\n", 'A' + 1, '0', a > b ? "besar" : "kecil"); printf("%c%c\n", 'A' + 1, 66);
  double d = a > 0 ? 1 : 2.5; printf("%.2f %5d|%-5d|%05.1f|%x|%X\n", d, 42, 42, 3.14159, 255, 255);
  bool k = 5; printf("%d %d\n", k, k + k); k = 0.5; printf("%d\n", k);
}''',
    "ubah": r'''
int hitung = 0; int naik(void) { hitung++; return hitung; }
int main() {
  int i = 5; int a = i++; int b = ++i; int c = i--; int d = --i; printf("%d %d %d %d %d\n", a, b, c, d, i);
  int l[5] = {1, 2, 3}; int n = 0; l[n++] = 9; l[n++] += 5; printf("%d %d %d %d %d %d\n", l[0], l[1], l[2], l[3], l[4], n);
  int x, y, z; x = y = z = 4; printf("%d %d %d\n", x, y, z);
  if (naik() > 0 || naik() > 0) printf("%d\n", hitung); if (naik() > 5 && naik()) printf("tidak\n"); printf("%d\n", hitung);
  l[naik() - 3 + 1]++; printf("%d %d\n", l[1], hitung);
  int q = (x = 3) + x; printf("%d\n", q);
  while ((x = x - 1) > 0) printf("x%d\n", x);
}''',
    "alur": r'''
int uji(int v) { switch (v) { case 1: case 2: return 12; case 3: v = 30; case 4: v++; break; default: v = -1; } return v; }
enum { MATI, HIDUP = 5, KEDIP };
int main() {
  for (int i = 0; i < 6; i++) printf("%d\n", uji(i));
  for (int i = 0, j = 10; i < j; i++, j--) { if (i == 1) continue; if (i == 4) break; printf("%d %d\n", i, j); }
  int n = 0; do { n++; if (n == 2) continue; if (n > 4) break; } while (n < 10); printf("%d\n", n);
  for (;;) { if (++n > 8) break; } printf("%d\n", n);
  for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) { if (j == 1) break; printf("%d%d\n", i, j); }
  for (int i = 0; i < 4; i++) { switch (i) { case 1: continue; case 2: break; default: printf("d%d\n", i); } printf("s%d\n", i); }
  if (n == 1) printf("a\n"); else if (n == 9) { printf("b\n"); } else printf("c\n");
  int m = KEDIP; switch (m) { case MATI: printf("mati\n"); break; case KEDIP: printf("kedip\n"); } printf("%d %d\n", MATI, HIDUP);
  while (n-- > 6) printf("n%d\n", n); { int n = 1; printf("%d\n", n); } printf("%d\n", n);
  if (n) if (n > 100) printf("x\n"); else printf("else dekat\n");
}''',
    "larik": r'''
int fib(int n) { return n < 2 ? n : fib(n - 1) + fib(n - 2); }
void urut(int *a, int n) { for (int i = 0; i < n - 1; i++) for (int j = 0; j < n - 1 - i; j++) if (a[j] > a[j + 1]) { int t = a[j]; a[j] = a[j + 1]; a[j + 1] = t; } }
int jumlah(const int a[], int n) { int s = 0; while (n--) s += a[n]; return s; }
#define N 6
#define DUA (N * 2) // dengan komentar
const char *HARI[] = {"Senin", "Selasa", "Rabu"};
int m[2][3] = {{1, 2, 3}, {4, 5, 6}};
int main() {
  int a[N] = {5, 3, 9, -1, 0, 3}; urut(a, N); for (int i = 0; i < N; i++) printf("%d\n", a[i]);
  printf("%d %d %d\n", jumlah(a, N), fib(15), DUA); printf("%d %s\n", (int)(sizeof(HARI) / sizeof(HARI[0])), HARI[2]);
  m[1][2] *= 2; int s = 0; for (int i = 0; i < 2; i++) for (int j = 0; j < 3; j++) s += m[i][j]; printf("%d\n", s);
  uint8_t b[] = {250, 1}; b[0] += 10; printf("%d %d\n", b[0], (int)sizeof(b)); float f[2] = {1}; f[1] = 5; printf("%.1f %.1f\n", f[0], f[1] / 2);
}''',
    "struct": r'''
typedef struct { const char *nama; int lama; bool aktif; } Fase;
struct Titik { int x, y; float w[2]; };
typedef enum { SATU = 1, DUA_ } Mode;
Fase FASE[] = { {"Hijau", 5000, true}, {"Kuning", 2000}, {.nama = "Merah", .lama = 4000} };
struct Titik geser(struct Titik t, int d) { t.x += d; t.w[0] = d; return t; }
void isi(Fase *f, int v) { f->lama = v; f->lama++; (*f).aktif = !f->aktif; }
int main() {
  for (unsigned i = 0; i < sizeof(FASE) / sizeof(FASE[0]); i++) printf("%s %d %d\n", FASE[i].nama, FASE[i].lama, FASE[i].aktif);
  struct Titik a = {1, 2}, b = a; b.x = 9; b.w[1] = 1.5; struct Titik c = geser(b, 3); printf("%d %d %d %.1f %.1f\n", a.x, b.x, c.x, b.w[0], c.w[0]);
  isi(&FASE[1], 70); Fase *p = &FASE[1]; p->lama += 2; printf("%d %d %d\n", FASE[1].lama, FASE[1].aktif, p == NULL);
  Fase g = FASE[0]; FASE[0].lama = 1; printf("%d\n", g.lama); FASE[2] = g; g.lama = 0; printf("%d\n", FASE[2].lama);
  Mode m = DUA_; m = (Mode)SATU; printf("%d\n", m); p = NULL; if (!p) printf("kosong\n");
}''',
    "teks": r'''
char nama[16] = "abc"; static int panggil(void) { static int n = 10; return ++n; }
int hitungHuruf(const char *s, char c) { int n = 0; for (int i = 0; s[i] != '\0'; i++) if (s[i] == c) n++; return n; }
int main() {
  char b[20]; snprintf(b, sizeof(b), "%s-%02d", nama, 7); printf("%s %d\n", b, (int)strlen(b)); snprintf(b, 4, "%s", "panjang"); printf("%s\n", b);
  nama[0] = 'X'; printf("%s %d %d\n", nama, strcmp(nama, "Xbc"), strcmp("a", "b") < 0); printf("%d\n", hitungHuruf("banana", 'a'));
  printf("%d %.2f\n", atoi("42abc"), atof("2.5")); printf("\"kutip\" \\ %% \x41\101 " "sambung\n"); panggil(); printf("%d\n", panggil());
  printf("%.3f %.3f %.1f %.1f %.1f\n", sqrt(2), pow(2, 0.5), fabs(-2.5), floor(-1.5), ceil(1.2)); /* akhir
  dua baris */ printf("%d\n", __LINE__ > 0 ? 1 : 0);
  char c = nama[1]; if (c >= 'a' && c <= 'z') c -= 32; printf("%c\n", c);
}'''.replace("__LINE__", "3"),
    "nama": r'''
int end = 1, not = 2, type = 3, string = 4, next = 5, _x = 6, table = 7, math = 8; struct S { int end, n, _n; };
int then(int local) { return local + end; }
int main() { struct S s = {.end = 4, .n = 5}; s._n = 3; s.end++; printf("%d %d %d\n", s.end, s.n, s._n); printf("%d %d %d %d\n", then(5), not + type, string + next, _x + table + math); int a[3] = {1, 2, 3}; printf("%d\n", a[2]); }''',
}
HASIL = {
    "String s = \"Suhu \" + String(21.5) + ' ' + 'C'; void setup() { s += 5; catat(s, s.length(), s.substring(0, 4), s.indexOf(\"2\"), s.toInt()); String t = String(3.14159, 2); catat(t, t == \"3.14\", t.toFloat() * 2, 6.0 / 2); }":
        ["Suhu 21.5 C5 12 Suhu 5 0", "3.14 true 6.28 3"],
    "int n = 0;\nvoid setup() { catat(\"mulai\"); delay(100); catat(millis() >= 100); }\nvoid loop() { n++; if (n == 3) { catat(\"tiga\"); } delay(50); }": ["mulai", "true", "tiga"],
    "for (int i = 1; i <= 3; i++) nanti(i * 20, [i]() { catat(\"ke\", i); });": ["ke 1", "ke 2", "ke 3"],
    "auto f = [](int a, int b) { return a * b; }; auto x = f(3, 4); catat(x); auto y = 7; y /= 2; catat(y); int id = setiap(10, []() { static int k = 0; if (++k == 2) { catat(\"dua\"); henti(id); } });": ["12", "3", "dua"],
    "int a[] = {4, 5}; int s = 0; for (int v : a) s += v; for (auto v : a) s += v; catat(s, panjang(a), max(3, 7), min(2.5, 9), constrain(12, 0, 10), map(5, 0, 10, 0, 100), abs(-4));": ["18 2 7 2.5 10 50 4"],
    "simpan(\"x\", 5); float v = ingat(\"x\", 0); catat(v, ingat(\"y\", 3)); Serial.println(\"halo\"); atas(2);": ["5 3", "halo", "GALAT uji.c:1: 'atas' belum dibuat"],
    "void setup() { atas(2); saat_galat(aman); atur(\"x\", 1); }\nvoid aman() { catat(\"aman\"); }\nint atas(int k) { catat(k); return k; }": ["2", "GALAT uji.c:1: tidak ada widget", "aman"],
    "float g = 1.5;\nint a[3];\n\nvoid f(int i) {\n  a[i] = 1;\n}\nf(3);": ["GALAT uji.c:5: nomor 3 di luar larik, yang ada 0 sampai 2"],
    "int a = 0;\n\ncatat(5 / a);": ["GALAT uji.c:3: pembagian dengan nol"],
    "void f() {\n  while (true) {\n    int a = 5 / 2;\n  }\n}\nf();": ["GALAT uji.c:3: terlalu lama"],
    "typedef struct { int a; } S; S *p = NULL; catat(p == NULL); S t = {1}; p = &t; p->a = 8; catat(t.a, p->a);\ncatat(tidakAda + 1);": ["true", "8 8", "GALAT uji.c:2: 'tidakAda' belum dibuat"],
    "struct P { int n; auto jawab; }; P p; void setup() { p.jawab = [](int v) { return v * 2; }; P q = p; P *r = &q; catat(q.jawab(4), r->jawab(5)); p.jawab = NULL; catat(p.jawab == NULL); }": ["8 10", "true"],
    "delay(5);": ["GALAT uji.c:1: tunggu() hanya bisa dipakai di dalam jalankan()"],
}
SALAH = {
    "int a = 5\nint b;": "uji.c:1: kurang ';' sesudah '5'",
    "void f() {\n  if (a > 1 {\n  }\n}": "uji.c:2: kurang ')' sesudah '1'",
    "void f() {\n  int a = 1;\n": "uji.c:1: kurung { di baris ini belum ditutup",
    "int a;\nif (a = 5) a = 1;": "uji.c:2: '=' memberi nilai",
    "catat('halo');": "uji.c:1: '...' hanya untuk satu huruf",
    "\ncatat(\"halo);": "uji.c:2: tanda kutip belum ditutup",
    "int f(int a) { return a; }\nf(1, 2);": "uji.c:2: f() butuh 1 isian, diberi 2",
    "const int A = 1;\nA = 2;": "uji.c:2: 'A' dibuat dengan const",
    "int a = \"x\";": "uji.c:1: teks tidak bisa disimpan sebagai angka",
    "String s = \"a\";\nint b = s * 2;": "uji.c:2: teks tidak bisa dihitung",
    "}\n": "uji.c:1: ada '}' berlebih",
    "local x = 1": "uji.c:1: 'local' adalah gaya Lua",
    "function f()\nend": "uji.c:1: 'function' adalah gaya Lua",
    "f();\nvoid f() {}": "uji.c:1: fungsi 'f' baru dibuat di bawah",
    "break;": "uji.c:1: break hanya",
    "void f() { return 1; }": "uji.c:1: fungsi void tidak mengembalikan nilai",
    "int f() { return; }": "uji.c:1: fungsi ini harus mengembalikan nilai",
    "struct S { int a; };\nS s;\ns.b = 1;": "uji.c:3: struct S tidak punya 'b'",
    "int a = 1;\n5 = a;": "uji.c:2: bagian kiri '='",
    "int x;\nint *p = &x;": "uji.c:2: alamat (&)",
    "/* belum\n": "uji.c:1: komentar /*",
    "#if A\n#endif": "uji.c:1: #if belum didukung",
    "int a = @;": "uji.c:1: tanda '@' tidak dikenal",
    "goto x;": "uji.c:1: goto",
    "void f() {}\nint a = f();": "uji.c:2: fungsi ini tidak menghasilkan nilai",
    "nilai(\"a\"": "uji.c:1: ",
    "int f(int &a) { return a; }": "uji.c:1: & hanya untuk struct",
    "else a = 1;": "uji.c:1: else tanpa if",
    "int a = " + "(" * 200 + "1" + ")" * 200 + ";": "uji.c:1: terlalu banyak lapisan",
    "int f() { return 1; }\nint f() { return 2; }": "uji.c:2: fungsi 'f' sudah ada",
}


def main():
    d = Path(tempfile.mkdtemp(prefix="uji-gaya-c-"))
    gagal = 0
    try:
        def jalan(p):
            r = subprocess.run([str(x) for x in p], env=env_emcc(), cwd=str(d), stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=300)
            if r.returncode:
                raise SystemExit("gagal: %s\n%s" % (p[-1], r.stdout.decode("utf-8", "replace")[-6000:]))
            return r.stdout.decode("utf-8", "replace").splitlines()

        def asli(b):
            n, isi = b
            (d / (n + ".c")).write_text(KEPALA + isi, encoding="utf-8")
            jalan([EMCC, "-O0", "-w", "-fsigned-char", "-sENVIRONMENT=node", d / (n + ".c"), "-o", d / (n + ".js")])
            return jalan([NODE, d / (n + ".js")])

        def penjalan():
            (d / "ui_lua.c").write_text(gabung(), encoding="utf-8")
            jalan([EMCC, "-O1", "-Wall", "-Wextra", "-DLV_CONF_INCLUDE_SIMPLE", "-I" + str(SIM / "conf9"), "-isystem", str(SIM / "lib" / "lvgl9"), "-I" + str(DIR), "-I" + str(AKAR / "aset"),
                   "-sUSE_SDL=2", "-sENVIRONMENT=node", "-sALLOW_MEMORY_GROWTH=1", "-sNODERAWFS=1", "-sSTACK_SIZE=256KB", "-sEXIT_RUNTIME=1",
                   DIR / "uji_gaya_c.c", d / "ui_lua.c", AKAR / "aset" / "ui_hubungan.c", AKAR / "aset" / "ui_widget.c", pustaka("9"), "-o", d / "uji.js"])
        with ThreadPoolExecutor(8) as k:
            p = k.submit(penjalan)
            benar = list(k.map(asli, SAMA.items()))
            p.result()
        semua = [(n, KEPALA + isi, h, True) for (n, isi), h in zip(SAMA.items(), benar)]
        semua += [(i, i, h, False) for i, h in HASIL.items()] + [(i, i, ["TULISAN " + h], False) for i, h in SALAH.items()]
        for i, x in enumerate(semua):
            (d / ("%d.uji" % i)).write_text(x[1], encoding="utf-8", newline="\n")
        keluar = "\n".join(jalan([NODE, d / "uji.js"] + [d / ("%d.uji" % i) for i in range(len(semua))]))
        potong = [b.strip("\n").split("\n") if b.strip("\n") else [] for b in re.split(r"^=== \d+$", keluar, flags=re.M)[1:]]
        for (n, _, h, persis), b in zip(semua, potong):
            ok = b == h if persis else len(b) == len(h) and all(x == y or (x.startswith(y) and y.startswith(("GALAT", "TULISAN"))) for x, y in zip(b, h))
            if not ok:
                gagal += 1
                print("GAGAL %s\n  seharusnya %s\n  hasil      %s" % (n[:300], h, b))
        assert len(potong) == len(semua)
        print("SEMUA LULUS (%d)" % len(semua) if not gagal else "%d GAGAL dari %d" % (gagal, len(semua)))
    finally:
        shutil.rmtree(d, ignore_errors=True)
    return 1 if gagal else 0


if __name__ == "__main__":
    sys.exit(main())
