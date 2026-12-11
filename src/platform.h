// Funciones que dependen del sistema operativo: ventanas de abrir/guardar,
// lectura y escritura de archivos (con nombres con tildes) y carpetas.
// Todas las rutas van en UTF-8.
#ifndef PLATFORM_H
#define PLATFORM_H

#include <stdbool.h>

typedef enum {
    FILE_KIND_IMAGE,    // png, jpg...
    FILE_KIND_DESIGN,   // .lienzo
    FILE_KIND_PNG,
    FILE_KIND_PDF,
    FILE_KIND_FONT,     // .ttf / .otf
    FILE_KIND_JPG
} FileKind;

// Devuelven NULL si el usuario cancela. La cadena es estática (copiarla si hace falta).
const char *plat_open_dialog(const char *title, FileKind kind);
const char *plat_save_dialog(const char *title, const char *defaultName, FileKind kind);

// Lee el archivo entero. Liberar con free(). Devuelve NULL si falla.
unsigned char *plat_read_file(const char *path, int *size);
bool plat_write_file(const char *path, const void *data, int size);
bool plat_delete_file(const char *path);
bool plat_file_exists(const char *path);

// Carpeta de datos del programa (se crea si no existe), p. ej. %APPDATA%/LienzoCasero
const char *plat_data_dir(void);
bool plat_make_dir(const char *path);

// Lista los archivos de una carpeta que terminan en "ext". Devuelve cuántos.
int plat_list_dir(const char *dir, const char *ext, char (*names)[260], int max);

// Leer el texto de una imagen PNG (OCR). En Windows usa el lector de texto que trae el sistema.
// Lee varias imágenes de una vez. Por cada una escribe "#n" y luego una línea por palabra:
// "renglón x y ancho alto<TAB>palabra" (en píxeles de esa imagen).
// Devuelve false si no se ha podido (por ejemplo, Windows sin el idioma instalado).
bool plat_ocr(const char *const *paths, int count, char *out, int max);

// Baja un archivo de internet (https) a "path". false si no hay internet o falla.
bool plat_download(const char *url, const char *path);
// Abre un archivo con su programa (un instalador .exe se ejecuta)
bool plat_run_file(const char *path);
bool plat_run_file_args(const char *path, const char *args);   // con parámetros (p. ej. "/S")

// Elegir una carpeta. NULL si se cancela. Cadena estática.
const char *plat_pick_folder(const char *title);
// Lista las subcarpetas de una carpeta (sin "." ni ".."). Devuelve cuántas.
int plat_list_subdirs(const char *dir, char (*names)[260], int max);
// Hace fn(arg) en segundo plano. false si no se ha podido.
bool plat_start_thread(void (*fn)(void *), void *arg);
void plat_sleep_ms(int ms);
// Cerrojo para que dos hilos no usen lo mismo a la vez
void *plat_mutex_new(void);
void plat_mutex_lock(void *m);
void plat_mutex_unlock(void *m);

void plat_message(const char *title, const char *msg);
// 1 = sí, 0 = no, -1 = cancelar
int plat_ask_yes_no_cancel(const char *title, const char *msg);

#endif
