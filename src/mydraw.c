#include "mydraw.h"
#include "platform.h"
#include "zipread.h"
#include "svg.h"
#include "eps.h"
#include "pdf.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define SEP "\\"
#else
#define SEP "/"
#endif

#define MYD_MAX_ITEMS 4000
#define THUMB_SIDE 160

// ------------------------------------------------------------------ Nombres

static bool ends_with_ci(const char *s, const char *end)
{
    size_t a = strlen(s), b = strlen(end);
    if (b > a) return false;
    for (size_t i = 0; i < b; i++)
        if (tolower((unsigned char)s[a - b + i]) != tolower((unsigned char)end[i])) return false;
    return true;
}

typedef enum { F_NONE, F_SVG, F_EPS, F_AI, F_ZIP, F_JPG, F_PNG } FileType;

static FileType file_type(const char *name)
{
    if (ends_with_ci(name, ".svg")) return F_SVG;
    if (ends_with_ci(name, ".eps") || ends_with_ci(name, ".epsf")) return F_EPS;
    if (ends_with_ci(name, ".ai")) return F_AI;
    if (ends_with_ci(name, ".zip")) return F_ZIP;
    if (ends_with_ci(name, ".jpg") || ends_with_ci(name, ".jpeg")) return F_JPG;
    if (ends_with_ci(name, ".png")) return F_PNG;
    return F_NONE;
}

// "Christmas_Background.ai.zip" -> "Christmas Background"
static void nice_title(const char *file, char *out, int max)
{
    char tmp[260];
    snprintf(tmp, sizeof(tmp), "%s", file);
    for (int k = 0; k < 2; k++) {
        char *dot = strrchr(tmp, '.');
        if (dot && file_type(dot) != F_NONE) *dot = 0;
    }
    int n = 0;
    for (const char *p = tmp; *p && n < max - 1; p++) out[n++] = (*p == '_' || *p == '-') ? ' ' : *p;
    out[n] = 0;
}

// Los temas de vector4free y vecteezy vienen en inglés: los decimos en español
static const char *CAT_ES[][2] = {
    { "3d", "3D" }, { "abstract", "Abstractos" }, { "animals", "Animales" }, { "background", "Fondos" },
    { "banner", "Pancartas" }, { "brushes", "Pinceles" }, { "buildings", "Edificios" }, { "business", "Negocios" },
    { "cars", "Coches" }, { "cartoons", "Dibujos animados" }, { "celebration", "Celebraciones" },
    { "character", "Personajes" }, { "christmas", "Navidad" }, { "clip-art", "Clip art" },
    { "computers", "Ordenadores" }, { "design", "Diseño" }, { "elements", "Elementos" },
    { "exclusive", "Exclusivos" }, { "fantasy", "Fantasía" }, { "fashion", "Moda" }, { "flags", "Banderas" },
    { "food", "Comida" }, { "fun", "Diversión" }, { "girls", "Chicas" }, { "grunge", "Grunge" },
    { "holidays", "Vacaciones" }, { "horror", "Terror" }, { "icon", "Iconos" }, { "icons", "Iconos" },
    { "invitation", "Invitaciones" }, { "lifestyle", "Estilo de vida" }, { "logos", "Logos" },
    { "love", "Amor" }, { "military", "Militar" }, { "nature", "Naturaleza" }, { "office", "Oficina" },
    { "shopping", "Compras" }, { "signs", "Señales" }, { "silhouettes", "Siluetas" },
    { "technology", "Tecnología" }, { "transport", "Transporte" }, { "travel", "Viajes" },
    { "wallpaper", "Fondos de pantalla" }, { "people", "Personas" }, { "sport", "Deporte" },
    { "sports", "Deportes" }, { "music", "Música" }, { "halloween", "Halloween" }, { "easter", "Pascua" },
    { "birthday", "Cumpleaños" }, { "wedding", "Bodas" }, { "school", "Colegio" }, { "frames", "Marcos" },
    { "patterns", "Fondos de repetición" }, { "flowers", "Flores" }, { "kids", "Niños" },
};

static void cat_title(const char *folder, char *out, int max)
{
    for (size_t i = 0; i < sizeof(CAT_ES) / sizeof(CAT_ES[0]); i++) {
        const char *a = CAT_ES[i][0], *b = folder;
        while (*a && tolower((unsigned char)*a) == tolower((unsigned char)*b)) { a++; b++; }
        if (!*a && !*b) { snprintf(out, max, "%s", CAT_ES[i][1]); return; }
    }
    nice_title(folder, out, max);
    if (out[0] >= 'a' && out[0] <= 'z') out[0] = (char)(out[0] - 32);
}

// ------------------------------------------------------------------ Leer la carpeta

static int cmp_name(const void *a, const void *b)
{
    const char *x = (const char *)a, *y = (const char *)b;
    for (; *x && *y; x++, y++) {
        int d = tolower((unsigned char)*x) - tolower((unsigned char)*y);
        if (d) return d;
    }
    return (unsigned char)*x - (unsigned char)*y;
}

static void add_files(MyLibrary *lib, const char *dir, int depth)
{
    static char names[2000][260];
    int n = plat_list_dir(dir, "", names, 2000);
    qsort(names, n, 260, cmp_name);
    for (int i = 0; i < n && lib->count < MYD_MAX_ITEMS; i++) {
        FileType t = file_type(names[i]);
        if (t != F_SVG && t != F_EPS && t != F_AI && t != F_ZIP) continue;
        if (names[i][0] == '.') continue;   // "._algo" de los Mac
        MyDrawing *it = &lib->items[lib->count++];
        memset(it, 0, sizeof(*it));
        snprintf(it->path, sizeof(it->path), "%s" SEP "%s", dir, names[i]);
        nice_title(names[i], it->title, sizeof(it->title));
        snprintf(it->kind, sizeof(it->kind), "%s", t == F_SVG ? "SVG" : t == F_EPS ? "EPS" : t == F_AI ? "AI" : "ZIP");
        // "algo.ai.zip" -> AI
        if (t == F_ZIP) {
            if (ends_with_ci(names[i], ".ai.zip")) strcpy(it->kind, "AI");
            else if (ends_with_ci(names[i], ".eps.zip")) strcpy(it->kind, "EPS");
        }
    }
    if (depth >= 3) return;
    // Lo que haya en subcarpetas va al mismo tema
    static char subs[4][200][260];
    int m = plat_list_subdirs(dir, subs[depth], 200);
    qsort(subs[depth], m, 260, cmp_name);
    for (int i = 0; i < m; i++) {
        if (strcmp(subs[depth][i], "__MACOSX") == 0) continue;
        char sub[1200];
        snprintf(sub, sizeof(sub), "%s" SEP "%s", dir, subs[depth][i]);
        add_files(lib, sub, depth + 1);
    }
}

MyLibrary *mydraw_scan(const char *root)
{
    if (!root || !root[0] || !plat_file_exists(root)) return NULL;
    MyLibrary *lib = (MyLibrary *)calloc(1, sizeof(MyLibrary));
    lib->items = (MyDrawing *)calloc(MYD_MAX_ITEMS, sizeof(MyDrawing));
    snprintf(lib->root, sizeof(lib->root), "%s", root);

    // Primero los sueltos, luego una sección por subcarpeta
    static char cats[MYD_MAX_CATS][260];
    int nc = plat_list_subdirs(root, cats, MYD_MAX_CATS - 1);
    qsort(cats, nc, 260, cmp_name);
    for (int c = -1; c < nc; c++) {
        int start = lib->count;
        if (c < 0) {
            // Archivos sueltos en la carpeta principal (sin entrar en subcarpetas)
            static char names[2000][260];
            int n = plat_list_dir(root, "", names, 2000);
            qsort(names, n, 260, cmp_name);
            for (int i = 0; i < n && lib->count < MYD_MAX_ITEMS; i++) {
                FileType t = file_type(names[i]);
                if ((t != F_SVG && t != F_EPS && t != F_AI && t != F_ZIP) || names[i][0] == '.') continue;
                MyDrawing *it = &lib->items[lib->count++];
                memset(it, 0, sizeof(*it));
                snprintf(it->path, sizeof(it->path), "%s" SEP "%s", root, names[i]);
                nice_title(names[i], it->title, sizeof(it->title));
                snprintf(it->kind, sizeof(it->kind), "%s", t == F_SVG ? "SVG" : t == F_EPS ? "EPS" : t == F_AI ? "AI" : "ZIP");
            }
        } else {
            if (strcmp(cats[c], "__MACOSX") == 0 || cats[c][0] == '.') continue;
            char dir[1200];
            snprintf(dir, sizeof(dir), "%s" SEP "%s", root, cats[c]);
            add_files(lib, dir, 0);
        }
        if (lib->count == start) continue;
        int k = lib->catCount++;
        if (c < 0) snprintf(lib->catTitle[k], sizeof(lib->catTitle[k]), "Sin tema");
        else cat_title(cats[c], lib->catTitle[k], sizeof(lib->catTitle[k]));
        lib->catStart[k] = start;
    }
    lib->catStart[lib->catCount] = lib->count;
    if (lib->count == 0) { free(lib->items); free(lib); return NULL; }
    return lib;
}

// ------------------------------------------------------------------ Dentro de un .zip

static bool junk_entry(const char *name)
{
    if (strncmp(name, "__MACOSX/", 9) == 0) return true;
    const char *base = strrchr(name, '/');
    base = base ? base + 1 : name;
    return base[0] == '.';
}

// El mejor archivo del zip de cada clase: el dibujo (SVG > EPS > AI) y la vista previa (JPG/PNG)
static int zip_pick(const ZipEntry *e, int n, bool preview)
{
    int best = -1, bestRank = 99;
    for (int i = 0; i < n; i++) {
        if (junk_entry(e[i].name)) continue;
        FileType t = file_type(e[i].name);
        int rank = 99;
        if (preview) { if (t == F_JPG) rank = 0; else if (t == F_PNG) rank = 1; }
        else { if (t == F_SVG) rank = 0; else if (t == F_EPS) rank = 1; else if (t == F_AI) rank = 2; }
        // Entre dos del mismo tipo, el más grande (suele ser el dibujo completo)
        if (rank < bestRank || (rank == bestRank && rank < 99 && e[i].usize > e[best].usize)) { best = i; bestRank = rank; }
    }
    return bestRank < 99 ? best : -1;
}

// ------------------------------------------------------------------ Miniaturas

static Image fit_image(Image img, int side)
{
    if (!img.data) return img;
    if (img.format != PIXELFORMAT_UNCOMPRESSED_R8G8B8A8) ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    float s = (float)side / fmaxf((float)img.width, (float)img.height);
    if (s < 1) ImageResize(&img, (int)fmaxf(1, img.width * s), (int)fmaxf(1, img.height * s));
    return img;
}

static Image thumb_pdf(const unsigned char *data, int size, int side)
{
    Image out = { 0 };
    PdfResult r = { 0 };
    if (!pdf_import(data, size, 0, 0.5f, &r)) return out;
    int w = (int)fmaxf(1, r.pageW), h = (int)fmaxf(1, r.pageH);
    out = GenImageColor(w, h, BLANK);
    int drawn = 0;
    for (int i = 0; i < r.count; i++) {
        PdfItem *p = &r.items[i];
        if (p->kind == PDF_TEXT || !p->img.data) continue;
        Image im = ImageCopy(p->img);
        if (im.format != PIXELFORMAT_UNCOMPRESSED_R8G8B8A8) ImageFormat(&im, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
        if (fabsf(p->rotation) > 0.5f) ImageRotate(&im, (int)lroundf(p->rotation));
        Color tint = p->tint ? p->color : WHITE;
        tint.a = (unsigned char)(tint.a * fminf(1, fmaxf(0, p->opacity > 0 ? p->opacity : 1)));
        float cx = p->x + p->w / 2, cy = p->y + p->h / 2;
        float dw = p->w, dh = p->h;
        if (fabsf(p->rotation) > 0.5f) { dw = (float)im.width * p->w / fmaxf(1, (float)p->img.width); dh = (float)im.height * p->h / fmaxf(1, (float)p->img.height); }
        ImageDraw(&out, im, (Rectangle){ 0, 0, (float)im.width, (float)im.height },
                  (Rectangle){ cx - dw / 2, cy - dh / 2, dw, dh }, tint);
        UnloadImage(im);
        drawn++;
    }
    pdf_free(&r);
    if (!drawn) { UnloadImage(out); return (Image){ 0 }; }
    return fit_image(out, side);
}

static Image thumb_vector(const unsigned char *data, int size, FileType t, int side)
{
    Image img = { 0 };
    if (t == F_SVG) return svg_to_image(data, size, side);
    if (t == F_JPG || t == F_PNG) return fit_image(LoadImageFromMemory(t == F_JPG ? ".jpg" : ".png", data, size), side);
    if (t == F_AI) {
        for (int i = 0; i + 4 <= size && i < 1024; i++)
            if (memcmp(data + i, "%PDF", 4) == 0) return thumb_pdf(data, size, side);
    }
    if (t == F_EPS || t == F_AI) {
        int skipped = 0;
        char *svg = eps_to_svg(data, size, &skipped);
        if (svg) { img = svg_to_image((const unsigned char *)svg, (int)strlen(svg), side); free(svg); }
    }
    return img;
}

Image mydraw_make_thumb(const char *path, int side)
{
    Image img = { 0 };
    int size = 0;
    unsigned char *data = plat_read_file(path, &size);
    if (!data) return img;
    FileType t = file_type(path);
    if (t == F_ZIP) {
        static ZipEntry entries[512];   // solo lo usa el hilo de las miniaturas o las pruebas
        int n = zip_list(data, size, entries, 512);
        int v = n > 0 ? zip_pick(entries, n, false) : -1;
        int pv = n > 0 ? zip_pick(entries, n, true) : -1;
        // Si hay SVG se usa (es lo que se va a ver al añadirlo); si no, la vista previa del zip
        int order[3] = { -1, -1, -1 };
        if (v >= 0 && file_type(entries[v].name) == F_SVG) { order[0] = v; order[1] = pv; }
        else { order[0] = pv; order[1] = v; }
        for (int k = 0; k < 2 && !img.data; k++) {
            if (order[k] < 0) continue;
            int es = 0;
            unsigned char *e = zip_extract(data, size, &entries[order[k]], &es);
            if (!e) continue;
            img = thumb_vector(e, es, file_type(entries[order[k]].name), side);
            free(e);
        }
    } else {
        img = thumb_vector(data, size, t, side);
    }
    free(data);
    if (img.data && img.format != PIXELFORMAT_UNCOMPRESSED_R8G8B8A8) ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    return img;
}

static unsigned long long hash_path(const char *s)
{
    unsigned long long h = 1469598103934665603ULL;
    for (; *s; s++) { h ^= (unsigned char)*s; h *= 1099511628211ULL; }
    return h;
}

static void cache_path(const char *path, char *out, int max)
{
    snprintf(out, max, "%s" SEP "miniaturas" SEP "%016llx.png", plat_data_dir(), hash_path(path));
}

static Image cached_thumb(const char *path)
{
    char cp[1200];
    cache_path(path, cp, sizeof(cp));
    int size = 0;
    unsigned char *d = plat_read_file(cp, &size);
    if (!d) return (Image){ 0 };
    Image img = LoadImageFromMemory(".png", d, size);
    free(d);
    return img;
}

static void save_cached_thumb(const char *path, Image img)
{
    char dir[1100], cp[1200];
    snprintf(dir, sizeof(dir), "%s" SEP "miniaturas", plat_data_dir());
    plat_make_dir(dir);
    cache_path(path, cp, sizeof(cp));
    int n = 0;
    unsigned char *png = ExportImageToMemory(img, ".png", &n);
    if (png) { plat_write_file(cp, png, n); MemFree(png); }
}

// ------------------------------------------------------------------ Hilo de las miniaturas

static MyLibrary *volatile g_lib;
static bool g_worker;

static void worker(void *arg)
{
    (void)arg;
    for (;;) {
        MyLibrary *lib = g_lib;
        MyDrawing *job = NULL;
        if (lib) {
            // Primero las que se ven en pantalla; luego, el resto poco a poco
            for (int i = 0; i < lib->count && !job; i++) if (lib->items[i].state == MYD_WANTED) job = &lib->items[i];
            for (int i = 0; i < lib->count && !job; i++) if (lib->items[i].state == MYD_NONE) job = &lib->items[i];
        }
        if (!job) { plat_sleep_ms(60); continue; }
        job->state = MYD_WORKING;
        Image img = cached_thumb(job->path);
        if (!img.data) {
            img = mydraw_make_thumb(job->path, THUMB_SIDE);
            if (img.data) save_cached_thumb(job->path, img);
        }
        job->img = img;
        job->state = img.data ? MYD_READY : MYD_FAILED;
    }
}

void mydraw_set_library(MyLibrary *lib)
{
    // La biblioteca anterior no se libera: el hilo podría estar usándola (es poca memoria)
    g_lib = lib;
    if (lib && !g_worker) pdf_prepare_threads();
    if (lib && !g_worker) g_worker = plat_start_thread(worker, NULL);
}

// ------------------------------------------------------------------ Abrir un dibujo

bool mydraw_prepare(const MyDrawing *it, char *out, int max)
{
    FileType t = file_type(it->path);
    if (t != F_ZIP) { snprintf(out, max, "%s", it->path); return true; }
    int size = 0;
    unsigned char *data = plat_read_file(it->path, &size);
    if (!data) return false;
    ZipEntry *entries = (ZipEntry *)malloc(sizeof(ZipEntry) * 512);
    int n = zip_list(data, size, entries, 512);
    int v = n > 0 ? zip_pick(entries, n, false) : -1;
    bool ok = false;
    if (v >= 0) {
        int es = 0;
        unsigned char *e = zip_extract(data, size, &entries[v], &es);
        if (e) {
            char dir[1100];
            snprintf(dir, sizeof(dir), "%s" SEP "mis-dibujos", plat_data_dir());
            plat_make_dir(dir);
            const char *base = strrchr(entries[v].name, '/');
            base = base ? base + 1 : entries[v].name;
            snprintf(out, max, "%s" SEP "%08llx-%s", dir, hash_path(it->path) & 0xffffffffULL, base);
            ok = plat_write_file(out, e, es);
            free(e);
        }
    }
    free(entries);
    free(data);
    return ok;
}
