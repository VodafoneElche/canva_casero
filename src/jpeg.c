#include "jpeg.h"

#include <stdlib.h>
#include <string.h>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_STATIC
#include "external/stb_image_write.h"

typedef struct { unsigned char *buf; int len, cap; } Buf;

static void put(void *ctx, void *data, int size)
{
    Buf *b = (Buf *)ctx;
    if (b->len + size > b->cap) {
        int nc = (b->cap ? b->cap * 2 : 65536);
        while (nc < b->len + size) nc *= 2;
        unsigned char *n = (unsigned char *)realloc(b->buf, nc);
        if (!n) return;
        b->buf = n;
        b->cap = nc;
    }
    memcpy(b->buf + b->len, data, size);
    b->len += size;
}

unsigned char *jpeg_encode(Image img, int quality, int *size)
{
    Image c = ImageCopy(img);
    // El JPG no tiene transparencia: lo transparente queda blanco
    ImageFormat(&c, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    Image bg = GenImageColor(c.width, c.height, WHITE);
    ImageDraw(&bg, c, (Rectangle){ 0, 0, (float)c.width, (float)c.height }, (Rectangle){ 0, 0, (float)c.width, (float)c.height }, WHITE);
    UnloadImage(c);
    ImageFormat(&bg, PIXELFORMAT_UNCOMPRESSED_R8G8B8);
    Buf b = { 0 };
    int ok = stbi_write_jpg_to_func(put, &b, bg.width, bg.height, 3, bg.data, quality < 1 ? 1 : quality > 100 ? 100 : quality);
    UnloadImage(bg);
    if (!ok || !b.buf) { free(b.buf); return NULL; }
    *size = b.len;
    return b.buf;
}
