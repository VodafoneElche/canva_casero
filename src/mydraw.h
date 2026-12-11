// "Mis dibujos": una carpeta del ordenador con dibujos propios (SVG, EPS, AI o .zip con ellos)
// que se ven en el panel Dibujos. No se copian al programa ni se suben a ningún sitio:
// se leen de esa carpeta. Cada subcarpeta es un tema.
#ifndef MYDRAW_H
#define MYDRAW_H

#include "raylib.h"
#include <stdbool.h>

enum { MYD_NONE, MYD_WANTED, MYD_WORKING, MYD_READY, MYD_SHOWN, MYD_FAILED };

typedef struct {
    char path[1024];         // archivo en la carpeta
    char title[160];         // nombre para la ayuda al pasar el ratón
    char kind[8];            // "SVG", "EPS", "AI" (lo que se ve si no hay miniatura)
    volatile int state;      // miniatura: MYD_...
    Image img;               // miniatura hecha en segundo plano (MYD_READY)
    Texture2D tex;           // miniatura ya en la tarjeta gráfica (MYD_SHOWN)
} MyDrawing;

#define MYD_MAX_CATS 200

typedef struct {
    char root[1024];
    MyDrawing *items;
    int count;
    int catCount;
    char catTitle[MYD_MAX_CATS][128];
    int catStart[MYD_MAX_CATS + 1];
} MyLibrary;

// Lee la carpeta (sin abrir los archivos: es rápido). NULL si no existe o no hay dibujos.
MyLibrary *mydraw_scan(const char *root);
// Las miniaturas se hacen en segundo plano para esta biblioteca (NULL = ninguna)
void mydraw_set_library(MyLibrary *lib);
// Deja listo el dibujo para abrirlo: si está dentro de un .zip lo saca a la carpeta del programa.
// Escribe en "out" la ruta de un .svg, .eps o .ai.
bool mydraw_prepare(const MyDrawing *it, char *out, int max);
// La miniatura de un archivo (para las pruebas). Imagen vacía si no se puede.
Image mydraw_make_thumb(const char *path, int side);

#endif
