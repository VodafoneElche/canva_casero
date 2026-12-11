#include "zipread.h"
#include "raylib.h"   // DecompressData (deflate)

#include <stdlib.h>
#include <string.h>

static unsigned rd16(const unsigned char *p) { return p[0] | (p[1] << 8); }
static unsigned rd32(const unsigned char *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((unsigned)p[3] << 24); }

int zip_list(const unsigned char *zip, int size, ZipEntry *out, int max)
{
    if (!zip || size < 22) return -1;
    // El final del zip ("PK\5\6") está en los últimos 64 KB
    int eocd = -1;
    int stop = size - 22 - 65535;
    if (stop < 0) stop = 0;
    for (int i = size - 22; i >= stop; i--) {
        if (zip[i] == 'P' && zip[i + 1] == 'K' && zip[i + 2] == 5 && zip[i + 3] == 6) { eocd = i; break; }
    }
    if (eocd < 0) return -1;
    unsigned count = rd16(zip + eocd + 10);
    unsigned cdOff = rd32(zip + eocd + 16);
    if (cdOff >= (unsigned)size) return -1;
    int n = 0;
    unsigned p = cdOff;
    for (unsigned k = 0; k < count && n < max; k++) {
        if (p + 46 > (unsigned)size || rd32(zip + p) != 0x02014b50) break;
        unsigned method = rd16(zip + p + 10);
        unsigned csize = rd32(zip + p + 20), usize = rd32(zip + p + 24);
        unsigned nameLen = rd16(zip + p + 28), extraLen = rd16(zip + p + 30), commLen = rd16(zip + p + 32);
        unsigned local = rd32(zip + p + 42);
        if (p + 46 + nameLen > (unsigned)size) break;
        const char *name = (const char *)zip + p + 46;
        bool isDir = nameLen > 0 && name[nameLen - 1] == '/';
        if (!isDir && nameLen < sizeof(out[n].name)) {
            ZipEntry *e = &out[n++];
            memcpy(e->name, name, nameLen);
            e->name[nameLen] = 0;
            for (char *c = e->name; *c; c++) if (*c == '\\') *c = '/';
            e->method = method;
            e->csize = csize;
            e->usize = usize;
            e->localOffset = local;
        }
        p += 46 + nameLen + extraLen + commLen;
    }
    return n;
}

unsigned char *zip_extract(const unsigned char *zip, int size, const ZipEntry *e, int *outSize)
{
    unsigned p = e->localOffset;
    if (p + 30 > (unsigned)size || rd32(zip + p) != 0x04034b50) return NULL;
    unsigned start = p + 30 + rd16(zip + p + 26) + rd16(zip + p + 28);
    if (start > (unsigned)size || e->csize > (unsigned)size - start) return NULL;
    const unsigned char *src = zip + start;
    if (e->method == 0) {
        unsigned char *d = (unsigned char *)malloc(e->csize + 1);
        if (!d) return NULL;
        memcpy(d, src, e->csize);
        d[e->csize] = 0;
        *outSize = (int)e->csize;
        return d;
    }
    if (e->method != 8) return NULL;
    int n = 0;
    unsigned char *raw = DecompressData(src, (int)e->csize, &n);
    if (!raw) return NULL;
    if (n <= 0 || (e->usize && (unsigned)n != e->usize)) { MemFree(raw); return NULL; }
    // Copia con un 0 al final (los SVG se leen como texto)
    unsigned char *d = (unsigned char *)malloc(n + 1);
    if (d) { memcpy(d, raw, n); d[n] = 0; *outSize = n; }
    MemFree(raw);
    return d;
}
