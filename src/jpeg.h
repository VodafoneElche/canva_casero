// Guardar una imagen en JPG con la calidad que elijas (pesa mucho menos que PNG)
#ifndef JPEG_H
#define JPEG_H

#include "raylib.h"

// Devuelve los bytes del JPG (liberar con free) o NULL. quality: 1..100
unsigned char *jpeg_encode(Image img, int quality, int *size);

#endif
