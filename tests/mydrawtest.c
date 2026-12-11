// Prueba de "Mis dibujos": lee una carpeta, hace todas las miniaturas y las junta en una hoja.
// Uso: mydrawtest carpeta salida.png
#include "../src/mydraw.h"
#include <stdio.h>
#include <time.h>

int main(int argc, char **argv)
{
    if (argc < 3) { printf("Uso: mydrawtest carpeta salida.png\n"); return 1; }
    SetTraceLogLevel(LOG_WARNING);
    MyLibrary *lib = mydraw_scan(argv[1]);
    if (!lib) { printf("Sin dibujos\n"); return 1; }
    printf("%d dibujos, %d temas\n", lib->count, lib->catCount);
    int cols = 8, cell = 170;
    Image sheet = GenImageColor(cols * cell, ((lib->count + cols - 1) / cols) * cell, RAYWHITE);
    int ok = 0;
    for (int i = 0; i < lib->count; i++) {
        clock_t t0 = clock();
        Image img = mydraw_make_thumb(lib->items[i].path, 160);
        double ms = (double)(clock() - t0) * 1000.0 / CLOCKS_PER_SEC;
        char prep[1400];
        bool p = mydraw_prepare(&lib->items[i], prep, sizeof(prep));
        printf("%-4s %-45.45s %6.0f ms %s -> %s\n", lib->items[i].kind, lib->items[i].title, ms, img.data ? "OK" : "FALLA", p ? GetFileName(prep) : "SIN ARCHIVO");
        if (img.data) {
            ok++;
            int x = (i % cols) * cell + (cell - img.width) / 2, y = (i / cols) * cell + (cell - img.height) / 2;
            ImageDraw(&sheet, img, (Rectangle){ 0, 0, img.width, img.height }, (Rectangle){ x, y, img.width, img.height }, WHITE);
            UnloadImage(img);
        }
    }
    for (int c = 0; c < lib->catCount; c++) printf("Tema %s: %d\n", lib->catTitle[c], lib->catStart[c + 1] - lib->catStart[c]);
    ExportImage(sheet, argv[2]);
    printf("%d/%d con miniatura\n", ok, lib->count);
    return 0;
}
