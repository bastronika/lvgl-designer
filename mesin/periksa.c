/* Pemeriksa tulisan logika untuk editor designer, dibangun sendiri sebagai WebAssembly
 * kecil supaya kesalahan terlihat sambil mengetik. */
#include <emscripten.h>
#include <stdint.h>
#include "logika.h"
EMSCRIPTEN_KEEPALIVE const char * periksa(const char * nama, const char * isi) { return logika_periksa(nama, isi); }
