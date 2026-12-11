// Leer archivos .zip (los dibujos de Vecteezy y otras webs vienen así).
// Solo lo justo: ver qué hay dentro y sacar un archivo (guardado o comprimido con "deflate").
#ifndef ZIPREAD_H
#define ZIPREAD_H

#include <stdbool.h>

typedef struct {
    char name[260];          // ruta dentro del zip, en UTF-8, con "/"
    unsigned method;         // 0 = sin comprimir, 8 = deflate
    unsigned csize, usize;   // tamaño comprimido y real
    unsigned localOffset;
} ZipEntry;

// Rellena "out" con los archivos del zip (no las carpetas). Devuelve cuántos, o -1 si no es un zip.
int zip_list(const unsigned char *zip, int size, ZipEntry *out, int max);
// Saca un archivo. Liberar con free(). NULL si falla.
unsigned char *zip_extract(const unsigned char *zip, int size, const ZipEntry *e, int *outSize);

#endif
