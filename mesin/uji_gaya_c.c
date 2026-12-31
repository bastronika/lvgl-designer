/* Penjalan untuk uji_gaya_c.py: setiap berkas dijalankan sendiri, catatannya ke stdout. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "logika.h"
void logika_lapor(bool galat, const char * t) { printf("%s%s\n", galat ? "GALAT " : "", t); }

/* Tulisan yang sedang diketik hampir selalu rusak: tidak boleh macet, dan pesan
 * milik Lua ("near", "expected") berarti terjemahannya sendiri yang keliru. */
static int rusak(const char * isi)
{
    static char b[200000];
    int n = (int)strlen(isi), salah = 0;
    for(int k = 0; k < n * 3 && salah < 5; k++) {
        int i = k % n, d = k < n ? n : k < n * 2 ? 1 : 1 + (k * 7919) % 12;
        if(i + d > n) d = n - i;
        memcpy(b, isi, i);
        strcpy(b + i, isi + i + d);
        const char * g = logika_periksa("r.c", b);
        if(g && (strstr(g, " near ") || strstr(g, "expected") || strstr(g, "visible") || strncmp(g, "r.c:", 4))) { salah++; printf("RUSAK %s | %.60s\n", g, b + (i > 30 ? i - 30 : 0)); }
    }
    return salah;
}
int main(int argc, char ** argv)
{
    lv_init();
    for(int i = 1; i < argc; i++) {
        FILE * f = fopen(argv[i], "rb");
        static char isi[200000];
        size_t n = fread(isi, 1, sizeof(isi) - 1, f);
        isi[n] = 0;
        fclose(f);
        printf("=== %d\n", i - 1);
        const char * g = logika_periksa("uji.c", isi);
        if(g) { printf("TULISAN %s\n", g); continue; }
        if(strstr(isi, "#include")) rusak(isi);
        logika_lepas();
        logika_berkas("uji.c", isi);
        logika_mulai();
        for(int k = 0; k < 300 && logika_jalan(); k++) { lv_tick_inc(10); lv_timer_handler(); }
    }
    return 0;
}
