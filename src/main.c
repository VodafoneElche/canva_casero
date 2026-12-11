// Lienzo Casero: un programa de diseño sencillo para usar en casa.
#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"

#include "doc.h"
#include "platform.h"
#include "jpeg.h"
#include "render.h"
#include "ornament.h"
#include "magic.h"
#include "pdf.h"
#include "eps.h"
#include "update.h"
#include "svg.h"
#include "mydraw.h"
#include "templates.h"
#include "ui.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TB_BANNER_TEXT 120   // cuadro de texto del letrero en la barra de arriba

// raylib trae GLFW dentro; lo usamos para poder cancelar el cierre de la ventana
extern void glfwSetWindowShouldClose(void *window, int value);

#define APP_NAME "Lienzo Casero"
#define TOPBAR_H 44
#define TOOLBAR_H 44
#define RAIL_W 50
#define PANEL_W 310
#define BOTTOM_H 40

typedef enum { PANEL_DESIGN, PANEL_TEMPLATES, PANEL_ELEMENTS, PANEL_CLIPART, PANEL_TEXT, PANEL_IMAGES, PANEL_LAYERS, PANEL_COUNT } PanelId;
typedef enum { POP_NONE, POP_FILE, POP_EXPORT, POP_COLOR, POP_FONT, POP_EFFECT, POP_ADJUST, POP_STYLES, POP_WEIGHT } PopupId;
typedef enum { MODAL_NONE, MODAL_NEW, MODAL_SAVE_TEMPLATE, MODAL_SVG } ModalId;
typedef enum { DRAG_NONE, DRAG_MOVE, DRAG_RESIZE, DRAG_ROTATE, DRAG_PAN } DragMode;
enum { IT_NONE, IT_CROP, IT_CIRCLE, IT_ERASE };
typedef enum { COLOR_FILL, COLOR_STROKE, COLOR_BG, COLOR_EFFECT, COLOR_PEN, COLOR_BTEXT } ColorTarget;

typedef struct { const char *name; int w, h; } SizePreset;
static const SizePreset PRESETS[] = {
    { "Publicación cuadrada (Instagram)", 1080, 1080 },
    { "Historia (Instagram / WhatsApp)", 1080, 1920 },
    { "Folio A4 vertical", 1240, 1754 },
    { "Folio A4 horizontal", 1754, 1240 },
    { "Tarjeta o invitación", 1500, 1050 },
    { "Presentación 16:9", 1920, 1080 },
    { "Póster", 1800, 2400 },
    { "Portada de Facebook", 1640, 624 },
    { "Marcapáginas", 600, 1800 },
};
#define PRESET_COUNT ((int)(sizeof(PRESETS) / sizeof(PRESETS[0])))

static const Color PALETTE[] = {
    { 0, 0, 0, 255 },       { 64, 66, 80, 255 },    { 128, 132, 148, 255 }, { 200, 204, 214, 255 }, { 240, 241, 245, 255 }, { 255, 255, 255, 255 },
    { 220, 50, 60, 255 },   { 240, 70, 110, 255 },  { 255, 140, 170, 255 }, { 255, 120, 40, 255 },  { 255, 196, 40, 255 },  { 255, 236, 140, 255 },
    { 30, 150, 80, 255 },   { 110, 200, 90, 255 },  { 31, 181, 166, 255 },  { 150, 225, 215, 255 }, { 40, 110, 220, 255 },  { 120, 180, 255, 255 },
    { 30, 32, 58, 255 },    { 80, 55, 200, 255 },   { 125, 92, 255, 255 },  { 190, 160, 255, 255 }, { 120, 80, 50, 255 },   { 232, 196, 120, 255 },
};
#define PALETTE_COUNT ((int)(sizeof(PALETTE) / sizeof(PALETTE[0])))

static struct {
    Document doc;
    int sel;
    char path[2048];
    bool dirty;
    Camera2D cam;
    Rectangle lastCanvas;

    PanelId panel;
    bool panelOpen;
    float panelScroll;
    float panelContentH;

    PopupId popup;
    Rectangle popupAnchor;
    Rectangle popupRect;
    bool closingPopup;
    ModalId modal;

    ColorTarget colorTarget;
    bool colorPushed;
    float hue, sat, val;
    int colorDrag; // 0 nada, 1 cuadro, 2 tono
    float fontScroll;

    DragMode drag;
    int handle;
    Vector2 dragStartWorld;
    Vector2 dragStartMouse;
    Element dragOrig;
    bool dragPushed;
    Vector2 panStartTarget;

    bool editing;
    bool editPushed;
    int caret;

    Element clipboard;
    bool hasClipboard;

    char toast[300];
    double toastUntil;

    bool snapX, snapY;
    float snapXv, snapYv;

    char templateName[128];
    bool wand;              // lápiz mágico activo
    bool fixText;           // corregir un texto de una imagen
    bool penMode;           // dibujando a mano alzada
    bool ocrMode;           // textos de la imagen ya leídos y marcados para tocarlos
    int ocrElem, ocrAsset;  // imagen a la que pertenecen
    int ocrPending;         // frames que faltan para leer (así antes se ve el aviso)
    bool replaceOnType;     // al escribir se cambia todo el texto (recién sacado de la imagen)
    float wandTol;
    bool boxDrag;           // dibujando un recuadro con el lápiz
    Vector2 boxStart, boxEnd;
    char svgPath[2048];     // SVG esperando a que elijas "entero" o "por partes"
    Vector2 svgAt;
    char customW[16], customH[16];

    int imgTool;            // editando la imagen: recortar, recorte redondo o borrador
    Vector2 cropA, cropB;   // recuadro del recorte (medidas del lienzo, desde el centro de la imagen, sin girar)
    Vector2 cropA0, cropB0, cropGrab;
    int cropDrag;           // 0 nada, 1 recuadro nuevo, 2 mover, 10+ asa
    bool cropFree;          // recorte redondo: óvalo en vez de círculo

    bool updateLaunched;    // el instalador de la versión nueva ya se ha abierto

    double lastClickTime;
    int lastClickSel;
    bool quit;
} A;

// ------------------------------------------------------------------ Utilidades

static bool ctrl_down(void) { return IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL); }
static bool shift_down(void) { return IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT); }

static void toast(const char *msg)
{
    strncpy(A.toast, msg, sizeof(A.toast) - 1);
    A.toastUntil = GetTime() + 2.8 + strlen(msg) / 25.0;
}

static void begin_change(void)
{
    history_push(&A.doc);
    A.dirty = true;
}

// Varios objetos seleccionados a la vez (arrastrando un recuadro, Mayús + clic o Ctrl + A).
// Mientras hay varios, A.sel es -1 y la lista está aquí.
static bool g_multi[MAX_ELEMENTS];
static int g_multiN;
static Element g_clipMany[MAX_ELEMENTS];   // varios copiados con Ctrl + C
static int g_clipManyN;
static void multi_clear(void) { memset(g_multi, 0, sizeof(g_multi)); g_multiN = 0; }

static Element *selected(void)
{
    if (A.sel < 0 || A.sel >= A.doc.count) return NULL;
    return &A.doc.el[A.sel];
}

static void fix_text_height(Element *e)
{
    if (e->type == EL_TEXT) e->h = text_height(e);
}

static const char *doc_display_name(void)
{
    if (!A.path[0]) return "Diseño sin título";
    return GetFileNameWithoutExt(A.path);
}

static void update_title(void)
{
    char t[600];
    snprintf(t, sizeof(t), "%s%s - %s", doc_display_name(), A.dirty ? " *" : "", APP_NAME);
    SetWindowTitle(t);
}

static void ensure_ext(char *path, size_t cap, const char *ext)
{
    const char *cur = GetFileExtension(path);
    if (cur && TextIsEqual(TextToLower(cur), ext)) return;
    strncat(path, ext, cap - strlen(path) - 1);
}

// Filas de la barra de herramientas: si no cabe todo en una, pasa a dos (o tres)
static int g_tbRows = 1;
static float g_tbLeft, g_tbRight;
static int g_tbRowsNow;

static Rectangle canvas_rect(void)
{
    float left = RAIL_W + (A.panelOpen ? PANEL_W : 0);
    float top = TOPBAR_H + TOOLBAR_H * g_tbRows;
    return (Rectangle){ left, top, ui_sw() - left, ui_sh() - top - BOTTOM_H };
}

static void fit_view(void)
{
    Rectangle cr = canvas_rect();
    float z = fminf((cr.width - 80) / A.doc.w, (cr.height - 80) / A.doc.h);
    if (z <= 0.01f) z = 0.01f;
    A.cam.zoom = z;
    A.cam.offset = (Vector2){ cr.x + cr.width / 2, cr.y + cr.height / 2 };
    A.cam.target = (Vector2){ A.doc.w / 2.0f, A.doc.h / 2.0f };
    A.cam.rotation = 0;
    A.lastCanvas = cr;
}

static void zoom_at(Vector2 screen, float factor)
{
    Vector2 before = GetScreenToWorld2D(screen, A.cam);
    A.cam.zoom = Clamp(A.cam.zoom * factor, 0.05f, 8.0f);
    Vector2 after = GetScreenToWorld2D(screen, A.cam);
    A.cam.target = Vector2Add(A.cam.target, Vector2Subtract(before, after));
}

static void stop_editing(void)
{
    A.replaceOnType = false;
    A.editing = false;
    A.editPushed = false;
}

static void img_tool_stop(void);
static void eraser_commit(void);
static Rectangle popup_place(Rectangle anchor, float w, float h);
static void popup_card(Rectangle r);
static void open_popup(PopupId p, Rectangle anchor);

static void select_index(int i)
{
    if (i != A.sel) { stop_editing(); A.wand = false; A.fixText = false; A.boxDrag = false; img_tool_stop(); }
    if (i >= 0) A.penMode = false;
    A.sel = i;
    multi_clear();
}

// Deja seleccionados los objetos marcados en "on" (uno solo = selección normal)
static void select_many(const bool *on)
{
    int n = 0, last = -1;
    for (int i = 0; i < A.doc.count; i++) if (on[i]) { n++; last = i; }
    if (n <= 1) { select_index(last); return; }
    select_index(-1);
    for (int i = 0; i < A.doc.count; i++) g_multi[i] = on[i];
    g_multiN = n;
}

static void after_history_change(void)
{
    stop_editing();
    img_tool_stop();
    multi_clear();
    if (A.sel >= A.doc.count) A.sel = -1;
    A.dirty = true;
}

static void new_document(int w, int h)
{
    history_clear();
    doc_init(&A.doc, w, h, WHITE);
    A.sel = -1;
    multi_clear();
    A.path[0] = 0;
    A.dirty = false;
    stop_editing();
    fit_view();
}

// ------------------------------------------------------------------ Archivos

static void after_load(void)
{
    for (int i = 0; i < A.doc.count; i++) fix_text_height(&A.doc.el[i]);
    history_clear();
    A.sel = -1;
    stop_editing();
    fit_view();
}

static bool save_to(const char *path)
{
    char p[2048];
    strncpy(p, path, sizeof(p) - 1);
    p[sizeof(p) - 1] = 0;
    ensure_ext(p, sizeof(p), ".lienzo");
    eraser_commit();
    if (!doc_save(&A.doc, p)) {
        plat_message(APP_NAME, "No se ha podido guardar el diseño. Comprueba que la carpeta existe y que tienes permiso.");
        return false;
    }
    strncpy(A.path, p, sizeof(A.path) - 1);
    A.dirty = false;
    toast("Diseño guardado");
    return true;
}

static void cmd_save(bool saveAs)
{
    if (!saveAs && A.path[0]) { save_to(A.path); return; }
    char def[300];
    snprintf(def, sizeof(def), "%s.lienzo", A.path[0] ? doc_display_name() : "Mi diseño");
    const char *p = plat_save_dialog("Guardar diseño", def, FILE_KIND_DESIGN);
    if (p) save_to(p);
}

// true si se puede seguir (no había cambios, se guardaron o el usuario no los quiere)
static bool confirm_discard(void)
{
    if (!A.dirty) return true;
    int r = plat_ask_yes_no_cancel(APP_NAME, "El diseño tiene cambios sin guardar.\n¿Quieres guardarlos antes de continuar?");
    if (r == 1) { cmd_save(false); return !A.dirty; }
    return r == 0;
}

static void open_path(const char *path)
{
    if (!doc_load(&A.doc, path)) {
        plat_message(APP_NAME, "No se ha podido abrir el archivo. ¿Es un diseño de Lienzo Casero (.lienzo)?");
        return;
    }
    strncpy(A.path, path, sizeof(A.path) - 1);
    A.dirty = false;
    after_load();
    toast("Diseño abierto");
}

static void cmd_open(void)
{
    if (!confirm_discard()) return;
    const char *p = plat_open_dialog("Abrir diseño", FILE_KIND_DESIGN);
    if (p) {
        char copy[2048];
        strncpy(copy, p, sizeof(copy) - 1);
        copy[sizeof(copy) - 1] = 0;
        open_path(copy);
    }
}

static void cmd_export(bool pdf)
{
    char def[300];
    snprintf(def, sizeof(def), "%s%s", A.path[0] ? doc_display_name() : "Mi diseño", pdf ? ".pdf" : ".png");
    const char *p = plat_save_dialog(pdf ? "Exportar como PDF" : "Exportar como imagen PNG", def, pdf ? FILE_KIND_PDF : FILE_KIND_PNG);
    if (!p) return;
    char path[2048];
    strncpy(path, p, sizeof(path) - 1);
    path[sizeof(path) - 1] = 0;
    ensure_ext(path, sizeof(path), pdf ? ".pdf" : ".png");
    stop_editing();
    bool ok = pdf ? export_pdf(&A.doc, path) : export_png(&A.doc, path);
    if (ok) {
        char msg[400];
        snprintf(msg, sizeof(msg), "Exportado: %s", GetFileName(path));
        toast(msg);
    } else {
        plat_message(APP_NAME, "No se ha podido exportar el archivo.");
    }
}

static void open_template(int i)
{
    if (!confirm_discard()) return;
    if (doc_load(&A.doc, g_templates[i].path)) {
        A.path[0] = 0;   // es un diseño nuevo basado en la plantilla
        A.dirty = false;
        after_load();
        toast("Plantilla abierta. Guárdala con otro nombre cuando termines.");
    }
}

// ------------------------------------------------------------------ Añadir elementos

static Vector2 doc_center(void) { return (Vector2){ A.doc.w / 2.0f, A.doc.h / 2.0f }; }

static float base_size(void) { return fminf(A.doc.w, A.doc.h) * 0.32f; }

static void add_shape(int type)
{
    begin_change();
    Element *e = doc_add(&A.doc, type);
    if (!e) return;
    float s = base_size();
    e->w = s;
    e->h = (type == EL_LINE || type == EL_ARROW) ? fmaxf(20, s * 0.12f) : s;
    if (type == EL_LINE || type == EL_ARROW) { e->w = s * 1.4f; e->strokeW = fmaxf(4, s * 0.03f); }
    if (type == EL_CURVE) { e->w = s * 1.4f; e->h = s * 0.45f; e->strokeW = fmaxf(4, s * 0.03f); }
    if (type == EL_BLOCKARROW) { e->w = s * 1.3f; e->h = s * 0.7f; }
    if (type == EL_BUBBLE) { e->w = s * 1.3f; e->h = s; e->strokeW = fmaxf(3, s * 0.02f); }
    float dm = fminf(A.doc.w, A.doc.h);
    if (type == EL_FRAME) {   // rodea todo el diseño
        float m = dm * 0.03f;
        e->w = A.doc.w - 2 * m; e->h = A.doc.h - 2 * m;
        e->strokeW = fmaxf(1.5f, dm * 0.005f);
    }
    if (type == EL_ORNAMENT) e->strokeW = fmaxf(1.5f, s * 0.03f);
    if (type == EL_BANNER) {
        e->w = A.doc.w * 0.72f; e->h = e->w * 0.26f;
        e->fontSize = roundf(e->h * 0.25f);
        e->strokeW = fmaxf(1.5f, e->h * 0.018f);
        int f = font_find("Cinzel");
        if (f >= 0) e->font = f;
    }
    Vector2 c = doc_center();
    e->x = c.x - e->w / 2;
    e->y = c.y - e->h / 2;
    select_index(A.doc.count - 1);
}

static void add_text(const char *text, int font, float sizeFactor)
{
    begin_change();
    Element *e = doc_add(&A.doc, EL_TEXT);
    if (!e) return;
    strncpy(e->text, text, TEXT_MAX - 1);
    e->font = font;
    e->fontSize = roundf(fmaxf(16, fminf(A.doc.w, A.doc.h) * sizeFactor));
    e->w = A.doc.w * 0.7f;
    e->align = ALIGN_CENTER;
    fix_text_height(e);
    Vector2 c = doc_center();
    e->x = c.x - e->w / 2;
    e->y = c.y - e->h / 2;
    select_index(A.doc.count - 1);
}

static void add_image_asset(int asset, Vector2 center)
{
    if (asset < 0) return;
    begin_change();
    Element *e = doc_add(&A.doc, EL_IMAGE);
    if (!e) return;
    e->asset = asset;
    float aw = (float)g_assets[asset].w, ah = (float)g_assets[asset].h;
    float s = fminf(A.doc.w * 0.6f / aw, A.doc.h * 0.6f / ah);
    e->w = aw * s;
    e->h = ah * s;
    e->x = center.x - e->w / 2;
    e->y = center.y - e->h / 2;
    e->fill = WHITE;
    e->stroke = WHITE;
    select_index(A.doc.count - 1);
}

// Mete cada parte del SVG como una imagen suelta, en su sitio
static int import_svg_parts(const char *path, int mode, Vector2 center)
{
    int size = 0;
    unsigned char *data = plat_read_file(path, &size);
    if (!data) return 0;
    static SvgPart parts[SVG_MAX_PARTS];
    float sw, sh;
    int how;
    int n = svg_split(data, size, 1800, mode, parts, SVG_MAX_PARTS, &sw, &sh, &how);
    free(data);
    if (n < 1) return 0;
    float k = fminf(A.doc.w * 0.8f / sw, A.doc.h * 0.8f / sh);
    float ox = center.x - sw * k / 2, oy = center.y - sh * k / 2;
    begin_change();
    int added = 0;
    for (int i = 0; i < n; i++) {
        int id = asset_add_image(parts[i].img);
        if (id < 0) continue;
        g_assets[id].hidden = true;
        Element *e = doc_add(&A.doc, EL_IMAGE);
        if (!e) break;
        e->asset = id;
        e->x = ox + parts[i].x * k;
        e->y = oy + parts[i].y * k;
        e->w = parts[i].w * k;
        e->h = parts[i].h * k;
        e->tint = parts[i].single;
        e->fill = parts[i].single ? parts[i].color : WHITE;
        e->stroke = WHITE;
        snprintf(e->text, TEXT_MAX, "%s", parts[i].name);
        added++;
    }
    svg_free_parts(parts, n);
    if (added) select_index(A.doc.count - 1);
    return added;
}

static void ask_svg(const char *path, Vector2 at)
{
    snprintf(A.svgPath, sizeof(A.svgPath), "%s", path);
    A.svgAt = at;
    A.modal = MODAL_SVG;
}

// ---- Importar PDF ----

static void norm_name(const char *in, char *out, int max)
{
    int n = 0;
    for (const char *p = in; *p && n < max - 1; p++)
        if (isalnum((unsigned char)*p)) out[n++] = (char)tolower((unsigned char)*p);
    out[n] = 0;
}

// Elige la fuente nuestra que más se parece a la del PDF
static int match_font(const PdfItem *it)
{
    char full[80], fam[80];
    norm_name(it->font, full, sizeof(full));
    char famRaw[80];
    snprintf(famRaw, sizeof(famRaw), "%s", it->font);
    char *cut = strpbrk(famRaw, "-,_");
    if (cut) *cut = 0;
    norm_name(famRaw, fam, sizeof(fam));
    // Quitamos "MT", "PS", "Std" del final de la familia
    int best = -1, bestScore = 0;
    for (int i = 0; i < g_fontCount; i++) {
        char nm[80], file[80];
        norm_name(g_fonts[i].name, nm, sizeof(nm));
        norm_name(GetFileNameWithoutExt(g_fonts[i].path), file, sizeof(file));
        int score = 0;
        if (full[0] && (strcmp(file, full) == 0)) score = 100;
        else if (fam[0] && strlen(fam) >= 4 && (strncmp(file, fam, strlen(fam)) == 0 || strncmp(nm, fam, strlen(fam)) == 0)) {
            score = 50;
            bool fb = strstr(file, "bold") || strstr(file, "black") || strstr(nm, "negrita");
            if (fb == it->bold) score += 10;
        }
        if (score > bestScore) { bestScore = score; best = i; }
    }
    if (best >= 0) return best;
    const char *fallback = it->script ? "Manuscrita" : it->serif ? (it->bold ? "Clásica negrita" : "Clásica") : (it->bold ? "Moderna negrita" : "Moderna");
    int f = font_find(fallback);
    return f >= 0 ? f : 0;
}

static bool import_pdf(const char *path)
{
    int size = 0;
    unsigned char *data = plat_read_file(path, &size);
    if (!data) return false;
    PdfResult r;
    bool ok = pdf_import(data, size, 0, 150.0f / 72.0f, &r);
    free(data);
    if (!ok || r.pageW < 16 || r.pageH < 16) { pdf_free(&r); return false; }
    new_document((int)r.pageW, (int)r.pageH);
    int start = 0;
    // Un rectángulo de un color que cubre toda la página es el fondo
    if (r.count > 0 && r.items[0].kind == PDF_SHAPE && r.items[0].tint && r.items[0].w >= r.pageW * 0.98f && r.items[0].h >= r.pageH * 0.98f) {
        A.doc.bg = r.items[0].color;
        start = 1;
    }
    int added = 0, texts = 0;
    for (int i = start; i < r.count; i++) {
        PdfItem *it = &r.items[i];
        if (it->kind == PDF_TEXT) {
            Element *e = doc_add(&A.doc, EL_TEXT);
            if (!e) break;
            snprintf(e->text, TEXT_MAX, "%s", it->text);
            e->font = match_font(it);
            float em = font_em_ratio(e->font);
            e->fontSize = fmaxf(4, roundf(it->fontSize * em * 10) / 10);
            e->fill = it->color;
            e->align = it->align == 1 ? ALIGN_CENTER : it->align == 2 ? ALIGN_RIGHT : ALIGN_LEFT;
            // El interlineado del PDF va en "em"; el nuestro, en alto de letra
            e->lineSpacing = it->lineSpacing > 0.3f ? it->lineSpacing / em : 0;
            // Un poco más ancho: nuestras fuentes pueden ocupar algo más que las del PDF
            e->w = it->w * 1.12f + e->fontSize * 0.5f;
            if (e->align == ALIGN_CENTER) e->x = it->x + it->w / 2 - e->w / 2;
            else if (e->align == ALIGN_RIGHT) e->x = it->x + it->w - e->w;
            else e->x = it->x;
            float ls = e->lineSpacing > 0.3f ? e->lineSpacing : 1.18f;
            e->y = it->baseline - (e->fontSize * (ls - 1) / 2 + font_ascent_ratio(e->font) * e->fontSize);
            e->rotation = it->rotation;
            fix_text_height(e);
            texts++;
        } else {
            int id = asset_add_image(it->img);
            if (id < 0) continue;
            if (it->kind == PDF_SHAPE) g_assets[id].hidden = true;
            Element *e = doc_add(&A.doc, EL_IMAGE);
            if (!e) break;
            e->asset = id;
            e->x = it->x; e->y = it->y; e->w = it->w; e->h = it->h;
            e->rotation = it->rotation;
            e->opacity = it->opacity > 0 ? it->opacity : 1;
            e->tint = it->tint;
            e->fill = it->tint ? it->color : WHITE;
            e->stroke = WHITE;
            snprintf(e->text, TEXT_MAX, "%s", it->kind == PDF_SHAPE ? "Dibujo" : "Imagen");
        }
        added++;
    }
    char msg[200];
    if (r.pages > 1) snprintf(msg, sizeof(msg), "PDF abierto (página 1 de %d): %d piezas, %d textos para editar", r.pages, added, texts);
    else snprintf(msg, sizeof(msg), "PDF abierto: %d piezas, %d textos para editar", added, texts);
    toast(msg);
    pdf_free(&r);
    A.panel = PANEL_LAYERS;
    A.panelOpen = true;
    A.panelScroll = 0;
    fit_view();
    return true;
}

// Un .ai moderno es un PDF por dentro: metemos sus piezas en el diseño que ya está abierto,
// en pequeño y centradas en "at", sin cambiar de documento.
static bool add_pdf_drawing(const unsigned char *data, int size, Vector2 at)
{
    PdfResult r;
    if (!pdf_import(data, size, 0, 150.0f / 72.0f, &r) || r.count == 0 || r.pageW < 4 || r.pageH < 4) { pdf_free(&r); return false; }
    float s = fminf(1.0f, fminf(A.doc.w * 0.8f / r.pageW, A.doc.h * 0.8f / r.pageH));
    float ox = at.x - r.pageW * s / 2, oy = at.y - r.pageH * s / 2;
    begin_change();
    int added = 0;
    for (int i = 0; i < r.count; i++) {
        PdfItem *it = &r.items[i];
        if (it->kind == PDF_TEXT) {
            Element *e = doc_add(&A.doc, EL_TEXT);
            if (!e) break;
            snprintf(e->text, TEXT_MAX, "%s", it->text);
            e->font = match_font(it);
            float em = font_em_ratio(e->font);
            e->fontSize = fmaxf(4, roundf(it->fontSize * s * em * 10) / 10);
            e->fill = it->color;
            e->align = it->align == 1 ? ALIGN_CENTER : it->align == 2 ? ALIGN_RIGHT : ALIGN_LEFT;
            e->lineSpacing = it->lineSpacing > 0.3f ? it->lineSpacing / em : 0;
            e->w = it->w * s * 1.12f + e->fontSize * 0.5f;
            float x = ox + it->x * s;
            if (e->align == ALIGN_CENTER) e->x = x + it->w * s / 2 - e->w / 2;
            else if (e->align == ALIGN_RIGHT) e->x = x + it->w * s - e->w;
            else e->x = x;
            float ls = e->lineSpacing > 0.3f ? e->lineSpacing : 1.18f;
            e->y = oy + it->baseline * s - (e->fontSize * (ls - 1) / 2 + font_ascent_ratio(e->font) * e->fontSize);
            e->rotation = it->rotation;
            fix_text_height(e);
        } else {
            int id = asset_add_image(it->img);
            if (id < 0) continue;
            if (it->kind == PDF_SHAPE) g_assets[id].hidden = true;
            Element *e = doc_add(&A.doc, EL_IMAGE);
            if (!e) break;
            e->asset = id;
            e->x = ox + it->x * s; e->y = oy + it->y * s; e->w = it->w * s; e->h = it->h * s;
            e->rotation = it->rotation;
            e->opacity = it->opacity > 0 ? it->opacity : 1;
            e->tint = it->tint;
            e->fill = it->tint ? it->color : WHITE;
            e->stroke = WHITE;
            snprintf(e->text, TEXT_MAX, "%s", it->kind == PDF_SHAPE ? "Dibujo" : "Imagen");
        }
        added++;
    }
    pdf_free(&r);
    if (added == 0) return false;
    char m[120];
    snprintf(m, sizeof(m), "Dibujo añadido en %d partes. Míralas en \"Capas\".", added);
    toast(m);
    return true;
}

// Dibujos EPS y AI (los que bajas de Vecteezy, Freepik...). Un EPS o un .ai antiguo es
// PostScript: lo pasamos a SVG y se abre como cualquier SVG (entero o por partes).
static void import_vector(const char *path, Vector2 at)
{
    int size = 0;
    unsigned char *data = plat_read_file(path, &size);
    if (!data) { plat_message(APP_NAME, "No se ha podido abrir ese archivo."); return; }
    // Un .ai moderno empieza por %PDF (a veces tras unos bytes de cabecera)
    bool isPdf = false;
    for (int i = 0; i + 4 <= size && i < 1024; i++) if (memcmp(data + i, "%PDF", 4) == 0) { isPdf = true; break; }
    if (isPdf) {
        bool ok = add_pdf_drawing(data, size, at);
        free(data);
        if (!ok) plat_message(APP_NAME, "No se ha podido leer ese dibujo AI. Si puedes, descarga el mismo dibujo en EPS o SVG.");
        return;
    }
    int skipped = 0;
    char *svg = eps_to_svg(data, size, &skipped);
    free(data);
    if (!svg) { plat_message(APP_NAME, "No se ha podido leer ese dibujo. Si puedes, descarga el mismo dibujo en SVG."); return; }
    char out[1200];
#ifdef _WIN32
    snprintf(out, sizeof(out), "%s\\%s.svg", plat_data_dir(), GetFileNameWithoutExt(path));
#else
    snprintf(out, sizeof(out), "%s/%s.svg", plat_data_dir(), GetFileNameWithoutExt(path));
#endif
    bool ok = plat_write_file(out, svg, (int)strlen(svg));
    free(svg);
    if (!ok) { plat_message(APP_NAME, "No se ha podido preparar ese dibujo."); return; }
    if (skipped > 0) toast("Algunos detalles del dibujo (degradados o fotos) no se han podido copiar.");
    ask_svg(out, at);
}

static bool is_vector_file(const char *p) { return IsFileExtension(p, ".eps;.EPS;.ai;.AI;.epsf;.ps"); }

static void cmd_import_pdf(void)
{
    if (!confirm_discard()) return;
    const char *p = plat_open_dialog("Importar un PDF", FILE_KIND_PDF);
    if (!p) return;
    if (!import_pdf(p)) plat_message(APP_NAME, "No se ha podido leer ese PDF. Si lo descargaste de Canva, prueba a descargarlo otra vez como \"PDF estándar\".");
}

static void cmd_upload_image(void)
{
    const char *p = plat_open_dialog("Elegir una imagen", FILE_KIND_IMAGE);
    if (!p) return;
    if (IsFileExtension(p, ".svg;.SVG")) { ask_svg(p, doc_center()); return; }
    if (is_vector_file(p)) { import_vector(p, doc_center()); return; }
    int id = asset_load_file(p);
    if (id < 0) { plat_message(APP_NAME, "No se ha podido leer esa imagen. Prueba con una foto PNG o JPG."); return; }
    add_image_asset(id, doc_center());
}

static void cmd_add_font(void)
{
    const char *p = plat_open_dialog("Añadir una fuente", FILE_KIND_FONT);
    if (!p) return;
    int idx = font_install_file(p);
    if (idx < 0) { plat_message(APP_NAME, "No se ha podido usar ese archivo. Tiene que ser una fuente .ttf o .otf."); return; }
    char msg[200];
    snprintf(msg, sizeof(msg), "Fuente añadida: %s", font_name(idx));
    toast(msg);
    Element *e = selected();
    if (e && e->type == EL_TEXT) { begin_change(); e->font = idx; fix_text_height(e); }
}

static void cmd_delete(void)
{
    if (g_multiN >= 2) {
        begin_change();
        for (int i = A.doc.count - 1; i >= 0; i--) if (g_multi[i] && !A.doc.el[i].locked) doc_remove(&A.doc, i);
        select_index(-1);
        return;
    }
    Element *e = selected();
    if (!e) return;
    begin_change();
    doc_remove(&A.doc, A.sel);
    A.sel = -1;
    stop_editing();
}

static void cmd_duplicate(void)
{
    if (g_multiN >= 2) {
        static bool on[MAX_ELEMENTS];
        memset(on, 0, sizeof(on));
        begin_change();
        int n = A.doc.count;
        for (int i = 0; i < n && A.doc.count < MAX_ELEMENTS; i++) {
            if (!g_multi[i]) continue;
            Element c = A.doc.el[i];
            c.x += 30; c.y += 30; c.locked = false;
            on[A.doc.count] = true;
            A.doc.el[A.doc.count++] = c;
        }
        select_many(on);
        return;
    }
    if (!selected()) return;
    begin_change();
    select_index(doc_duplicate(&A.doc, A.sel));
}

static void cmd_layer(int delta)
{
    if (!selected()) return;
    begin_change();
    A.sel = doc_move_layer(&A.doc, A.sel, delta);
}

static void cmd_undo(void) { if (history_undo(&A.doc)) after_history_change(); }
static void cmd_redo(void) { if (history_redo(&A.doc)) after_history_change(); }

static void cmd_paste(void)
{
#if defined(_WIN32)
    Image img = GetClipboardImage();
    if (img.data) {
        int id = asset_add_image(img);
        UnloadImage(img);
        if (id >= 0) { add_image_asset(id, doc_center()); return; }
    }
#endif
    if (g_clipManyN > 0) {
        static bool on[MAX_ELEMENTS];
        memset(on, 0, sizeof(on));
        begin_change();
        for (int k = 0; k < g_clipManyN && A.doc.count < MAX_ELEMENTS; k++) {
            g_clipMany[k].x += 30;
            g_clipMany[k].y += 30;
            on[A.doc.count] = true;
            A.doc.el[A.doc.count++] = g_clipMany[k];
        }
        select_many(on);
        return;
    }
    if (A.hasClipboard && A.doc.count < MAX_ELEMENTS) {
        begin_change();
        A.clipboard.x += 30;
        A.clipboard.y += 30;
        A.doc.el[A.doc.count++] = A.clipboard;
        select_index(A.doc.count - 1);
    }
}

static void cmd_copy(void)
{
    g_clipManyN = 0;
    if (g_multiN >= 2) {
        for (int i = 0; i < A.doc.count; i++)
            if (g_multi[i]) { g_clipMany[g_clipManyN] = A.doc.el[i]; g_clipMany[g_clipManyN++].locked = false; }
        A.hasClipboard = false;
        SetClipboardText(" ");
        return;
    }
    Element *e = selected();
    if (!e) return;
    A.clipboard = *e;
    A.clipboard.locked = false;
    A.hasClipboard = true;
    SetClipboardText(e->type == EL_TEXT ? e->text : " "); // vacía una imagen copiada antes
}

// ------------------------------------------------------------------ Geometría de selección

static Vector2 el_center(const Element *e) { return (Vector2){ e->x + e->w / 2, e->y + e->h / 2 }; }

static Vector2 to_local(const Element *e, Vector2 w)
{
    return Vector2Rotate(Vector2Subtract(w, el_center(e)), -e->rotation * DEG2RAD);
}

static Vector2 to_world(const Element *e, Vector2 l)
{
    return Vector2Add(el_center(e), Vector2Rotate(l, e->rotation * DEG2RAD));
}

static bool hit_element(const Element *e, Vector2 w, float pad)
{
    Vector2 l = to_local(e, w);
    float hh = e->h / 2;
    if (e->type == EL_LINE || e->type == EL_ARROW) hh = fmaxf(hh, pad * 2);
    if (e->type == EL_PATH || e->type == EL_CURVE) pad += e->strokeW / 2;
    bool in = fabsf(l.x) <= e->w / 2 + pad && fabsf(l.y) <= hh + pad;
    if (in && e->type == EL_FRAME) {   // el marco solo se coge por el borde, no por el centro
        float b = frame_band(e) + pad;
        if (fabsf(l.x) < e->w / 2 - b && fabsf(l.y) < e->h / 2 - b) return false;
    }
    return in;
}

// En las imágenes con transparencia (partes de un SVG, dibujos) solo cuenta lo que tiene color
static bool hit_opaque(const Element *e, Vector2 w)
{
    if (e->type != EL_IMAGE) return true;
    Vector2 l = to_local(e, w);
    float u = (l.x + e->w / 2) / e->w, v = (l.y + e->h / 2) / e->h;
    return asset_opaque_at(e->asset, u, v);
}

static int pick(Vector2 w)
{
    for (int i = A.doc.count - 1; i >= 0; i--)
        if (A.doc.el[i].visible && hit_element(&A.doc.el[i], w, 2 / A.cam.zoom) && hit_opaque(&A.doc.el[i], w)) return i;
    for (int i = A.doc.count - 1; i >= 0; i--)
        if (A.doc.el[i].visible && hit_element(&A.doc.el[i], w, 2 / A.cam.zoom)) return i;
    return -1;
}

static const int HX[8] = { -1, 0, 1, 1, 1, 0, -1, -1 };
static const int HY[8] = { -1, -1, -1, 0, 1, 1, 1, 0 };

static bool handle_enabled(const Element *e, int h)
{
    if (h == 8) return true;
    if (e->type == EL_LINE || e->type == EL_ARROW) return h == 3 || h == 7;
    if (e->type == EL_TEXT) return HY[h] != 0 ? HX[h] != 0 : true;
    return true;
}

static Vector2 handle_world(const Element *e, int h)
{
    if (h == 8) return to_world(e, (Vector2){ 0, -e->h / 2 - 34 / A.cam.zoom });
    return to_world(e, (Vector2){ HX[h] * e->w / 2, HY[h] * e->h / 2 });
}

static int handle_at(const Element *e, Vector2 screen)
{
    for (int h = 8; h >= 0; h--) {
        if (!handle_enabled(e, h)) continue;
        Vector2 s = GetWorldToScreen2D(handle_world(e, h), A.cam);
        if (Vector2Distance(s, screen) <= 10) return h;
    }
    return -1;
}

static int caret_from_point(const Element *e, Vector2 world)
{
    Vector2 l = to_local(e, world);
    int len = (int)strlen(e->text);
    int best = len;
    float bestD = 1e9f;
    for (int i = 0; i <= len; i++) {
        if (i < len && ((unsigned char)e->text[i] & 0xC0) == 0x80) continue;
        float lh;
        Vector2 p = text_caret_pos(e, i, &lh);
        float dy = 0;
        if (l.y < p.y) dy = p.y - l.y;
        else if (l.y > p.y + lh) dy = l.y - (p.y + lh);
        float d = dy * 1000 + fabsf(l.x - p.x);
        if (d < bestD) { bestD = d; best = i; }
    }
    return best;
}

// ------------------------------------------------------------------ Ratón sobre el lienzo

static void apply_resize(Element *e, Vector2 mouseWorld)
{
    const Element *o = &A.dragOrig;
    int hx = HX[A.handle], hy = HY[A.handle];
    Vector2 lp = to_local(o, mouseWorld);
    float l = -o->w / 2, r = o->w / 2, t = -o->h / 2, b = o->h / 2;
    float minS = 8;
    if (hx == 1) r = fmaxf(lp.x, l + minS);
    if (hx == -1) l = fminf(lp.x, r - minS);
    if (hy == 1) b = fmaxf(lp.y, t + minS);
    if (hy == -1) t = fminf(lp.y, b - minS);

    bool corner = hx != 0 && hy != 0;
    bool keepAspect = corner && (o->type == EL_IMAGE || o->type == EL_TEXT) ? !shift_down() : (corner && shift_down());
    if (keepAspect) {
        float s = fmaxf((r - l) / o->w, (b - t) / o->h);
        float nw = o->w * s, nh = o->h * s;
        if (hx == 1) r = l + nw; else l = r - nw;
        if (hy == 1) b = t + nh; else t = b - nh;
    }
    float nw = r - l, nh = b - t;
    if (o->type == EL_TEXT) {
        if (corner) {
            float s = nw / o->w;
            e->fontSize = fmaxf(6, o->fontSize * s);
        }
        e->w = nw;
        fix_text_height(e);
        nh = e->h;
        if (hy == -1) t = b - nh; else b = t + nh;
        if (hy == 0) { t = -o->h / 2; b = t + nh; }
    }
    if (o->type == EL_LINE || o->type == EL_ARROW) { t = -o->h / 2; b = o->h / 2; nh = o->h; }
    Vector2 lc = { (l + r) / 2, (t + b) / 2 };
    Vector2 wc = Vector2Add(el_center(o), Vector2Rotate(lc, o->rotation * DEG2RAD));
    e->w = nw;
    e->h = nh;
    e->x = wc.x - nw / 2;
    e->y = wc.y - nh / 2;
}

static void apply_move(Element *e, Vector2 mouseWorld)
{
    Vector2 d = Vector2Subtract(mouseWorld, A.dragStartWorld);
    e->x = A.dragOrig.x + d.x;
    e->y = A.dragOrig.y + d.y;
    // Imán: centrar y alinear con los bordes del lienzo
    A.snapX = A.snapY = false;
    if (shift_down()) return;
    float th = 7 / A.cam.zoom;
    Rectangle b = element_bounds(e);
    float xs[3] = { b.x, b.x + b.width / 2, b.x + b.width };
    float tx[3] = { 0, A.doc.w / 2.0f, (float)A.doc.w };
    float bestX = th, dx = 0;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            if (fabsf(xs[i] - tx[j]) < bestX) { bestX = fabsf(xs[i] - tx[j]); dx = tx[j] - xs[i]; A.snapX = true; A.snapXv = tx[j]; }
    float ys[3] = { b.y, b.y + b.height / 2, b.y + b.height };
    float ty[3] = { 0, A.doc.h / 2.0f, (float)A.doc.h };
    float bestY = th, dy = 0;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            if (fabsf(ys[i] - ty[j]) < bestY) { bestY = fabsf(ys[i] - ty[j]); dy = ty[j] - ys[i]; A.snapY = true; A.snapYv = ty[j]; }
    e->x += dx;
    e->y += dy;
}

static void apply_rotate(Element *e, Vector2 mouseWorld)
{
    Vector2 c = el_center(e);
    float a = atan2f(mouseWorld.y - c.y, mouseWorld.x - c.x) * RAD2DEG + 90;
    if (shift_down()) a = roundf(a / 15) * 15;
    else {
        float near45 = roundf(a / 45) * 45;
        if (fabsf(a - near45) < 4) a = near45;
    }
    while (a > 180) a -= 360;
    while (a <= -180) a += 360;
    e->rotation = a;
}

// ------------------------------------------------------------------ Varios objetos a la vez

static Rectangle multi_bounds(void)
{
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (int i = 0; i < A.doc.count; i++) {
        if (!g_multi[i]) continue;
        Rectangle b = element_bounds(&A.doc.el[i]);
        x0 = fminf(x0, b.x); y0 = fminf(y0, b.y);
        x1 = fmaxf(x1, b.x + b.width); y1 = fmaxf(y1, b.y + b.height);
    }
    if (x1 < x0) return (Rectangle){ 0 };
    return (Rectangle){ x0, y0, x1 - x0, y1 - y0 };
}

static void select_all(void)
{
    static bool on[MAX_ELEMENTS];
    for (int i = 0; i < A.doc.count; i++) on[i] = A.doc.el[i].visible && !A.doc.el[i].locked;
    select_many(on);
    if (g_multiN >= 2) {
        char m[80];
        snprintf(m, sizeof(m), "%d objetos seleccionados", g_multiN);
        toast(m);
    }
}

// Mayús + clic: añade o quita un objeto de la selección
static void toggle_in_selection(int hit)
{
    static bool on[MAX_ELEMENTS];
    for (int i = 0; i < A.doc.count; i++) on[i] = g_multiN >= 2 ? g_multi[i] : i == A.sel;
    on[hit] = !on[hit];
    select_many(on);
}

static int g_groupDrag;          // 0 = nada, 1 = mover, 2 = cambiar el tamaño
static int g_groupCorner;
static Element g_groupOrig[MAX_ELEMENTS];
static Rectangle g_groupBox0;
static Vector2 g_groupStart, g_groupStartMouse;
static bool g_groupPushed;
static Vector2 g_mqStartScreen;
static bool g_marquee;           // arrastrando un recuadro para elegir objetos
static Vector2 g_mqStart, g_mqEnd;
static int g_mqHit;

static Vector2 box_corner(Rectangle b, int k)
{
    return (Vector2){ (k == 1 || k == 2) ? b.x + b.width : b.x, k >= 2 ? b.y + b.height : b.y };
}

static int group_corner_at(Vector2 screen)
{
    Rectangle b = multi_bounds();
    for (int k = 0; k < 4; k++)
        if (Vector2Distance(GetWorldToScreen2D(box_corner(b, k), A.cam), screen) <= 11) return k;
    return -1;
}

static void group_begin(int mode, int corner, Vector2 w, Vector2 m)
{
    g_groupDrag = mode;
    g_groupCorner = corner;
    g_groupBox0 = multi_bounds();
    g_groupStart = w;
    g_groupStartMouse = m;
    g_groupPushed = false;
    for (int i = 0; i < A.doc.count; i++) g_groupOrig[i] = A.doc.el[i];
}

static void group_update(Vector2 w, Vector2 m)
{
    if (!g_groupPushed && Vector2Distance(m, g_groupStartMouse) > 2) { begin_change(); g_groupPushed = true; }
    if (!g_groupPushed) return;
    if (g_groupDrag == 1) {
        Vector2 d = Vector2Subtract(w, g_groupStart);
        for (int i = 0; i < A.doc.count; i++) {
            if (!g_multi[i] || A.doc.el[i].locked) continue;
            A.doc.el[i].x = g_groupOrig[i].x + d.x;
            A.doc.el[i].y = g_groupOrig[i].y + d.y;
        }
        return;
    }
    // Esquina: todo crece o encoge a la vez, desde la esquina contraria
    Vector2 anchor = box_corner(g_groupBox0, (g_groupCorner + 2) % 4);
    Vector2 c0 = Vector2Subtract(box_corner(g_groupBox0, g_groupCorner), anchor);
    Vector2 v = Vector2Subtract(w, anchor);
    float dd = c0.x * c0.x + c0.y * c0.y;
    float sc = dd > 0 ? (v.x * c0.x + v.y * c0.y) / dd : 1;
    if (sc < 0.05f) sc = 0.05f;
    for (int i = 0; i < A.doc.count; i++) {
        if (!g_multi[i] || A.doc.el[i].locked) continue;
        const Element *o = &g_groupOrig[i];
        Element *e = &A.doc.el[i];
        Vector2 c = Vector2Add(anchor, Vector2Scale(Vector2Subtract(el_center(o), anchor), sc));
        e->w = o->w * sc;
        e->h = o->h * sc;
        e->strokeW = o->strokeW * sc;
        if (e->type == EL_TEXT) { e->fontSize = fmaxf(4, o->fontSize * sc); fix_text_height(e); }
        e->x = c.x - e->w / 2;
        e->y = c.y - e->h / 2;
    }
}

// Lápiz mágico: separa la parte tocada de la imagen seleccionada en una capa nueva
static void wand_at(int index, Vector2 w)
{
    Element *e = &A.doc.el[index];
    if (e->asset < 0 || e->asset >= g_assetCount) return;
    Asset *as = &g_assets[e->asset];
    Image src = LoadImageFromMemory(".png", as->png, as->pngSize);
    if (!src.data) return;
    Vector2 l = to_local(e, w);
    int px = (int)((l.x + e->w / 2) / e->w * src.width), py = (int)((l.y + e->h / 2) / e->h * src.height);
    Image part, rest;
    int bx, by;
    int ok = magic_extract(src, px, py, A.wandTol, &part, &bx, &by, &rest);
    UnloadImage(src);
    if (!ok) { toast("Ahí solo hay fondo. Toca encima de un dibujo o de un texto."); return; }
    int partId = asset_add_image(part), restId = asset_add_image(rest);
    // La parte separada sale en "Imágenes usadas" (para volver a ponerla); el resto no
    if (restId >= 0) g_assets[restId].hidden = true;
    float sx = e->w / (float)rest.width, sy = e->h / (float)rest.height;
    UnloadImage(part);
    UnloadImage(rest);
    if (partId < 0 || restId < 0) { toast("No caben más imágenes en este diseño"); return; }
    begin_change();
    e = &A.doc.el[index];
    Element orig = *e;
    Element *n = doc_add(&A.doc, EL_IMAGE);
    if (!n) { toast("No caben más elementos en este diseño"); return; }
    e = &A.doc.el[index];
    e->asset = restId;
    *n = orig;
    n->asset = partId;
    n->w = g_assets[partId].w * sx;
    n->h = g_assets[partId].h * sy;
    Vector2 lc = { (bx + g_assets[partId].w / 2.0f) * sx - orig.w / 2, (by + g_assets[partId].h / 2.0f) * sy - orig.h / 2 };
    Vector2 c = to_world(&orig, lc);
    n->x = c.x - n->w / 2;
    n->y = c.y - n->h / 2;
    n->locked = false;
    snprintf(n->text, TEXT_MAX, "Recorte");
    // Justo encima de la imagen de la que sale
    doc_move_layer(&A.doc, A.doc.count - 1, index + 1 - (A.doc.count - 1));
    A.sel = index;
    toast("Parte separada: ya la puedes mover. Toca otra o pulsa Esc para terminar.");
}

// Recuadro en coordenadas del lienzo -> píxeles de la imagen del elemento
static void box_to_pixels(const Element *e, int imgW, int imgH, int *x0, int *y0, int *x1, int *y1)
{
    Vector2 a = to_local(e, A.boxStart), b = to_local(e, A.boxEnd);
    float ax = (fminf(a.x, b.x) + e->w / 2) / e->w * imgW, bx = (fmaxf(a.x, b.x) + e->w / 2) / e->w * imgW;
    float ay = (fminf(a.y, b.y) + e->h / 2) / e->h * imgH, by = (fmaxf(a.y, b.y) + e->h / 2) / e->h * imgH;
    *x0 = (int)ax; *y0 = (int)ay; *x1 = (int)bx; *y1 = (int)by;
}

// Separa lo que hay dentro del recuadro. asText: en vez de una imagen, deja un texto para escribir
static void wand_box(int index, bool asText)
{
    Element *e = &A.doc.el[index];
    if (e->asset < 0 || e->asset >= g_assetCount) return;
    Asset *as = &g_assets[e->asset];
    Image src = LoadImageFromMemory(".png", as->png, as->pngSize);
    if (!src.data) return;
    int x0, y0, x1, y1;
    box_to_pixels(e, src.width, src.height, &x0, &y0, &x1, &y1);
    Image part, rest;
    int bx, by;
    Color main;
    int ok = magic_extract_box(src, x0, y0, x1, y1, A.wandTol, &part, &bx, &by, &rest, &main);
    UnloadImage(src);
    if (!ok) { toast("En ese recuadro no hay nada que separar del fondo."); return; }
    float sx = e->w / (float)rest.width, sy = e->h / (float)rest.height;
    int pw = part.width, ph = part.height;
    int restId = asset_add_image(rest);
    int partId = asText ? -1 : asset_add_image(part);
    if (restId >= 0) g_assets[restId].hidden = true;
    UnloadImage(part);
    UnloadImage(rest);
    if (restId < 0 || (!asText && partId < 0)) { toast("No caben más imágenes en este diseño"); return; }
    begin_change();
    e = &A.doc.el[index];
    Element orig = *e;
    e->asset = restId;
    Vector2 lc = { (bx + pw / 2.0f) * sx - orig.w / 2, (by + ph / 2.0f) * sy - orig.h / 2 };
    Vector2 c = to_world(&orig, lc);
    if (asText) {
        Element *n = doc_add(&A.doc, EL_TEXT);
        if (!n) return;
        n->text[0] = 0;
        n->fill = main;
        n->align = ALIGN_CENTER;
        int fi = font_find("Moderna negrita");
        n->font = fi >= 0 ? fi : 0;
        // Las mayúsculas ocupan unas tres cuartas partes del tamaño de letra
        n->fontSize = fmaxf(10, roundf(ph * sy / 0.75f));
        n->w = fmaxf(pw * sx * 1.25f, n->fontSize * 4);
        n->rotation = orig.rotation;
        fix_text_height(n);
        n->x = c.x - n->w / 2;
        n->y = c.y - n->h / 2;
        int ni = doc_move_layer(&A.doc, A.doc.count - 1, index + 1 - (A.doc.count - 1));
        A.fixText = false;
        select_index(ni);
        A.editing = true;
        A.editPushed = true;
        A.caret = 0;
        toast("Escribe el texto corregido. Arriba puedes cambiar la letra, el tamaño y el color.");
    } else {
        Element *n = doc_add(&A.doc, EL_IMAGE);
        if (!n) return;
        *n = orig;
        n->asset = partId;
        n->w = pw * sx;
        n->h = ph * sy;
        n->x = c.x - n->w / 2;
        n->y = c.y - n->h / 2;
        n->locked = false;
        snprintf(n->text, TEXT_MAX, "Recorte");
        doc_move_layer(&A.doc, A.doc.count - 1, index + 1 - (A.doc.count - 1));
        A.sel = index;
        toast("Parte separada: ya la puedes mover. Rodea otra o pulsa Esc para terminar.");
    }
}

// ---- Editar imagen: recortar (rectángulo o redondo), borrador y brillo / contraste / color ----
// El brillo, el contraste y el color no cambian la foto: se aplican al dibujarla (render.c).
// Recortar y borrar sí crean una imagen nueva (Ctrl + Z vuelve a la de antes).

static Image g_erImg, g_erOrig;      // la imagen que se está borrando y cómo era al empezar
static int g_erAsset = -1;           // imagen nueva donde se borra (se crea con el primer trazo)
static bool g_erDown, g_erRestore, g_erChanged;
static float g_erSize = 20;          // radio del pincel, en medidas del lienzo
static Vector2 g_erLast;
#define ER_UNDO 8
static Image g_erUndo[ER_UNDO];
static int g_erUndoN;

static bool img_load(int asset, Image *out)
{
    if (asset < 0 || asset >= g_assetCount) return false;
    Image img = LoadImageFromMemory(".png", g_assets[asset].png, g_assets[asset].pngSize);
    if (!img.data) return false;
    ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    *out = img;
    return true;
}

// Guarda lo borrado dentro de la imagen (para guardar el diseño o al terminar)
static void eraser_commit(void)
{
    if (g_erAsset >= 0 && g_erChanged && g_erImg.data) {
        asset_replace_image(g_erAsset, g_erImg);
        g_erChanged = false;
    }
}

static void eraser_free(void)
{
    if (g_erImg.data) UnloadImage(g_erImg);
    if (g_erOrig.data) UnloadImage(g_erOrig);
    for (int i = 0; i < g_erUndoN; i++) UnloadImage(g_erUndo[i]);
    g_erImg = (Image){ 0 };
    g_erOrig = (Image){ 0 };
    g_erUndoN = 0;
    g_erAsset = -1;
    g_erDown = false;
    g_erChanged = false;
}

static void img_tool_stop(void)
{
    if (A.imgTool == IT_ERASE) { eraser_commit(); eraser_free(); }
    A.imgTool = IT_NONE;
    A.cropDrag = 0;
}

static void img_tool_begin(int tool)
{
    Element *e = selected();
    if (!e || e->type != EL_IMAGE || e->locked) return;
    img_tool_stop();
    A.wand = false;
    A.fixText = false;
    A.boxDrag = false;
    A.ocrMode = false;
    A.popup = POP_NONE;
    A.imgTool = tool;
    A.cropDrag = 0;
    if (tool == IT_CROP) {
        A.cropA = (Vector2){ -e->w / 2, -e->h / 2 };
        A.cropB = (Vector2){ e->w / 2, e->h / 2 };
        toast("Mueve las esquinas, o arrastra sobre la imagen, para elegir lo que se queda");
    } else if (tool == IT_CIRCLE) {
        float r = fminf(e->w, e->h) * 0.45f;
        A.cropA = (Vector2){ -r, -r };
        A.cropB = (Vector2){ r, r };
        toast("Mueve el círculo y sus esquinas para elegir lo que se queda");
    } else if (tool == IT_ERASE) {
        if (!img_load(e->asset, &g_erImg)) { A.imgTool = IT_NONE; return; }
        g_erOrig = ImageCopy(g_erImg);
        g_erSize = fmaxf(e->w, e->h) * 0.04f;
        g_erRestore = false;
        toast("Pasa el ratón con el botón pulsado por lo que quieras borrar");
    }
}

// ---- Recortar ----

static Vector2 crop_clamp(const Element *e, Vector2 l)
{
    return (Vector2){ fmaxf(-e->w / 2, fminf(e->w / 2, l.x)), fmaxf(-e->h / 2, fminf(e->h / 2, l.y)) };
}

// Punto k del recuadro de recorte (las mismas 8 posiciones que las asas normales)
static Vector2 crop_handle(int k)
{
    float cx = (A.cropA.x + A.cropB.x) / 2, cy = (A.cropA.y + A.cropB.y) / 2;
    return (Vector2){ HX[k] < 0 ? A.cropA.x : HX[k] > 0 ? A.cropB.x : cx, HY[k] < 0 ? A.cropA.y : HY[k] > 0 ? A.cropB.y : cy };
}

static bool crop_handle_on(int k)
{
    if (A.imgTool == IT_CIRCLE && !A.cropFree) return HX[k] != 0 && HY[k] != 0;
    return true;
}

static int crop_handle_at(const Element *e, Vector2 screen)
{
    for (int k = 0; k < 8; k++) {
        if (!crop_handle_on(k)) continue;
        Vector2 s = GetWorldToScreen2D(to_world(e, crop_handle(k)), A.cam);
        if (Vector2Distance(s, screen) <= 14) return k;
    }
    return -1;
}

// Recuadro desde el punto fijo f hasta p; en el redondo, cuadrado (círculo) si no es óvalo
static void crop_from(const Element *e, Vector2 f, Vector2 p, bool keepX, bool keepY)
{
    p = crop_clamp(e, p);
    if (A.imgTool == IT_CIRCLE && !A.cropFree && !keepX && !keepY) {
        float dx = p.x - f.x, dy = p.y - f.y;
        float s = fmaxf(fabsf(dx), fabsf(dy));
        float sx = dx < 0 ? -1.0f : 1.0f, sy = dy < 0 ? -1.0f : 1.0f;
        // Que no se salga de la imagen
        float roomX = sx > 0 ? e->w / 2 - f.x : f.x + e->w / 2;
        float roomY = sy > 0 ? e->h / 2 - f.y : f.y + e->h / 2;
        s = fminf(s, fminf(roomX, roomY));
        p = (Vector2){ f.x + sx * s, f.y + sy * s };
    }
    Vector2 a = { fminf(f.x, p.x), fminf(f.y, p.y) }, b = { fmaxf(f.x, p.x), fmaxf(f.y, p.y) };
    if (keepX) { a.x = A.cropA0.x; b.x = A.cropB0.x; }
    if (keepY) { a.y = A.cropA0.y; b.y = A.cropB0.y; }
    float minS = 6 / A.cam.zoom;
    if (b.x - a.x < minS || b.y - a.y < minS) return;
    A.cropA = a;
    A.cropB = b;
}

static void crop_input(Element *e, bool over, Vector2 w)
{
    Vector2 m = GetMousePosition();
    Vector2 l = to_local(e, w);
    int h = crop_handle_at(e, m);
    bool inside = l.x >= A.cropA.x && l.x <= A.cropB.x && l.y >= A.cropA.y && l.y <= A.cropB.y;
    bool full = A.cropB.x - A.cropA.x >= e->w - 0.5f && A.cropB.y - A.cropA.y >= e->h - 0.5f;
    if (over && A.cropDrag == 0) {
        if (h >= 0) SetMouseCursor((HX[h] == 0) ? MOUSE_CURSOR_RESIZE_NS : (HY[h] == 0) ? MOUSE_CURSOR_RESIZE_EW : MOUSE_CURSOR_RESIZE_ALL);
        else if (inside && !full) SetMouseCursor(MOUSE_CURSOR_RESIZE_ALL);
        else SetMouseCursor(MOUSE_CURSOR_CROSSHAIR);
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            A.cropA0 = A.cropA;
            A.cropB0 = A.cropB;
            A.cropGrab = l;
            if (h >= 0) A.cropDrag = 10 + h;
            else if (inside && !full) A.cropDrag = 2;
            else { A.cropDrag = 1; A.cropGrab = crop_clamp(e, l); }
        }
    }
    if (A.cropDrag == 0) return;
    if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) { A.cropDrag = 0; return; }
    if (A.cropDrag == 1) {
        crop_from(e, A.cropGrab, l, false, false);
    } else if (A.cropDrag == 2) {
        float dx = l.x - A.cropGrab.x, dy = l.y - A.cropGrab.y;
        float bw = A.cropB0.x - A.cropA0.x, bh = A.cropB0.y - A.cropA0.y;
        float nx = fmaxf(-e->w / 2, fminf(e->w / 2 - bw, A.cropA0.x + dx));
        float ny = fmaxf(-e->h / 2, fminf(e->h / 2 - bh, A.cropA0.y + dy));
        A.cropA = (Vector2){ nx, ny };
        A.cropB = (Vector2){ nx + bw, ny + bh };
    } else {
        int k = A.cropDrag - 10;
        // El punto fijo es el contrario al asa
        Vector2 f = { HX[k] < 0 ? A.cropB0.x : A.cropA0.x, HY[k] < 0 ? A.cropB0.y : A.cropA0.y };
        crop_from(e, f, l, HX[k] == 0, HY[k] == 0);
    }
}

// Deja solo lo que hay dentro del recuadro (o del círculo)
static void crop_apply(void)
{
    Element *e = selected();
    if (!e || e->type != EL_IMAGE) { img_tool_stop(); return; }
    Image img;
    if (!img_load(e->asset, &img)) { img_tool_stop(); return; }
    float sx = img.width / e->w, sy = img.height / e->h;
    int x0 = (int)floorf((A.cropA.x + e->w / 2) * sx), y0 = (int)floorf((A.cropA.y + e->h / 2) * sy);
    int x1 = (int)ceilf((A.cropB.x + e->w / 2) * sx), y1 = (int)ceilf((A.cropB.y + e->h / 2) * sy);
    x0 = x0 < 0 ? 0 : x0; y0 = y0 < 0 ? 0 : y0;
    x1 = x1 > img.width ? img.width : x1; y1 = y1 > img.height ? img.height : y1;
    if (x1 - x0 < 2 || y1 - y0 < 2) { UnloadImage(img); toast("El recorte es demasiado pequeño"); return; }
    bool round = A.imgTool == IT_CIRCLE;
    if (!round && x0 == 0 && y0 == 0 && x1 == img.width && y1 == img.height) {
        UnloadImage(img);
        img_tool_stop();
        toast("No has cambiado nada. Mueve las esquinas para recortar.");
        return;
    }
    ImageCrop(&img, (Rectangle){ (float)x0, (float)y0, (float)(x1 - x0), (float)(y1 - y0) });
    if (round) {
        // Lo de fuera del óvalo, transparente (con el borde suave)
        unsigned char *px = (unsigned char *)img.data;
        float rx = img.width / 2.0f, ry = img.height / 2.0f, rmin = fminf(rx, ry);
        for (int y = 0; y < img.height; y++)
            for (int x = 0; x < img.width; x++) {
                float dx = (x + 0.5f - rx) / rx, dy = (y + 0.5f - ry) / ry;
                float d = (sqrtf(dx * dx + dy * dy) - 1) * rmin;   // píxeles fuera del borde
                float k = fmaxf(0, fminf(1, 0.5f - d));
                unsigned char *p = px + ((size_t)y * img.width + x) * 4;
                p[3] = (unsigned char)(p[3] * k);
            }
    }
    int id = asset_add_image(img);
    UnloadImage(img);
    if (id < 0) { toast("No caben más imágenes en este diseño"); return; }
    begin_change();
    e = selected();
    // Recuadro final en medidas del lienzo (ajustado a los píxeles)
    Vector2 la = { x0 / sx - e->w / 2, y0 / sy - e->h / 2 }, lb = { x1 / sx - e->w / 2, y1 / sy - e->h / 2 };
    Vector2 c = to_world(e, (Vector2){ (la.x + lb.x) / 2, (la.y + lb.y) / 2 });
    e->asset = id;
    e->w = lb.x - la.x;
    e->h = lb.y - la.y;
    e->x = c.x - e->w / 2;
    e->y = c.y - e->h / 2;
    e->roundness = round ? 1 : 0;   // el borde de la imagen, redondo también
    img_tool_stop();
    toast(round ? "Recortada en redondo. Ctrl + Z para deshacer." : "Recortada. Ctrl + Z para deshacer.");
}

// ---- Borrador ----

static void eraser_dab(const Element *e, Vector2 l)
{
    int W = g_erImg.width, H = g_erImg.height;
    float sx = W / e->w, sy = H / e->h;
    float px = (l.x + e->w / 2) * sx, py = (l.y + e->h / 2) * sy;
    float rx = fmaxf(0.5f, g_erSize * sx), ry = fmaxf(0.5f, g_erSize * sy);
    int x0 = (int)fmaxf(0, floorf(px - rx)), x1 = (int)fminf(W - 1, ceilf(px + rx));
    int y0 = (int)fmaxf(0, floorf(py - ry)), y1 = (int)fminf(H - 1, ceilf(py + ry));
    unsigned char *d = (unsigned char *)g_erImg.data;
    const unsigned char *o = (const unsigned char *)g_erOrig.data;
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            float dx = (x + 0.5f - px) / rx, dy = (y + 0.5f - py) / ry;
            float r = sqrtf(dx * dx + dy * dy);
            if (r >= 1) continue;
            float k = r < 0.7f ? 1 : (1 - r) / 0.3f;   // el borde del pincel, suave
            size_t i = ((size_t)y * W + x) * 4 + 3;
            if (!g_erRestore) {
                unsigned char na = (unsigned char)(d[i] * (1 - k));
                if (na < d[i]) { d[i] = na; g_erChanged = true; }
            } else {
                unsigned char na = (unsigned char)(o[i] * k);
                if (na > d[i]) { d[i] = na; g_erChanged = true; }
            }
        }
}

static void eraser_line(const Element *e, Vector2 a, Vector2 b)
{
    float len = Vector2Distance(a, b);
    float step = fmaxf(0.5f, g_erSize * 0.3f);
    int n = (int)(len / step) + 1;
    for (int i = 1; i <= n; i++) eraser_dab(e, Vector2Lerp(a, b, (float)i / n));
}

static void eraser_show(void)
{
    if (g_erAsset < 0) return;
    Texture2D *t = &g_assets[g_erAsset].tex;
    if (t->width != g_erImg.width || t->height != g_erImg.height) return;
    UpdateTexture(*t, g_erImg.data);
    GenTextureMipmaps(t);
}

static void eraser_undo(void)
{
    if (g_erUndoN == 0) { toast("No hay más trazos que deshacer"); return; }
    Image prev = g_erUndo[--g_erUndoN];
    UnloadImage(g_erImg);
    g_erImg = prev;
    g_erChanged = true;
    eraser_show();
}

static void eraser_press(Element *e, Vector2 l);

static void eraser_input(Element *e, bool over, Vector2 w)
{
    Vector2 l = to_local(e, w);
    if (over && hit_element(e, w, g_erSize)) SetMouseCursor(MOUSE_CURSOR_CROSSHAIR);
    if (over && !g_erDown && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) eraser_press(e, l);
    if (g_erDown) {
        if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) { g_erDown = false; return; }
        if (Vector2Distance(l, g_erLast) > 0.01f) {
            eraser_line(e, g_erLast, l);
            g_erLast = l;
            eraser_show();
        }
    }
}

static void eraser_press(Element *e, Vector2 l)
{
    {
        if (g_erAsset < 0) {
            // Primer trazo: la imagen borrada es una nueva (Ctrl + Z al terminar vuelve a la original)
            int id = asset_add_image_unique(g_erImg);
            if (id < 0) { toast("No caben más imágenes en este diseño"); return; }
            begin_change();
            e = selected();
            e->asset = id;
            g_erAsset = id;
        }
        if (g_erUndoN == ER_UNDO) { UnloadImage(g_erUndo[0]); memmove(g_erUndo, g_erUndo + 1, sizeof(Image) * (ER_UNDO - 1)); g_erUndoN--; }
        g_erUndo[g_erUndoN++] = ImageCopy(g_erImg);
        g_erDown = true;
        g_erLast = l;
        eraser_dab(e, l);
        eraser_show();
        A.dirty = true;
    }
}

static void img_tool_input(Element *e, bool over, Vector2 w)
{
    if (A.imgTool == IT_ERASE) eraser_input(e, over, w);
    else crop_input(e, over, w);
}

// Triángulo en pantalla sin importar el sentido de los vértices
static void tri_any(Vector2 a, Vector2 b, Vector2 c, Color col)
{
    float cr = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (cr < 0) DrawTriangle(a, b, c, col); else DrawTriangle(a, c, b, col);
}

static void img_tool_draw(const Element *e)
{
#define SCR(v) GetWorldToScreen2D(to_world(e, (v)), A.cam)
    if (A.imgTool == IT_ERASE) {
        Vector2 m = GetMousePosition();
        float r = g_erSize * A.cam.zoom;
        DrawCircleLinesV(m, r, WHITE);
        DrawCircleLinesV(m, r + 1, (Color){ 30, 30, 40, 200 });
        return;
    }
    // Lo que se va a quitar, más oscuro
    Color dark = { 20, 20, 35, 150 };
    float hw = e->w / 2, hh = e->h / 2;
    Vector2 a = A.cropA, b = A.cropB;
    Vector2 strips[4][2] = {
        { { -hw, -hh }, { hw, a.y } }, { { -hw, b.y }, { hw, hh } },
        { { -hw, a.y }, { a.x, b.y } }, { { b.x, a.y }, { hw, b.y } },
    };
    for (int i = 0; i < 4; i++) {
        Vector2 p0 = strips[i][0], p1 = strips[i][1];
        if (p1.x - p0.x < 0.01f || p1.y - p0.y < 0.01f) continue;
        Vector2 q0 = SCR(p0), q1 = SCR(((Vector2){ p1.x, p0.y })), q2 = SCR(p1), q3 = SCR(((Vector2){ p0.x, p1.y }));
        tri_any(q0, q1, q2, dark);
        tri_any(q0, q2, q3, dark);
    }
    Vector2 c = { (a.x + b.x) / 2, (a.y + b.y) / 2 };
    float rx = (b.x - a.x) / 2, ry = (b.y - a.y) / 2;
    if (A.imgTool == IT_CIRCLE) {
        // Las cuatro esquinas que quedan fuera del óvalo
        const int N = 64;
        Vector2 prev = { 0 };
        for (int i = 0; i <= N; i++) {
            float t = (float)i / N * 2 * PI;
            Vector2 p = { c.x + cosf(t) * rx, c.y + sinf(t) * ry };
            if (i > 0) {
                float tm = ((float)i - 0.5f) / N * 2 * PI;
                Vector2 corner = { cosf(tm) >= 0 ? b.x : a.x, sinf(tm) >= 0 ? b.y : a.y };
                tri_any(SCR(corner), SCR(prev), SCR(p), dark);
                DrawLineEx(SCR(prev), SCR(p), 2, WHITE);
            }
            prev = p;
        }
    } else {
        // Líneas de tercios (ayudan a encuadrar)
        Color th = { 255, 255, 255, 110 };
        for (int i = 1; i <= 2; i++) {
            float fx = a.x + (b.x - a.x) * i / 3, fy = a.y + (b.y - a.y) * i / 3;
            DrawLineEx(SCR(((Vector2){ fx, a.y })), SCR(((Vector2){ fx, b.y })), 1, th);
            DrawLineEx(SCR(((Vector2){ a.x, fy })), SCR(((Vector2){ b.x, fy })), 1, th);
        }
    }
    Vector2 corners[4] = { SCR(a), SCR(((Vector2){ b.x, a.y })), SCR(b), SCR(((Vector2){ a.x, b.y })) };
    for (int i = 0; i < 4; i++) DrawLineEx(corners[i], corners[(i + 1) % 4], A.imgTool == IT_CIRCLE ? 1 : 2, A.imgTool == IT_CIRCLE ? (Color){ 255, 255, 255, 150 } : WHITE);
    for (int k = 0; k < 8; k++) {
        if (!crop_handle_on(k)) continue;
        Vector2 s = SCR(crop_handle(k));
        float r = (HX[k] != 0 && HY[k] != 0) ? 8 : 6;
        DrawCircleV(s, r, WHITE);
        DrawCircleLinesV(s, r, COL_ACCENT);
    }
#undef SCR
}

// ---- Ajustes y estilos (como los filtros de las apps de fotos del móvil) ----

static bool img_adjusted(const Element *e)
{
    return e->brightness != 0 || e->contrast != 0 || e->saturation != 0 || e->warmth != 0 || e->sharpness != 0 || e->vignette != 0;
}

typedef struct { const char *name; float b, c, s, w, n, v; } ImgStyle;
static const ImgStyle IMG_STYLES[] = {
    { "Original",        0, 0, 0, 0, 0, 0 },
    { "Vivo",            0.05f, 0.25f, 0.55f, 0.05f, 0.2f, 0 },
    { "Cálido",          0.05f, 0.05f, 0.15f, 0.7f, 0, 0.15f },
    { "Frío",            0, 0.1f, -0.1f, -0.7f, 0, 0 },
    { "Antiguo",         0.05f, -0.2f, -0.45f, 0.55f, -0.2f, 0.5f },
    { "Drama",           -0.05f, 0.55f, -0.25f, 0, 0.7f, 0.55f },
    { "Suave",           0.12f, -0.3f, -0.1f, 0.1f, -0.6f, -0.25f },
    { "Blanco y negro",  0, 0.15f, -1, 0, 0.2f, 0 },
    { "Noir",            -0.08f, 0.65f, -1, 0, 0.4f, 0.7f },
};
#define IMG_STYLE_COUNT ((int)(sizeof(IMG_STYLES) / sizeof(IMG_STYLES[0])))

static void img_apply_style(Element *e, const ImgStyle *st)
{
    e->brightness = st->b; e->contrast = st->c; e->saturation = st->s;
    e->warmth = st->w; e->sharpness = st->n; e->vignette = st->v;
}

// Girar 90 grados (a la derecha) o voltear como en un espejo
static void img_rotate_flip(bool rotate)
{
    Element *e = selected();
    if (!e || e->type != EL_IMAGE || e->locked) return;
    Image img;
    if (!img_load(e->asset, &img)) return;
    if (rotate) ImageRotateCW(&img); else ImageFlipHorizontal(&img);
    int id = asset_add_image(img);
    UnloadImage(img);
    if (id < 0) { toast("No caben más imágenes en este diseño"); return; }
    begin_change();
    e = selected();
    e->asset = id;
    if (rotate) {
        Vector2 c = el_center(e);
        float t = e->w; e->w = e->h; e->h = t;
        e->x = c.x - e->w / 2;
        e->y = c.y - e->h / 2;
    }
}

// ---- Tamaño y peso: menos píxeles y JPG para usarla en una web, mandarla, etc. ----

static int g_wtWidth;          // ancho elegido en píxeles (0 = el de la imagen)
static float g_wtQuality = 80; // calidad del JPG
static bool g_wtPng;           // PNG (mantiene lo transparente) en vez de JPG
static int g_wtBytes = -1;     // lo que pesará (calculado)
static char g_wtKey[200];
static double g_wtChanged;

// La imagen tal como se ve (recorte, brillo, estilo...) con ese ancho
static Image img_render_alone(const Element *e, int tw)
{
    int th = (int)roundf(tw * e->h / e->w);
    if (th < 1) th = 1;
    Document *tmp = (Document *)calloc(1, sizeof(Document));
    if (!tmp) return (Image){ 0 };
    doc_init(tmp, tw, th, BLANK);
    Element c = *e;
    c.strokeW *= tw / e->w;
    c.x = 0; c.y = 0; c.w = (float)tw; c.h = (float)th;
    c.rotation = 0;
    c.visible = true;
    tmp->el[0] = c;
    tmp->count = 1;
    Image img = render_to_image(tmp, 1.0f);
    free(tmp);
    return img;
}

static unsigned char *img_encode(const Element *e, int tw, bool png, int quality, int *size)
{
    Image img = img_render_alone(e, tw);
    if (!img.data) return NULL;
    unsigned char *out = NULL;
    if (png) {
        unsigned char *m = ExportImageToMemory(img, ".png", size);
        if (m) { out = (unsigned char *)malloc(*size); memcpy(out, m, *size); MemFree(m); }
    } else out = jpeg_encode(img, quality, size);
    UnloadImage(img);
    return out;
}

static int img_pixels_w(const Element *e)
{
    return (e->asset >= 0 && e->asset < g_assetCount) ? g_assets[e->asset].w : (int)e->w;
}

static void weight_text(int bytes, char *out, int max)
{
    if (bytes < 0) snprintf(out, max, "calculando...");
    else if (bytes < 1024 * 1024) snprintf(out, max, "%d KB", (bytes + 1023) / 1024);
    else snprintf(out, max, "%.1f MB", bytes / (1024.0 * 1024.0));
}

static void weight_save_file(void)
{
    Element *e = selected();
    if (!e || e->type != EL_IMAGE) return;
    int tw = g_wtWidth > 0 ? g_wtWidth : img_pixels_w(e);
    char def[300];
    snprintf(def, sizeof(def), "%s%s", e->text[0] ? e->text : "Imagen", g_wtPng ? ".png" : ".jpg");
    const char *p = plat_save_dialog(g_wtPng ? "Guardar imagen PNG" : "Guardar imagen JPG", def, g_wtPng ? FILE_KIND_PNG : FILE_KIND_JPG);
    if (!p) return;
    char path[2048];
    strncpy(path, p, sizeof(path) - 1);
    path[sizeof(path) - 1] = 0;
    if (!IsFileExtension(path, g_wtPng ? ".png;.PNG" : ".jpg;.jpeg;.JPG;.JPEG")) strncat(path, g_wtPng ? ".png" : ".jpg", sizeof(path) - strlen(path) - 1);
    int size = 0;
    unsigned char *data = img_encode(e, tw, g_wtPng, (int)g_wtQuality, &size);
    bool ok = data && plat_write_file(path, data, size);
    free(data);
    char msg[400], w[32];
    weight_text(size, w, sizeof(w));
    if (ok) snprintf(msg, sizeof(msg), "Guardada: %s (%s)", GetFileName(path), w);
    else snprintf(msg, sizeof(msg), "No se ha podido guardar la imagen");
    toast(msg);
}

// Deja la imagen del diseño con menos píxeles (el archivo .lienzo pesa menos)
static void weight_reduce_in_design(void)
{
    Element *e = selected();
    if (!e || e->type != EL_IMAGE) return;
    Image img;
    if (!img_load(e->asset, &img)) return;
    int tw = g_wtWidth;
    if (tw <= 0 || tw >= img.width) { UnloadImage(img); return; }
    ImageResize(&img, tw, (int)fmaxf(1, roundf((float)img.height * tw / img.width)));
    int id = asset_add_image(img);
    char msg[120];
    snprintf(msg, sizeof(msg), "La imagen del diseño ahora tiene %d × %d píxeles", img.width, img.height);
    UnloadImage(img);
    if (id < 0) { toast("No caben más imágenes en este diseño"); return; }
    begin_change();
    selected()->asset = id;
    g_wtWidth = 0;
    toast(msg);
}

static void draw_weight_popup(Rectangle *rr)
{
    Element *e = selected();
    if (!e || e->type != EL_IMAGE) { A.popup = POP_NONE; return; }
    Rectangle r = popup_place(A.popupAnchor, 470, 320);
    *rr = r;
    popup_card(r);
    int W = img_pixels_w(e), H = (e->asset >= 0 && e->asset < g_assetCount) ? g_assets[e->asset].h : (int)e->h;
    if (g_wtWidth >= W) g_wtWidth = 0;
    int tw = g_wtWidth > 0 ? g_wtWidth : W;
    int th = (int)roundf(tw * e->h / e->w);
    ui_text_bold("Tamaño y peso de la imagen", r.x + 18, r.y + 14, 18, COL_TEXT);
    char t[160];
    snprintf(t, sizeof(t), "Ahora tiene %d × %d píxeles", W, H);
    ui_text(t, r.x + 18, r.y + 44, 15, COL_MUTED);
    // Ancho
    ui_text("Ancho", r.x + 18, r.y + 80, 17, COL_TEXT);
    static const int opts[] = { 0, 1920, 1280, 800, 480, 240 };
    float x = r.x + 90, y = r.y + 72;
    for (int i = 0; i < 6; i++) {
        if (opts[i] && opts[i] >= W) continue;
        char lb[32];
        if (opts[i]) snprintf(lb, sizeof(lb), "%d", opts[i]); else snprintf(lb, sizeof(lb), "Igual");
        float bw = ui_text_width(lb, 17) + 22;
        if (x + bw > r.x + r.width - 18) { x = r.x + 90; y += 42; }
        Rectangle b = { x, y, bw, 34 };
        bool act = g_wtWidth == opts[i];
        if (act) DrawRectangleRounded(b, 0.25f, 6, COL_ACCENT_LT);
        if (ui_button(b, lb, BTN_GHOST)) g_wtWidth = opts[i];
        if (act) ui_text_center(lb, b, 17, COL_ACCENT);
        x += bw + 4;
    }
    y += 50;
    ui_text("Tipo", r.x + 18, y + 8, 17, COL_TEXT);
    const char *fm[2] = { "JPG (pesa poco)", "PNG (con transparencia)" };
    x = r.x + 90;
    for (int i = 0; i < 2; i++) {
        float bw = ui_text_width(fm[i], 17) + 22;
        Rectangle b = { x, y, bw, 34 };
        bool act = g_wtPng == (i == 1);
        if (act) DrawRectangleRounded(b, 0.25f, 6, COL_ACCENT_LT);
        if (ui_button(b, fm[i], BTN_GHOST)) g_wtPng = i == 1;
        if (act) ui_text_center(fm[i], b, 17, COL_ACCENT);
        x += bw + 4;
    }
    y += 50;
    if (!g_wtPng) {
        ui_text("Calidad", r.x + 18, y, 17, COL_TEXT);
        char q[16];
        snprintf(q, sizeof(q), "%.0f", g_wtQuality);
        ui_text(q, r.x + r.width - 18 - ui_text_width(q, 17), y, 17, COL_ACCENT);
        ui_slider(50, (Rectangle){ r.x + 100, y + 6, r.width - 160, 12 }, &g_wtQuality, 30, 95);
        g_wtQuality = roundf(g_wtQuality);
    } else ui_text("El PNG guarda lo transparente, pero pesa más.", r.x + 18, y, 15, COL_MUTED);
    y += 40;
    // Lo que pesará: se calcula un momento después de cambiar algo
    char key[200];
    snprintf(key, sizeof(key), "%d %d %d %d %.3f %.3f %.3f %.3f %.3f %.3f %.0f %.0f", e->asset, tw, g_wtPng, (int)g_wtQuality,
             e->brightness, e->contrast, e->saturation, e->warmth, e->sharpness, e->vignette, e->w, e->h);
    if (strcmp(key, g_wtKey) != 0) { strcpy(g_wtKey, key); g_wtBytes = -1; g_wtChanged = GetTime(); }
    if (g_wtBytes < 0 && GetTime() - g_wtChanged > 0.25 && !IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
        int size = 0;
        unsigned char *d = img_encode(e, tw, g_wtPng, (int)g_wtQuality, &size);
        free(d);
        g_wtBytes = d ? size : 0;
    }
    char wt[32];
    weight_text(g_wtBytes, wt, sizeof(wt));
    snprintf(t, sizeof(t), "Quedará de %d × %d px y pesará %s", tw, th, wt);
    ui_text_bold(t, r.x + 18, y, 17, COL_TEXT);
    y = r.y + r.height - 54;
    if (ui_button((Rectangle){ r.x + 18, y, 210, 38 }, "Guardar como archivo...", BTN_PRIMARY)) { A.popup = POP_NONE; weight_save_file(); return; }
    if (ui_button_enabled((Rectangle){ r.x + 236, y, r.width - 254, 38 }, "Reducir en el diseño", BTN_NORMAL, g_wtWidth > 0)) { A.popup = POP_NONE; weight_reduce_in_design(); return; }
}

// ---- Unir varios objetos en una sola imagen ----

static void cmd_merge(void)
{
    if (g_multiN < 2) return;
    Rectangle b = multi_bounds();
    if (b.width < 1 || b.height < 1) return;
    // Con el detalle de la imagen más nítida (sin pasar de 2400 píxeles)
    float scale = 1;
    for (int i = 0; i < A.doc.count; i++) {
        const Element *e = &A.doc.el[i];
        if (g_multi[i] && e->type == EL_IMAGE && e->asset >= 0 && e->asset < g_assetCount && e->w > 0)
            scale = fmaxf(scale, g_assets[e->asset].w / e->w);
    }
    scale = fminf(scale, 2400.0f / fmaxf(b.width, b.height));
    Document *tmp = (Document *)calloc(1, sizeof(Document));
    if (!tmp) return;
    int w = (int)ceilf(b.width), h = (int)ceilf(b.height);
    doc_init(tmp, w, h, BLANK);
    int top = -1;
    for (int i = 0; i < A.doc.count; i++) {
        if (!g_multi[i]) continue;
        Element c = A.doc.el[i];
        c.x -= b.x;
        c.y -= b.y;
        tmp->el[tmp->count++] = c;
        top = i;
    }
    Image img = render_to_image(tmp, scale);
    free(tmp);
    int id = asset_add_image(img);
    UnloadImage(img);
    if (id < 0) { toast("No caben más imágenes en este diseño"); return; }
    begin_change();
    int target = top - (g_multiN - 1);
    for (int i = A.doc.count - 1; i >= 0; i--) if (g_multi[i]) doc_remove(&A.doc, i);
    multi_clear();
    Element *n = doc_add(&A.doc, EL_IMAGE);
    if (!n) return;
    n->asset = id;
    n->x = b.x;
    n->y = b.y;
    n->w = (float)w;
    n->h = (float)h;
    n->fill = WHITE;
    n->stroke = WHITE;
    snprintf(n->text, TEXT_MAX, "Imagen unida");
    int ni = doc_move_layer(&A.doc, A.doc.count - 1, target - (A.doc.count - 1));
    A.sel = -1;
    select_index(ni);
    toast("Ahora es una sola imagen. Si te has equivocado, pulsa Ctrl + Z.");
}

// ---- Editar texto de la imagen: leer las letras (OCR), borrarlas y poner un texto igual ----

typedef struct { float x, y, w, h; char text[400]; } OcrLine;

// Una "palabra" de un solo signo que no es número ni una palabra de una letra (a, e, o, u, y)
static bool ocr_junk(const char *t)
{
    int cp = 0, bytes = 0;
    // Solo rayas, puntos u otros signos (por ejemplo "————" de una línea dibujada)
    bool letters = false;
    for (const char *q = t; *q;) {
        int b = 0, c = GetCodepoint(q, &b);
        q += b > 0 ? b : 1;
        if ((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= 0xC0 && c <= 0x24F && c != 0xD7 && c != 0xF7)) { letters = true; break; }
    }
    if (!letters) return true;
    cp = GetCodepoint(t, &bytes);
    if (t[bytes] != 0) return false;
    if (cp >= '0' && cp <= '9') return false;
    if (cp < 128 && strchr("aeouyAEOUY", cp)) return false;
    return true;
}

static char g_ocrError[300];

// Lee las letras de una zona de la imagen. Una zona grande se parte en trozos que se
// solapan (el lector de Windows no admite imágenes de más de unos 2600 px y lee mejor las
// letras grandes); luego se juntan las palabras en renglones.
typedef struct { int x, y, w, h, tile, line; char t[120]; } OcrWord;

static int run_ocr(Image src, int x0, int y0, int x1, int y1, OcrLine *lines, int max)
{
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > src.width) x1 = src.width;
    if (y1 > src.height) y1 = src.height;
    if (x1 - x0 < 4 || y1 - y0 < 4) return 0;
    int rw = x1 - x0, rh = y1 - y0;
    // Trozos de como mucho TILE px que se solapan OVER px
    const int TILE = 1100, OVER = 300;
    int nx = rw <= TILE ? 1 : 1 + (rw - TILE + (TILE - OVER) - 1) / (TILE - OVER);
    int ny = rh <= TILE ? 1 : 1 + (rh - TILE + (TILE - OVER) - 1) / (TILE - OVER);
    if (nx * ny > 24) { nx = nx > 4 ? 4 : nx; ny = ny > 6 ? 6 : ny; }
    int tw = nx == 1 ? rw : (rw + (nx - 1) * OVER + nx - 1) / nx;
    int th = ny == 1 ? rh : (rh + (ny - 1) * OVER + ny - 1) / ny;
    int ntiles = nx * ny;
    // Fondo para lo transparente: blanco, salvo que las letras sean claras (por ejemplo, la
    // parte blanca de un dibujo SVG por colores): entonces negro, o no se verían
    unsigned char flat = 255;
    {
        Image tmp = ImageFromImage(src, (Rectangle){ (float)x0, (float)y0, (float)rw, (float)rh });
        ImageFormat(&tmp, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
        const unsigned char *q = (const unsigned char *)tmp.data;
        long clear = 0, ink = 0;
        double lum = 0;
        for (int i = 0; i < tmp.width * tmp.height; i++) {
            if (q[i * 4 + 3] < 40) { clear++; continue; }
            if (q[i * 4 + 3] < 200) continue;
            lum += 0.299 * q[i * 4] + 0.587 * q[i * 4 + 1] + 0.114 * q[i * 4 + 2];
            ink++;
        }
        if (clear > (long)tmp.width * tmp.height / 20 && ink > 0 && lum / ink > 150) flat = 0;
        UnloadImage(tmp);
    }
    static char paths[24][1200];
    const char *pp[24];
    int tx0[24], ty0[24], tx1[24], ty1[24];
    float ups[24];
    int made = 0;
    for (int j = 0; j < ny; j++)
        for (int i = 0; i < nx; i++) {
            int k = j * nx + i;
            int ax = x0 + (nx == 1 ? 0 : i * (rw - tw) / (nx - 1));
            int ay = y0 + (ny == 1 ? 0 : j * (rh - th) / (ny - 1));
            int bw = tw < rw ? tw : rw, bh = th < rh ? th : rh;
            tx0[k] = ax; ty0[k] = ay; tx1[k] = ax + bw; ty1[k] = ay + bh;
            Image crop = ImageFromImage(src, (Rectangle){ (float)ax, (float)ay, (float)bw, (float)bh });
            // El lector va mejor con letras grandes
            float up = 1;
            if (crop.height < 400) up = fminf(3.0f, 400.0f / crop.height);
            else up = 2;
            float big = (float)(crop.width > crop.height ? crop.width : crop.height);
            if (big * up > 2500) up = 2500 / big;
            if (up < 1) up = 1;
            ups[k] = up;
            if (fabsf(up - 1) > 0.01f) ImageResize(&crop, (int)(crop.width * up), (int)(crop.height * up));
            ImageFormat(&crop, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
            // Sin transparencia (el lector se lía con ella)
            unsigned char *px = (unsigned char *)crop.data;
            for (int q = 0; q < crop.width * crop.height; q++) {
                float a = px[q * 4 + 3] / 255.0f;
                for (int c = 0; c < 3; c++) px[q * 4 + c] = (unsigned char)(px[q * 4 + c] * a + flat * (1 - a));
                px[q * 4 + 3] = 255;
            }
#if defined(_WIN32)
            snprintf(paths[k], sizeof(paths[k]), "%s\\lector%d.png", plat_data_dir(), k);
#else
            snprintf(paths[k], sizeof(paths[k]), "%s/lector%d.png", plat_data_dir(), k);
#endif
            int size = 0;
            unsigned char *png = ExportImageToMemory(crop, ".png", &size);
            UnloadImage(crop);
            if (!png) continue;
            plat_write_file(paths[k], png, size);
            MemFree(png);
            pp[k] = paths[k];
            made++;
        }
    if (made < ntiles) { for (int k = 0; k < ntiles; k++) plat_delete_file(paths[k]); return 0; }
    static char out[262144];
    bool ok = plat_ocr(pp, ntiles, out, sizeof(out));
    for (int k = 0; k < ntiles; k++) plat_delete_file(paths[k]);
    g_ocrError[0] = 0;
    if (!ok) {
        snprintf(g_ocrError, sizeof(g_ocrError), "%s", strncmp(out, "ERROR ", 6) == 0 ? out + 6 : out[0] ? out : "sin respuesta");
        for (char *q = g_ocrError; *q; q++) if (*q == '\r' || *q == '\n') *q = ' ';
        return 0;
    }
    // Palabras, ya en píxeles de la imagen. De cada trozo solo nos quedamos con las palabras
    // cuyo centro cae en su parte "propia" (sin la mitad del solape), para no repetirlas.
    static OcrWord words[3000];
    int nw = 0, tile = -1;
    for (char *l = out; *l && nw < 3000;) {
        char *nl = strchr(l, '\n');
        if (nl) *nl = 0;
        if (l[0] == '#') tile = atoi(l + 1);
        else if (tile >= 0 && tile < ntiles) {
            OcrWord wd;
            char *tab = strchr(l, '\t');
            if (tab && sscanf(l, "%d %d %d %d %d", &wd.line, &wd.x, &wd.y, &wd.w, &wd.h) == 5 && wd.w > 0 && wd.h > 0) {
                char *t = tab + 1;
                while (*t == ' ') t++;
                int len = (int)strlen(t);
                while (len > 0 && (t[len - 1] == ' ' || t[len - 1] == '\r')) t[--len] = 0;
                float up = ups[tile];
                wd.x = (int)(tx0[tile] + wd.x / up); wd.y = (int)(ty0[tile] + wd.y / up);
                wd.w = (int)(wd.w / up + 0.5f); wd.h = (int)(wd.h / up + 0.5f);
                wd.tile = tile;
                float cx = wd.x + wd.w / 2.0f, cy = wd.y + wd.h / 2.0f;
                int ti = tile % nx, tj = tile / nx;
                float cx0 = ti > 0 ? tx0[tile] + OVER / 2.0f : -1e9f, cx1 = ti < nx - 1 ? tx1[tile] - OVER / 2.0f : 1e9f;
                float cy0 = tj > 0 ? ty0[tile] + OVER / 2.0f : -1e9f, cy1 = tj < ny - 1 ? ty1[tile] - OVER / 2.0f : 1e9f;
                if (len > 0 && cx >= cx0 && cx < cx1 && cy >= cy0 && cy < cy1) {
                    snprintf(wd.t, sizeof(wd.t), "%s", t);
                    words[nw++] = wd;
                }
            }
        }
        if (!nl) break;
        l = nl + 1;
    }
    // Renglones: las palabras de un mismo renglón del lector (y del mismo trozo)
    int n = 0;
    for (int i = 0; i < nw && n < max;) {
        int j = i;
        while (j < nw && words[j].line == words[i].line && words[j].tile == words[i].tile) j++;
        // Fuera las marcas sueltas al principio o al final del renglón (trocitos de un dibujo
        // o de un círculo que el lector confunde con una letra)
        int a0 = i, a1 = j;
        while (a0 < a1 && ocr_junk(words[a0].t)) a0++;
        while (a1 > a0 && ocr_junk(words[a1 - 1].t)) a1--;
        // Palabras de un tamaño muy distinto al resto del renglón, en las puntas: son de otro
        // texto que está al lado (por ejemplo, una frase pequeña junto a un título)
        if (a1 - a0 >= 3) {
            int hs[64], nh = 0;
            for (int k = a0; k < a1 && nh < 64; k++) hs[nh++] = words[k].h;
            for (int x = 1; x < nh; x++) { int v = hs[x], y = x - 1; while (y >= 0 && hs[y] > v) { hs[y + 1] = hs[y]; y--; } hs[y + 1] = v; }
            float med = (float)hs[nh / 2];
            while (a1 - a0 > 1 && (words[a1 - 1].h < med * 0.55f || words[a1 - 1].h > med * 1.8f)) a1--;
            while (a1 - a0 > 1 && (words[a0].h < med * 0.55f || words[a0].h > med * 1.8f)) a0++;
            // Y lo que está muy separado del resto (otro texto en la misma fila)
            for (int k = a0 + 1; k < a1; k++)
                if (words[k].x - (words[k - 1].x + words[k - 1].w) > med * 2.5f) {
                    // Nos quedamos con el lado que tiene más letras
                    int left = 0, right = 0;
                    for (int q = a0; q < k; q++) left += (int)strlen(words[q].t);
                    for (int q = k; q < a1; q++) right += (int)strlen(words[q].t);
                    if (left >= right) a1 = k; else a0 = k;
                    break;
                }
        }
        if (a1 > a0) {
            int bx0 = 1 << 30, by0 = 1 << 30, bx1 = -(1 << 30), by1 = -(1 << 30);
            lines[n].text[0] = 0;
            for (int k = a0; k < a1; k++) {
                if (words[k].x < bx0) bx0 = words[k].x;
                if (words[k].y < by0) by0 = words[k].y;
                if (words[k].x + words[k].w > bx1) bx1 = words[k].x + words[k].w;
                if (words[k].y + words[k].h > by1) by1 = words[k].y + words[k].h;
                if (k > a0) strncat(lines[n].text, " ", sizeof(lines[n].text) - strlen(lines[n].text) - 1);
                strncat(lines[n].text, words[k].t, sizeof(lines[n].text) - strlen(lines[n].text) - 1);
            }
            lines[n].x = (float)bx0; lines[n].y = (float)by0;
            lines[n].w = (float)(bx1 - bx0); lines[n].h = (float)(by1 - by0);
            n++;
        }
        i = j;
    }
    // Renglones partidos entre dos trozos: si están a la misma altura y casi pegados, uno solo
    for (bool merged = true; merged;) {
        merged = false;
        for (int i = 0; i < n && !merged; i++)
            for (int j = 0; j < n && !merged; j++) {
                if (i == j) continue;
                OcrLine *A1 = &lines[i], *B1 = &lines[j];
                if (B1->x < A1->x) continue;
                float h = fmaxf(A1->h, B1->h);
                float gap = B1->x - (A1->x + A1->w);
                bool sameRow = fabsf((A1->y + A1->h / 2) - (B1->y + B1->h / 2)) < h * 0.3f && fminf(A1->h, B1->h) > h * 0.7f;
                if (!sameRow || gap > h * 0.9f) continue;
                if (gap < -h * 0.3f) {
                    // Se pisan: es la misma palabra leída en los dos trozos; nos quedamos con la más larga
                    if (strlen(B1->text) > strlen(A1->text)) *A1 = *B1;
                } else {
                    float nx1 = fmaxf(A1->x + A1->w, B1->x + B1->w);
                    float ny0 = fminf(A1->y, B1->y), ny1 = fmaxf(A1->y + A1->h, B1->y + B1->h);
                    strncat(A1->text, " ", sizeof(A1->text) - strlen(A1->text) - 1);
                    strncat(A1->text, B1->text, sizeof(A1->text) - strlen(A1->text) - 1);
                    A1->w = nx1 - A1->x; A1->y = ny0; A1->h = ny1 - ny0;
                }
                lines[j] = lines[n - 1];
                n--;
                merged = true;
            }
    }
    // De arriba abajo
    for (int i = 1; i < n; i++) {
        OcrLine t = lines[i];
        int k = i - 1;
        while (k >= 0 && lines[k].y > t.y) { lines[k + 1] = lines[k]; k--; }
        lines[k + 1] = t;
    }
    return n;
}

// Busca entre nuestras fuentes la que dibuja ese texto con una forma más parecida a la de la
// imagen. mask: transparencia de las letras recortadas (mw x mh). Devuelve la fuente, y en
// size / topOff el tamaño y lo que queda por encima de las letras.
// Rasgos de la forma de un texto, que no dependen de que cada letra caiga en el mismo sitio:
// cuánta tinta hay en cada altura (dónde quedan las minúsculas, mayúsculas y remates) y lo
// largos que son los trazos en horizontal y en vertical (grosor de palos, contraste, serifas)
#define FEAT_H 48
#define FEAT_ROWS 24
#define FEAT_RUNS 16
#define FEAT_CH 8
#define FEAT_CW 160
typedef struct { float aspect, ink; float rows[FEAT_ROWS]; float hr[FEAT_RUNS], vr[FEAT_RUNS]; float coarse[FEAT_CH * FEAT_CW]; } ShapeFeat;

static void shape_features(const float *orig, int ow, int sh, int cw, ShapeFeat *f)
{
    memset(f, 0, sizeof(*f));
    // Quitamos las columnas vacías (huecos entre letras y palabras): así un texto con las
    // letras muy separadas se compara igual que uno con las letras juntas
    float *src = (float *)malloc(sizeof(float) * ow * sh);
    int sw = 0;
    for (int x = 0; x < ow; x++) {
        float mx = 0;
        for (int y = 0; y < sh; y++) mx = fmaxf(mx, orig[y * ow + x]);
        if (mx < 0.25f) continue;
        for (int y = 0; y < sh; y++) src[y * ow + sw] = orig[y * ow + x];
        sw++;
    }
    if (sw < 2) { free(src); return; }
    // (src sigue teniendo filas de ow de ancho; copiamos a filas de sw)
    for (int y = 1; y < sh; y++) memmove(src + y * sw, src + y * ow, sizeof(float) * sw);
    f->aspect = (float)sw / sh;
    int H = FEAT_H, W = (int)(FEAT_H * f->aspect + 0.5f);
    if (W < 4) W = 4;
    if (W > 2400) W = 2400;
    float *g = (float *)calloc((size_t)W * H, sizeof(float));
    float *cnt = (float *)calloc((size_t)W * H, sizeof(float));
    // Reducir por medias (o ampliar repitiendo) a FEAT_H de alto
    for (int y = 0; y < sh; y++)
        for (int x = 0; x < sw; x++) {
            int gi = (y * H / sh) * W + x * W / sw;
            g[gi] += src[y * sw + x];
            cnt[gi] += 1;
        }
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int i = y * W + x;
            if (cnt[i] > 0) g[i] /= cnt[i];
            else {
                int sx = x * sw / W, sy = y * sh / H;
                g[i] = src[sy * sw + sx];
            }
        }
    free(cnt);
    float total = 0;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            total += g[y * W + x];
            f->rows[y * FEAT_ROWS / H] += g[y * W + x];
        }
    f->ink = total / ((float)W * H);
    for (int i = 0; i < FEAT_ROWS; i++) f->rows[i] /= total > 0 ? total : 1;
    // Trazos: tramos seguidos de tinta (más de la mitad) por filas y por columnas
    float hs = 0, vs = 0;
    for (int y = 0; y < H; y++) {
        int run = 0;
        for (int x = 0; x <= W; x++) {
            if (x < W && g[y * W + x] > 0.5f) run++;
            else if (run) { int b = run < FEAT_RUNS ? run : FEAT_RUNS - 1; f->hr[b] += run; hs += run; run = 0; }
        }
    }
    for (int x = 0; x < W; x++) {
        int run = 0;
        for (int y = 0; y <= H; y++) {
            if (y < H && g[y * W + x] > 0.5f) run++;
            else if (run) { int b = run < FEAT_RUNS ? run : FEAT_RUNS - 1; f->vr[b] += run; vs += run; run = 0; }
        }
    }
    for (int i = 0; i < FEAT_RUNS; i++) { f->hr[i] /= hs > 0 ? hs : 1; f->vr[i] /= vs > 0 ? vs : 1; }
    // Rejilla gruesa (unas pocas celdas por letra) estirada a la caja del texto: dónde hay
    // letras altas, bajas, huecos entre palabras... sin exigir que cada trazo coincida
    {
        float cc[FEAT_CH * FEAT_CW] = { 0 }, cn[FEAT_CH * FEAT_CW] = { 0 };
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++) {
                int ci = (y * FEAT_CH / H) * FEAT_CW + x * cw / W;
                cc[ci] += g[y * W + x];
                cn[ci] += 1;
            }
        for (int i = 0; i < FEAT_CH * FEAT_CW; i++) f->coarse[i] = cn[i] > 0 ? cc[i] / cn[i] : 0;
    }
    free(g);
    free(src);
}

// Parecido de dos histogramas (1 = iguales); se suaviza un poco para tolerar un píxel de diferencia
static float hist_match(const float *a, const float *b, int n)
{
    float s = 0;
    for (int i = 0; i < n; i++) {
        float aa = a[i] * 0.5f + (i > 0 ? a[i - 1] : 0) * 0.25f + (i < n - 1 ? a[i + 1] : 0) * 0.25f;
        float bb = b[i] * 0.5f + (i > 0 ? b[i - 1] : 0) * 0.25f + (i < n - 1 ? b[i + 1] : 0) * 0.25f;
        s += fminf(aa, bb);
    }
    return s;
}

static float shape_similarity(const ShapeFeat *a, const ShapeFeat *b, float *parts)
{
    float ar = fminf(a->aspect, b->aspect) / fmaxf(a->aspect, b->aspect);
    float ink = (a->ink > 0 && b->ink > 0) ? fminf(a->ink, b->ink) / fmaxf(a->ink, b->ink) : 0;
    float rows = hist_match(a->rows, b->rows, FEAT_ROWS);
    float hr = hist_match(a->hr, b->hr, FEAT_RUNS), vr = hist_match(a->vr, b->vr, FEAT_RUNS);
    float inter = 0, uni = 0;
    for (int i = 0; i < FEAT_CH * FEAT_CW; i++) { inter += fminf(a->coarse[i], b->coarse[i]); uni += fmaxf(a->coarse[i], b->coarse[i]); }
    float layout = uni > 0 ? inter / uni : 0;
    if (parts) { parts[0] = ar; parts[1] = ink; parts[2] = rows; parts[3] = hr; parts[4] = vr; parts[5] = layout; }
    return ar * 0.2f + ink * 0.1f + rows * 0.15f + hr * 0.15f + vr * 0.15f + layout * 0.25f;
}

// Elige la fuente que, escribiendo el mismo texto, deja una forma más parecida a la de la imagen
static int match_font_shape(const char *text, const unsigned char *mask, int mw, int mh, float *size, float *topOff, float *inkW)
{
    int best = 0;
    float bestScore = -1;
    *size = mh / 0.75f;
    *topOff = 0;
    // ¿Está casi todo en mayúsculas?
    int upper = 0, lower = 0;
    for (const char *q = text; *q;) {
        int bytes = 0, cp = GetCodepoint(q, &bytes);
        q += bytes > 0 ? bytes : 1;
        if ((cp >= 'A' && cp <= 'Z') || (cp >= 0xC0 && cp <= 0xDE)) upper++;
        else if ((cp >= 'a' && cp <= 'z') || (cp >= 0xDF && cp <= 0xFF)) lower++;
    }
    bool caps = upper > 0 && upper >= 4 * lower;
    float *src = (float *)malloc(sizeof(float) * mw * mh);
    for (int i = 0; i < mw * mh; i++) src[i] = mask[i] / 255.0f;
    ShapeFeat target, cf;
    // Rejilla gruesa: unas dos celdas por cada letra de alto
    shape_features(src, mw, mh, FEAT_CW, &target);
    int cw = (int)(target.aspect * FEAT_CH * 0.35f + 0.5f);
    if (cw < 2) cw = 2;
    if (cw > FEAT_CW) cw = FEAT_CW;
    shape_features(src, mw, mh, cw, &target);
    free(src);
#if defined(LIENZO_TESTS)
    if (getenv("LIENZO_DEBUG_FONTS")) {
        Image dm = GenImageColor(mw, mh, BLACK);
        for (int y = 0; y < mh; y++) for (int x = 0; x < mw; x++) { unsigned char v = mask[y * mw + x]; ImageDrawPixel(&dm, x, y, (Color){ v, v, v, 255 }); }
        ExportImage(dm, "debug_mascara.png");
        UnloadImage(dm);
    }
#endif
    for (int fi = 0; fi < g_fontCount; fi++) {
        Font f = font_get(fi);
        if (f.texture.id == 0 || g_fonts[fi].failed) continue;
        // Del mismo alto que en la imagen, para que el grosor de los trazos se compare bien
        const float S = 100;
        Image im = ImageTextEx(f, text, S, S * 0.02f, WHITE);
        if (!im.data) continue;
        ImageFormat(&im, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
        unsigned char *p = (unsigned char *)im.data;
        int x0 = im.width, y0 = im.height, x1 = -1, y1 = -1;
        for (int y = 0; y < im.height; y++)
            for (int x = 0; x < im.width; x++)
                if (p[(y * im.width + x) * 4 + 3] > 100) {
                    if (x < x0) x0 = x;
                    if (x > x1) x1 = x;
                    if (y < y0) y0 = y;
                    if (y > y1) y1 = y;
                }
        if (x1 < 0) { UnloadImage(im); continue; }
        int rw = x1 - x0 + 1, rh = y1 - y0 + 1;
        float *cand = (float *)malloc(sizeof(float) * rw * rh);
        for (int y = 0; y < rh; y++)
            for (int x = 0; x < rw; x++) cand[y * rw + x] = p[((y0 + y) * im.width + x0 + x) * 4 + 3] / 255.0f;
        shape_features(cand, rw, rh, cw, &cf);
        free(cand);
        float parts[6];
        float score = shape_similarity(&target, &cf, parts);
        // Las letras de caligrafía (unidas) casi nunca van en carteles con textos normales, y
        // menos en mayúsculas: solo ganan si se parecen claramente más
        static const char *SCRIPTS[] = { "Satisfy", "Great Vibes", "Dancing Script", "Pacifico", "Lobster", "Manuscrita" };
        for (size_t k = 0; k < sizeof(SCRIPTS) / sizeof(SCRIPTS[0]); k++)
            if (strcmp(font_name(fi), SCRIPTS[k]) == 0) score -= caps ? 0.08f : 0.04f;
#if defined(LIENZO_TESTS)
        if (getenv("LIENZO_DEBUG_FONTS")) printf("  %-22s ar %.3f ink %.3f filas %.3f horiz %.3f vert %.3f forma %.3f = %.3f\n", font_name(fi), parts[0], parts[1], parts[2], parts[3], parts[4], parts[5], score);
#endif
        if (score > bestScore) {
            bestScore = score;
            best = fi;
            *size = S * mh / rh;
            *topOff = y0 * (*size / S);
            *inkW = rw * (*size / S);
        }
        UnloadImage(im);
    }
    return best;
}

// Caja para borrar un renglón: un poco más grande que las letras, pero sin meterse en los
// renglones de arriba y de abajo (si no, el borde de la caja cogería sus letras como fondo)
static void line_box(const OcrLine *lines, int n, int i, int *x0, int *y0, int *x1, int *y1)
{
    float pad = lines[i].h * 0.3f + 2, padY = lines[i].h * 0.06f + 1;
    float top = lines[i].y - padY, bottom = lines[i].y + lines[i].h + padY;
    for (int j = 0; j < n; j++) {
        if (j == i) continue;
        // Solo si se tocan en horizontal
        if (lines[j].x > lines[i].x + lines[i].w || lines[j].x + lines[j].w < lines[i].x) continue;
        float jb = lines[j].y + lines[j].h, jt = lines[j].y;
        if (jb <= lines[i].y + lines[i].h * 0.5f && jb + 1 > top) top = fminf(lines[i].y, jb + 1);
        if (jt >= lines[i].y + lines[i].h * 0.5f && jt - 1 < bottom) bottom = fmaxf(lines[i].y + lines[i].h, jt - 1);
    }
    *x0 = (int)(lines[i].x - pad); *y0 = (int)top;
    *x1 = (int)(lines[i].x + lines[i].w + pad); *y1 = (int)bottom;
}

// Borra de la imagen los renglones leídos y pone en su sitio un texto igual que se puede
// cambiar. src es la imagen del elemento (se libera aquí). Devuelve el texto nuevo o -1.
static int convert_text_lines(int index, Image src, const OcrLine *lines, int n)
{
    Element *e = &A.doc.el[index];
    // Borrar cada renglón por separado (así no se tocan los dibujos de alrededor)
    Image work = ImageCopy(src);
    Color main = BLACK;
    bool gotColor = false;
    int longest = 0;
    unsigned char *mask = NULL;
    int mw = 0, mh = 0, maskTop = 0;
    for (int i = 0; i < n; i++) if (strlen(lines[i].text) > strlen(lines[longest].text)) longest = i;
    // Dónde hemos borrado letras (para la pasada de limpieza del final)
    unsigned char *erased = (unsigned char *)calloc((size_t)src.width * src.height, 1);
    for (int i = 0; i < n; i++) {
        int lx0, ly0, lx1, ly1;
        line_box(lines, n, i, &lx0, &ly0, &lx1, &ly1);
        Image part, rest;
        int bx, by;
        Color c;
        if (!magic_extract_text(work, lx0, ly0, lx1, ly1, A.wandTol, &part, &bx, &by, &rest, &c)) continue;
        {
            unsigned char *pa = (unsigned char *)part.data;
            for (int y = 0; y < part.height; y++)
                for (int x = 0; x < part.width; x++) {
                    int gx = bx + x, gy = by + y;
                    if (gx >= 0 && gy >= 0 && gx < src.width && gy < src.height && pa[(y * part.width + x) * 4 + 3] >= 64) erased[gy * src.width + gx] = 1;
                }
        }
#if defined(LIENZO_TESTS)
        if (getenv("LIENZO_DEBUG_FONTS")) { char dp[64]; snprintf(dp, sizeof(dp), "debug_parte%d.png", i); ExportImage(part, dp); snprintf(dp, sizeof(dp), "debug_resto%d.png", i); ExportImage(rest, dp); }
        printf("renglon %d: %.0f %.0f %.0f %.0f color %02X%02X%02X '%s'\n", i, lines[i].x, lines[i].y, lines[i].w, lines[i].h, c.r, c.g, c.b, lines[i].text);
#endif
        // Nos quedamos con el color que más contrasta con el fondo (el de las letras de verdad)
        {
            Color bg = GetImageColor(work, lx0 < 0 ? 0 : lx0, ly0 < 0 ? 0 : ly0);
            float d = fabsf((c.r + c.g + c.b) - (float)(bg.r + bg.g + bg.b));
            static float bestD;
            if (!gotColor || d > bestD) { main = c; bestD = d; gotColor = true; }
        }
        if (i == longest) {
            // Máscara de las letras: recortada justo a la tinta, igual que se recortan las
            // letras de prueba de cada fuente, para que coincidan al compararlas
            unsigned char *pp = (unsigned char *)part.data;
            // Solo dentro de la caja del renglón leído (con 2 píxeles de margen), para no coger
            // trocitos del renglón de arriba o de abajo
            int ry0 = (int)lines[i].y - 2 - by, ry1 = (int)(lines[i].y + lines[i].h) + 2 - by;
            int rx0 = (int)lines[i].x - 2 - bx, rx1 = (int)(lines[i].x + lines[i].w) + 2 - bx;
            if (ry0 < 0) ry0 = 0;
            if (rx0 < 0) rx0 = 0;
            if (ry1 > part.height) ry1 = part.height;
            if (rx1 > part.width) rx1 = part.width;
            int qx0 = part.width, qy0 = part.height, qx1 = -1, qy1 = -1;
            for (int y = ry0; y < ry1; y++)
                for (int x = rx0; x < rx1; x++)
                    if (pp[(y * part.width + x) * 4 + 3] > 100) {
                        if (x < qx0) qx0 = x;
                        if (x > qx1) qx1 = x;
                        if (y < qy0) qy0 = y;
                        if (y > qy1) qy1 = y;
                    }
            mw = qx1 - qx0 + 1; mh = qy1 - qy0 + 1;
            if (qx1 >= 0 && mw > 2 && mh > 2) {
                mask = (unsigned char *)calloc((size_t)mw * mh, 1);
                for (int y = 0; y < mh; y++)
                    for (int x = 0; x < mw; x++) mask[y * mw + x] = pp[((qy0 + y) * part.width + qx0 + x) * 4 + 3];
                maskTop = by + qy0;
            }
        }
        // Sombra o contorno de las letras (otro color pegado a ellas): una segunda pasada que
        // solo se acepta si lo que coge está casi todo junto a las letras ya borradas
        {
            Image part2, rest2;
            int bx2, by2;
            Color c2;
            if (magic_extract_text(rest, lx0, ly0, lx1, ly1, A.wandTol, &part2, &bx2, &by2, &rest2, &c2)) {
                int rad = (int)fmaxf(3, lines[i].h * 0.12f);
                unsigned char *p1 = (unsigned char *)part.data, *p2 = (unsigned char *)part2.data;
                int ink = 0, near = 0;
                for (int y = 0; y < part2.height; y++)
                    for (int x = 0; x < part2.width; x++) {
                        if (p2[(y * part2.width + x) * 4 + 3] < 128) continue;
                        ink++;
                        // ¿Hay letra borrada cerca?
                        int gx = bx2 + x - bx, gy = by2 + y - by;
                        bool found = false;
                        for (int dy = -rad; dy <= rad && !found; dy += 1)
                            for (int dx = -rad; dx <= rad && !found; dx += 1) {
                                int xx = gx + dx, yy = gy + dy;
                                if (xx < 0 || yy < 0 || xx >= part.width || yy >= part.height) continue;
                                if (p1[(yy * part.width + xx) * 4 + 3] >= 128) found = true;
                            }
                        if (found) near++;
                    }
#if defined(LIENZO_TESTS)
                printf("  sombra: %d de %d junto a las letras (letras %d), color %02X%02X%02X\n", near, ink, part.width * part.height, c2.r, c2.g, c2.b);
#endif
                int ink1 = 0;
                for (int k = 0; k < part.width * part.height; k++) if (p1[k * 4 + 3] >= 128) ink1++;
                // Una sombra es menos que las propias letras; si coge más, es el fondo
                if (ink > 0 && near >= ink * 0.85f && ink <= ink1) { UnloadImage(rest); rest = rest2; }
                else UnloadImage(rest2);
                UnloadImage(part2);
            }
        }
        UnloadImage(part);
        UnloadImage(work);
        work = rest;
    }
    // Limpieza: al borrar un renglón, el relleno puede coger color de las letras del renglón
    // de al lado, que aún no estaban borradas. Ahora que ya no están, se repasa cada renglón y
    // se quita lo que quede pegado a donde había letras.
    for (int i = 0; i < n; i++) {
        int lx0, ly0, lx1, ly1;
        line_box(lines, n, i, &lx0, &ly0, &lx1, &ly1);
        Image part, rest;
        int bx, by;
        Color c;
        if (!magic_extract_text(work, lx0, ly0, lx1, ly1, A.wandTol * 0.7f, &part, &bx, &by, &rest, &c)) continue;
        int rad = (int)fmaxf(2, lines[i].h * 0.08f);
        unsigned char *pa = (unsigned char *)part.data;
        int ink = 0, near = 0;
        for (int y = 0; y < part.height; y++)
            for (int x = 0; x < part.width; x++) {
                if (pa[(y * part.width + x) * 4 + 3] < 128) continue;
                ink++;
                int gx = bx + x, gy = by + y;
                bool found = false;
                for (int dy = -rad; dy <= rad && !found; dy++)
                    for (int dx = -rad; dx <= rad && !found; dx++) {
                        int xx = gx + dx, yy = gy + dy;
                        if (xx >= 0 && yy >= 0 && xx < src.width && yy < src.height && erased[yy * src.width + xx]) found = true;
                    }
                if (found) near++;
            }
#if defined(LIENZO_TESTS)
        printf("  limpieza %d: %d de %d junto a lo borrado\n", i, near, ink);
#endif
        UnloadImage(part);
        if (ink > 0 && near >= ink * 0.9f) { UnloadImage(work); work = rest; }
        else UnloadImage(rest);
    }
    free(erased);
    UnloadImage(src);
    // Elegir la fuente y el tamaño
    float size = lines[longest].h / 0.75f, topOff = 0, letterSp = 0;
    int font = font_find("Moderna");
    if (font < 0) font = 0;
    if (mask) {
        float inkW = 0;
        font = match_font_shape(lines[longest].text, mask, mw, mh, &size, &topOff, &inkW);
        // Espacio entre letras: lo que falta (o sobra) de ancho, repartido entre las letras
        int chars = 0;
        for (const char *q = lines[longest].text; *q;) { int b = 0; GetCodepoint(q, &b); q += b > 0 ? b : 1; chars++; }
        if (inkW > 0 && chars > 1) {
            float extra = (mw - inkW) / (chars - 1) / size;
            if (extra < -0.04f) {
                // Más estrecho que nuestra letra: un poco más pequeña y algo más juntas
                float k2 = fmaxf(0.88f, (float)mw / inkW);
                size *= k2; topOff *= k2; inkW *= k2;
                extra = (mw - inkW) / (chars - 1) / size;
            }
            if (fabsf(extra) > 0.012f) letterSp = fmaxf(-0.05f, fminf(0.6f, extra));
        }
        free(mask);
    }
    bool hadMask = mask != NULL;
    float sx = e->w / (float)work.width, sy = e->h / (float)work.height;
    int restId = asset_add_image(work);
    UnloadImage(work);
    if (restId < 0) { toast("No caben más imágenes en este diseño"); return -1; }
    begin_change();
    e = &A.doc.el[index];
    Element orig = *e;
    e->asset = restId;
    g_assets[restId].hidden = true;
    Element *t = doc_add(&A.doc, EL_TEXT);
    if (!t) return -1;
    // Texto: renglones unidos; alineación según cómo empiezan y acaban los renglones
    t->text[0] = 0;
    float minL = 1e9f, maxR = -1e9f, maxW = 0;
    for (int i = 0; i < n; i++) {
        if (i) strncat(t->text, "\n", TEXT_MAX - strlen(t->text) - 1);
        strncat(t->text, lines[i].text, TEXT_MAX - strlen(t->text) - 1);
        minL = fminf(minL, lines[i].x);
        maxR = fmaxf(maxR, lines[i].x + lines[i].w);
        maxW = fmaxf(maxW, lines[i].w);
    }
    int align = ALIGN_LEFT;
    if (n > 1) {
        float dl = 0, dr = 0, dc = 0, mc = (minL + maxR) / 2;
        for (int i = 0; i < n; i++) {
            dl = fmaxf(dl, fabsf(lines[i].x - minL));
            dr = fmaxf(dr, fabsf(lines[i].x + lines[i].w - maxR));
            dc = fmaxf(dc, fabsf(lines[i].x + lines[i].w / 2 - mc));
        }
        if (dc < dl && dc <= dr) align = ALIGN_CENTER;
        else if (dr < dl) align = ALIGN_RIGHT;
    } else align = ALIGN_CENTER;
    // Todo en píxeles de la imagen; luego pasamos al lienzo
    float k = sy;
    t->font = font;
    t->fontSize = fmaxf(6, roundf(size * k));
    t->letterSpacing = letterSp;
    t->fill = main;
    t->align = align;
    if (n > 1) {
        float step = (lines[n - 1].y - lines[0].y) / (n - 1);
        t->lineSpacing = step / size;
        if (t->lineSpacing < 0.6f || t->lineSpacing > 3) t->lineSpacing = 0;
    }
    float ls = t->lineSpacing > 0.3f ? t->lineSpacing : 1.18f;
    float boxW = (maxR - minL) * sx;
    // Caja tan ancha como el renglón más largo escrito con la letra elegida (así no se parte)
    float maxMeasured = 0;
    for (int i = 0; i < n; i++) {
        Vector2 m = MeasureTextEx(font_get(font), lines[i].text, t->fontSize, t->fontSize * (0.02f + t->letterSpacing));
        maxMeasured = fmaxf(maxMeasured, m.x);
    }
    t->w = fmaxf(boxW, maxMeasured) * 1.04f + t->fontSize * 0.3f;
    float left = minL * sx, right = maxR * sx;
    float lx = align == ALIGN_CENTER ? (left + right) / 2 - t->w / 2 : align == ALIGN_RIGHT ? right - t->w : left - t->fontSize * 0.05f;
    // Arriba de la tinta del primer renglón (medida en el renglón más largo)
    float inkTop = hadMask ? maskTop - (lines[longest].y - lines[0].y) : lines[0].y;
    float ty = inkTop * sy - (t->fontSize * (ls - 1) / 2 + topOff * k);
    fix_text_height(t);
    t->rotation = orig.rotation;
    // Posición dentro de la imagen (por si la imagen no empieza en 0,0 o está girada)
    Vector2 lc = { lx + t->w / 2 - orig.w / 2, ty + t->h / 2 - orig.h / 2 };
    Vector2 c = to_world(&orig, lc);
    t->x = c.x - t->w / 2;
    t->y = c.y - t->h / 2;
    int ni = doc_move_layer(&A.doc, A.doc.count - 1, index + 1 - (A.doc.count - 1));
    return ni;
}

static void edit_text_box(int index)
{
    Element *e = &A.doc.el[index];
    if (e->asset < 0 || e->asset >= g_assetCount) return;
    Asset *as = &g_assets[e->asset];
    Image src = LoadImageFromMemory(".png", as->png, as->pngSize);
    if (!src.data) return;
    int x0, y0, x1, y1;
    box_to_pixels(e, src.width, src.height, &x0, &y0, &x1, &y1);
    static OcrLine lines[64];
    int n = run_ocr(src, x0, y0, x1, y1, lines, 64);
    if (n == 0) {
        UnloadImage(src);
        // Sin lector: borramos y dejamos un texto vacío como antes
        wand_box(index, true);
        char msg[500];
        if (g_ocrError[0]) snprintf(msg, sizeof(msg), "No he podido leer las letras (%s). Escribe tú el texto.", g_ocrError);
        else snprintf(msg, sizeof(msg), "No he encontrado letras en el recuadro. Escribe tú el texto o rodéalo un poco más grande.");
        toast(msg);
        return;
    }
    int ni = convert_text_lines(index, src, lines, n);
    if (ni < 0) return;
    A.fixText = false;
    bool fromOcr = A.ocrMode && A.ocrElem == index;
    if (fromOcr) A.ocrAsset = A.doc.el[index].asset;
    select_index(ni);
    if (fromOcr) {
        A.editing = true;
        A.editPushed = false;
        A.caret = (int)strlen(A.doc.el[ni].text);
        A.replaceOnType = true;
    } else toast("Texto leído: haz doble clic para cambiarlo. Arriba puedes cambiar la letra, el tamaño y el color.");
}

// ---- Todos los textos de la imagen: se leen de una vez y se marcan para tocarlos ----

#define OCR_MAX_LINES 400
#define OCR_MAX_BLOCKS 200
static OcrLine g_ocrLines[OCR_MAX_LINES];
static int g_ocrN;
typedef struct { float x, y, w, h; int idx[24]; int n; bool used; } OcrBlock;
static OcrBlock g_ocrBlocks[OCR_MAX_BLOCKS];
static int g_ocrNB;

// Junta los renglones en párrafos: uno debajo de otro, de altura parecida y bien pegados
static void ocr_build_blocks(void)
{
    g_ocrNB = 0;
    for (int i = 0; i < g_ocrN; i++) {
        const OcrLine *L = &g_ocrLines[i];
        int best = -1;
        for (int b = 0; b < g_ocrNB; b++) {
            OcrBlock *B = &g_ocrBlocks[b];
            if (B->n >= 24) continue;
            const OcrLine *P = &g_ocrLines[B->idx[B->n - 1]];
            float h = fmaxf(P->h, L->h);
            float gap = L->y - (P->y + P->h);
            if (gap < -h * 0.3f || gap > h * 0.65f) continue;
            // Mismo tamaño de letra (un título y su explicación pequeña van aparte)
            const OcrLine *F = &g_ocrLines[B->idx[0]];
            if (fmaxf(P->h, L->h) > fminf(P->h, L->h) * 1.25f || fmaxf(F->h, L->h) > fminf(F->h, L->h) * 1.3f) continue;
            // Que se toquen en horizontal (o tengan el centro casi igual)
            float ov = fminf(P->x + P->w, L->x + L->w) - fmaxf(P->x, L->x);
            float dc = fabsf((P->x + P->w / 2) - (L->x + L->w / 2));
            if (ov < fminf(P->w, L->w) * 0.3f && dc > h) continue;
            best = b;
            break;
        }
        if (best < 0) {
            if (g_ocrNB >= OCR_MAX_BLOCKS) continue;
            best = g_ocrNB++;
            g_ocrBlocks[best] = (OcrBlock){ L->x, L->y, L->w, L->h, { 0 }, 0, false };
        }
        OcrBlock *B = &g_ocrBlocks[best];
        B->idx[B->n++] = i;
        float x0 = fminf(B->x, L->x), y0 = fminf(B->y, L->y);
        float x1 = fmaxf(B->x + B->w, L->x + L->w), y1 = fmaxf(B->y + B->h, L->y + L->h);
        B->x = x0; B->y = y0; B->w = x1 - x0; B->h = y1 - y0;
    }
}

static bool ocr_valid(void)
{
    if (!A.ocrMode) return false;
    if (A.ocrElem < 0 || A.ocrElem >= A.doc.count) return false;
    const Element *e = &A.doc.el[A.ocrElem];
    return e->type == EL_IMAGE && e->asset == A.ocrAsset && e->visible;
}

static void ocr_scan(int index)
{
    A.ocrMode = false;
    if (index < 0 || index >= A.doc.count) return;
    Element *e = &A.doc.el[index];
    if (e->type != EL_IMAGE || e->asset < 0 || e->asset >= g_assetCount) return;
    Asset *as = &g_assets[e->asset];
    Image src = LoadImageFromMemory(".png", as->png, as->pngSize);
    if (!src.data) return;
    g_ocrN = run_ocr(src, 0, 0, src.width, src.height, g_ocrLines, OCR_MAX_LINES);
    UnloadImage(src);
    if (g_ocrN == 0) {
        char msg[500];
        if (g_ocrError[0]) snprintf(msg, sizeof(msg), "No he podido leer las letras (%s).", g_ocrError);
        else snprintf(msg, sizeof(msg), "No he encontrado textos en esta imagen.");
        toast(msg);
        return;
    }
    // Renglones de una sola letra suelta: casi siempre son trozos de dibujo
    {
        int k = 0;
        for (int i = 0; i < g_ocrN; i++) {
            int alnum = 0;
            for (const char *c = g_ocrLines[i].text; *c;) {
                int by = 0, cp = GetCodepoint(c, &by);
                c += by > 0 ? by : 1;
                if ((cp >= '0' && cp <= '9') || (cp >= 'A' && cp <= 'Z') || (cp >= 'a' && cp <= 'z') || (cp >= 0xC0 && cp <= 0x24F)) alnum++;
            }
            if (alnum >= 2) g_ocrLines[k++] = g_ocrLines[i];
        }
        g_ocrN = k;
    }
    ocr_build_blocks();
    // Fuera los "textos" que son trocitos de dibujo: muy pocas letras o casi todo signos
    {
        int k = 0;
        for (int b = 0; b < g_ocrNB; b++) {
            int alnum = 0, other = 0;
            for (int q = 0; q < g_ocrBlocks[b].n; q++)
                for (const char *c = g_ocrLines[g_ocrBlocks[b].idx[q]].text; *c;) {
                    int by = 0, cp = GetCodepoint(c, &by);
                    c += by > 0 ? by : 1;
                    if (cp == ' ') continue;
                    if ((cp >= '0' && cp <= '9') || (cp >= 'A' && cp <= 'Z') || (cp >= 'a' && cp <= 'z') || (cp >= 0xC0 && cp <= 0x24F)) alnum++;
                    else other++;
                }
            if (alnum >= 3 && alnum >= (alnum + other) * 0.6f && g_ocrBlocks[b].h >= 6) g_ocrBlocks[k++] = g_ocrBlocks[b];
        }
        g_ocrNB = k;
    }
    if (g_ocrNB == 0) { toast("No he encontrado textos en esta imagen."); return; }
    A.ocrMode = true;
    A.ocrElem = index;
    A.ocrAsset = e->asset;
    A.wand = false;
    A.fixText = false;
    char msg[200];
    snprintf(msg, sizeof(msg), "He encontrado %d textos. Pulsa encima del que quieras cambiar y escribe. Esc para terminar.", g_ocrNB);
    toast(msg);
}

// Esquinas de un recuadro de la imagen (en píxeles de la imagen) en el lienzo
static void ocr_block_corners(const Element *e, const OcrBlock *b, Vector2 *c)
{
    const Asset *as = &g_assets[e->asset];
    float sx = e->w / (float)as->w, sy = e->h / (float)as->h;
    float pad = fminf(8, b->h * 0.15f);
    float xs[2] = { (b->x - pad) * sx - e->w / 2, (b->x + b->w + pad) * sx - e->w / 2 };
    float ys[2] = { (b->y - pad) * sy - e->h / 2, (b->y + b->h + pad) * sy - e->h / 2 };
    c[0] = to_world(e, (Vector2){ xs[0], ys[0] });
    c[1] = to_world(e, (Vector2){ xs[1], ys[0] });
    c[2] = to_world(e, (Vector2){ xs[1], ys[1] });
    c[3] = to_world(e, (Vector2){ xs[0], ys[1] });
}

static int ocr_block_at(Vector2 w)
{
    if (!ocr_valid()) return -1;
    const Element *e = &A.doc.el[A.ocrElem];
    const Asset *as = &g_assets[e->asset];
    Vector2 l = to_local(e, w);
    float px = (l.x + e->w / 2) / e->w * as->w, py = (l.y + e->h / 2) / e->h * as->h;
    int best = -1;
    float bestArea = 1e30f;
    for (int i = 0; i < g_ocrNB; i++) {
        const OcrBlock *b = &g_ocrBlocks[i];
        if (b->used) continue;
        float pad = fminf(8, b->h * 0.15f);
        if (px >= b->x - pad && px <= b->x + b->w + pad && py >= b->y - pad && py <= b->y + b->h + pad && b->w * b->h < bestArea) {
            best = i;
            bestArea = b->w * b->h;
        }
    }
    return best;
}

static void ocr_use_block(int bi)
{
    if (!ocr_valid() || bi < 0 || bi >= g_ocrNB) return;
    OcrBlock *b = &g_ocrBlocks[bi];
    Element *e = &A.doc.el[A.ocrElem];
    Asset *as = &g_assets[e->asset];
    Image src = LoadImageFromMemory(".png", as->png, as->pngSize);
    if (!src.data) return;
    OcrLine tmp[24];
    for (int i = 0; i < b->n; i++) tmp[i] = g_ocrLines[b->idx[i]];
    stop_editing();
    int ni = convert_text_lines(A.ocrElem, src, tmp, b->n);
    if (ni < 0) return;
    b->used = true;
    // La imagen sigue en el mismo sitio (el texto va justo encima), con el hueco ya borrado
    A.ocrAsset = A.doc.el[A.ocrElem].asset;
    select_index(ni);
    Element *t = &A.doc.el[ni];
    A.editing = true;
    A.editPushed = false;
    A.caret = (int)strlen(t->text);
    A.replaceOnType = true;
}

static void ocr_draw(void)
{
    if (!ocr_valid()) { A.ocrMode = false; return; }
    const Element *e = &A.doc.el[A.ocrElem];
    Vector2 mw = GetScreenToWorld2D(GetMousePosition(), A.cam);
    int hover = ui_mouse_free() && A.popup == POP_NONE ? ocr_block_at(mw) : -1;
    for (int i = 0; i < g_ocrNB; i++) {
        if (g_ocrBlocks[i].used) continue;
        Vector2 c[4];
        ocr_block_corners(e, &g_ocrBlocks[i], c);
        for (int k = 0; k < 4; k++) c[k] = GetWorldToScreen2D(c[k], A.cam);
        Color fill = i == hover ? (Color){ 109, 74, 255, 60 } : (Color){ 109, 74, 255, 18 };
        DrawTriangle(c[0], c[2], c[1], fill);
        DrawTriangle(c[0], c[3], c[2], fill);
        DrawTriangle(c[0], c[1], c[2], fill);
        DrawTriangle(c[0], c[2], c[3], fill);
        Color line = i == hover ? COL_ACCENT : (Color){ 109, 74, 255, 150 };
        for (int k = 0; k < 4; k++) DrawLineEx(c[k], c[(k + 1) % 4], i == hover ? 2.5f : 1.5f, line);
    }
}

// ------------------------------------------------------------------ Dibujar a mano alzada

#define PEN_MAX 4000
static Vector2 g_pen[PEN_MAX];
static int g_penN;
static bool g_penDown;
static Color g_penColor = { 40, 40, 50, 255 };
static float g_penWidth = 0;   // 0 = según el tamaño del lienzo

static void start_pen(void)
{
    if (A.penMode) { A.penMode = false; return; }
    select_index(-1);
    A.penMode = true;
    A.ocrMode = false;
    if (g_penWidth <= 0) g_penWidth = fmaxf(3, fminf(A.doc.w, A.doc.h) * 0.008f);
    toast("Arrastra el ratón sobre el lienzo para dibujar. Esc o \"Terminar\" para acabar.");
}

// Quita puntos que casi no cambian el trazo (Ramer-Douglas-Peucker)
static void rdp(const Vector2 *p, int a, int b, float tol, bool *keep)
{
    if (b <= a + 1) return;
    Vector2 d = Vector2Subtract(p[b], p[a]);
    float len = Vector2Length(d);
    float best = -1;
    int bi = -1;
    for (int i = a + 1; i < b; i++) {
        Vector2 v = Vector2Subtract(p[i], p[a]);
        float dist = len > 0.0001f ? fabsf(d.x * v.y - d.y * v.x) / len : Vector2Length(v);
        if (dist > best) { best = dist; bi = i; }
    }
    if (best > tol) {
        keep[bi] = true;
        rdp(p, a, bi, tol, keep);
        rdp(p, bi, b, tol, keep);
    }
}

static void finish_pen_stroke(void)
{
    if (g_penN < 1) return;
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (int i = 0; i < g_penN; i++) {
        x0 = fminf(x0, g_pen[i].x); y0 = fminf(y0, g_pen[i].y);
        x1 = fmaxf(x1, g_pen[i].x); y1 = fmaxf(y1, g_pen[i].y);
    }
    float pad = g_penWidth / 2;
    x0 -= pad; y0 -= pad; x1 += pad; y1 += pad;
    float bw = fmaxf(x1 - x0, 1), bh = fmaxf(y1 - y0, 1);
    static bool keep[PEN_MAX];
    char buf[TEXT_MAX];
    // Cada vez con menos detalle hasta que quepa en el texto del elemento
    for (float tol = 0.6f / A.cam.zoom; ; tol *= 1.5f) {
        memset(keep, 0, sizeof(bool) * g_penN);
        keep[0] = keep[g_penN - 1] = true;
        rdp(g_pen, 0, g_penN - 1, tol, keep);
        int len = 0;
        bool fits = true;
        buf[0] = 0;
        for (int i = 0; i < g_penN; i++) {
            if (!keep[i]) continue;
            int px = (int)roundf((g_pen[i].x - x0) / bw * 1000), py = (int)roundf((g_pen[i].y - y0) / bh * 1000);
            int w = snprintf(buf + len, sizeof(buf) - len, "%d,%d ", px, py);
            if (w <= 0 || len + w >= (int)sizeof(buf) - 1) { fits = false; break; }
            len += w;
        }
        if (fits) break;
    }
    begin_change();
    Element *e = doc_add(&A.doc, EL_PATH);
    if (!e) return;
    snprintf(e->text, TEXT_MAX, "%s", buf);
    e->x = x0; e->y = y0; e->w = bw; e->h = bh;
    e->strokeW = g_penWidth;
    e->fill = g_penColor;
}

// Devuelve true si el lápiz se ha quedado con el ratón
static bool pen_input(bool over, Vector2 w)
{
    if (!A.penMode) return false;
    if (g_penDown) {
        if (g_penN < PEN_MAX && (g_penN == 0 || Vector2Distance(w, g_pen[g_penN - 1]) * A.cam.zoom > 1.5f)) g_pen[g_penN++] = w;
        if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) { g_penDown = false; finish_pen_stroke(); g_penN = 0; }
        SetMouseCursor(MOUSE_CURSOR_CROSSHAIR);
        return true;
    }
    if (!over) return false;
    SetMouseCursor(MOUSE_CURSOR_CROSSHAIR);
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) { g_penDown = true; g_penN = 0; g_pen[g_penN++] = w; }
    return true;
}

static void pen_draw(void)
{
    if (!A.penMode || !g_penDown || g_penN < 1) return;
    float t = g_penWidth * A.cam.zoom;
    for (int i = 0; i + 1 < g_penN; i++) {
        Vector2 a = GetWorldToScreen2D(g_pen[i], A.cam), b = GetWorldToScreen2D(g_pen[i + 1], A.cam);
        DrawLineEx(a, b, t, g_penColor);
        DrawCircleV(b, t / 2, g_penColor);
    }
    DrawCircleV(GetWorldToScreen2D(g_pen[0], A.cam), t / 2, g_penColor);
}

static void canvas_input(Rectangle cr)
{
    Vector2 m = GetMousePosition();
    bool over = CheckCollisionPointRec(m, cr) && ui_mouse_free() && A.modal == MODAL_NONE && A.popup == POP_NONE && !A.closingPopup;
    Vector2 w = GetScreenToWorld2D(m, A.cam);
    bool space = IsKeyDown(KEY_SPACE) && !A.editing && !ui_textbox_focused();

    if (over) {
        // Como en Canva: rueda o dos dedos en el pad = mover el documento; Ctrl + rueda (o
        // pellizcar en el pad) = zoom; Mayúsculas + rueda = a izquierda y derecha
        Vector2 wv = GetMouseWheelMoveV();
        if (wv.x != 0 || wv.y != 0) {
            if (ctrl_down()) {
                float z = wv.y != 0 ? wv.y : wv.x;
                zoom_at(m, powf(1.12f, fmaxf(-3, fminf(3, z))));
            } else {
                float dx = -wv.x, dy = -wv.y;
                if (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT)) { dx = -wv.y; dy = 0; }
                A.cam.target.x += dx * 60 / A.cam.zoom;
                A.cam.target.y += dy * 60 / A.cam.zoom;
                // Que el documento no se pierda de vista
                A.cam.target.x = fmaxf(0, fminf((float)A.doc.w, A.cam.target.x));
                A.cam.target.y = fmaxf(0, fminf((float)A.doc.h, A.cam.target.y));
            }
        }
    }

    // Mover la vista: botón derecho, rueda pulsada o espacio + clic
    if (A.drag == DRAG_NONE && over &&
        (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) || IsMouseButtonPressed(MOUSE_BUTTON_MIDDLE) || (space && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)))) {
        A.drag = DRAG_PAN;
        A.dragStartMouse = m;
        A.panStartTarget = A.cam.target;
    }
    if (A.drag == DRAG_PAN) {
        Vector2 d = Vector2Scale(Vector2Subtract(m, A.dragStartMouse), 1 / A.cam.zoom);
        A.cam.target = Vector2Subtract(A.panStartTarget, d);
        if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT) && !IsMouseButtonDown(MOUSE_BUTTON_RIGHT) && !IsMouseButtonDown(MOUSE_BUTTON_MIDDLE)) A.drag = DRAG_NONE;
        return;
    }

    if (pen_input(over, w)) return;
    Element *sel = selected();
    if (A.imgTool && (!sel || sel->type != EL_IMAGE || sel->locked)) img_tool_stop();
    if (A.imgTool) { img_tool_input(sel, over && !space, w); return; }
    if ((A.wand || A.fixText) && (!sel || sel->type != EL_IMAGE)) { A.wand = false; A.fixText = false; A.boxDrag = false; }
    if (A.boxDrag) {
        A.boxEnd = w;
        if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
            A.boxDrag = false;
            Vector2 a = GetWorldToScreen2D(A.boxStart, A.cam), b = GetWorldToScreen2D(A.boxEnd, A.cam);
            bool click = fabsf(a.x - b.x) < 6 && fabsf(a.y - b.y) < 6;
            if (click && A.wand) wand_at(A.sel, A.boxStart);
            else if (click) { A.fixText = false; toast("Ahí no he encontrado texto. Si hay uno, arrastra para rodearlo."); }
            else if (A.fixText) edit_text_box(A.sel);
            else wand_box(A.sel, false);
        }
        return;
    }
    // Textos de la imagen ya leídos: pulsar encima de uno lo convierte en texto para escribir
    if (ocr_valid() && over && A.drag == DRAG_NONE && !space) {
        int b = ocr_block_at(w);
        bool inEdit = A.editing && sel && hit_element(sel, w, 0);
        if (b >= 0 && !inEdit) {
            SetMouseCursor(MOUSE_CURSOR_POINTING_HAND);
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) { ocr_use_block(b); return; }
        } else if (!inEdit && hit_element(&A.doc.el[A.ocrElem], w, 0) && pick(w) == A.ocrElem) {
            // Fuera de los textos encontrados: arrastrando se rodea uno que no haya visto
            SetMouseCursor(MOUSE_CURSOR_CROSSHAIR);
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                select_index(A.ocrElem);
                A.fixText = true;
                A.boxDrag = true;
                A.boxStart = A.boxEnd = w;
                return;
            }
        }
    }
    if ((A.wand || A.fixText) && over && A.drag == DRAG_NONE) {
        bool onIt = hit_element(sel, w, 0);
        if (onIt) SetMouseCursor(MOUSE_CURSOR_CROSSHAIR);
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !space) {
            if (onIt) { A.boxDrag = true; A.boxStart = A.boxEnd = w; return; }
            A.wand = false;
            A.fixText = false;
        }
    }
    // Recuadro para elegir varios objetos
    if (g_marquee) {
        g_mqEnd = w;
        if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
            g_marquee = false;
            Vector2 a = GetWorldToScreen2D(g_mqStart, A.cam), b = GetWorldToScreen2D(g_mqEnd, A.cam);
            (void)a; (void)b;
            // Se mide en la pantalla con el ratón: la vista puede moverse si cambia la barra de arriba
            if (fabsf(m.x - g_mqStartScreen.x) < 5 && fabsf(m.y - g_mqStartScreen.y) < 5) { select_index(g_mqHit); return; }
            Rectangle r = { fminf(g_mqStart.x, g_mqEnd.x), fminf(g_mqStart.y, g_mqEnd.y), fabsf(g_mqStart.x - g_mqEnd.x), fabsf(g_mqStart.y - g_mqEnd.y) };
            static bool on[MAX_ELEMENTS];
            for (int i = 0; i < A.doc.count; i++) {
                const Element *e = &A.doc.el[i];
                on[i] = e->visible && !e->locked && CheckCollisionRecs(r, element_bounds(e));
                if (on[i] && e->type == EL_FRAME) {   // un marco solo cuenta si el recuadro toca su borde
                    Rectangle eb = element_bounds(e);
                    float bd = frame_band(e);
                    Rectangle hole = { eb.x + bd, eb.y + bd, eb.width - 2 * bd, eb.height - 2 * bd };
                    if (r.x > hole.x && r.y > hole.y && r.x + r.width < hole.x + hole.width && r.y + r.height < hole.y + hole.height) on[i] = false;
                }
            }
            select_many(on);
        }
        return;
    }
    // Mover o cambiar el tamaño de varios a la vez
    if (g_groupDrag) {
        group_update(w, m);
        if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) g_groupDrag = 0;
        SetMouseCursor(g_groupCorner >= 0 ? MOUSE_CURSOR_RESIZE_NWSE : MOUSE_CURSOR_RESIZE_ALL);
        return;
    }
    if (over && A.drag == DRAG_NONE && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !space && !A.editing) {
        int hit = pick(w);
        if (g_multiN >= 2) {
            int k = group_corner_at(m);
            if (k >= 0) { group_begin(2, k, w, m); return; }
            if (shift_down() && hit >= 0) { toggle_in_selection(hit); return; }
            bool inBox = CheckCollisionPointRec(w, multi_bounds());
            if ((hit >= 0 && g_multi[hit]) || (inBox && (hit < 0 || A.doc.el[hit].locked))) { group_begin(1, -1, w, m); return; }
        } else if (shift_down() && hit >= 0) {
            toggle_in_selection(hit);
            return;
        }
        // En un hueco (o encima de algo bloqueado, como un fondo): recuadro para elegir varios
        bool onHandle = sel && !sel->locked && handle_at(sel, m) >= 0;
        if (!onHandle && (hit < 0 || A.doc.el[hit].locked) && !(sel && hit == A.sel)) {
            g_marquee = true;
            g_mqStart = g_mqEnd = w;
            g_mqStartScreen = m;
            g_mqHit = hit;
            select_index(-1);
            return;
        }
    }
    if (g_multiN >= 2 && over) {
        Rectangle gb = multi_bounds();
        if (group_corner_at(m) >= 0) SetMouseCursor(MOUSE_CURSOR_RESIZE_NWSE);
        else if (CheckCollisionPointRec(w, gb)) SetMouseCursor(MOUSE_CURSOR_RESIZE_ALL);
        else SetMouseCursor(MOUSE_CURSOR_DEFAULT);
        if (!IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) return;
    }
    if (over && A.drag == DRAG_NONE && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !space) {
        if (sel && !sel->locked) {
            int h = handle_at(sel, m);
            if (h >= 0) {
                A.drag = h == 8 ? DRAG_ROTATE : DRAG_RESIZE;
                A.handle = h;
                A.dragOrig = *sel;
                A.dragStartWorld = w;
                A.dragStartMouse = m;
                A.dragPushed = false;
                return;
            }
        }
        int hit = pick(w);
        // Si estamos escribiendo y se pulsa dentro del mismo texto: mover el cursor
        if (A.editing && hit == A.sel && sel) {
            A.caret = caret_from_point(sel, w);
            A.replaceOnType = false;
            return;
        }
        double now = GetTime();
        bool dbl = hit >= 0 && hit == A.lastClickSel && now - A.lastClickTime < 0.45;
        A.lastClickTime = now;
        A.lastClickSel = hit;
        select_index(hit);
        sel = selected();
        if (sel && dbl && sel->type == EL_BANNER && !sel->locked) ui_focus_textbox(TB_BANNER_TEXT);
        if (sel && dbl && sel->type == EL_TEXT && !sel->locked) {
            A.editing = true;
            A.editPushed = false;
            A.caret = caret_from_point(sel, w);
            return;
        }
        if (sel && !sel->locked) {
            A.drag = DRAG_MOVE;
            A.dragOrig = *sel;
            A.dragStartWorld = w;
            A.dragStartMouse = m;
            A.dragPushed = false;
        }
    }

    if (A.drag == DRAG_MOVE || A.drag == DRAG_RESIZE || A.drag == DRAG_ROTATE) {
        if (!sel) { A.drag = DRAG_NONE; return; }
        if (!A.dragPushed && Vector2Distance(m, A.dragStartMouse) > 2) {
            begin_change();
            A.dragPushed = true;
        }
        if (A.dragPushed) {
            if (A.drag == DRAG_MOVE) apply_move(sel, w);
            else if (A.drag == DRAG_RESIZE) apply_resize(sel, w);
            else apply_rotate(sel, w);
        }
        if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
            A.drag = DRAG_NONE;
            A.snapX = A.snapY = false;
        }
    }

    // Forma del puntero
    int cursor = MOUSE_CURSOR_DEFAULT;
    if (A.drag == DRAG_PAN || space) cursor = MOUSE_CURSOR_RESIZE_ALL;
    else if (over && sel && !sel->locked) {
        int h = A.drag == DRAG_RESIZE ? A.handle : handle_at(sel, m);
        if (A.drag == DRAG_ROTATE || h == 8) cursor = MOUSE_CURSOR_POINTING_HAND;
        else if (h >= 0) {
            float a = atan2f((float)HY[h], (float)HX[h]) * RAD2DEG + sel->rotation;
            while (a < 0) a += 180;
            while (a >= 180) a -= 180;
            if (a < 22.5f || a >= 157.5f) cursor = MOUSE_CURSOR_RESIZE_EW;
            else if (a < 67.5f) cursor = MOUSE_CURSOR_RESIZE_NWSE;
            else if (a < 112.5f) cursor = MOUSE_CURSOR_RESIZE_NS;
            else cursor = MOUSE_CURSOR_RESIZE_NESW;
        } else if (A.editing && hit_element(sel, w, 0)) cursor = MOUSE_CURSOR_IBEAM;
        else if (A.drag == DRAG_MOVE || hit_element(sel, w, 0)) cursor = MOUSE_CURSOR_RESIZE_ALL;
    }
    SetMouseCursor(cursor);
}

// ------------------------------------------------------------------ Teclado

static int prev_char(const char *t, int i)
{
    if (i <= 0) return 0;
    i--;
    while (i > 0 && ((unsigned char)t[i] & 0xC0) == 0x80) i--;
    return i;
}

static int next_char(const char *t, int i)
{
    int len = (int)strlen(t);
    if (i >= len) return len;
    i++;
    while (i < len && ((unsigned char)t[i] & 0xC0) == 0x80) i++;
    return i;
}

static void text_edit_change(void)
{
    if (!A.editPushed) { begin_change(); A.editPushed = true; }
    A.dirty = true;
}

static void insert_text(Element *e, const char *s, int n)
{
    int len = (int)strlen(e->text);
    if (len + n >= TEXT_MAX) return;
    text_edit_change();
    memmove(e->text + A.caret + n, e->text + A.caret, len - A.caret + 1);
    memcpy(e->text + A.caret, s, n);
    A.caret += n;
    fix_text_height(e);
}

static bool key_hit(int key) { return IsKeyPressed(key) || IsKeyPressedRepeat(key); }

static void text_edit_input(void)
{
    Element *e = selected();
    if (!e || e->type != EL_TEXT) { stop_editing(); return; }
    int len = (int)strlen(e->text);
    if (A.caret > len) A.caret = len;

    int ch;
    // Texto recién sacado de la imagen: lo primero que escribes lo sustituye entero
    // (con las flechas o pulsando dentro del texto se corrige solo una parte)
    if (A.replaceOnType) {
        bool typed = false;
        int pend[32], np = 0;
        while ((ch = GetCharPressed()) != 0 && np < 32) pend[np++] = ch;
        if (np > 0 || key_hit(KEY_BACKSPACE) || key_hit(KEY_DELETE)) {
            text_edit_change();
            e->text[0] = 0;
            A.caret = 0;
            typed = true;
        }
        for (int i = 0; i < np; i++) {
            int bytes = 0;
            const char *u = CodepointToUTF8(pend[i], &bytes);
            insert_text(e, u, bytes);
        }
        if (typed) { A.replaceOnType = false; fix_text_height(e); return; }
        if (key_hit(KEY_LEFT) || key_hit(KEY_RIGHT) || key_hit(KEY_HOME) || key_hit(KEY_END) || key_hit(KEY_UP) || key_hit(KEY_DOWN)) A.replaceOnType = false;
    }
    while ((ch = GetCharPressed()) != 0) {
        int bytes = 0;
        const char *u = CodepointToUTF8(ch, &bytes);
        insert_text(e, u, bytes);
    }
    if (key_hit(KEY_ENTER) || key_hit(KEY_KP_ENTER)) insert_text(e, "\n", 1);
    if (key_hit(KEY_BACKSPACE) && A.caret > 0) {
        text_edit_change();
        int p = prev_char(e->text, A.caret);
        memmove(e->text + p, e->text + A.caret, strlen(e->text) - A.caret + 1);
        A.caret = p;
        fix_text_height(e);
    }
    if (key_hit(KEY_DELETE) && A.caret < (int)strlen(e->text)) {
        text_edit_change();
        int n = next_char(e->text, A.caret);
        memmove(e->text + A.caret, e->text + n, strlen(e->text) - n + 1);
        fix_text_height(e);
    }
    if (key_hit(KEY_LEFT)) A.caret = prev_char(e->text, A.caret);
    if (key_hit(KEY_RIGHT)) A.caret = next_char(e->text, A.caret);
    if (key_hit(KEY_HOME)) { while (A.caret > 0 && e->text[A.caret - 1] != '\n') A.caret--; }
    if (key_hit(KEY_END)) { while (e->text[A.caret] && e->text[A.caret] != '\n') A.caret++; }
    if (key_hit(KEY_UP) || key_hit(KEY_DOWN)) {
        float lh;
        Vector2 p = text_caret_pos(e, A.caret, &lh);
        p.y += key_hit(KEY_UP) ? -lh * 0.5f : lh * 1.5f;
        A.caret = caret_from_point(e, to_world(e, p));
    }
    if (ctrl_down() && IsKeyPressed(KEY_V)) {
        const char *clip = GetClipboardText();
        if (clip) {
            char buf[TEXT_MAX];
            int n = 0;
            for (const char *c = clip; *c && n < TEXT_MAX - 1; c++)
                if (*c != '\r') buf[n++] = *c;
            insert_text(e, buf, n);
        }
    }
    if (ctrl_down() && IsKeyPressed(KEY_A)) A.caret = (int)strlen(e->text);
    if (IsKeyPressed(KEY_ESCAPE)) stop_editing();
}

static void shortcuts(void)
{
    if (A.modal != MODAL_NONE) {
        if (IsKeyPressed(KEY_ESCAPE)) A.modal = MODAL_NONE;
        return;
    }
    if (ui_textbox_focused()) return;
    if (A.editing) { text_edit_input(); return; }
    // Vaciar letras pulsadas para que no se acumulen
    while (GetCharPressed() != 0) {}

    bool c = ctrl_down();
    if (A.imgTool) {
        bool crop = A.imgTool == IT_CROP || A.imgTool == IT_CIRCLE;
        if (IsKeyPressed(KEY_ESCAPE)) { img_tool_stop(); return; }
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) { if (crop) crop_apply(); else img_tool_stop(); return; }
        if (c && IsKeyPressed(KEY_Z) && A.imgTool == IT_ERASE && g_erUndoN > 0) { eraser_undo(); return; }
        if (c && (IsKeyPressed(KEY_Z) || IsKeyPressed(KEY_Y))) img_tool_stop();
        if (!c) return;   // las flechas, Supr... no hacen nada mientras se edita la imagen
    }
    if (c && IsKeyPressed(KEY_Z)) { if (shift_down()) cmd_redo(); else cmd_undo(); }
    if (c && IsKeyPressed(KEY_Y)) cmd_redo();
    if (c && IsKeyPressed(KEY_S)) cmd_save(shift_down());
    if (c && IsKeyPressed(KEY_O)) cmd_open();
    if (c && IsKeyPressed(KEY_N)) A.modal = MODAL_NEW;
    if (c && IsKeyPressed(KEY_A)) select_all();
    if (c && IsKeyPressed(KEY_D)) cmd_duplicate();
    if (c && IsKeyPressed(KEY_C)) cmd_copy();
    if (c && IsKeyPressed(KEY_X)) { cmd_copy(); cmd_delete(); }
    if (c && IsKeyPressed(KEY_V)) cmd_paste();
    if (c && IsKeyPressed(KEY_E)) cmd_export(false);
    if (c && IsKeyPressed(KEY_P)) cmd_export(true);
    if (c && (IsKeyPressed(KEY_ZERO) || IsKeyPressed(KEY_KP_0))) fit_view();
    if (c && (IsKeyPressed(KEY_EQUAL) || IsKeyPressed(KEY_KP_ADD))) zoom_at((Vector2){ A.cam.offset.x, A.cam.offset.y }, 1.25f);
    if (c && (IsKeyPressed(KEY_MINUS) || IsKeyPressed(KEY_KP_SUBTRACT))) zoom_at((Vector2){ A.cam.offset.x, A.cam.offset.y }, 0.8f);
    if (c) return;

    if (g_multiN >= 2) {
        if (IsKeyPressed(KEY_ESCAPE)) { A.popup = POP_NONE; select_index(-1); return; }
        if (IsKeyPressed(KEY_DELETE) || IsKeyPressed(KEY_BACKSPACE)) { cmd_delete(); return; }
        float step = shift_down() ? 10 : 1;
        int keys[4] = { KEY_LEFT, KEY_RIGHT, KEY_UP, KEY_DOWN };
        float dx[4] = { -step, step, 0, 0 }, dy[4] = { 0, 0, -step, step };
        for (int k = 0; k < 4; k++) {
            if (IsKeyPressed(keys[k])) begin_change();
            if (key_hit(keys[k]))
                for (int i = 0; i < A.doc.count; i++)
                    if (g_multi[i] && !A.doc.el[i].locked) { A.doc.el[i].x += dx[k]; A.doc.el[i].y += dy[k]; }
        }
        return;
    }
    Element *e = selected();
    if (IsKeyPressed(KEY_ESCAPE) && A.penMode) { A.penMode = false; return; }
    if (IsKeyPressed(KEY_ESCAPE) && A.ocrMode && !A.editing) { A.ocrMode = false; return; }
    if (IsKeyPressed(KEY_ESCAPE)) { A.popup = POP_NONE; if (A.wand || A.fixText) { A.wand = false; A.fixText = false; A.boxDrag = false; } else select_index(-1); }
    if (!e) return;
    if (IsKeyPressed(KEY_DELETE) || IsKeyPressed(KEY_BACKSPACE)) { if (!e->locked) cmd_delete(); return; }
    if ((IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_F2)) && e->type == EL_TEXT && !e->locked) {
        A.editing = true;
        A.editPushed = false;
        A.caret = (int)strlen(e->text);
        return;
    }
    if (e->locked) return;
    float step = shift_down() ? 10 : 1;
    int keys[4] = { KEY_LEFT, KEY_RIGHT, KEY_UP, KEY_DOWN };
    float dx[4] = { -step, step, 0, 0 }, dy[4] = { 0, 0, -step, step };
    for (int i = 0; i < 4; i++) {
        if (IsKeyPressed(keys[i])) begin_change();
        if (key_hit(keys[i])) { e->x += dx[i]; e->y += dy[i]; }
    }
}

// ------------------------------------------------------------------ Dibujo del lienzo

static void draw_checker(Rectangle r, float cell)
{
    DrawRectangleRec(r, WHITE);
    Color g = { 225, 226, 232, 255 };
    for (float y = 0; y < r.height; y += cell)
        for (float x = 0; x < r.width; x += cell)
            if (((int)(x / cell) + (int)(y / cell)) % 2)
                DrawRectangleRec((Rectangle){ r.x + x, r.y + y, fminf(cell, r.width - x), fminf(cell, r.height - y) }, g);
}

static void draw_element_outline(const Element *e, Color c, float thick)
{
    Vector2 p[4];
    float hw = e->w / 2, hh = e->h / 2;
    Vector2 l[4] = { { -hw, -hh }, { hw, -hh }, { hw, hh }, { -hw, hh } };
    for (int i = 0; i < 4; i++) p[i] = GetWorldToScreen2D(to_world(e, l[i]), A.cam);
    for (int i = 0; i < 4; i++) DrawLineEx(p[i], p[(i + 1) % 4], thick, c);
}

static void draw_canvas(Rectangle cr)
{
    DrawRectangleRec(cr, COL_BG);
    ui_scissor(cr.x, cr.y, cr.width, cr.height);

    // Sombra de la hoja
    Vector2 p0 = GetWorldToScreen2D((Vector2){ 0, 0 }, A.cam);
    Vector2 p1 = GetWorldToScreen2D((Vector2){ (float)A.doc.w, (float)A.doc.h }, A.cam);
    Rectangle page = { p0.x, p0.y, p1.x - p0.x, p1.y - p0.y };
    for (int i = 1; i <= 8; i++)
        DrawRectangleRec((Rectangle){ page.x - i + 2, page.y - i + 4, page.width + 2 * i - 4, page.height + 2 * i - 4 }, (Color){ 30, 30, 60, 6 });
    if (A.doc.bg.a < 255) draw_checker(page, 16);

    BeginMode2D(ui_camera(A.cam));
    render_document(&A.doc, true);
    EndMode2D();
    ui_apply_scale();

    // Lo que se sale de la hoja se ve más claro (no saldrá al exportar)
    Color veil = { COL_BG.r, COL_BG.g, COL_BG.b, 215 };
    DrawRectangleRec((Rectangle){ cr.x, cr.y, cr.width, page.y - cr.y }, veil);
    DrawRectangleRec((Rectangle){ cr.x, page.y + page.height, cr.width, cr.y + cr.height - page.y - page.height }, veil);
    DrawRectangleRec((Rectangle){ cr.x, page.y, page.x - cr.x, page.height }, veil);
    DrawRectangleRec((Rectangle){ page.x + page.width, page.y, cr.x + cr.width - page.x - page.width, page.height }, veil);

    // Guías del imán
    Color guide = { 255, 60, 170, 255 };
    if (A.snapX) {
        Vector2 a = GetWorldToScreen2D((Vector2){ A.snapXv, 0 }, A.cam);
        DrawLineEx((Vector2){ a.x, page.y }, (Vector2){ a.x, page.y + page.height }, 1.5f, guide);
    }
    if (A.snapY) {
        Vector2 a = GetWorldToScreen2D((Vector2){ 0, A.snapYv }, A.cam);
        DrawLineEx((Vector2){ page.x, a.y }, (Vector2){ page.x + page.width, a.y }, 1.5f, guide);
    }

    // Borde al pasar el ratón
    Vector2 mw = GetScreenToWorld2D(GetMousePosition(), A.cam);
    if (A.drag == DRAG_NONE && ui_mouse_free() && A.popup == POP_NONE && CheckCollisionPointRec(GetMousePosition(), cr)) {
        int h = pick(mw);
        if (h >= 0 && h != A.sel) draw_element_outline(&A.doc.el[h], (Color){ 109, 74, 255, 140 }, 1.5f);
    }

    if (A.ocrMode) ocr_draw();
    pen_draw();
    if (A.boxDrag) {
        Vector2 a = GetWorldToScreen2D(A.boxStart, A.cam), b = GetWorldToScreen2D(A.boxEnd, A.cam);
        Rectangle br = { fminf(a.x, b.x), fminf(a.y, b.y), fabsf(a.x - b.x), fabsf(a.y - b.y) };
        DrawRectangleRec(br, (Color){ 109, 74, 255, 40 });
        DrawRectangleLinesEx(br, 2, COL_ACCENT);
    }

    if (g_marquee) {
        Vector2 a = GetWorldToScreen2D(g_mqStart, A.cam), b = GetWorldToScreen2D(g_mqEnd, A.cam);
        Rectangle br = { fminf(a.x, b.x), fminf(a.y, b.y), fabsf(a.x - b.x), fabsf(a.y - b.y) };
        DrawRectangleRec(br, (Color){ 109, 74, 255, 30 });
        DrawRectangleLinesEx(br, 1.5f, COL_ACCENT);
        // Lo que va a quedar elegido
        Rectangle r = { fminf(g_mqStart.x, g_mqEnd.x), fminf(g_mqStart.y, g_mqEnd.y), fabsf(g_mqStart.x - g_mqEnd.x), fabsf(g_mqStart.y - g_mqEnd.y) };
        for (int i = 0; i < A.doc.count; i++) {
            const Element *el = &A.doc.el[i];
            if (el->visible && !el->locked && CheckCollisionRecs(r, element_bounds(el))) draw_element_outline(el, (Color){ 109, 74, 255, 170 }, 1.5f);
        }
    }
    if (g_multiN >= 2) {
        for (int i = 0; i < A.doc.count; i++) if (g_multi[i]) draw_element_outline(&A.doc.el[i], (Color){ 109, 74, 255, 150 }, 1.5f);
        Rectangle gb = multi_bounds();
        Vector2 a = GetWorldToScreen2D((Vector2){ gb.x, gb.y }, A.cam), b = GetWorldToScreen2D((Vector2){ gb.x + gb.width, gb.y + gb.height }, A.cam);
        Rectangle sr = { a.x - 4, a.y - 4, b.x - a.x + 8, b.y - a.y + 8 };
        DrawRectangleLinesEx(sr, 2, COL_ACCENT);
        Vector2 cs[4] = { { sr.x, sr.y }, { sr.x + sr.width, sr.y }, { sr.x + sr.width, sr.y + sr.height }, { sr.x, sr.y + sr.height } };
        for (int k = 0; k < 4; k++) { DrawCircleV(cs[k], 7, WHITE); DrawCircleLinesV(cs[k], 7, COL_ACCENT); }
    }

    Element *e = selected();
    if (e) {
        draw_element_outline(e, e->locked ? COL_MUTED : COL_ACCENT, 2);
        if (A.imgTool) img_tool_draw(e);
        else if (!e->locked && !A.editing) {
            Vector2 top = GetWorldToScreen2D(handle_world(e, 1), A.cam);
            Vector2 rot = GetWorldToScreen2D(handle_world(e, 8), A.cam);
            DrawLineEx(top, rot, 1.5f, COL_ACCENT);
            for (int h = 0; h < 9; h++) {
                if (!handle_enabled(e, h)) continue;
                Vector2 s = GetWorldToScreen2D(handle_world(e, h), A.cam);
                if (h == 8) {
                    DrawCircleV(s, 11, WHITE);
                    DrawCircleLinesV(s, 11, COL_ACCENT);
                    DrawRing(s, 4.5f, 6.5f, 40, 320, 16, COL_ACCENT);
                    DrawTriangle((Vector2){ s.x + 6, s.y - 7 }, (Vector2){ s.x + 2, s.y - 3 }, (Vector2){ s.x + 8.5f, s.y - 1.5f }, COL_ACCENT);
                } else if (HX[h] != 0 && HY[h] != 0) {
                    DrawCircleV(s, 7, WHITE);
                    DrawCircleLinesV(s, 7, COL_ACCENT);
                } else {
                    float a = e->rotation;
                    Rectangle pill = { s.x, s.y, HX[h] ? 7 : 18, HX[h] ? 18 : 7 };
                    DrawRectanglePro(pill, (Vector2){ pill.width / 2, pill.height / 2 }, a, WHITE);
                    Rectangle in = { s.x, s.y, pill.width - 2, pill.height - 2 };
                    DrawRectanglePro((Rectangle){ s.x, s.y, pill.width + 2, pill.height + 2 }, (Vector2){ pill.width / 2 + 1, pill.height / 2 + 1 }, a, COL_ACCENT);
                    DrawRectanglePro(in, (Vector2){ in.width / 2, in.height / 2 }, a, WHITE);
                }
            }
        }
        if (A.editing && A.replaceOnType && e->type == EL_TEXT) {
            // Todo el texto "seleccionado": lo que escribas lo sustituye
            Vector2 c[4] = { to_world(e, (Vector2){ -e->w / 2, -e->h / 2 }), to_world(e, (Vector2){ e->w / 2, -e->h / 2 }),
                             to_world(e, (Vector2){ e->w / 2, e->h / 2 }), to_world(e, (Vector2){ -e->w / 2, e->h / 2 }) };
            for (int k = 0; k < 4; k++) c[k] = GetWorldToScreen2D(c[k], A.cam);
            Color sc = { 109, 74, 255, 45 };
            DrawTriangle(c[0], c[2], c[1], sc); DrawTriangle(c[0], c[3], c[2], sc);
            DrawTriangle(c[0], c[1], c[2], sc); DrawTriangle(c[0], c[2], c[3], sc);
        }
        if (A.editing && e->type == EL_TEXT && fmod(GetTime(), 1.0) < 0.6) {
            float lh;
            Vector2 cp = text_caret_pos(e, A.caret, &lh);
            Vector2 a = GetWorldToScreen2D(to_world(e, cp), A.cam);
            Vector2 b = GetWorldToScreen2D(to_world(e, (Vector2){ cp.x, cp.y + lh }), A.cam);
            DrawLineEx(a, b, 2, COL_ACCENT);
        }
        if (A.drag == DRAG_ROTATE) {
            char buf[32];
            snprintf(buf, sizeof(buf), "%.0f°", e->rotation);
            Vector2 mp = GetMousePosition();
            DrawRectangleRounded((Rectangle){ mp.x + 16, mp.y + 10, 56, 26 }, 0.5f, 6, COL_RAIL);
            ui_text(buf, mp.x + 26, mp.y + 13, 17, WHITE);
        }
    }
    EndScissorMode();
}

// ------------------------------------------------------------------ Ventanas emergentes

static void open_popup(PopupId p, Rectangle anchor)
{
    A.popup = p;
    A.popupAnchor = anchor;
}

static Color *color_target_ptr(void)
{
    Element *e = selected();
    if (A.colorTarget == COLOR_BG) return &A.doc.bg;
    if (A.colorTarget == COLOR_PEN) return &g_penColor;
    if (!e) return NULL;
    if (A.colorTarget == COLOR_EFFECT) return &e->effectColor;
    if (A.colorTarget == COLOR_BTEXT) return &e->textColor;
    return A.colorTarget == COLOR_FILL ? &e->fill : &e->stroke;
}

static void open_color(ColorTarget t, Rectangle anchor)
{
    A.colorTarget = t;
    A.colorPushed = false;
    Color *c = color_target_ptr();
    if (c) {
        Vector3 hsv = ColorToHSV(*c);
        A.hue = hsv.x; A.sat = hsv.y; A.val = hsv.z;
    }
    open_popup(POP_COLOR, anchor);
}

static void set_target_color(Color col)
{
    Color *c = color_target_ptr();
    if (!c) return;
    if (!A.colorPushed) { begin_change(); A.colorPushed = true; c = color_target_ptr(); }
    *c = col;
    Element *e = selected();
    if (A.colorTarget == COLOR_STROKE && e && e->strokeW <= 0 && col.a > 0) e->strokeW = fmaxf(3, fminf(e->w, e->h) * 0.02f);
}

typedef struct { float hue, sat, val; int drag; } HsvState;
static HsvState g_popHsv, g_bgHsv;

// Paleta, cuadro de color libre, barra de tono y "sin color". Devuelve dónde acaba.
static float color_picker(float x, float y, float w, Color *cur, HsvState *st, void (*apply)(Color))
{
    float sx = x, sy = y, cs = 32, gap = (w - 6 * cs) / 5;
    for (int i = 0; i < PALETTE_COUNT; i++) {
        Rectangle sw = { sx + (i % 6) * (cs + gap), sy + (i / 6) * (cs + gap), cs, cs };
        Color pc = PALETTE[i];
        bool isSel = cur->r == pc.r && cur->g == pc.g && cur->b == pc.b && cur->a == 255;
        if (ui_swatch(sw, pc, isSel)) {
            apply(pc);
            Vector3 hsv = ColorToHSV(pc);
            st->hue = hsv.x; st->sat = hsv.y; st->val = hsv.z;
        }
    }
    // Selector libre: cuadro de saturación/brillo y barra de tono
    int rows = (PALETTE_COUNT + 5) / 6;
    Rectangle sv = { x, sy + rows * (cs + gap) + 4, w, 92 };
    Color hueCol = ColorFromHSV(st->hue, 1, 1);
    DrawRectangleGradientH((int)sv.x, (int)sv.y, (int)sv.width, (int)sv.height, WHITE, hueCol);
    DrawRectangleGradientV((int)sv.x, (int)sv.y, (int)sv.width, (int)sv.height, BLANK, BLACK);
    DrawRectangleLinesEx(sv, 1, COL_BORDER);
    Rectangle hb = { sv.x, sv.y + sv.height + 12, sv.width, 14 };
    for (int i = 0; i < (int)hb.width; i++) DrawRectangle((int)hb.x + i, (int)hb.y, 1, (int)hb.height, ColorFromHSV(i / hb.width * 360, 1, 1));
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        if (ui_hover(sv)) st->drag = 1;
        else if (ui_hover((Rectangle){ hb.x, hb.y - 4, hb.width, hb.height + 8 })) st->drag = 2;
    }
    if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) st->drag = 0;
    Vector2 m = GetMousePosition();
    if (st->drag == 1) {
        st->sat = Clamp((m.x - sv.x) / sv.width, 0, 1);
        st->val = Clamp(1 - (m.y - sv.y) / sv.height, 0, 1);
        apply(ColorFromHSV(st->hue, st->sat, st->val));
    } else if (st->drag == 2) {
        st->hue = Clamp((m.x - hb.x) / hb.width, 0, 0.999f) * 360;
        apply(ColorFromHSV(st->hue, st->sat, st->val));
    }
    DrawCircleLinesV((Vector2){ sv.x + st->sat * sv.width, sv.y + (1 - st->val) * sv.height }, 6, WHITE);
    DrawCircleLinesV((Vector2){ sv.x + st->sat * sv.width, sv.y + (1 - st->val) * sv.height }, 7, BLACK);
    DrawRectangleLinesEx((Rectangle){ hb.x + st->hue / 360 * hb.width - 3, hb.y - 3, 6, hb.height + 6 }, 2, WHITE);
    // Transparente
    Rectangle tr = { x, hb.y + hb.height + 12, 26, 26 };
    if (ui_swatch(tr, BLANK, cur->a == 0)) apply(BLANK);
    ui_text("Sin color", tr.x + 36, tr.y + 4, 16, COL_MUTED);
    char hex[16];
    snprintf(hex, sizeof(hex), "#%02X%02X%02X", cur->r, cur->g, cur->b);
    ui_text(hex, x + w - ui_text_width(hex, 16), tr.y + 4, 16, COL_MUTED);
    return tr.y + tr.height;
}

static Rectangle popup_place(Rectangle anchor, float w, float h)
{
    float x = anchor.x, y = anchor.y + anchor.height + 6;
    if (x + w > ui_sw() - 8) x = ui_sw() - 8 - w;
    if (y + h > ui_sh() - 8) y = anchor.y - h - 6;
    if (x < 8) x = 8;
    return (Rectangle){ x, y, w, h };
}

static void popup_card(Rectangle r)
{
    ui_shadow(r, 10);
    DrawRectangleRounded(r, 12 / fminf(r.width, r.height) * 2, 10, WHITE);
}

static bool menu_item(Rectangle r, const char *label, const char *hint)
{
    bool hover = ui_hover(r);
    if (hover) DrawRectangleRounded(r, 0.25f, 6, COL_HOVER);
    ui_text(label, r.x + 12, r.y + (r.height - 18) / 2, 18, COL_TEXT);
    if (hint) ui_text(hint, r.x + r.width - 12 - ui_text_width(hint, 15), r.y + (r.height - 15) / 2, 15, COL_MUTED);
    return hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
}

// ------------------------------------------------------------------ Tamaño del programa

static const float UI_SIZES[3] = { 1.0f, 1.25f, 1.5f };
static const char *UI_SIZE_NAMES[3] = { "Normal", "Grande", "Muy grande" };
static int g_uiSize = 1;   // por defecto, grande: se lee mejor
static char g_myFolder[1024];   // carpeta de "Mis dibujos" (vacía = sin elegir)

static void settings_path(char *out, int max)
{
#ifdef _WIN32
    snprintf(out, max, "%s\\ajustes.txt", plat_data_dir());
#else
    snprintf(out, max, "%s/ajustes.txt", plat_data_dir());
#endif
}

// Si la ventana es pequeña, la lupa baja un poco para que quepa todo
static void apply_ui_size(void)
{
    float s = UI_SIZES[g_uiSize];
    float fit = fminf(GetScreenWidth() / 1100.0f, GetScreenHeight() / 620.0f);
    if (s > fit) s = fmaxf(1.0f, fit);
    if (fabsf(s - ui_scale()) < 0.01f) return;
    ui_set_scale(s);
    fonts_reload_ui((int)ceilf(20 * s));
}

static void load_settings(void)
{
    char p[1200];
    settings_path(p, sizeof(p));
    int size = 0;
    unsigned char *d = plat_read_file(p, &size);
    if (!d) return;
    char buf[2048] = { 0 };
    memcpy(buf, d, size < 2047 ? size : 2047);
    free(d);
    int v;
    const char *k = strstr(buf, "tamano ");
    if (k && sscanf(k + 7, "%d", &v) == 1 && v >= 0 && v < 3) g_uiSize = v;
    k = strstr(buf, "midibujos ");
    if (k) {
        k += 10;
        int n = 0;
        while (k[n] && k[n] != '\n' && k[n] != '\r' && n < (int)sizeof(g_myFolder) - 1) { g_myFolder[n] = k[n]; n++; }
        g_myFolder[n] = 0;
    }
}

static void save_settings(void)
{
    char p[1200], buf[1200];
    settings_path(p, sizeof(p));
    snprintf(buf, sizeof(buf), "tamano %d\n%s%s%s", g_uiSize, g_myFolder[0] ? "midibujos " : "", g_myFolder, g_myFolder[0] ? "\n" : "");
    plat_write_file(p, buf, (int)strlen(buf));
}

static void cmd_ui_size(void)
{
    g_uiSize = (g_uiSize + 1) % 3;
    save_settings();
    apply_ui_size();
    fit_view();
    char m[120];
    snprintf(m, sizeof(m), "Tamaño del programa: %s", UI_SIZE_NAMES[g_uiSize]);
    toast(m);
}

// ------------------------------------------------------------------ Actualizaciones

static bool g_updManual;   // la búsqueda la pidió el usuario: avisar también si no hay nada

// Instala la versión nueva sin preguntar nada (Windows solo pide permiso una vez).
// reopen: al terminar, el programa se vuelve a abrir solo.
static bool install_update(bool reopen)
{
    return plat_run_file_args(update_installer(), reopen ? "/S /reabrir" : "/S");
}

static void run_installer(void)
{
    if (!confirm_discard()) return;
    if (install_update(true)) { A.updateLaunched = true; A.quit = true; }
    else plat_message(APP_NAME, "No se ha podido abrir el instalador de la versión nueva.");
}

static void cmd_check_updates(void)
{
    UpdateState st = update_state();
    if (st == UPD_READY) { run_installer(); return; }
    if (st == UPD_AVAILABLE || st == UPD_FAILED) { update_download(); return; }
    if (st == UPD_CHECKING || st == UPD_DOWNLOADING) { toast("Un momento, estoy en ello..."); return; }
    g_updManual = true;
    toast("Buscando una versión nueva...");
    update_check(APP_VERSION);
}

// Cada fotograma: se actualiza solo. Si hay versión nueva en GitHub la baja sin preguntar
// y se instala al cerrar el programa (o antes, si pulsas "Actualizar ahora").
static void update_tick(void)
{
    static UpdateState last = UPD_IDLE;
    static double lastCheck = 0;
    static int retries = 0;
    UpdateState st = update_state();
    // Con el programa abierto mucho rato, vuelve a mirar cada 4 horas
    if (st == UPD_LATEST && GetTime() - lastCheck > 4 * 3600 && !getenv("LIENZO_TEST") && !getenv("LIENZO_SIN_ACTUALIZAR")) {
        lastCheck = GetTime();
        update_check(APP_VERSION);
    }
    if (st == UPD_CHECKING) lastCheck = GetTime();
    if (st == last) return;
    last = st;
    char m[200];
    if (st == UPD_AVAILABLE) {
        update_download();   // sin esperar a que nadie pulse nada
    } else if (st == UPD_LATEST && g_updManual) {
        toast("Ya tienes la última versión (" APP_VERSION ").");
    } else if (st == UPD_FAILED) {
        if (retries++ < 2) update_download();
        else if (g_updManual) toast("No se ha podido bajar la versión nueva. Mira si hay internet y vuelve a probar.");
    } else if (st == UPD_READY) {
        snprintf(m, sizeof(m), "La versión %s ya está bajada: se instalará sola al cerrar el programa.", update_version());
        toast(m);
    }
    if (st != UPD_CHECKING) g_updManual = false;
}

static void draw_popup(void)
{
    if (A.popup == POP_NONE) return;
    ui_set_layer(1);
    Rectangle r = { 0 };
    if (A.popup == POP_FILE) {
        r = popup_place(A.popupAnchor, 330, 9 * 42 + 16);
        popup_card(r);
        float y = r.y + 8;
        PopupId keep = POP_NONE;
        if (menu_item((Rectangle){ r.x + 8, y, r.width - 16, 40 }, "Nuevo diseño...", "Ctrl+N")) A.modal = MODAL_NEW;
        y += 42;
        if (menu_item((Rectangle){ r.x + 8, y, r.width - 16, 40 }, "Abrir...", "Ctrl+O")) { A.popup = POP_NONE; cmd_open(); }
        y += 42;
        if (menu_item((Rectangle){ r.x + 8, y, r.width - 16, 40 }, "Importar PDF (de Canva...)", NULL)) { A.popup = POP_NONE; cmd_import_pdf(); }
        y += 42;
        if (menu_item((Rectangle){ r.x + 8, y, r.width - 16, 40 }, "Guardar", "Ctrl+S")) { A.popup = POP_NONE; cmd_save(false); }
        y += 42;
        if (menu_item((Rectangle){ r.x + 8, y, r.width - 16, 40 }, "Guardar como...", "Ctrl+Mayús+S")) { A.popup = POP_NONE; cmd_save(true); }
        y += 42;
        if (menu_item((Rectangle){ r.x + 8, y, r.width - 16, 40 }, "Guardar como plantilla...", NULL)) { A.modal = MODAL_SAVE_TEMPLATE; A.templateName[0] = 0; ui_focus_textbox(100); }
        y += 42;
        if (menu_item((Rectangle){ r.x + 8, y, r.width - 16, 40 }, "Tamaño de las letras", UI_SIZE_NAMES[g_uiSize])) { keep = POP_FILE; cmd_ui_size(); }
        y += 42;
        if (menu_item((Rectangle){ r.x + 8, y, r.width - 16, 40 }, "Buscar actualizaciones", "v" APP_VERSION)) { A.popup = POP_NONE; cmd_check_updates(); }
        y += 42;
        if (menu_item((Rectangle){ r.x + 8, y, r.width - 16, 40 }, "Salir", NULL)) A.quit = true;
        if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(GetMousePosition(), r)) A.popup = keep;
    } else if (A.popup == POP_EXPORT) {
        r = popup_place(A.popupAnchor, 330, 200);
        popup_card(r);
        ui_text_bold("Descargar el diseño", r.x + 18, r.y + 14, 18, COL_TEXT);
        Rectangle b1 = { r.x + 12, r.y + 46, r.width - 24, 64 };
        Rectangle b2 = { r.x + 12, r.y + 118, r.width - 24, 64 };
        bool h1 = ui_hover(b1), h2 = ui_hover(b2);
        DrawRectangleRounded(b1, 0.2f, 6, h1 ? COL_ACCENT_LT : COL_HOVER);
        DrawRectangleRounded(b2, 0.2f, 6, h2 ? COL_ACCENT_LT : COL_HOVER);
        ui_text_bold("Imagen PNG", b1.x + 14, b1.y + 10, 18, COL_TEXT);
        ui_text("Para WhatsApp, redes o fondo de pantalla", b1.x + 14, b1.y + 35, 15, COL_MUTED);
        ui_text_bold("Documento PDF", b2.x + 14, b2.y + 10, 18, COL_TEXT);
        ui_text("Para imprimir o mandar por correo", b2.x + 14, b2.y + 35, 15, COL_MUTED);
        if (h1 && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) { A.popup = POP_NONE; cmd_export(false); }
        if (h2 && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) { A.popup = POP_NONE; cmd_export(true); }
    } else if (A.popup == POP_FONT) {
        Element *e = selected();
        float rowH = 42;
        float maxH = ui_sh() - (A.popupAnchor.y + A.popupAnchor.height) - 24;
        float contentH = 0;
        int lastGroup = -1;
        for (int i = 0; i < g_fontCount; i++) {
            if (g_fonts[i].group != lastGroup) { contentH += 30; lastGroup = g_fonts[i].group; }
            contentH += rowH;
        }
        float h = fminf(contentH + 16, maxH);
        r = popup_place(A.popupAnchor, 280, h);
        popup_card(r);
        if (CheckCollisionPointRec(GetMousePosition(), r)) A.fontScroll -= GetMouseWheelMove() * 60;
        A.fontScroll = Clamp(A.fontScroll, 0, fmaxf(0, contentH + 16 - h));
        ui_set_clip((Rectangle){ r.x, r.y + 6, r.width, r.height - 12 });
        ui_scissor(r.x, r.y + 6, r.width, r.height - 12);
        float y = r.y + 8 - A.fontScroll;
        lastGroup = -1;
        const char *groupNames[3] = { "De Windows", "Incluidas en el programa", "Mis fuentes" };
        for (int i = 0; i < g_fontCount; i++) {
            if (g_fonts[i].group != lastGroup) {
                lastGroup = g_fonts[i].group;
                ui_text_bold(groupNames[lastGroup], r.x + 18, y + 8, 14, COL_MUTED);
                y += 30;
            }
            Rectangle it = { r.x + 8, y, r.width - 16, rowH - 2 };
            y += rowH;
            if (it.y + it.height < r.y || it.y > r.y + r.height) continue;
            bool hover = ui_hover(it);
            bool cur = e && e->font == i;
            if (hover || cur) DrawRectangleRounded(it, 0.25f, 6, cur ? COL_ACCENT_LT : COL_HOVER);
            DrawTextEx(font_get_preview(i), g_fonts[i].name, (Vector2){ it.x + 12, it.y + 7 }, 25, 0, COL_TEXT);
            if (hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT) && e) {
                begin_change();
                e->font = i;
                fix_text_height(e);
                A.popup = POP_NONE;
            }
        }
        EndScissorMode();
        ui_clear_clip();
    } else if (A.popup == POP_EFFECT) {
        Element *e = selected();
        if (!e || e->type != EL_TEXT) { A.popup = POP_NONE; ui_set_layer(0); return; }
        r = popup_place(A.popupAnchor, 384, 330);
        popup_card(r);
        ui_text_bold("Efectos del texto", r.x + 18, r.y + 14, 18, COL_TEXT);
        float cw = 110, chh = 82;
        for (int fx = 0; fx < FX_COUNT; fx++) {
            Rectangle c = { r.x + 18 + (fx % 3) * (cw + 9), r.y + 46 + (fx / 3) * (chh + 30), cw, chh };
            bool hover = ui_hover(c);
            bool cur = e->effect == fx;
            Color cardBg = cur ? COL_ACCENT_LT : hover ? COL_HOVER : (Color){ 247, 248, 251, 255 };
            if (fx == FX_NEON) cardBg = (Color){ 30, 28, 52, 255 }; // el neón luce sobre oscuro
            DrawRectangleRounded(c, 0.15f, 6, cardBg);
            if (cur) DrawRectangleRoundedLinesEx(c, 0.15f, 6, 2, COL_ACCENT);
            // Muestra con la fuente y el color del texto
            Element p = *e;
            p.effect = fx;
            p.effectColor = fx == e->effect ? e->effectColor : effect_default_color(e, fx);
            if (fx == FX_NONE) p.effectColor = BLANK;
            strcpy(p.text, "Aa");
            p.fontSize = 44;
            p.align = ALIGN_CENTER;
            p.rotation = 0;
            p.opacity = 1;
            p.w = cw;
            p.h = 52;
            p.x = c.x;
            p.y = c.y + (chh - 52) / 2 - 2;
            if (p.fill.r > 235 && p.fill.g > 235 && p.fill.b > 235 && fx != FX_OUTLINE && fx != FX_NEON) p.fill = (Color){ 200, 200, 210, 255 };
            render_element(&p);
            float tw = ui_text_width(effect_name(fx), 15);
            ui_text(effect_name(fx), c.x + (cw - tw) / 2, c.y + chh + 5, 15, COL_TEXT);
            if (hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT) && !cur) {
                begin_change();
                e->effect = fx;
                e->effectColor = effect_default_color(e, fx);
            }
        }
        float y = r.y + 46 + 2 * (chh + 30) + 2;
        bool has = e->effect != FX_NONE && e->effect != FX_EMBOSS;
        if (has) {
            ui_text("Color", r.x + 18, y + 6, 15, COL_MUTED);
            Rectangle sw = { r.x + 66, y, 30, 28 };
            if (ui_swatch(sw, e->effectColor, false)) { open_color(COLOR_EFFECT, A.popupAnchor); ui_set_layer(0); return; }
        }
        if (e->effect != FX_NONE) {
            ui_text("Intensidad", r.x + 120, y + 6, 15, COL_MUTED);
            float v = e->effectAmount;
            int sr = ui_slider(20, (Rectangle){ r.x + 206, y + 8, r.width - 230, 12 }, &v, 0, 1);
            if (sr == 1) begin_change();
            if (sr) e->effectAmount = v;
        }
    } else if (A.popup == POP_ADJUST) {
        Element *e = selected();
        if (!e || e->type != EL_IMAGE) { A.popup = POP_NONE; ui_set_layer(0); return; }
        r = popup_place(A.popupAnchor, 380, 392);
        popup_card(r);
        ui_text_bold("Ajustar la foto", r.x + 18, r.y + 14, 18, COL_TEXT);
        struct { const char *name, *lo, *hi; float *v; } rows[] = {
            { "Brillo", "Oscura", "Clara", &e->brightness },
            { "Contraste", "Suave", "Fuerte", &e->contrast },
            { "Color", "Gris", "Vivo", &e->saturation },
            { "Calidez", "Fría", "Cálida", &e->warmth },
            { "Nitidez", "Suave", "Nítida", &e->sharpness },
            { "Viñeta", "Bordes claros", "Bordes oscuros", &e->vignette },
        };
        for (int i = 0; i < 6; i++) {
            float yy = r.y + 50 + i * 52;
            ui_text(rows[i].name, r.x + 18, yy, 17, COL_TEXT);
            char num[16];
            snprintf(num, sizeof(num), "%+.0f", *rows[i].v * 100);
            if (fabsf(*rows[i].v) < 0.005f) strcpy(num, "0");
            ui_text(num, r.x + r.width - 18 - ui_text_width(num, 16), yy, 16, COL_ACCENT);
            float v = *rows[i].v;
            int sr = ui_slider(40 + i, (Rectangle){ r.x + 22, yy + 26, r.width - 44, 12 }, &v, -1, 1);
            if (sr == 1) begin_change();
            if (sr) {
                if (fabsf(v) < 0.04f) v = 0;   // cerca del centro, se queda como estaba
                *rows[i].v = v;
            }
        }
        float by = r.y + r.height - 50;
        ui_text("Mitad de la barra = como está", r.x + 18, by + 10, 14, COL_MUTED);
        if (ui_button_enabled((Rectangle){ r.x + r.width - 140, by, 122, 36 }, "Como antes", BTN_NORMAL, img_adjusted(e))) {
            begin_change();
            img_apply_style(e, &IMG_STYLES[0]);
        }
    } else if (A.popup == POP_WEIGHT) {
        draw_weight_popup(&r);
        if (A.popup == POP_NONE) { ui_set_layer(0); return; }
    } else if (A.popup == POP_STYLES) {
        Element *e = selected();
        if (!e || e->type != EL_IMAGE) { A.popup = POP_NONE; ui_set_layer(0); return; }
        float cw = 120, chh = 90;
        r = popup_place(A.popupAnchor, 18 * 2 + 3 * cw + 2 * 10, 52 + 3 * (chh + 30));
        popup_card(r);
        ui_text_bold("Estilos de foto", r.x + 18, r.y + 14, 18, COL_TEXT);
        Texture2D tex = asset_texture(e->asset);
        for (int i = 0; i < IMG_STYLE_COUNT; i++) {
            const ImgStyle *st = &IMG_STYLES[i];
            Rectangle c = { r.x + 18 + (i % 3) * (cw + 10), r.y + 46 + (i / 3) * (chh + 30), cw, chh };
            bool hover = ui_hover(c);
            bool cur = e->brightness == st->b && e->contrast == st->c && e->saturation == st->s && e->warmth == st->w && e->sharpness == st->n && e->vignette == st->v;
            DrawRectangleRounded(c, 0.12f, 6, hover ? COL_HOVER : (Color){ 247, 248, 251, 255 });
            // Vista previa: la misma foto con el estilo puesto
            if (tex.id) {
                float k = fminf((cw - 8) / tex.width, (chh - 8) / tex.height);
                Element p = *e;
                img_apply_style(&p, st);
                p.rotation = 0; p.opacity = 1; p.strokeW = 0; p.visible = true;
                p.w = tex.width * k; p.h = tex.height * k;
                p.x = c.x + (cw - p.w) / 2; p.y = c.y + (chh - p.h) / 2;
                render_element(&p);
            }
            if (cur) DrawRectangleRoundedLinesEx(c, 0.12f, 6, 3, COL_ACCENT);
            float tw = ui_text_width(st->name, 15);
            ui_text(st->name, c.x + (cw - tw) / 2, c.y + chh + 5, 15, cur ? COL_ACCENT : COL_TEXT);
            if (hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT) && !cur) {
                begin_change();
                img_apply_style(e, st);
            }
        }
    } else if (A.popup == POP_COLOR) {
        r = popup_place(A.popupAnchor, 284, 372);
        popup_card(r);
        Color *cur = color_target_ptr();
        if (!cur) { A.popup = POP_NONE; ui_set_layer(0); return; }
        const char *title = A.colorTarget == COLOR_PEN ? "Color del lápiz" : A.colorTarget == COLOR_BG ? "Color de fondo" : A.colorTarget == COLOR_STROKE ? "Color del borde" : A.colorTarget == COLOR_EFFECT ? "Color del efecto" : A.colorTarget == COLOR_BTEXT ? "Color de las letras" : "Color";
        ui_text_bold(title, r.x + 16, r.y + 12, 18, COL_TEXT);
        g_popHsv.hue = A.hue; g_popHsv.sat = A.sat; g_popHsv.val = A.val; g_popHsv.drag = A.colorDrag;
        color_picker(r.x + 16, r.y + 44, r.width - 32, cur, &g_popHsv, set_target_color);
        A.hue = g_popHsv.hue; A.sat = g_popHsv.sat; A.val = g_popHsv.val; A.colorDrag = g_popHsv.drag;
    }
    A.popupRect = r;
    ui_set_layer(0);
}

// ------------------------------------------------------------------ Ventanas centrales (modales)

static void draw_modal(void)
{
    if (A.modal == MODAL_NONE) return;
    ui_set_layer(1);
    int sw = ui_sw(), sh = ui_sh();
    DrawRectangle(0, 0, sw, sh, (Color){ 15, 15, 30, 120 });
    if (A.modal == MODAL_NEW) {
        Rectangle r = { sw / 2.0f - 330, sh / 2.0f - 300, 660, 600 };
        popup_card(r);
        ui_text_bold("Crear un diseño nuevo", r.x + 28, r.y + 24, 24, COL_TEXT);
        ui_text("Elige el tamaño. Podrás cambiarlo después en \"Diseño\".", r.x + 28, r.y + 58, 16, COL_MUTED);
        for (int i = 0; i < PRESET_COUNT; i++) {
            Rectangle b = { r.x + 28 + (i % 2) * 306, r.y + 96 + (i / 2) * 70, 296, 60 };
            bool hover = ui_hover(b);
            DrawRectangleRounded(b, 0.2f, 6, hover ? COL_ACCENT_LT : COL_HOVER);
            ui_text_fit(PRESETS[i].name, b.x + 14, b.y + 9, b.width - 28, 17, COL_TEXT);
            char s[64];
            snprintf(s, sizeof(s), "%d × %d px", PRESETS[i].w, PRESETS[i].h);
            ui_text(s, b.x + 14, b.y + 33, 15, COL_MUTED);
            if (hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT) && confirm_discard()) {
                new_document(PRESETS[i].w, PRESETS[i].h);
                A.modal = MODAL_NONE;
            }
        }
        float y = r.y + 96 + ((PRESET_COUNT + 1) / 2) * 70 + 4;
        ui_text("Tamaño a medida:", r.x + 28, y + 10, 17, COL_TEXT);
        ui_textbox(101, (Rectangle){ r.x + 190, y, 100, 40 }, A.customW, 6, NULL);
        ui_text("×", r.x + 300, y + 9, 20, COL_MUTED);
        ui_textbox(102, (Rectangle){ r.x + 322, y, 100, 40 }, A.customH, 6, NULL);
        ui_text("px", r.x + 430, y + 10, 17, COL_MUTED);
        if (ui_button((Rectangle){ r.x + r.width - 140, y, 112, 40 }, "Crear", BTN_PRIMARY)) {
            int w = atoi(A.customW), h = atoi(A.customH);
            if (w >= 16 && h >= 16 && w <= 8000 && h <= 8000) {
                if (confirm_discard()) { new_document(w, h); A.modal = MODAL_NONE; }
            } else {
                plat_message(APP_NAME, "Escribe un ancho y un alto entre 16 y 8000 píxeles.");
            }
        }
        if (ui_button((Rectangle){ r.x + r.width - 140, r.y + r.height - 56, 112, 40 }, "Cancelar", BTN_NORMAL)) A.modal = MODAL_NONE;
    } else if (A.modal == MODAL_SAVE_TEMPLATE) {
        Rectangle r = { sw / 2.0f - 240, sh / 2.0f - 110, 480, 220 };
        popup_card(r);
        ui_text_bold("Guardar como plantilla", r.x + 28, r.y + 24, 22, COL_TEXT);
        ui_text("Aparecerá en \"Plantillas\" para usarla otras veces.", r.x + 28, r.y + 56, 16, COL_MUTED);
        bool submitted = false;
        ui_textbox(100, (Rectangle){ r.x + 28, r.y + 90, r.width - 56, 42 }, A.templateName, 60, &submitted);
        if (!A.templateName[0]) ui_text("Nombre de la plantilla", r.x + 40, r.y + 101, 18, (Color){ 160, 163, 180, 255 });
        bool save = ui_button((Rectangle){ r.x + r.width - 148, r.y + r.height - 62, 120, 42 }, "Guardar", BTN_PRIMARY) || submitted;
        if (ui_button((Rectangle){ r.x + r.width - 280, r.y + r.height - 62, 120, 42 }, "Cancelar", BTN_NORMAL)) A.modal = MODAL_NONE;
        if (save && A.templateName[0]) {
            stop_editing();
            if (templates_save(&A.doc, A.templateName)) {
                templates_refresh();
                toast("Plantilla guardada");
                A.panel = PANEL_TEMPLATES;
                A.panelOpen = true;
            } else {
                plat_message(APP_NAME, "No se ha podido guardar la plantilla.");
            }
            A.modal = MODAL_NONE;
        }
    } else if (A.modal == MODAL_SVG) {
        Rectangle r = { sw / 2.0f - 280, sh / 2.0f - 190, 560, 380 };
        popup_card(r);
        ui_text_bold("¿Cómo quieres abrir el dibujo?", r.x + 28, r.y + 24, 22, COL_TEXT);
        const char *base = GetFileName(A.svgPath);
        ui_text_fit(base, r.x + 28, r.y + 56, r.width - 56, 16, COL_MUTED);
        struct { const char *t, *d; } opt[3] = {
            { "Entero", "Una sola imagen, como está." },
            { "Por partes", "Cada bloque del dibujo se puede mover y borrar." },
            { "Por partes y colores", "Además, cada color por separado para poder cambiarlo." },
        };
        for (int i = 0; i < 3; i++) {
            Rectangle b = { r.x + 28, r.y + 92 + i * 76, r.width - 56, 66 };
            bool hover = ui_hover(b);
            DrawRectangleRounded(b, 0.2f, 6, hover ? COL_ACCENT_LT : COL_HOVER);
            ui_text_bold(opt[i].t, b.x + 16, b.y + 10, 18, COL_TEXT);
            ui_text(opt[i].d, b.x + 16, b.y + 37, 15, COL_MUTED);
            if (hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
                A.modal = MODAL_NONE;
                if (i == 0) {
                    int id = asset_load_file(A.svgPath);
                    if (id >= 0) add_image_asset(id, A.svgAt);
                    else plat_message(APP_NAME, "No se ha podido leer ese dibujo SVG.");
                } else {
                    int n = import_svg_parts(A.svgPath, i - 1, A.svgAt);
                    if (n <= 0) plat_message(APP_NAME, "No se ha podido leer ese dibujo SVG.");
                    else {
                        char m[120];
                        snprintf(m, sizeof(m), "Dibujo separado en %d partes. Míralas en \"Capas\".", n);
                        toast(m);
                    }
                }
            }
        }
        if (ui_button((Rectangle){ r.x + r.width - 140, r.y + r.height - 56, 112, 40 }, "Cancelar", BTN_NORMAL)) A.modal = MODAL_NONE;
    }
    ui_set_layer(0);
}

// ------------------------------------------------------------------ Iconos de los botones pequeños
// Dibujos sencillos hechos con líneas (unos 20 × 20 puntos), como en los programas de dibujo.

enum {
    IC_CROP, IC_CROP_ROUND, IC_ERASER, IC_LIGHT, IC_STYLES, IC_ROTATE, IC_FLIP, IC_WEIGHT,
    IC_WAND, IC_OCR, IC_FRONT, IC_BACK, IC_DUPLICATE, IC_LOCK, IC_UNLOCK, IC_DELETE,
    IC_TEXTFX, IC_ALIGN_L, IC_ALIGN_C, IC_ALIGN_R, IC_LINE_SOLID, IC_LINE_DASH, IC_LINE_DOT,
    IC_FX_NONE, IC_FX_SHADOW, IC_FX_RELIEF, IC_RESIZE, IC_MERGE, IC_CIRCLE, IC_OVAL, IC_FIT_FRAME,
    IC_UNDO, IC_REDO, IC_BRUSH, IC_CHECK, IC_CLOSE, IC_OPACITY, IC_THICK, IC_CORNERS, IC_SPACING,
    IC_CURVE, IC_SIZE, IC_TOLERANCE, IC_UNDO_STROKE, IC_PEN_SIZE,
};

#define IP(px, py) ((Vector2){ cx + (px), cy + (py) })

static void ic_tri(Vector2 a, Vector2 b, Vector2 c, Color col)
{
    DrawTriangle(a, b, c, col);   // raylib solo pinta un sentido: se prueban los dos
    DrawTriangle(a, c, b, col);
}

static void ic_line(float cx, float cy, float x1, float y1, float x2, float y2, float t, Color c)
{
    DrawLineEx(IP(x1, y1), IP(x2, y2), t, c);
}

static void ic_rect(float cx, float cy, float x, float y, float w, float h, Color c)
{
    DrawRectangleLinesEx((Rectangle){ cx + x, cy + y, w, h }, 2, c);
}

static void ic_squares(float cx, float cy, bool frontFilled, Color c, Color bg)
{
    if (frontFilled) {
        ic_rect(cx, cy, -9, -9, 12, 12, c);
        DrawRectangle((int)(cx - 3), (int)(cy - 3), 12, 12, c);
    } else {
        DrawRectangle((int)(cx - 9), (int)(cy - 9), 12, 12, c);
        DrawRectangle((int)(cx - 3), (int)(cy - 3), 12, 12, bg);
        ic_rect(cx, cy, -3, -3, 12, 12, c);
    }
}

static void draw_icon(int ic, float cx, float cy, Color c, Color bg)
{
    switch (ic) {
    case IC_CROP:
        ic_line(cx, cy, -5, -10, -5, 5, 2, c); ic_line(cx, cy, -6, 5, 10, 5, 2, c);
        ic_line(cx, cy, -10, -5, 5, -5, 2, c); ic_line(cx, cy, 5, -6, 5, 10, 2, c);
        break;
    case IC_CROP_ROUND:
        DrawRing(IP(0, 0), 6.5f, 8.5f, 0, 360, 32, c);
        ic_line(cx, cy, -10, -10, -6, -10, 2, c); ic_line(cx, cy, -10, -10, -10, -6, 2, c);
        ic_line(cx, cy, 10, 10, 6, 10, 2, c); ic_line(cx, cy, 10, 10, 10, 6, 2, c);
        break;
    case IC_ERASER:
        DrawRectanglePro((Rectangle){ cx + 1, cy - 2, 20, 9 }, (Vector2){ 10, 4.5f }, -40, c);
        DrawRectanglePro((Rectangle){ cx - 5, cy + 3, 6, 5 }, (Vector2){ 3, 2.5f }, -40, bg);
        ic_line(cx, cy, -10, 9, 10, 9, 2, c);
        break;
    case IC_LIGHT:
        DrawCircleV(IP(0, 0), 4.5f, c);
        for (int i = 0; i < 8; i++) {
            float a = i * PI / 4;
            ic_line(cx, cy, cosf(a) * 7, sinf(a) * 7, cosf(a) * 10, sinf(a) * 10, 2, c);
        }
        break;
    case IC_STYLES:
        DrawRing(IP(-3.5f, -2.5f), 4.5f, 6.2f, 0, 360, 24, c);
        DrawRing(IP(3.5f, -2.5f), 4.5f, 6.2f, 0, 360, 24, c);
        DrawRing(IP(0, 3.5f), 4.5f, 6.2f, 0, 360, 24, c);
        break;
    case IC_ROTATE:
    case IC_UNDO_STROKE:
        DrawRing(IP(0, 1), 6, 8, -60, 200, 24, c);
        ic_tri(IP(1, -11), IP(1, -1), IP(8, -6), c);
        if (ic == IC_UNDO_STROKE) { /* mismo dibujo, girado al revés con una raya */
            ic_line(cx, cy, -9, 10, 9, 10, 2, c);
        }
        break;
    case IC_FLIP:
        for (int i = 0; i < 5; i++) ic_line(cx, cy, 0, -10 + i * 4.5f, 0, -8 + i * 4.5f, 2, c);
        ic_tri(IP(-3, -7), IP(-10, 8), IP(-3, 8), c);
        ic_line(cx, cy, 3, -7, 10, 8, 2, c); ic_line(cx, cy, 10, 8, 3, 8, 2, c); ic_line(cx, cy, 3, 8, 3, -7, 2, c);
        break;
    case IC_WEIGHT:
        ic_tri(IP(-9, 9), IP(9, 9), IP(6, -3), c);
        ic_tri(IP(-9, 9), IP(6, -3), IP(-6, -3), c);
        DrawRing(IP(0, -6), 2.2f, 4, 0, 360, 16, c);
        break;
    case IC_WAND:
        ic_line(cx, cy, -9, 9, 4, -4, 3, c);
        ic_line(cx, cy, 7, -10, 7, -2, 2, c); ic_line(cx, cy, 3, -6, 11, -6, 2, c);
        DrawCircleV(IP(-3, -8), 1.5f, c); DrawCircleV(IP(9, 3), 1.5f, c);
        break;
    case IC_OCR:
        ic_line(cx, cy, -10, -10, -5, -10, 2, c); ic_line(cx, cy, -10, -10, -10, -5, 2, c);
        ic_line(cx, cy, 10, -10, 5, -10, 2, c); ic_line(cx, cy, 10, -10, 10, -5, 2, c);
        ic_line(cx, cy, -10, 10, -5, 10, 2, c); ic_line(cx, cy, -10, 10, -10, 5, 2, c);
        ic_line(cx, cy, 10, 10, 5, 10, 2, c); ic_line(cx, cy, 10, 10, 10, 5, 2, c);
        ic_line(cx, cy, -5, -5, 5, -5, 2.5f, c); ic_line(cx, cy, 0, -5, 0, 6, 2.5f, c);
        break;
    case IC_FRONT: ic_squares(cx, cy, true, c, bg); break;
    case IC_BACK: ic_squares(cx, cy, false, c, bg); break;
    case IC_DUPLICATE:
        ic_rect(cx, cy, -9, -9, 12, 12, c);
        DrawRectangle((int)(cx - 3), (int)(cy - 3), 12, 12, bg);
        ic_rect(cx, cy, -3, -3, 12, 12, c);
        ic_line(cx, cy, 3, 0, 3, 6, 1.6f, c); ic_line(cx, cy, 0, 3, 6, 3, 1.6f, c);
        break;
    case IC_LOCK:
    case IC_UNLOCK:
        DrawRectangleRounded((Rectangle){ cx - 8, cy - 1, 16, 11 }, 0.25f, 4, c);
        if (ic == IC_LOCK) DrawRing(IP(0, -2), 3.5f, 5.5f, 180, 360, 16, c), ic_line(cx, cy, -4.5f, -2, -4.5f, 0, 2, c), ic_line(cx, cy, 4.5f, -2, 4.5f, 0, 2, c);
        else DrawRing(IP(5, -4), 3.5f, 5.5f, 180, 360, 16, c), ic_line(cx, cy, 9.5f, -4, 9.5f, -1, 2, c);
        DrawCircleV(IP(0, 4), 1.6f, bg);
        break;
    case IC_DELETE:
        ic_line(cx, cy, -9, -6, 9, -6, 2, c);
        ic_rect(cx, cy, -3, -10, 6, 4, c);
        ic_line(cx, cy, -6, -5, -5, 10, 2, c); ic_line(cx, cy, 6, -5, 5, 10, 2, c); ic_line(cx, cy, -5, 10, 5, 10, 2, c);
        ic_line(cx, cy, -2, -2, -2, 7, 1.5f, c); ic_line(cx, cy, 2, -2, 2, 7, 1.5f, c);
        break;
    case IC_TEXTFX:
        DrawTextEx(g_uiFontBold, "A", IP(-6, -11), 24, 0, (Color){ c.r, c.g, c.b, 80 });
        DrawTextEx(g_uiFontBold, "A", IP(-8, -13), 24, 0, c);
        break;
    case IC_ALIGN_L: case IC_ALIGN_C: case IC_ALIGN_R: {
        float lens[4] = { 18, 12, 16, 10 };
        for (int i = 0; i < 4; i++) {
            float l = lens[i];
            float x0 = ic == IC_ALIGN_L ? -9 : ic == IC_ALIGN_R ? 9 - l : -l / 2;
            ic_line(cx, cy, x0, -7.5f + i * 5, x0 + l, -7.5f + i * 5, 2, c);
        }
        break;
    }
    case IC_LINE_SOLID: ic_line(cx, cy, -10, 0, 10, 0, 3, c); break;
    case IC_LINE_DASH: for (int i = 0; i < 3; i++) ic_line(cx, cy, -10 + i * 7.5f, 0, -5 + i * 7.5f, 0, 3, c); break;
    case IC_LINE_DOT: for (int i = 0; i < 5; i++) DrawCircleV(IP(-9 + i * 4.5f, 0), 1.7f, c); break;
    case IC_FX_NONE: ic_rect(cx, cy, -8, -8, 16, 16, c); break;
    case IC_FX_SHADOW:
        DrawRectangle((int)cx - 4, (int)cy - 4, 14, 14, (Color){ c.r, c.g, c.b, 90 });
        DrawRectangle((int)cx - 9, (int)cy - 9, 14, 14, bg);
        ic_rect(cx, cy, -9, -9, 14, 14, c);
        break;
    case IC_FX_RELIEF:
        ic_rect(cx, cy, -9, -5, 13, 13, c);
        ic_line(cx, cy, -9, -5, -4, -10, 2, c); ic_line(cx, cy, 4, -5, 9, -10, 2, c); ic_line(cx, cy, 4, 8, 9, 3, 2, c);
        ic_line(cx, cy, -4, -10, 9, -10, 2, c); ic_line(cx, cy, 9, -10, 9, 3, 2, c);
        break;
    case IC_RESIZE:
        ic_rect(cx, cy, -10, -8, 20, 16, c);
        ic_line(cx, cy, -5, 4, 5, -4, 2, c);
        ic_tri(IP(6, -5), IP(0, -5), IP(6, 1), c);
        ic_tri(IP(-6, 5), IP(0, 5), IP(-6, -1), c);
        break;
    case IC_MERGE:
        ic_rect(cx, cy, -10, -8, 20, 16, c);
        DrawRectangle((int)cx - 7, (int)cy - 5, 6, 10, c);
        DrawRectangle((int)cx + 1, (int)cy - 5, 6, 10, c);
        break;
    case IC_CIRCLE: DrawRing(IP(0, 0), 7.5f, 9.5f, 0, 360, 32, c); break;
    case IC_OVAL: DrawEllipseLines((int)cx, (int)cy, 10, 6, c); DrawEllipseLines((int)cx, (int)cy, 9, 5, c); break;
    case IC_FIT_FRAME:
        ic_rect(cx, cy, -10, -10, 20, 20, c);
        DrawRectangleLinesEx((Rectangle){ cx - 6, cy - 6, 12, 12 }, 3, c);
        break;
    case IC_UNDO: case IC_REDO: {
        float s = ic == IC_UNDO ? 1 : -1;
        DrawRing(IP(s * 2, 2), 5, 7, 180, 360, 20, c);
        ic_tri(IP(s * -9, 1), IP(s * -1, 1), IP(s * -5, 7), c);
        break;
    }
    case IC_BRUSH:
        ic_line(cx, cy, 9, -9, -1, 1, 3, c);
        DrawCircleV(IP(-4, 4), 4.5f, c);
        ic_tri(IP(-8, 5), IP(-1, 8), IP(-10, 10), c);
        break;
    case IC_CHECK:
        ic_line(cx, cy, -8, 0, -3, 6, 3, c); ic_line(cx, cy, -4, 6, 9, -7, 3, c);
        break;
    case IC_CLOSE:
        ic_line(cx, cy, -7, -7, 7, 7, 2.5f, c); ic_line(cx, cy, 7, -7, -7, 7, 2.5f, c);
        break;
    case IC_OPACITY:
        DrawRing(IP(0, 0), 7.5f, 9.3f, 0, 360, 32, c);
        DrawCircleSector(IP(0, 0), 8, 90, 270, 16, c);
        break;
    case IC_THICK: case IC_PEN_SIZE:
        ic_line(cx, cy, -9, -6, 9, -6, 1, c);
        ic_line(cx, cy, -9, 0, 9, 0, 2.5f, c);
        ic_line(cx, cy, -9, 7, 9, 7, 4.5f, c);
        break;
    case IC_CORNERS:
        DrawRing(IP(1, 1), 8, 10, 180, 270, 12, c);
        ic_line(cx, cy, -8, 1, -8, 10, 2, c); ic_line(cx, cy, 1, -8, 10, -8, 2, c);
        break;
    case IC_SPACING:
        DrawTextEx(g_uiFontBold, "A", IP(-10, -11), 15, 0, c);
        DrawTextEx(g_uiFontBold, "A", IP(2, -11), 15, 0, c);
        ic_line(cx, cy, -9, 7, 9, 7, 2, c);
        ic_tri(IP(-10, 7), IP(-6, 3.5f), IP(-6, 10.5f), c);
        ic_tri(IP(10, 7), IP(6, 3.5f), IP(6, 10.5f), c);
        break;
    case IC_CURVE: DrawRing(IP(0, 10), 10, 12, 205, 335, 20, c); break;
    case IC_SIZE:
        DrawCircleV(IP(-5, 4), 4, c);
        DrawRing(IP(4, -2), 6, 7.8f, 0, 360, 24, c);
        break;
    case IC_TOLERANCE:
        DrawRectangle((int)cx - 10, (int)cy - 7, 7, 14, c);
        DrawRectangle((int)cx - 3, (int)cy - 7, 7, 14, (Color){ c.r, c.g, c.b, 140 });
        DrawRectangle((int)cx + 4, (int)cy - 7, 6, 14, (Color){ c.r, c.g, c.b, 60 });
        break;
    default: break;
    }
}

// Botón pequeño con dibujo. active = encendido (fondo violeta claro).
static bool icon_button(Rectangle r, int ic, bool active, bool enabled, Color tone)
{
    bool hover = enabled && ui_hover(r);
    bool down = hover && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    Color bg = active ? COL_ACCENT_LT : hover ? COL_HOVER : COL_PANEL;
    if (down) bg = (Color){ 226, 228, 238, 255 };
    if (active || hover) DrawRectangleRounded(r, 0.25f, 6, bg);
    if (active) DrawRectangleRoundedLinesEx(r, 0.25f, 6, 1, (Color){ 190, 175, 255, 255 });
    Color c = active ? COL_ACCENT : tone;
    if (!enabled) c.a = 80;
    draw_icon(ic, r.x + r.width / 2, r.y + r.height / 2, c, active || hover ? bg : COL_PANEL);
    return enabled && hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
}

// ------------------------------------------------------------------ Barra superior

// Botón pequeño blanco sobre la barra de colores de arriba
static bool top_icon(Rectangle r, int ic, bool enabled, const char *tip, const char *desc)
{
    bool hover = enabled && ui_hover(r);
    if (hover) DrawRectangleRounded(r, 0.3f, 6, (Color){ 255, 255, 255, 50 });
    draw_icon(ic, r.x + r.width / 2, r.y + r.height / 2, enabled ? WHITE : (Color){ 255, 255, 255, 90 }, BLANK);
    ui_tooltip(r, tip, desc);
    return hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
}

static void draw_topbar(void)
{
    int sw = ui_sw();
    DrawRectangleGradientH(0, 0, sw, TOPBAR_H, COL_ACCENT2, COL_ACCENT);
    // Logotipo
    DrawRectangleRounded((Rectangle){ 12, 9, 26, 26 }, 0.35f, 8, WHITE);
    DrawCircle(21, 19, 5, COL_ACCENT2);
    DrawTriangle((Vector2){ 28.5f, 17 }, (Vector2){ 23, 31 }, (Vector2){ 34, 31 }, COL_ACCENT);
    ui_text_bold(APP_NAME, 46, 12, 18, WHITE);

    float x = 46 + ui_text_width(APP_NAME, 18) + 22;
    Rectangle bFile = { x, 6, 84, 32 };
    if (ui_button(bFile, "Archivo", BTN_TOP)) { if (A.popup == POP_FILE) A.popup = POP_NONE; else open_popup(POP_FILE, bFile); }
    ui_tooltip(bFile, "Archivo", "Nuevo, abrir, guardar, importar dibujos y más");
    x += 92;
    if (top_icon((Rectangle){ x, 6, 32, 32 }, IC_UNDO, history_can_undo(), "Deshacer (Ctrl+Z)", "Quita el último cambio")) cmd_undo();
    x += 36;
    if (top_icon((Rectangle){ x, 6, 32, 32 }, IC_REDO, history_can_redo(), "Rehacer (Ctrl+Y)", "Vuelve a poner lo que quitaste")) cmd_redo();
    x += 44;

    char title[400];
    snprintf(title, sizeof(title), "%s%s", doc_display_name(), A.dirty ? " (sin guardar)" : "");
    float right = sw - 10;
    Rectangle bExport = { right - 112, 6, 112, 32 };
    Rectangle bTpl = { bExport.x - 166, 6, 158, 32 };
    float maxW = bTpl.x - x - 20;
    float tw = ui_text_width(title, 17);
    float tx = fmaxf(x + 10, (sw - tw) / 2);
    if (tx + tw > bTpl.x - 20) tx = x + 10;
    ui_text_fit(title, tx, 12, maxW, 17, (Color){ 255, 255, 255, 230 });

    if (ui_button(bTpl, "Guardar plantilla", BTN_TOP)) { A.modal = MODAL_SAVE_TEMPLATE; A.templateName[0] = 0; ui_focus_textbox(100); }
    DrawRectangleRoundedLinesEx(bTpl, 0.45f, 8, 1, (Color){ 255, 255, 255, 150 });
    ui_tooltip(bTpl, "Guardar plantilla", "Guarda este diseño para usarlo otra vez");
    bool h = ui_hover(bExport);
    DrawRectangleRounded(bExport, 0.45f, 8, h ? (Color){ 245, 243, 255, 255 } : WHITE);
    ui_text_center("Exportar", bExport, 17, COL_ACCENT);
    ui_tooltip(bExport, "Exportar", "Guarda el diseño como foto (PNG, JPG) o PDF");
    if (h && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) { if (A.popup == POP_EXPORT) A.popup = POP_NONE; else open_popup(POP_EXPORT, bExport); }
}

// ------------------------------------------------------------------ Barra lateral (iconos)

static void icon_panel(PanelId p, float cx, float cy, Color c)
{
    switch (p) {
    case PANEL_DESIGN:
        DrawRectangleRoundedLinesEx((Rectangle){ cx - 11, cy - 9, 22, 18 }, 0.2f, 4, 2, c);
        DrawLineEx((Vector2){ cx - 11, cy - 3 }, (Vector2){ cx + 11, cy - 3 }, 2, c);
        break;
    case PANEL_TEMPLATES:
        for (int i = 0; i < 4; i++) DrawRectangleRounded((Rectangle){ cx - 10 + (i % 2) * 11, cy - 10 + (i / 2) * 11, 9, 9 }, 0.3f, 4, c);
        break;
    case PANEL_ELEMENTS:
        DrawCircleV((Vector2){ cx - 5, cy - 4 }, 6, c);
        DrawRectangle((int)cx + 1, (int)cy - 1, 10, 10, c);
        DrawTriangle((Vector2){ cx - 6, cy + 2 }, (Vector2){ cx - 12, cy + 11 }, (Vector2){ cx, cy + 11 }, c);
        break;
    case PANEL_CLIPART:
        DrawCircleLinesV((Vector2){ cx, cy }, 11, c);
        DrawCircleLinesV((Vector2){ cx, cy }, 10.4f, c);
        DrawCircleV((Vector2){ cx - 4, cy - 3 }, 1.8f, c);
        DrawCircleV((Vector2){ cx + 4, cy - 3 }, 1.8f, c);
        DrawRing((Vector2){ cx, cy + 1 }, 4.5f, 6, 20, 160, 10, c);
        break;
    case PANEL_TEXT:
        DrawTextEx(g_uiFontBold, "T", (Vector2){ cx - 7, cy - 13 }, 26, 0, c);
        break;
    case PANEL_IMAGES:
        DrawRectangleRoundedLinesEx((Rectangle){ cx - 11, cy - 9, 22, 18 }, 0.2f, 4, 2, c);
        DrawTriangle((Vector2){ cx - 3, cy - 1 }, (Vector2){ cx - 9, cy + 7 }, (Vector2){ cx + 3, cy + 7 }, c);
        DrawTriangle((Vector2){ cx + 4, cy + 1 }, (Vector2){ cx, cy + 7 }, (Vector2){ cx + 9, cy + 7 }, c);
        DrawCircleV((Vector2){ cx + 5, cy - 4 }, 2.5f, c);
        break;
    case PANEL_LAYERS:
        for (int i = 0; i < 3; i++) DrawRectangleRoundedLinesEx((Rectangle){ cx - 10 + i * 2, cy - 10 + i * 6, 18, 8 }, 0.3f, 4, 2, c);
        break;
    default:
        break;
    }
}

static const char *PANEL_NAMES[PANEL_COUNT] = { "Diseño", "Plantillas", "Elementos", "Dibujos", "Texto", "Imágenes", "Capas" };
static const char *PANEL_TIPS[PANEL_COUNT] = {
    "Color de fondo y tamaño del lienzo",
    "Diseños ya hechos para empezar",
    "Formas, líneas, marcos, adornos y letreros",
    "Dibujos y emojis para añadir",
    "Títulos y textos",
    "Tus fotos e imágenes",
    "Todo lo que hay en el diseño, por orden",
};

static void draw_rail(void)
{
    int sh = ui_sh();
    DrawRectangle(0, TOPBAR_H, RAIL_W, sh - TOPBAR_H, COL_RAIL);
    for (int i = 0; i < PANEL_COUNT; i++) {
        Rectangle r = { 5, TOPBAR_H + 6 + i * 46.0f, RAIL_W - 10, 40 };
        bool active = A.panelOpen && A.panel == (PanelId)i;
        bool hover = ui_hover(r);
        if (active || hover) DrawRectangleRounded(r, 0.25f, 6, active ? (Color){ 255, 255, 255, 30 } : (Color){ 255, 255, 255, 14 });
        if (active) DrawRectangleRounded((Rectangle){ 1, r.y + 8, 3, r.height - 16 }, 1, 4, COL_ACCENT2);
        Color c = active ? WHITE : COL_RAIL_TXT;
        icon_panel((PanelId)i, r.x + r.width / 2, r.y + r.height / 2, c);
        ui_tooltip_right(r, PANEL_NAMES[i], PANEL_TIPS[i]);
        if (hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
            if (active) A.panelOpen = false;
            else {
                A.panel = (PanelId)i;
                A.panelOpen = true;
                A.panelScroll = 0;
                if (i == PANEL_TEMPLATES) templates_refresh();
            }
        }
    }
}

// ------------------------------------------------------------------ Panel lateral

static float section_title(const char *t, float x, float y)
{
    ui_text_bold(t, x, y, 17, COL_TEXT);
    return y + 30;
}

static void draw_shape_preview(int type, Rectangle cell)
{
    Element e = element_default(type);
    e.w = cell.width * 0.62f;
    e.h = (type == EL_LINE || type == EL_ARROW) ? 16 : cell.height * 0.62f;
    if (type == EL_LINE || type == EL_ARROW) e.strokeW = 5;
    if (type == EL_CURVE || type == EL_PATH) { e.strokeW = 5; e.h = cell.height * 0.45f; }
    if (type == EL_PATH) strcpy(e.text, "0,700 150,250 300,650 450,200 600,700 750,150 900,550 1000,400");
    if (type == EL_BLOCKARROW) e.h = cell.height * 0.42f;
    if (type == EL_BUBBLE) e.strokeW = 3;
    if (type == EL_RECT) e.fill = (Color){ 125, 92, 255, 255 };
    e.x = cell.x + (cell.width - e.w) / 2;
    e.y = cell.y + (cell.height - e.h) / 2;
    render_element(&e);
}

static bool g_bgPushed;
static void set_bg_color(Color c)
{
    if (!g_bgPushed) { begin_change(); g_bgPushed = true; }
    A.doc.bg = c;
}

static float panel_design(float x, float y, float w)
{
    y = section_title("Color de fondo", x, y);
    // Los mismos colores que para los textos, y el cuadro para elegir cualquiera
    if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) g_bgPushed = false;
    if (!g_bgHsv.drag) {
        Vector3 hsv = ColorToHSV(A.doc.bg);
        if (hsv.y > 0.01f) g_bgHsv.hue = hsv.x;
        g_bgHsv.sat = hsv.y; g_bgHsv.val = hsv.z;
    }
    y = color_picker(x, y, fminf(w, 300), &A.doc.bg, &g_bgHsv, set_bg_color) + 24;
    y = section_title("Tamaño del lienzo", x, y);
    char cur[80];
    snprintf(cur, sizeof(cur), "Ahora: %d × %d píxeles", A.doc.w, A.doc.h);
    ui_text(cur, x, y - 4, 16, COL_MUTED);
    y += 24;
    for (int i = 0; i < PRESET_COUNT; i++) {
        Rectangle b = { x, y, w, 50 };
        bool hover = ui_hover(b);
        bool isCur = A.doc.w == PRESETS[i].w && A.doc.h == PRESETS[i].h;
        if (hover || isCur) DrawRectangleRounded(b, 0.2f, 6, isCur ? COL_ACCENT_LT : COL_HOVER);
        // Miniatura de la proporción
        float s = 30.0f / fmaxf(PRESETS[i].w, PRESETS[i].h);
        float pw = PRESETS[i].w * s, ph = PRESETS[i].h * s;
        DrawRectangleLinesEx((Rectangle){ b.x + 12 + (30 - pw) / 2, b.y + 10 + (30 - ph) / 2, pw, ph }, 2, COL_MUTED);
        ui_text_fit(PRESETS[i].name, b.x + 54, b.y + 6, w - 64, 16, COL_TEXT);
        char d[40];
        snprintf(d, sizeof(d), "%d × %d", PRESETS[i].w, PRESETS[i].h);
        ui_text(d, b.x + 54, b.y + 27, 14, COL_MUTED);
        if (hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT) && !isCur) {
            begin_change();
            // Escalamos el contenido para que siga encajando
            float sc = fminf((float)PRESETS[i].w / A.doc.w, (float)PRESETS[i].h / A.doc.h);
            float ox = (PRESETS[i].w - A.doc.w * sc) / 2, oy = (PRESETS[i].h - A.doc.h * sc) / 2;
            for (int k = 0; k < A.doc.count; k++) {
                Element *e = &A.doc.el[k];
                e->x = e->x * sc + ox; e->y = e->y * sc + oy;
                e->w *= sc; e->h *= sc;
                if (e->type == EL_TEXT) { e->fontSize *= sc; fix_text_height(e); }
                if (e->type != EL_TEXT && e->type != EL_IMAGE) e->strokeW *= sc;
            }
            A.doc.w = PRESETS[i].w;
            A.doc.h = PRESETS[i].h;
            fit_view();
        }
        y += 54;
    }
    y += 10;
    if (ui_button((Rectangle){ x, y, w, 44 }, "Crear un diseño nuevo...", BTN_PRIMARY)) A.modal = MODAL_NEW;
    return y + 54;
}

static float panel_templates(float x, float y, float w)
{
    if (ui_button((Rectangle){ x, y, w, 44 }, "Guardar este diseño como plantilla", BTN_PRIMARY)) {
        A.modal = MODAL_SAVE_TEMPLATE;
        A.templateName[0] = 0;
        ui_focus_textbox(100);
    }
    y += 60;
    y = section_title("Mis plantillas", x, y);
    if (g_templateCount == 0) {
        ui_text("Todavía no hay plantillas.", x, y, 16, COL_MUTED);
        return y + 30;
    }
    float cw = (w - 12) / 2, chh = cw + 30;
    int deleteIndex = -1;
    for (int i = 0; i < g_templateCount; i++) {
        Rectangle cell = { x + (i % 2) * (cw + 12), y + (i / 2) * (chh + 10), cw, cw };
        bool hover = ui_hover(cell);
        DrawRectangleRounded(cell, 0.06f, 6, COL_HOVER);
        TemplateInfo *t = &g_templates[i];
        if (t->thumb.id) {
            float s = fminf((cw - 12) / t->thumb.width, (cw - 12) / t->thumb.height);
            float tw = t->thumb.width * s, th = t->thumb.height * s;
            Rectangle dst = { cell.x + (cw - tw) / 2, cell.y + (cw - th) / 2, tw, th };
            DrawRectangleRec((Rectangle){ dst.x + 1, dst.y + 2, dst.width, dst.height }, (Color){ 0, 0, 0, 25 });
            DrawTexturePro(t->thumb, (Rectangle){ 0, 0, (float)t->thumb.width, (float)t->thumb.height }, dst, (Vector2){ 0 }, 0, WHITE);
        }
        if (hover) DrawRectangleRoundedLinesEx(cell, 0.06f, 6, 2, COL_ACCENT);
        ui_text_fit(t->name, cell.x + 2, cell.y + cw + 6, cw - 4, 15, COL_TEXT);
        Rectangle del = { cell.x + cw - 30, cell.y + 6, 24, 24 };
        bool overDel = false;
        if (hover) {
            overDel = ui_hover(del);
            DrawCircleV((Vector2){ del.x + 12, del.y + 12 }, 12, overDel ? COL_DANGER : (Color){ 0, 0, 0, 120 });
            DrawLineEx((Vector2){ del.x + 7, del.y + 7 }, (Vector2){ del.x + 17, del.y + 17 }, 2, WHITE);
            DrawLineEx((Vector2){ del.x + 17, del.y + 7 }, (Vector2){ del.x + 7, del.y + 17 }, 2, WHITE);
        }
        if (hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
            if (overDel) deleteIndex = i;
            else open_template(i);
        }
    }
    if (deleteIndex >= 0) {
        char msg[400];
        snprintf(msg, sizeof(msg), "¿Borrar la plantilla \"%s\"?", g_templates[deleteIndex].name);
        if (plat_ask_yes_no_cancel(APP_NAME, msg) == 1) {
            templates_delete(deleteIndex);
            templates_refresh();
        }
    }
    int rows = (g_templateCount + 1) / 2;
    return y + rows * (chh + 10);
}

static void start_pen(void);
static bool g_bannerFresh;   // letrero recién puesto: lo primero que escribas sustituye el texto de ejemplo

static float panel_elements(float x, float y, float w)
{
    y = section_title("Formas", x, y);
    // -1 = rectángulo redondeado
    int shapes[] = { EL_RECT, -1, EL_ELLIPSE, EL_TRIANGLE, EL_DIAMOND, EL_PENTAGON, EL_HEXAGON, EL_OCTAGON,
                     EL_STAR, EL_HEART, EL_CROSS, EL_BLOCKARROW, EL_BUBBLE };
    int ns = (int)(sizeof(shapes) / sizeof(shapes[0]));
    float cs = (w - 20) / 3;
    for (int i = 0; i < ns; i++) {
        Rectangle cell = { x + (i % 3) * (cs + 10), y + (i / 3) * (cs + 10), cs, cs };
        bool hover = ui_hover(cell);
        DrawRectangleRounded(cell, 0.12f, 6, hover ? COL_ACCENT_LT : COL_HOVER);
        if (shapes[i] < 0) {
            Element e = element_default(EL_RECT);
            e.w = cs * 0.62f; e.h = cs * 0.62f; e.roundness = 0.5f;
            e.fill = (Color){ 31, 181, 166, 255 };
            e.x = cell.x + (cs - e.w) / 2; e.y = cell.y + (cs - e.h) / 2;
            render_element(&e);
            if (hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
                add_shape(EL_RECT);
                Element *s = selected();
                if (s) { s->roundness = 0.4f; s->fill = e.fill; }
            }
        } else {
            draw_shape_preview(shapes[i], cell);
            if (hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) add_shape(shapes[i]);
        }
    }
    y += ((ns + 2) / 3) * (cs + 10) + 10;

    // Formas que ya vienen con relieve 3D
    y = section_title("Con relieve 3D", x, y);
    int fx3d[] = { EL_RECT, EL_ELLIPSE, EL_STAR, EL_HEART, EL_HEXAGON, EL_BLOCKARROW };
    Color fx3dCol[] = { { 125, 92, 255, 255 }, { 31, 181, 166, 255 }, { 255, 196, 40, 255 }, { 240, 70, 110, 255 }, { 255, 140, 60, 255 }, { 60, 140, 240, 255 } };
    for (int i = 0; i < 6; i++) {
        Rectangle cell = { x + (i % 3) * (cs + 10), y + (i / 3) * (cs + 10), cs, cs };
        bool hover = ui_hover(cell);
        DrawRectangleRounded(cell, 0.12f, 6, hover ? COL_ACCENT_LT : COL_HOVER);
        Element e = element_default(fx3d[i]);
        e.w = cs * 0.56f; e.h = fx3d[i] == EL_BLOCKARROW ? cs * 0.36f : cs * 0.56f;
        e.fill = fx3dCol[i];
        e.effect = FX_RELIEF; e.effectAmount = 0.5f;
        e.x = cell.x + (cs - e.w) / 2 - cs * 0.04f; e.y = cell.y + (cs - e.h) / 2 - cs * 0.05f;
        render_element(&e);
        if (hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
            add_shape(fx3d[i]);
            Element *s = selected();
            if (s) { s->fill = e.fill; s->effect = FX_RELIEF; s->effectAmount = 0.5f; }
        }
    }
    y += 2 * (cs + 10) + 10;

    y = section_title("Líneas", x, y);
    // tipo, estilo (0 continua, 1 discontinua, 2 puntos)
    int lt[6][2] = { { EL_LINE, 0 }, { EL_LINE, 1 }, { EL_LINE, 2 }, { EL_ARROW, 0 }, { EL_CURVE, 0 }, { EL_PATH, 0 } };
    const char *ln[6] = { "Recta", "Discontinua", "De puntos", "Flecha", "Curva", "A mano" };
    float lh = cs * 0.78f;
    for (int i = 0; i < 6; i++) {
        Rectangle cell = { x + (i % 3) * (cs + 10), y + (i / 3) * (lh + 10), cs, lh };
        bool hover = ui_hover(cell);
        bool active = lt[i][0] == EL_PATH && A.penMode;
        DrawRectangleRounded(cell, 0.12f, 6, active ? COL_ACCENT : hover ? COL_ACCENT_LT : COL_HOVER);
        Element e = element_default(lt[i][0]);
        e.lineStyle = lt[i][1];
        e.strokeW = 5;
        e.w = cs * 0.66f;
        e.h = (lt[i][0] == EL_LINE || lt[i][0] == EL_ARROW) ? 16 : lh * 0.34f;
        if (lt[i][0] == EL_PATH) strcpy(e.text, "0,700 150,250 300,650 450,200 600,700 750,150 900,550 1000,400");
        if (active) e.fill = WHITE;
        e.x = cell.x + (cs - e.w) / 2; e.y = cell.y + lh * 0.42f - e.h / 2;
        render_element(&e);
        ui_text_center(ln[i], (Rectangle){ cell.x, cell.y + lh - 26, cs, 22 }, 14, active ? WHITE : COL_MUTED);
        if (hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
            if (lt[i][0] == EL_PATH) start_pen();
            else {
                add_shape(lt[i][0]);
                Element *s = selected();
                if (s) s->lineStyle = lt[i][1];
            }
        }
    }
    y += 2 * (lh + 10) + 10;
    // Marcos para rodear todo el diseño
    y = section_title("Marcos para rodear el diseño", x, y);
    float fh = cs * 0.95f;
    for (int i = 0; i < FRAME_VARIANTS; i++) {
        Rectangle cell = { x + (i % 3) * (cs + 10), y + (i / 3) * (fh + 10), cs, fh };
        bool hover = ui_hover(cell);
        DrawRectangleRounded(cell, 0.12f, 6, hover ? COL_ACCENT_LT : COL_HOVER);
        Element e = element_default(EL_FRAME);
        e.variant = i;
        e.strokeW = 1.4f;
        e.x = cell.x + 8; e.y = cell.y + 8; e.w = cs - 16; e.h = fh - 36;
        render_element(&e);
        ui_text_center(frame_variant_name(i), (Rectangle){ cell.x, cell.y + fh - 26, cs, 22 }, 13, COL_MUTED);
        if (hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
            add_shape(EL_FRAME);
            Element *s = selected();
            if (s) s->variant = i;
        }
    }
    y += ((FRAME_VARIANTS + 2) / 3) * (fh + 10) + 10;

    // Adornos sueltos
    y = section_title("Espirales y adornos", x, y);
    static const float ornAspect[ORNAMENT_VARIANTS] = { 1, 2, 1.1f, 4, 1, 1, 4, 4 };
    for (int i = 0; i < ORNAMENT_VARIANTS; i++) {
        Rectangle cell = { x + (i % 3) * (cs + 10), y + (i / 3) * (fh + 10), cs, fh };
        bool hover = ui_hover(cell);
        DrawRectangleRounded(cell, 0.12f, 6, hover ? COL_ACCENT_LT : COL_HOVER);
        Element e = element_default(EL_ORNAMENT);
        e.variant = i;
        e.strokeW = 2;
        float bw = cs * 0.74f, bh = bw / ornAspect[i];
        if (bh > fh * 0.55f) { bh = fh * 0.55f; bw = bh * ornAspect[i]; }
        e.w = bw; e.h = bh;
        e.x = cell.x + (cs - bw) / 2; e.y = cell.y + (fh - 26 - bh) / 2 + 2;
        render_element(&e);
        ui_text_center(ornament_variant_name(i), (Rectangle){ cell.x, cell.y + fh - 26, cs, 22 }, 13, COL_MUTED);
        if (hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
            add_shape(EL_ORNAMENT);
            Element *s = selected();
            if (s) {
                float sz = base_size();
                s->variant = i;
                s->w = ornAspect[i] >= 2 ? sz * 1.6f : sz;
                s->h = s->w / ornAspect[i];
                Vector2 c = doc_center();
                s->x = c.x - s->w / 2; s->y = c.y - s->h / 2;
            }
        }
    }
    y += ((ORNAMENT_VARIANTS + 2) / 3) * (fh + 10) + 10;

    // Letreros: cintas con el texto en curva
    y = section_title("Letreros", x, y);
    float bwc = (w - 10) / 2, bhc = bwc * 0.5f;
    for (int i = 0; i < BANNER_VARIANTS; i++) {
        Rectangle cell = { x + (i % 2) * (bwc + 10), y + (i / 2) * (bhc + 10), bwc, bhc };
        bool hover = ui_hover(cell);
        DrawRectangleRounded(cell, 0.12f, 6, hover ? COL_ACCENT_LT : COL_HOVER);
        Element e = element_default(EL_BANNER);
        e.variant = i;
        e.w = bwc * 0.9f; e.h = bhc * 0.62f;
        e.strokeW = 1.2f;
        e.fontSize = e.h * 0.4f;
        int f = font_find("Cinzel");
        if (f >= 0) e.font = f;
        strcpy(e.text, "Texto");
        e.x = cell.x + (bwc - e.w) / 2; e.y = cell.y + (bhc - 22 - e.h) / 2 + 2;
        render_element(&e);
        ui_text_center(banner_variant_name(i), (Rectangle){ cell.x, cell.y + bhc - 24, bwc, 22 }, 13, COL_MUTED);
        if (hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
            add_shape(EL_BANNER);
            Element *s = selected();
            if (s) { s->variant = i; g_bannerFresh = true; ui_focus_textbox(TB_BANNER_TEXT); }
        }
    }
    y += ((BANNER_VARIANTS + 1) / 2) * (bhc + 10) + 10;

    ui_text("Consejo: con Mayús. pulsada las formas", x, y, 15, COL_MUTED);
    ui_text("mantienen la proporción y giran de 15° en 15°.", x, y + 20, 15, COL_MUTED);
    return y + 50;
}

// ------------------------------------------------------------------ Dibujos incluidos
// Están en la carpeta "dibujos" junto al programa, una subcarpeta por tema.

typedef struct { char path[1400]; Texture2D thumb; bool tried; } ClipItem;
static const struct { const char *folder; const char *title; } CLIP_CATS[] = {
    { "01-fiestas", "Fiestas y cumpleaños" }, { "02-amor", "Amor" }, { "03-naturaleza", "Naturaleza" },
    { "04-animales", "Animales" }, { "05-comida", "Comida" }, { "06-casa-y-cole", "Casa y cole" },
    { "07-viajes", "Viajes" }, { "08-navidad-y-fiestas", "Navidad, Halloween y Pascua" },
    { "09-caras-y-manos", "Caras y manos" }, { "10-simbolos", "Símbolos" },
};
#define CLIP_CAT_COUNT ((int)(sizeof(CLIP_CATS) / sizeof(CLIP_CATS[0])))
#define MAX_CLIPS 1000
static ClipItem g_clips[MAX_CLIPS];
static int g_clipCount = 0;
static int g_clipCatStart[CLIP_CAT_COUNT + 1];
static bool g_clipsLoaded = false;

static int cmp_str260(const void *a, const void *b) { return strcmp((const char *)a, (const char *)b); }

static void clipart_init(void)
{
    if (g_clipsLoaded) return;
    g_clipsLoaded = true;
    static char names[300][260];
    for (int c = 0; c < CLIP_CAT_COUNT; c++) {
        g_clipCatStart[c] = g_clipCount;
        char dir[1300];
        snprintf(dir, sizeof(dir), "%sdibujos/%s", GetApplicationDirectory(), CLIP_CATS[c].folder);
        int n = plat_list_dir(dir, ".svg", names, 300);
        qsort(names, n, 260, cmp_str260);
        for (int i = 0; i < n && g_clipCount < MAX_CLIPS; i++) {
            ClipItem *it = &g_clips[g_clipCount++];
            memset(it, 0, sizeof(*it));
            snprintf(it->path, sizeof(it->path), "%s/%s", dir, names[i]);
        }
    }
    g_clipCatStart[CLIP_CAT_COUNT] = g_clipCount;
}

static Texture2D clip_thumb(int i, int *budget)
{
    ClipItem *it = &g_clips[i];
    if (!it->tried && *budget > 0) {
        (*budget)--;
        it->tried = true;
        int size = 0;
        unsigned char *data = plat_read_file(it->path, &size);
        if (data) {
            Image img = svg_to_image(data, size, 96);
            free(data);
            if (img.data) {
                it->thumb = LoadTextureFromImage(img);
                SetTextureFilter(it->thumb, TEXTURE_FILTER_BILINEAR);
                UnloadImage(img);
            }
        }
    }
    return it->thumb;
}

static void add_clip(int i)
{
    int id = asset_load_file(g_clips[i].path);
    if (id < 0) { toast("No se ha podido abrir ese dibujo"); return; }
    add_image_asset(id, doc_center());
    Element *e = selected();
    if (e) {
        // Los dibujos entran más pequeños que las fotos
        float s = base_size() / fmaxf(e->w, e->h);
        Vector2 c = { e->x + e->w / 2, e->y + e->h / 2 };
        e->w *= s; e->h *= s;
        e->x = c.x - e->w / 2; e->y = c.y - e->h / 2;
    }
}

// ------------------------------------------------------------------ Mis dibujos
// Los dibujos propios de una carpeta del ordenador (los de vecteezy, vector4free...).
// No se pueden incluir en el programa por su licencia: se leen de esa carpeta y no se suben.

static MyLibrary *g_myLib;
static bool g_myScanned;
static int g_clipTab;   // 0 = incluidos, 1 = mis dibujos

static void mydraw_rescan(void)
{
    // Las miniaturas de la biblioteca anterior se quitan de la tarjeta gráfica
    if (g_myLib) {
        for (int i = 0; i < g_myLib->count; i++)
            if (g_myLib->items[i].state == MYD_SHOWN) { UnloadTexture(g_myLib->items[i].tex); g_myLib->items[i].tex.id = 0; }
    }
    g_myLib = g_myFolder[0] ? mydraw_scan(g_myFolder) : NULL;
    g_myScanned = true;
    mydraw_set_library(g_myLib);
}

static void cmd_pick_my_folder(void)
{
    const char *p = plat_pick_folder("Elige la carpeta donde guardas tus dibujos");
    if (!p) return;
    snprintf(g_myFolder, sizeof(g_myFolder), "%s", p);
    save_settings();
    mydraw_rescan();
    if (!g_myLib) toast("En esa carpeta no hay dibujos SVG, EPS, AI ni .zip");
    else {
        char m[120];
        snprintf(m, sizeof(m), "%d dibujos en %d temas", g_myLib->count, g_myLib->catCount);
        toast(m);
    }
}

static void add_my_drawing(int i)
{
    char path[1400];
    if (!mydraw_prepare(&g_myLib->items[i], path, sizeof(path))) {
        plat_message(APP_NAME, "No se ha podido abrir ese dibujo. Puede que el .zip esté dañado o no traiga ningún SVG, EPS o AI.");
        return;
    }
    if (IsFileExtension(path, ".svg;.SVG")) ask_svg(path, doc_center());
    else import_vector(path, doc_center());
}

static float panel_my_drawings(float x, float y, float w)
{
    if (!g_myScanned) mydraw_rescan();
    if (!g_myFolder[0] || !g_myLib) {
        ui_text_bold("Tus dibujos, a mano", x, y, 17, COL_TEXT);
        y += 30;
        const char *lines[] = {
            "Elige la carpeta donde guardas los dibujos",
            "que descargas (SVG, EPS, AI o .zip).",
            "Cada subcarpeta sale como un tema.",
            "",
            "Se leen de tu ordenador: no se copian",
            "al programa ni se suben a internet.",
        };
        for (int i = 0; i < 6; i++) { ui_text(lines[i], x, y, 15, COL_MUTED); y += 20; }
        y += 10;
        if (g_myFolder[0] && !g_myLib) {
            ui_text("No encuentro dibujos en la carpeta:", x, y, 14, COL_DANGER);
            ui_text_fit(GetFileName(g_myFolder), x, y + 18, w, 14, COL_DANGER);
            y += 44;
        }
        if (ui_button((Rectangle){ x, y, w, 42 }, "Elegir mi carpeta de dibujos", BTN_PRIMARY)) cmd_pick_my_folder();
        return y + 60;
    }

    char info[200];
    snprintf(info, sizeof(info), "%d dibujos en \"%s\"", g_myLib->count, GetFileName(g_myFolder));
    ui_text_fit(info, x, y, w, 15, COL_MUTED);
    y += 24;
    float bw = (w - 8) / 2;
    Rectangle bChange = { x, y, bw, 34 }, bReload = { x + bw + 8, y, bw, 34 };
    if (ui_button(bChange, "Cambiar carpeta", BTN_NORMAL)) cmd_pick_my_folder();
    ui_tooltip(bChange, "Cambiar carpeta", "Elige otra carpeta con tus dibujos");
    if (ui_button(bReload, "Volver a mirar", BTN_NORMAL)) {
        mydraw_rescan();
        if (g_myLib) { char m[80]; snprintf(m, sizeof(m), "%d dibujos", g_myLib->count); toast(m); }
    }
    ui_tooltip(bReload, "Volver a mirar", "Por si has añadido o quitado dibujos de la carpeta");
    y += 46;
    if (!g_myLib) return y;

    int cols = 3;   // miniaturas grandes: se ven mejor
    float gap = 8, cs = (w - gap * (cols - 1)) / cols;
    int uploads = 4;   // miniaturas que se suben a la tarjeta gráfica en cada vuelta
    for (int c = 0; c < g_myLib->catCount; c++) {
        int first = g_myLib->catStart[c], last = g_myLib->catStart[c + 1];
        y = section_title(g_myLib->catTitle[c], x, y);
        for (int i = first; i < last; i++) {
            int k = i - first;
            Rectangle cell = { x + (k % cols) * (cs + gap), y + (k / cols) * (cs + gap), cs, cs };
            if (cell.y > ui_sh() || cell.y + cell.height < TOPBAR_H + TOOLBAR_H * g_tbRows) continue;
            MyDrawing *it = &g_myLib->items[i];
            if (it->state == MYD_NONE) it->state = MYD_WANTED;
            if (it->state == MYD_READY && uploads > 0) {
                uploads--;
                it->tex = LoadTextureFromImage(it->img);
                SetTextureFilter(it->tex, TEXTURE_FILTER_BILINEAR);
                UnloadImage(it->img);
                it->img = (Image){ 0 };
                it->state = MYD_SHOWN;
            }
            bool hover = ui_hover(cell);
            DrawRectangleRounded(cell, 0.14f, 6, hover ? COL_ACCENT_LT : COL_HOVER);
            if (it->state == MYD_SHOWN && it->tex.id) {
                Texture2D t = it->tex;
                float s = (cs - 10) / fmaxf(t.width, t.height);
                Rectangle dst = { cell.x + (cs - t.width * s) / 2, cell.y + (cs - t.height * s) / 2, t.width * s, t.height * s };
                DrawTexturePro(t, (Rectangle){ 0, 0, (float)t.width, (float)t.height }, dst, (Vector2){ 0 }, 0, WHITE);
            } else if (it->state == MYD_FAILED) {
                ui_text_center(it->kind, cell, 15, COL_MUTED);
            } else {
                ui_text_center("...", cell, 18, COL_MUTED);
            }
            ui_tooltip(cell, it->title, "Pulsa para añadirlo al diseño");
            if (hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) add_my_drawing(i);
        }
        y += ((last - first + cols - 1) / cols) * (cs + gap) + 12;
    }
    ui_text("Solo para uso en casa: respeta la licencia", x, y, 13, COL_MUTED);
    ui_text("de la web de donde los descargaste.", x, y + 17, 13, COL_MUTED);
    return y + 44;
}

static float panel_clipart(float x, float y, float w)
{
    clipart_init();
    // Pestañas: los que trae el programa y los de tu carpeta
    float tw = (w - 6) / 2;
    Rectangle t0 = { x, y, tw, 38 }, t1 = { x + tw + 6, y, tw, 38 };
    if (ui_button(t0, "Incluidos", g_clipTab == 0 ? BTN_PRIMARY : BTN_NORMAL)) { g_clipTab = 0; A.panelScroll = 0; }
    ui_tooltip(t0, "Incluidos", "Dibujos que vienen con el programa");
    if (ui_button(t1, "Mis dibujos", g_clipTab == 1 ? BTN_PRIMARY : BTN_NORMAL)) { g_clipTab = 1; A.panelScroll = 0; }
    ui_tooltip(t1, "Mis dibujos", "Los dibujos de tu carpeta (vecteezy, vector4free...)");
    y += 50;
    if (g_clipTab == 1) return panel_my_drawings(x, y, w);

    if (ui_button((Rectangle){ x, y, w, 42 }, "Abrir un dibujo SVG, EPS o AI", BTN_NORMAL)) cmd_upload_image();
    y += 48;
    ui_text("Para tenerlos siempre a mano, guárdalos", x, y, 14, COL_MUTED);
    ui_text("en una carpeta y mira \"Mis dibujos\".", x, y + 18, 14, COL_MUTED);
    y += 48;
    if (g_clipCount == 0) {
        ui_text("No se encuentra la carpeta \"dibujos\".", x, y, 15, COL_MUTED);
        return y + 30;
    }
    int budget = 6;
    int cols = 5;
    float gap = 7, cs = (w - gap * (cols - 1)) / cols;
    for (int c = 0; c < CLIP_CAT_COUNT; c++) {
        int first = g_clipCatStart[c], last = g_clipCatStart[c + 1];
        if (first == last) continue;
        y = section_title(CLIP_CATS[c].title, x, y);
        for (int i = first; i < last; i++) {
            int k = i - first;
            Rectangle cell = { x + (k % cols) * (cs + gap), y + (k / cols) * (cs + gap), cs, cs };
            if (cell.y > ui_sh() || cell.y + cell.height < TOPBAR_H + TOOLBAR_H * g_tbRows) continue;
            bool hover = ui_hover(cell);
            DrawRectangleRounded(cell, 0.18f, 6, hover ? COL_ACCENT_LT : COL_HOVER);
            Texture2D t = clip_thumb(i, &budget);
            if (t.id) {
                float s = (cs - 12) / fmaxf(t.width, t.height);
                Rectangle dst = { cell.x + (cs - t.width * s) / 2, cell.y + (cs - t.height * s) / 2, t.width * s, t.height * s };
                DrawTexturePro(t, (Rectangle){ 0, 0, (float)t.width, (float)t.height }, dst, (Vector2){ 0 }, 0, WHITE);
            }
            if (hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) add_clip(i);
        }
        y += ((last - first + cols - 1) / cols) * (cs + gap) + 12;
    }
    ui_text("Dibujos: Twemoji (CC BY 4.0).", x, y, 13, COL_MUTED);
    return y + 30;
}

static float panel_text(float x, float y, float w)
{
    struct { const char *label; int font; float size; float factor; } adds[] = {
        { "Añadir un título", 1, 30, 0.11f },
        { "Añadir un subtítulo", 0, 22, 0.065f },
        { "Añadir un poco de texto", 0, 17, 0.04f },
    };
    for (int i = 0; i < 3; i++) {
        Rectangle b = { x, y, w, i == 0 ? 60.0f : 50.0f };
        bool hover = ui_hover(b);
        DrawRectangleRounded(b, 0.2f, 6, hover ? COL_ACCENT_LT : COL_HOVER);
        Font f = font_get(adds[i].font);
        Vector2 m = MeasureTextEx(f, adds[i].label, adds[i].size, 0);
        DrawTextEx(f, adds[i].label, (Vector2){ b.x + 14, b.y + (b.height - m.y) / 2 }, adds[i].size, 0, COL_TEXT);
        if (hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
            const char *txt = i == 0 ? "Un título" : i == 1 ? "Un subtítulo" : "Escribe aquí tu texto";
            add_text(txt, adds[i].font, adds[i].factor);
        }
        y += b.height + 10;
    }
    y += 10;
    if (ui_button((Rectangle){ x, y, w, 42 }, "Añadir una fuente (.ttf u .otf)", BTN_NORMAL)) cmd_add_font();
    y += 48;
    ui_text("Hay miles gratis en fonts.google.com", x, y, 14, COL_MUTED);
    ui_text("o dafont.com. Descárgala y añádela aquí.", x, y + 18, 14, COL_MUTED);
    y += 48;
    const char *groupNames[3] = { "Fuentes de Windows", "Incluidas en el programa", "Mis fuentes" };
    int lastGroup = -1;
    for (int i = 0; i < g_fontCount; i++) {
        if (g_fonts[i].group != lastGroup) {
            lastGroup = g_fonts[i].group;
            y += 6;
            y = section_title(groupNames[lastGroup], x, y);
        }
        Rectangle b = { x, y, w, 46 };
        y += 48;
        if (b.y > ui_sh() || b.y + b.height < TOPBAR_H + TOOLBAR_H * g_tbRows) continue; // fuera de la vista
        bool hover = ui_hover(b);
        if (hover) DrawRectangleRounded(b, 0.2f, 6, COL_HOVER);
        DrawTextEx(font_get_preview(i), g_fonts[i].name, (Vector2){ b.x + 14, b.y + 9 }, 27, 0, COL_TEXT);
        if (hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) add_text("Tu texto aquí", i, 0.08f);
    }
    if (lastGroup != FONT_GROUP_USER) {
        y += 6;
        y = section_title(groupNames[FONT_GROUP_USER], x, y);
        ui_text("Aún no has añadido ninguna.", x, y, 15, COL_MUTED);
        y += 26;
    }
    y += 10;
    ui_text("Doble clic en un texto para escribir.", x, y, 15, COL_MUTED);
    return y + 30;
}

static float panel_images(float x, float y, float w)
{
    if (ui_button((Rectangle){ x, y, w, 44 }, "Subir una imagen del ordenador", BTN_PRIMARY)) cmd_upload_image();
    y += 56;
    ui_text("También puedes arrastrar fotos a la", x, y, 15, COL_MUTED);
    ui_text("ventana o pegarlas con Ctrl+V.", x, y + 20, 15, COL_MUTED);
    y += 54;
    y = section_title("Imágenes usadas", x, y);
    if (g_assetCount == 0) {
        ui_text("Aún no has subido ninguna.", x, y, 16, COL_MUTED);
        return y + 30;
    }
    float cw = (w - 10) / 2;
    int shown = 0;
    for (int i = 0; i < g_assetCount; i++) {
        if (g_assets[i].hidden) continue;
        int k = shown++;
        Rectangle cell = { x + (k % 2) * (cw + 10), y + (k / 2) * (cw * 0.8f + 10), cw, cw * 0.8f };
        bool hover = ui_hover(cell);
        DrawRectangleRounded(cell, 0.08f, 6, COL_HOVER);
        Texture2D t = g_assets[i].tex;
        float s = fminf((cell.width - 8) / t.width, (cell.height - 8) / t.height);
        Rectangle dst = { cell.x + (cell.width - t.width * s) / 2, cell.y + (cell.height - t.height * s) / 2, t.width * s, t.height * s };
        DrawTexturePro(t, (Rectangle){ 0, 0, (float)t.width, (float)t.height }, dst, (Vector2){ 0 }, 0, WHITE);
        if (hover) DrawRectangleRoundedLinesEx(cell, 0.08f, 6, 2, COL_ACCENT);
        if (hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) add_image_asset(i, doc_center());
    }
    return y + ((shown + 1) / 2) * (cw * 0.8f + 10);
}

static void element_label(const Element *e, char *out, int max)
{
    if (e->type == EL_TEXT) {
        char first[64];
        int n = 0;
        for (const char *p = e->text; *p && *p != '\n' && n < 40; p++) first[n++] = *p;
        first[n] = 0;
        snprintf(out, max, "\"%s\"", n ? first : "(vacío)");
    } else if (e->type == EL_IMAGE && e->text[0]) {
        snprintf(out, max, "%s", e->text);
    } else {
        snprintf(out, max, "%s", element_type_name(e->type));
    }
}

static void icon_eye(Vector2 c, bool open, Color col)
{
    Vector2 p[24];
    for (int i = 0; i < 24; i++) {
        float a = i / 24.0f * 2 * PI;
        p[i] = (Vector2){ c.x + cosf(a) * 9, c.y + sinf(a) * 5 };
    }
    for (int i = 0; i < 24; i++) DrawLineEx(p[i], p[(i + 1) % 24], 1.6f, col);
    if (open) DrawCircleV(c, 2.8f, col);
    else DrawLineEx((Vector2){ c.x - 9, c.y + 6 }, (Vector2){ c.x + 9, c.y - 6 }, 1.8f, col);
}

static void icon_lock(Vector2 c, bool locked, Color col)
{
    DrawRectangleRounded((Rectangle){ c.x - 6, c.y - 1, 12, 9 }, 0.3f, 4, col);
    if (locked) DrawRing((Vector2){ c.x, c.y - 2 }, 3, 4.6f, 180, 360, 12, col);
    else DrawRing((Vector2){ c.x + 4, c.y - 3 }, 3, 4.6f, 160, 360, 12, col);
}

static float panel_layers(float x, float y, float w)
{
    if (A.doc.count == 0) {
        ui_text("El diseño está vacío.", x, y, 16, COL_MUTED);
        ui_text("Añade textos, formas o imágenes.", x, y + 22, 16, COL_MUTED);
        return y + 50;
    }
    ui_text("Arriba lo que está delante.", x, y, 15, COL_MUTED);
    y += 28;
    for (int i = A.doc.count - 1; i >= 0; i--) {
        Element *e = &A.doc.el[i];
        Rectangle row = { x, y, w, 44 };
        bool hover = ui_hover(row);
        bool isSel = i == A.sel;
        if (hover || isSel) DrawRectangleRounded(row, 0.2f, 6, isSel ? COL_ACCENT_LT : COL_HOVER);
        Rectangle eye = { row.x + 4, row.y + 7, 30, 30 };
        Rectangle lock = { row.x + 36, row.y + 7, 30, 30 };
        Color ic = e->visible ? COL_TEXT : COL_MUTED;
        icon_eye((Vector2){ eye.x + 15, eye.y + 15 }, e->visible, ui_hover(eye) ? COL_ACCENT : ic);
        icon_lock((Vector2){ lock.x + 15, lock.y + 15 }, e->locked, ui_hover(lock) ? COL_ACCENT : (e->locked ? COL_TEXT : (Color){ 180, 183, 198, 255 }));
        // Muestra de color
        Color sc = (e->type == EL_IMAGE && !e->tint) ? (Color){ 200, 200, 210, 255 } : e->fill;
        if (sc.a == 0) sc = e->stroke;
        DrawRectangleRounded((Rectangle){ row.x + 74, row.y + 13, 18, 18 }, 0.3f, 4, sc);
        char label[128];
        element_label(e, label, sizeof(label));
        ui_text_fit(label, row.x + 102, row.y + 12, w - 110, 17, e->visible ? COL_TEXT : COL_MUTED);
        if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
            if (ui_hover(eye)) { begin_change(); e->visible = !e->visible; }
            else if (ui_hover(lock)) { begin_change(); e->locked = !e->locked; }
            else if (hover) select_index(i);
        }
        y += 48;
    }
    return y;
}

static void draw_panel(void)
{
    if (!A.panelOpen) return;
    int sh = ui_sh();
    float top = TOPBAR_H + TOOLBAR_H * g_tbRows;   // la barra de herramientas va por encima, a lo ancho
    Rectangle pr = { RAIL_W, top, PANEL_W, sh - top };
    DrawRectangleRec(pr, COL_PANEL);
    DrawLine((int)(pr.x + pr.width), (int)pr.y, (int)(pr.x + pr.width), sh, COL_BORDER);
    ui_text_bold(PANEL_NAMES[A.panel], pr.x + 20, pr.y + 14, 20, COL_TEXT);

    float bottomBar = A.panel == PANEL_LAYERS ? 64 : 0;
    Rectangle content = { pr.x, pr.y + 48, pr.width, pr.height - 48 - bottomBar };
    if (ui_hover(content)) {
        A.panelScroll -= GetMouseWheelMove() * 60;
    }
    float maxScroll = fmaxf(0, A.panelContentH - content.height + 20);
    A.panelScroll = Clamp(A.panelScroll, 0, maxScroll);

    ui_scissor(content.x, content.y, content.width, content.height);
    ui_set_clip(content); // los clics fuera de la zona visible no cuentan
    float x = pr.x + 20, w = pr.width - 40;
    float y0 = content.y + 4 - A.panelScroll;
    float yEnd = y0;
    switch (A.panel) {
    case PANEL_DESIGN: yEnd = panel_design(x, y0, w); break;
    case PANEL_TEMPLATES: yEnd = panel_templates(x, y0, w); break;
    case PANEL_ELEMENTS: yEnd = panel_elements(x, y0, w); break;
    case PANEL_CLIPART: yEnd = panel_clipart(x, y0, w); break;
    case PANEL_TEXT: yEnd = panel_text(x, y0, w); break;
    case PANEL_IMAGES: yEnd = panel_images(x, y0, w); break;
    case PANEL_LAYERS: yEnd = panel_layers(x, y0, w); break;
    default: break;
    }
    ui_clear_clip();
    A.panelContentH = yEnd - y0;
    EndScissorMode();

    if (A.panel == PANEL_LAYERS) {
        float by = pr.y + pr.height - bottomBar + 10;
        DrawLine((int)pr.x, (int)by - 10, (int)(pr.x + pr.width), (int)by - 10, COL_BORDER);
        bool has = selected() != NULL;
        float bw = (w - 18) / 4;
        if (ui_button_enabled((Rectangle){ x, by, bw, 40 }, "Subir", BTN_NORMAL, has)) cmd_layer(1);
        if (ui_button_enabled((Rectangle){ x + bw + 6, by, bw, 40 }, "Bajar", BTN_NORMAL, has)) cmd_layer(-1);
        if (ui_button_enabled((Rectangle){ x + 2 * (bw + 6), by, bw, 40 }, "Copiar", BTN_NORMAL, has)) cmd_duplicate();
        if (ui_button_enabled((Rectangle){ x + 3 * (bw + 6), by, bw, 40 }, "Borrar", BTN_DANGER, has)) cmd_delete();
    }
}

// ------------------------------------------------------------------ Barra de herramientas (según lo seleccionado)
// Botones pequeños con dibujo; al dejar el ratón encima dicen qué hacen.

#define TB_BTN 32      // lado de cada botón
#define TB_GAP 4
#define TB_PAD ((TOOLBAR_H - TB_BTN) / 2)

static Rectangle g_tbLast;   // el último botón dibujado (para colgar de él una ventanita)

// Si lo siguiente (de ancho w) no cabe en esta fila, empieza otra debajo
static void tb_fit(float *x, float *y, float w)
{
    if (*x + w <= g_tbRight || *x <= g_tbLeft + 1) return;
    *x = g_tbLeft;
    *y += TOOLBAR_H;
    g_tbRowsNow++;
}

static bool tb_icon_tone(float *x, float *y, int ic, const char *tip, const char *desc, bool active, Color tone)
{
    tb_fit(x, y, TB_BTN);
    Rectangle r = { *x, *y + TB_PAD, TB_BTN, TB_BTN };
    g_tbLast = r;
    bool clicked = icon_button(r, ic, active, true, tone);
    ui_tooltip(r, tip, desc);
    *x += TB_BTN + TB_GAP;
    return clicked;
}

static bool tb_icon(float *x, float *y, int ic, const char *tip, const char *desc, bool active)
{
    return tb_icon_tone(x, y, ic, tip, desc, active, COL_TEXT);
}

// Botón principal (Aplicar, Terminar): violeta, con dibujo
static bool tb_icon_primary(float *x, float *y, int ic, const char *tip, const char *desc)
{
    tb_fit(x, y, TB_BTN);
    Rectangle r = { *x, *y + TB_PAD, TB_BTN, TB_BTN };
    bool hover = ui_hover(r);
    DrawRectangleRounded(r, 0.25f, 6, hover ? (Color){ 92, 58, 240, 255 } : COL_ACCENT);
    draw_icon(ic, r.x + r.width / 2, r.y + r.height / 2, WHITE, COL_ACCENT);
    ui_tooltip(r, tip, desc);
    *x += TB_BTN + TB_GAP;
    return hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
}

// Cuadro de color. outline = es el color del borde (se ve como un marco)
static bool tb_swatch(float *x, float *y, Color c, bool selected, bool outline, const char *tip, const char *desc)
{
    tb_fit(x, y, 30);
    Rectangle r = { *x + 2, *y + (TOOLBAR_H - 26) / 2.0f, 26, 26 };
    g_tbLast = r;
    bool clicked = ui_swatch(r, c, selected);
    if (outline) {
        Rectangle in = { r.x + 7, r.y + 7, r.width - 14, r.height - 14 };
        DrawRectangleRec(in, COL_PANEL);
        DrawRectangleLinesEx(in, 1, (Color){ 0, 0, 0, 40 });
    }
    ui_tooltip(r, tip, desc);
    *x += 30 + TB_GAP + 2;
    return clicked;
}

// Deslizador con un dibujo delante (sin letrero: lo dice al pasar el ratón)
static float tb_slider(int id, int ic, const char *tip, const char *desc, float x, float *y, float w, float *field, float min, float max)
{
    tb_fit(&x, y, 26 + w + 10);
    Rectangle area = { x, *y + TB_PAD, 26 + w + 6, TB_BTN };
    draw_icon(ic, x + 12, *y + TOOLBAR_H / 2.0f, COL_MUTED, COL_PANEL);
    float v = *field;
    int r = ui_slider(id, (Rectangle){ x + 30, *y + TOOLBAR_H / 2.0f - 6, w - 4, 12 }, &v, min, max);
    if (r == 1) begin_change();
    if (r) *field = v;
    ui_tooltip(area, tip, desc);
    return x + 26 + w + 12;
}

// Botón de texto pequeño (para los que no se entienden con un dibujo)
static bool tb_text_btn(float *x, float *y, float w, const char *label, const char *tip, const char *desc, ButtonStyle st)
{
    tb_fit(x, y, w);
    Rectangle r = { *x, *y + TB_PAD, w, TB_BTN };
    g_tbLast = r;
    bool clicked = ui_button(r, label, st);
    ui_tooltip(r, tip, desc);
    *x += w + TB_GAP;
    return clicked;
}

static float tb_divider(float x, float y)
{
    if (x <= g_tbLeft + 1) return x;
    x += 3;
    DrawLine((int)x, (int)y + 10, (int)x, (int)y + TOOLBAR_H - 10, COL_BORDER);
    return x + 7;
}

// Texto de ayuda en gris, solo si cabe
static void tb_hint(const char *hint, float x, float y, float reserve)
{
    if (x + ui_text_width(hint, 14) + reserve <= g_tbRight) ui_text(hint, x + 4, y + (TOOLBAR_H - 14) / 2.0f, 14, COL_MUTED);
}

static void tb_title(const char *t, float *x, float y)
{
    ui_text_bold(t, *x, y + (TOOLBAR_H - 16) / 2.0f, 16, COL_TEXT);
    *x += MeasureTextEx(g_uiFontBold, t, 16, 0).x + 14;
}

// Elegir letra: cuadro con el nombre de la letra escrito con esa letra
static void tb_font_box(Element *e, float *x, float *y)
{
    tb_fit(x, y, 150);
    Rectangle fb = { *x, *y + TB_PAD, 150, TB_BTN };
    bool h = ui_hover(fb);
    DrawRectangleRounded(fb, 0.25f, 6, h ? COL_HOVER : WHITE);
    DrawRectangleRoundedLinesEx(fb, 0.25f, 6, 1, COL_BORDER);
    ui_scissor(fb.x, fb.y, fb.width - 24, fb.height);
    DrawTextEx(font_get(e->font), font_name(e->font), (Vector2){ fb.x + 8, fb.y + 7 }, 18, 0, COL_TEXT);
    EndScissorMode();
    DrawTriangle((Vector2){ fb.x + fb.width - 18, fb.y + 13 }, (Vector2){ fb.x + fb.width - 13, fb.y + 19 }, (Vector2){ fb.x + fb.width - 8, fb.y + 13 }, COL_MUTED);
    ui_tooltip(fb, "Tipo de letra", "Pulsa para elegir otra letra");
    if (h && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) { A.fontScroll = 0; open_popup(POP_FONT, fb); }
    *x += 150 + TB_GAP;
}

// Tamaño de letra: -  48  +
static int tb_font_size(Element *e, float *x, float *y)
{
    tb_fit(x, y, 28 + 40 + 28);
    int r = 0;
    Rectangle m = { *x, *y + TB_PAD, 28, TB_BTN };
    if (ui_button(m, "-", BTN_NORMAL)) r = -1;
    ui_tooltip(m, "Letra más pequeña", NULL);
    char sz[16];
    snprintf(sz, sizeof(sz), "%.0f", e->fontSize);
    Rectangle mid = { *x + 28, *y + TB_PAD, 40, TB_BTN };
    ui_text_center(sz, mid, 17, COL_TEXT);
    ui_tooltip(mid, "Tamaño de la letra", NULL);
    Rectangle p = { *x + 68, *y + TB_PAD, 28, TB_BTN };
    if (ui_button(p, "+", BTN_NORMAL)) r = 1;
    ui_tooltip(p, "Letra más grande", NULL);
    *x += 96 + TB_GAP + 4;
    if (r) {
        begin_change();
        e->fontSize = r < 0 ? fmaxf(6, roundf(e->fontSize * 0.9f)) : fminf(1000, roundf(e->fontSize * 1.1f + 1));
    }
    return r;
}

static void draw_toolbar_items(Element *e, Rectangle tb, float x, float y);

static void draw_toolbar(void)
{
    // A lo ancho de toda la ventana (también encima del panel), como en los programas de dibujo
    Rectangle tb = { RAIL_W, TOPBAR_H, (float)(ui_sw() - RAIL_W), (float)TOOLBAR_H * g_tbRows };
    DrawRectangleRec(tb, COL_PANEL);
    DrawLine((int)tb.x, (int)(tb.y + tb.height - 1), (int)(tb.x + tb.width), (int)(tb.y + tb.height - 1), COL_BORDER);
    float x = tb.x + 10, y = tb.y;
    g_tbLeft = x;
    g_tbRight = tb.x + tb.width - 10;
    g_tbRowsNow = 1;
    Element *e = selected();
    draw_toolbar_items(e, tb, x, y);
    if (g_tbRowsNow != g_tbRows) { g_tbRows = g_tbRowsNow; }
}

// Botones de la derecha (ordenar, duplicar, bloquear, borrar). Devuelve true si se pulsó alguno.
static void tb_right_buttons(float x, float *y, int n, const int *ics, const char *const *tips, const char *const *descs, int *pressed)
{
    float need = n * (TB_BTN + TB_GAP) + 10;
    if (x + need > g_tbRight) { *y += TOOLBAR_H; g_tbRowsNow++; }
    float bx = g_tbRight - n * (TB_BTN + TB_GAP) + TB_GAP;
    bx = tb_divider(bx - 10, *y);
    *pressed = -1;
    for (int i = 0; i < n; i++) {
        float yy = *y;
        if (tb_icon_tone(&bx, &yy, ics[i], tips[i], descs[i], false, ics[i] == IC_DELETE ? COL_DANGER : COL_TEXT)) *pressed = i;
    }
}

static void draw_toolbar_items(Element *e, Rectangle tb, float x, float y)
{
    (void)tb;
    if (!e && g_multiN >= 2) {
        char t[80];
        snprintf(t, sizeof(t), "%d objetos seleccionados", g_multiN);
        tb_title(t, &x, y);
        if (tb_icon_primary(&x, &y, IC_MERGE, "Unir en una imagen", "Junta todo lo seleccionado en una sola imagen")) cmd_merge();
        tb_hint("Arrástralos para moverlos; las esquinas cambian el tamaño.", x, y, 3 * (TB_BTN + TB_GAP) + 20);
        static const int ics[3] = { IC_DUPLICATE, IC_LOCK, IC_DELETE };
        static const char *tips[3] = { "Duplicar (Ctrl+D)", "Bloquear", "Borrar (Supr)" };
        static const char *descs[3] = { "Hace una copia de lo seleccionado", "Que no se mueva sin querer", "Quita lo seleccionado del diseño" };
        int p;
        tb_right_buttons(x, &y, 3, ics, tips, descs, &p);
        if (p == 0) cmd_duplicate();
        else if (p == 1) {
            begin_change();
            for (int i = 0; i < A.doc.count; i++) if (g_multi[i]) A.doc.el[i].locked = true;
            select_index(-1);
            toast("Bloqueados. Para soltar uno, púlsalo y elige \"Desbloquear\".");
        } else if (p == 2) cmd_delete();
        return;
    }
    if (e && A.imgTool && e->type == EL_IMAGE) {
        const char *title = A.imgTool == IT_CROP ? "Recortar" : A.imgTool == IT_CIRCLE ? "Recorte redondo" : "Borrador";
        tb_title(title, &x, y);
        if (A.imgTool == IT_ERASE) {
            if (tb_icon(&x, &y, IC_ERASER, "Borrar", "Pasa por encima para borrar trozos de la foto", !g_erRestore)) g_erRestore = false;
            if (tb_icon(&x, &y, IC_BRUSH, "Recuperar", "Pasa por encima para que vuelva lo borrado", g_erRestore)) g_erRestore = true;
            x = tb_divider(x, y);
            Element *el = e;
            float lo = fmaxf(1, fmaxf(el->w, el->h) * 0.005f), hi = fmaxf(el->w, el->h) * 0.2f;
            x = tb_slider(30, IC_PEN_SIZE, "Tamaño del pincel", "Lo gordo que borra o recupera", x, &y, 110, &g_erSize, lo, hi);
            x = tb_divider(x, y);
            tb_fit(&x, &y, 2 * (TB_BTN + TB_GAP));
            Rectangle ub = { x, y + TB_PAD, TB_BTN, TB_BTN };
            if (icon_button(ub, IC_UNDO, false, g_erUndoN > 0, COL_TEXT)) eraser_undo();
            ui_tooltip(ub, "Deshacer trazo", "Quita la última pasada del borrador");
            x += TB_BTN + TB_GAP;
            if (tb_icon_primary(&x, &y, IC_CHECK, "Terminar", "Guarda lo borrado y vuelve")) img_tool_stop();
            tb_hint(g_erRestore ? "Pasa por encima para que vuelva lo borrado." : "Pasa por encima con el botón pulsado para borrar.", x, y, 0);
        } else {
            if (A.imgTool == IT_CIRCLE) {
                if (tb_icon(&x, &y, IC_CIRCLE, "Círculo", "Recorte redondo perfecto", !A.cropFree) && A.cropFree) {
                    A.cropFree = false;   // vuelve a círculo: el lado más corto manda
                    float s = fminf(A.cropB.x - A.cropA.x, A.cropB.y - A.cropA.y) / 2;
                    Vector2 c = { (A.cropA.x + A.cropB.x) / 2, (A.cropA.y + A.cropB.y) / 2 };
                    A.cropA = (Vector2){ c.x - s, c.y - s };
                    A.cropB = (Vector2){ c.x + s, c.y + s };
                }
                if (tb_icon(&x, &y, IC_OVAL, "Óvalo", "Recorte redondo estirado", A.cropFree)) A.cropFree = true;
                x = tb_divider(x, y);
            }
            if (tb_icon_primary(&x, &y, IC_CHECK, "Aplicar recorte (Enter)", "Corta la foto por el recuadro")) crop_apply();
            if (tb_icon(&x, &y, IC_CLOSE, "Cancelar (Esc)", "Deja la foto como estaba", false)) img_tool_stop();
            tb_hint("Arrastra las esquinas o el recuadro. Enter = aplicar, Esc = cancelar.", x, y, 0);
        }
        return;
    }
    if (!e && A.penMode) {
        tb_title("Dibujar a mano", &x, y);
        if (tb_swatch(&x, &y, g_penColor, A.popup == POP_COLOR && A.colorTarget == COLOR_PEN, false, "Color del lápiz", NULL)) open_color(COLOR_PEN, g_tbLast);
        float pw = g_penWidth;
        x = tb_slider(7, IC_PEN_SIZE, "Grosor del lápiz", NULL, x, &y, 110, &pw, 1, fmaxf(40, fminf(A.doc.w, A.doc.h) * 0.06f));
        g_penWidth = pw;
        DrawCircleV((Vector2){ x + 6, y + TOOLBAR_H / 2.0f }, fminf(14, g_penWidth * A.cam.zoom / 2 + 1), g_penColor);
        x += 26;
        if (tb_icon_primary(&x, &y, IC_CHECK, "Terminar", "Deja de dibujar a mano")) A.penMode = false;
        tb_hint("Arrastra el ratón sobre el lienzo para dibujar.", x, y, 0);
        return;
    }
    if (!e) {
        if (tb_swatch(&x, &y, A.doc.bg, false, false, "Color de fondo", "El color de todo el lienzo")) open_color(COLOR_BG, g_tbLast);
        x = tb_divider(x, y);
        char s[80];
        snprintf(s, sizeof(s), "Lienzo de %d × %d px", A.doc.w, A.doc.h);
        ui_text(s, x, y + (TOOLBAR_H - 16) / 2.0f, 16, COL_TEXT);
        x += ui_text_width(s, 16) + 8;
        if (tb_icon(&x, &y, IC_RESIZE, "Cambiar tamaño", "Elige otra medida para el lienzo", false)) { A.panel = PANEL_DESIGN; A.panelOpen = true; A.panelScroll = 0; }
        tb_hint("Elige algo en el panel de la izquierda para añadirlo.", x + 8, y, 0);
        return;
    }

    bool shape = IS_SHAPE(e->type);
    if (e->type == EL_IMAGE && !e->locked) {
        // Editar la imagen: recortar, borrar, luz, estilos, girar...
        if (tb_icon(&x, &y, IC_CROP, "Recortar", "Quita los bordes que sobran de la foto", false)) img_tool_begin(IT_CROP);
        if (tb_icon(&x, &y, IC_CROP_ROUND, "Recorte redondo", "Deja la foto en círculo u óvalo", false)) img_tool_begin(IT_CIRCLE);
        if (tb_icon(&x, &y, IC_ERASER, "Borrador", "Borra trozos de la foto a mano", false)) img_tool_begin(IT_ERASE);
        x = tb_divider(x, y);
        bool adjOn = img_adjusted(e);
        if (tb_icon(&x, &y, IC_LIGHT, "Ajustar luz", "Brillo, contraste, color y nitidez", adjOn || A.popup == POP_ADJUST)) { if (A.popup == POP_ADJUST) A.popup = POP_NONE; else open_popup(POP_ADJUST, g_tbLast); }
        if (tb_icon(&x, &y, IC_STYLES, "Estilos", "Filtros ya hechos: vivo, antiguo, blanco y negro...", A.popup == POP_STYLES)) { if (A.popup == POP_STYLES) A.popup = POP_NONE; else open_popup(POP_STYLES, g_tbLast); }
        if (tb_icon(&x, &y, IC_ROTATE, "Girar", "Gira la foto un cuarto de vuelta", false)) img_rotate_flip(true);
        if (tb_icon(&x, &y, IC_FLIP, "Voltear", "Da la vuelta a la foto como en un espejo", false)) img_rotate_flip(false);
        if (tb_icon(&x, &y, IC_WEIGHT, "Tamaño y peso", "Hace la foto más ligera para la web (JPG/PNG)", A.popup == POP_WEIGHT)) { if (A.popup == POP_WEIGHT) A.popup = POP_NONE; else open_popup(POP_WEIGHT, g_tbLast); }
        x = tb_divider(x, y);
        if (tb_icon(&x, &y, IC_WAND, A.wand ? "Terminar lápiz mágico" : "Lápiz mágico", "Separa un dibujo del fondo tocándolo o rodeándolo", A.wand)) {
            A.wand = !A.wand;
            A.fixText = false;
            if (A.wand) toast("Toca un dibujo, o rodéalo arrastrando, para separarlo del fondo");
        }
        bool ocrOn = A.ocrMode && A.ocrElem == A.sel;
        if (tb_icon(&x, &y, IC_OCR, ocrOn ? "Terminar de editar textos" : "Editar textos de la imagen", "Lee las letras de la foto para cambiarlas", ocrOn)) {
            A.wand = false;
            A.fixText = false;
            if (ocrOn) A.ocrMode = false;
            else if (A.ocrMode == false && A.ocrAsset == e->asset && A.ocrElem == A.sel && g_ocrNB > 0) A.ocrMode = true;
            else {
                toast("Leyendo los textos de la imagen... (tarda unos segundos)");
                A.ocrPending = 2;
            }
        }
        if (A.wand || A.fixText) x = tb_slider(5, IC_TOLERANCE, "Parecido al fondo", "Cuánto se parece lo que se quita al fondo", x, &y, 90, &A.wandTol, 0, 1);
        x = tb_divider(x, y);
    }
    if (e->type != EL_IMAGE) {
        const char *lbl = e->type == EL_BANNER ? "Color de la cinta" : (e->type == EL_TEXT || IS_LINE(e->type) || IS_DECOR(e->type)) ? "Color" : "Color de relleno";
        if (tb_swatch(&x, &y, e->fill, A.popup == POP_COLOR && A.colorTarget == COLOR_FILL, false, lbl, "Pulsa para elegir otro color")) open_color(COLOR_FILL, g_tbLast);
    }
    if (e->type == EL_IMAGE && e->tint) {
        if (tb_swatch(&x, &y, e->fill, A.popup == POP_COLOR && A.colorTarget == COLOR_FILL, false, "Color del dibujo", "Pulsa para elegir otro color")) open_color(COLOR_FILL, g_tbLast);
    }
    if (shape || e->type == EL_IMAGE || e->type == EL_BANNER) {
        Color bc = e->strokeW > 0 ? e->stroke : BLANK;
        if (tb_swatch(&x, &y, bc, A.popup == POP_COLOR && A.colorTarget == COLOR_STROKE, true, "Color del borde", "Pulsa para elegir el color del borde")) open_color(COLOR_STROKE, g_tbLast);
        x = tb_slider(1, IC_THICK, "Grosor del borde", "0 = sin borde", x, &y, 80, &e->strokeW, 0, fmaxf(4, fminf(e->w, e->h) * 0.25f));
    }
    if (IS_LINE(e->type)) {
        x = tb_slider(2, IC_THICK, "Grosor de la línea", NULL, x, &y, 80, &e->strokeW, 1, fmaxf(10, fmaxf(e->w, e->h) * 0.15f));
        if ((e->type == EL_LINE || e->type == EL_ARROW) && e->h < e->strokeW * 3) e->h = e->strokeW * 3;
    }
    // Marcos, adornos y letreros: diseño, grosor, tamaño y texto
    if (IS_DECOR(e->type) || e->type == EL_BANNER) {
        int nv = e->type == EL_FRAME ? FRAME_VARIANTS : e->type == EL_ORNAMENT ? ORNAMENT_VARIANTS : BANNER_VARIANTS;
        const char *vn = e->type == EL_FRAME ? frame_variant_name(e->variant) : e->type == EL_ORNAMENT ? ornament_variant_name(e->variant) : banner_variant_name(e->variant);
        float vw = fmaxf(90, ui_text_width(vn, 17) + 24);
        if (tb_text_btn(&x, &y, vw, vn, "Diseño", "Pulsa para pasar al siguiente diseño", BTN_NORMAL)) { begin_change(); e->variant = (e->variant + 1) % nv; }
    }
    if (IS_DECOR(e->type)) x = tb_slider(9, IC_THICK, "Grosor", "Lo gordas que son las líneas", x, &y, 80, &e->strokeW, 0.5f, fmaxf(8, fminf(e->w, e->h) * 0.04f));
    if (e->type == EL_FRAME) {
        x = tb_slider(10, IC_SIZE, "Tamaño de los adornos", NULL, x, &y, 80, &e->roundness, 0, 1);
        if (tb_icon(&x, &y, IC_FIT_FRAME, "Rodear todo", "Pone el marco alrededor de todo el lienzo", false)) {
            begin_change();
            float m = fminf(A.doc.w, A.doc.h) * 0.03f;
            e->rotation = 0;
            e->x = m; e->y = m; e->w = A.doc.w - 2 * m; e->h = A.doc.h - 2 * m;
        }
    }
    if (e->type == EL_BANNER) {
        x = tb_slider(11, IC_CURVE, "Curva", "Dobla el letrero hacia arriba o hacia abajo", x, &y, 80, &e->bend, -1, 1);
        if (tb_swatch(&x, &y, e->textColor, A.popup == POP_COLOR && A.colorTarget == COLOR_BTEXT, false, "Color de las letras", NULL)) open_color(COLOR_BTEXT, g_tbLast);
        tb_fit(&x, &y, 154 + 104 + 210);
        tb_font_box(e, &x, &y);
        tb_font_size(e, &x, &y);
        // El texto del letrero se escribe aquí
        static char buf[TEXT_MAX];
        static int bufFor = -1;
        if (bufFor != A.sel || (!ui_textbox_focused() && strcmp(buf, e->text) != 0)) { strncpy(buf, e->text, TEXT_MAX - 1); bufFor = A.sel; }
        char before[TEXT_MAX];
        strcpy(before, buf);
        Rectangle tbx = { x, y + TB_PAD, 200, TB_BTN };
        ui_tooltip(tbx, "Texto del letrero", "Escribe aquí lo que pone el letrero");
        if (ui_textbox(TB_BANNER_TEXT, tbx, buf, TEXT_MAX, NULL)) {
            if (g_bannerFresh) {   // lo primero que escribes sustituye al texto de ejemplo
                size_t bl = strlen(before);
                if (strlen(buf) > bl && strncmp(buf, before, bl) == 0) memmove(buf, buf + bl, strlen(buf + bl) + 1);
                else buf[0] = 0;
                g_bannerFresh = false;
            }
            static int pushedFor = -2;
            static double pushedAt = 0;
            if (pushedFor != A.sel || GetTime() - pushedAt > 2) begin_change();
            pushedFor = A.sel; pushedAt = GetTime();
            strncpy(e->text, buf, TEXT_MAX - 1);
            A.dirty = true;
        }
        if (!ui_textbox_focused()) g_bannerFresh = false;
        x += 210;
    }
    if (IS_LINE(e->type) || shape || IS_DECOR(e->type) || e->type == EL_BANNER) {
        // Línea continua, discontinua o de puntos (también el borde de las formas)
        if (IS_LINE(e->type) || shape) {
            static const int lic[3] = { IC_LINE_SOLID, IC_LINE_DASH, IC_LINE_DOT };
            static const char *ln[3] = { "Línea continua", "Línea discontinua", "Línea de puntos" };
            x = tb_divider(x, y);
            for (int i = 0; i < 3; i++) {
                if (tb_icon(&x, &y, lic[i], ln[i], shape ? "Cómo es el borde de la forma" : "Cómo es la línea", e->lineStyle % 3 == i)) {
                    begin_change();
                    e->lineStyle = i;
                    if (shape && e->strokeW <= 0) { e->strokeW = fmaxf(6, fminf(e->w, e->h) * 0.05f); if (e->stroke.a == 0) e->stroke = (Color){ 40, 30, 80, 255 }; }
                }
            }
        }
        // Sombra o relieve 3D
        static const int fic[3] = { IC_FX_NONE, IC_FX_SHADOW, IC_FX_RELIEF };
        static const char *fxn[3] = { "Sin efecto", "Sombra", "Relieve 3D" };
        static const char *fxd[3] = { "Sin sombra ni relieve", "Pone una sombra detrás", "Le da volumen, como si saliera" };
        int cur = e->effect == FX_SHADOW ? 1 : e->effect == FX_RELIEF ? 2 : 0;
        x = tb_divider(x, y);
        for (int i = 0; i < 3; i++) {
            if (tb_icon(&x, &y, fic[i], fxn[i], fxd[i], cur == i) && cur != i) {
                begin_change();
                cur = i;
                e->effect = cur == 1 ? FX_SHADOW : cur == 2 ? FX_RELIEF : FX_NONE;
                if (e->effect != FX_NONE) e->effectColor = effect_default_color(e, e->effect);
            }
        }
        if (cur) x = tb_slider(8, IC_FX_SHADOW, cur == 2 ? "Profundidad" : "Distancia de la sombra", NULL, x, &y, 80, &e->effectAmount, 0, 1);
    }
    if (e->type == EL_RECT) x = tb_slider(3, IC_CORNERS, "Esquinas redondas", "Más a la derecha, más redondas", x, &y, 80, &e->roundness, 0, 1);

    if (e->type == EL_TEXT) {
        x = tb_divider(x, y);
        tb_font_box(e, &x, &y);
        if (tb_font_size(e, &x, &y)) fix_text_height(e);
        bool fxOn = e->effect != FX_NONE;
        if (tb_icon(&x, &y, IC_TEXTFX, "Efectos de texto", "Sombra, contorno, relieve, neón...", fxOn || A.popup == POP_EFFECT)) open_popup(POP_EFFECT, g_tbLast);
        static const int aic[3] = { IC_ALIGN_L, IC_ALIGN_C, IC_ALIGN_R };
        static const char *an[3] = { "Alinear a la izquierda", "Centrar", "Alinear a la derecha" };
        for (int i = 0; i < 3; i++)
            if (tb_icon(&x, &y, aic[i], an[i], NULL, e->align == i)) { begin_change(); e->align = i; }
        float ls0 = e->letterSpacing;
        x = tb_slider(6, IC_SPACING, "Espacio entre letras", NULL, x, &y, 80, &e->letterSpacing, -0.05f, 0.6f);
        if (e->letterSpacing != ls0) fix_text_height(e);
    }
    x = tb_divider(x, y);
    x = tb_slider(4, IC_OPACITY, "Transparencia", "Más a la izquierda, se ve más lo de detrás", x, &y, 80, &e->opacity, 0.05f, 1);

    // Botones de la derecha: si no caben al lado, en una fila nueva
    static const int ics[5] = { IC_FRONT, IC_BACK, IC_DUPLICATE, IC_LOCK, IC_DELETE };
    int icsNow[5] = { IC_FRONT, IC_BACK, IC_DUPLICATE, e->locked ? IC_UNLOCK : IC_LOCK, IC_DELETE };
    (void)ics;
    const char *tips[5] = { "Traer delante", "Llevar detrás", "Duplicar (Ctrl+D)", e->locked ? "Desbloquear" : "Bloquear", "Borrar (Supr)" };
    const char *descs[5] = { "Pone esto encima de lo demás", "Pone esto debajo de lo demás", "Hace una copia",
                             e->locked ? "Deja que se pueda mover otra vez" : "Que no se mueva sin querer", "Quita esto del diseño" };
    int p;
    tb_right_buttons(x, &y, 5, icsNow, tips, descs, &p);
    switch (p) {
    case 0: cmd_layer(1); break;
    case 1: cmd_layer(-1); break;
    case 2: cmd_duplicate(); break;
    case 3: begin_change(); e->locked = !e->locked; break;
    case 4: cmd_delete(); break;
    default: break;
    }
}

// ------------------------------------------------------------------ Barra inferior

static void draw_bottombar(void)
{
    Rectangle cr = canvas_rect();
    Rectangle bb = { cr.x, cr.y + cr.height, cr.width, BOTTOM_H };
    DrawRectangleRec(bb, COL_PANEL);
    DrawLine((int)bb.x, (int)bb.y, (int)(bb.x + bb.width), (int)bb.y, COL_BORDER);
    UpdateState us = update_state();
    if (us == UPD_READY) {
        char t[120];
        snprintf(t, sizeof(t), "Actualizar ahora a la %s", update_version());
        if (ui_button((Rectangle){ bb.x + 10, bb.y + 4, 290, 32 }, t, BTN_PRIMARY)) cmd_check_updates();
        ui_text("O sigue trabajando: se instala sola al cerrar.", bb.x + 314, bb.y + 11, 14, COL_MUTED);
    } else if (us == UPD_FAILED) {
        char t[120];
        snprintf(t, sizeof(t), "Volver a probar a bajar la versión %s", update_version());
        if (ui_button((Rectangle){ bb.x + 10, bb.y + 4, 330, 32 }, t, BTN_PRIMARY)) cmd_check_updates();
    } else if (us == UPD_AVAILABLE || us == UPD_DOWNLOADING) {
        char t[120];
        snprintf(t, sizeof(t), "Bajando la versión %s...", update_version());
        ui_text_bold(t, bb.x + 16, bb.y + 11, 14, COL_ACCENT);
    }
    float x = bb.x + bb.width - 16 - 300;
    if (us != UPD_AVAILABLE && us != UPD_FAILED && us != UPD_READY && us != UPD_DOWNLOADING) {
        const char *hint = "Rueda: mover  ·  Ctrl + rueda: zoom  ·  Botón derecho o Espacio: arrastrar la vista  ·  Doble clic: escribir";
        if (ui_text_width(hint, 14) > x - bb.x - 32) hint = "Rueda: mover  ·  Ctrl + rueda: zoom  ·  Doble clic: escribir";
        ui_text_fit(hint, bb.x + 16, bb.y + 11, x - bb.x - 32, 14, COL_MUTED);
    }
    if (x < bb.x + 200) return;
    if (ui_button((Rectangle){ x, bb.y + 5, 30, 30 }, "-", BTN_GHOST)) zoom_at(A.cam.offset, 0.8f);
    float z = logf(A.cam.zoom);
    int r = ui_slider(10, (Rectangle){ x + 40, bb.y + 14, 120, 12 }, &z, logf(0.05f), logf(8));
    if (r) {
        float factor = expf(z) / A.cam.zoom;
        zoom_at(A.cam.offset, factor);
    }
    if (ui_button((Rectangle){ x + 170, bb.y + 5, 30, 30 }, "+", BTN_GHOST)) zoom_at(A.cam.offset, 1.25f);
    char zs[16];
    snprintf(zs, sizeof(zs), "%.0f%%", A.cam.zoom * 100);
    ui_text(zs, x + 206, bb.y + 11, 15, COL_TEXT);
    if (ui_button((Rectangle){ x + 252, bb.y + 5, 64, 30 }, "Ajustar", BTN_GHOST)) fit_view();
}

static void draw_toast(void)
{
    if (GetTime() > A.toastUntil) return;
    float tw = ui_text_width(A.toast, 17);
    Rectangle r = { (ui_sw() - tw) / 2 - 22, ui_sh() - BOTTOM_H - 64.0f, tw + 44, 42 };
    DrawRectangleRounded(r, 0.5f, 8, (Color){ 24, 25, 38, 235 });
    ui_text(A.toast, r.x + 22, r.y + 11, 17, WHITE);
}

// ------------------------------------------------------------------ Archivos arrastrados

static void handle_drops(void)
{
    if (!IsFileDropped()) return;
    FilePathList files = LoadDroppedFiles();
    Vector2 at = GetScreenToWorld2D(GetMousePosition(), A.cam);
    if (at.x < 0 || at.y < 0 || at.x > A.doc.w || at.y > A.doc.h) at = doc_center();
    for (unsigned i = 0; i < files.count; i++) {
        const char *p = files.paths[i];
        if (IsFileExtension(p, ".lienzo")) {
            if (confirm_discard()) open_path(p);
            break;
        }
        if (IsFileExtension(p, ".pdf;.PDF")) {
            if (confirm_discard() && !import_pdf(p)) plat_message(APP_NAME, "No se ha podido leer ese PDF.");
            break;
        }
        if (IsFileExtension(p, ".ttf;.otf;.TTF;.OTF")) {
            int fi = font_install_file(p);
            if (fi >= 0) { char m[200]; snprintf(m, sizeof(m), "Fuente añadida: %s", font_name(fi)); toast(m); }
            continue;
        }
        if (IsFileExtension(p, ".svg;.SVG") && A.modal == MODAL_NONE) { ask_svg(p, at); continue; }
        if (is_vector_file(p) && A.modal == MODAL_NONE) { import_vector(p, at); continue; }
        int id = asset_load_file(p);
        if (id >= 0) {
            add_image_asset(id, at);
            at.x += 40; at.y += 40;
        } else {
            toast("Ese archivo no es una imagen que se pueda usar");
        }
    }
    UnloadDroppedFiles(files);
}

// ------------------------------------------------------------------ Pruebas automáticas
// Solo se compilan con -DLIENZO_TESTS=ON (sirven para hacer capturas al desarrollar)
#if defined(LIENZO_TESTS)

static void test_shot(const char *dir, const char *name)
{
    Image img = LoadImageFromScreen();
    char p[1200];
    snprintf(p, sizeof(p), "%s/%s.png", dir, name);
    ExportImage(img, p);
    UnloadImage(img);
}

static void test_img_tools(const char *dir, int frame)
{
    const char *a = getenv("LIENZO_TEST_IMG1"), *b = getenv("LIENZO_TEST_IMG2");
    char p[1200];
    // LIENZO_TEST_TIP="x,y": deja el ratón quieto ahí para ver la ayuda del botón
    const char *tip = getenv("LIENZO_TEST_TIP");
    int tx, ty;
    if (tip && frame > 5 && sscanf(tip, "%d,%d", &tx, &ty) == 2) {
        SetMousePosition((int)(tx * ui_scale()), (int)(ty * ui_scale()));
        if (frame == 70) { test_shot(dir, "ayuda"); A.quit = true; }
        if (frame > 5) { if (frame == 6) { /* fall through a la preparación */ } else return; }
    }
    switch (frame) {
    case 5:
        new_document(1600, 1000);
        add_image_asset(asset_load_file(a), (Vector2){ 420, 500 });
        add_image_asset(asset_load_file(b), (Vector2){ 1180, 500 });
        for (int i = 0; i < 2; i++) { Element *e = &A.doc.el[i]; float k = 640 / e->w; e->w *= k; e->h *= k; e->x = 60 + i * 780; e->y = 500 - e->h / 2; }
        A.panelOpen = false;
        fit_view();
        select_index(0);
        break;
    case 12: test_shot(dir, "img01_barra"); break;
    case 13: img_tool_begin(IT_CROP); A.cropA = (Vector2){ -200, -150 }; A.cropB = (Vector2){ 260, 170 }; break;
    case 18: test_shot(dir, "img02_recorte"); crop_apply(); break;
    case 20: select_index(1); img_tool_begin(IT_CIRCLE); break;
    case 25: test_shot(dir, "img03_redondo"); crop_apply(); A.doc.el[1].strokeW = 10; A.doc.el[1].stroke = (Color){ 255, 196, 40, 255 }; break;
    case 27: select_index(0); A.doc.el[0].brightness = 0.25f; A.doc.el[0].contrast = 0.4f; A.doc.el[0].saturation = 0.5f; break;
    case 32: test_shot(dir, "img04_brillo"); break;
    case 33: {
        img_tool_begin(IT_ERASE);
        Element *e = selected();
        g_erSize = 30;
        eraser_press(e, (Vector2){ -200, -100 });
        eraser_line(e, (Vector2){ -200, -100 }, (Vector2){ 200, 100 });
        eraser_show();
        g_erDown = false;
        break;
    }
    case 38: test_shot(dir, "img05_borrador"); break;
    case 39: {
        // Recuperar un trozo
        Element *e = selected();
        g_erRestore = true;
        eraser_press(e, (Vector2){ 0, 0 });
        eraser_line(e, (Vector2){ 0, 0 }, (Vector2){ 100, 50 });
        eraser_show();
        g_erDown = false;
        break;
    }
    case 42: test_shot(dir, "img06_recuperar"); img_tool_stop(); break;
    case 44: A.doc.el[1].x = A.doc.el[0].x + A.doc.el[0].w - 40; A.doc.el[1].y = A.doc.el[0].y; select_all(); break;
    case 48: test_shot(dir, "img07_varios"); cmd_merge(); break;
    case 52: test_shot(dir, "img08_unida"); snprintf(p, sizeof(p), "%s/img_export.png", dir); export_png(&A.doc, p);
        snprintf(p, sizeof(p), "%s/img.lienzo", dir); save_to(p); break;
    case 53: cmd_undo(); break;
    case 56: test_shot(dir, "img09_deshacer");
        printf("ANTES elementos=%d brillo=%.2f\n", A.doc.count, A.doc.el[0].brightness);
        snprintf(p, sizeof(p), "%s/img.lienzo", dir); open_path(p);
        printf("REABIERTO elementos=%d\n", A.doc.count);
        break;
    case 58: cmd_undo(); break; // sin historia tras abrir: no hace nada
    case 60: select_index(0); A.doc.el[0].brightness = 0.2f; A.doc.el[0].contrast = 0.3f; A.doc.el[0].warmth = 0.4f; open_popup(POP_ADJUST, (Rectangle){ 480, 66, 126, 36 }); break;
    case 66: test_shot(dir, "img10_ajustar"); A.popup = POP_NONE; break;
    case 67: img_apply_style(&A.doc.el[0], &IMG_STYLES[4]); open_popup(POP_STYLES, (Rectangle){ 610, 66, 90, 36 }); break;
    case 72: test_shot(dir, "img11_estilos"); A.popup = POP_NONE; img_rotate_flip(true); break;
    case 76: test_shot(dir, "img12_girada"); g_wtWidth = 480; open_popup(POP_WEIGHT, (Rectangle){ 900, 66, 150, 36 }); break;
    case 90: test_shot(dir, "img13_peso"); printf("PESO %d bytes\n", g_wtBytes);
        { int sz = 0; unsigned char *d = img_encode(&A.doc.el[0], 480, false, 80, &sz); snprintf(p, sizeof(p), "%s/web.jpg", dir); plat_write_file(p, d, sz); free(d); }
        A.popup = POP_NONE; weight_reduce_in_design(); printf("REDUCIDA %dx%d\n", g_assets[A.doc.el[0].asset].w, g_assets[A.doc.el[0].asset].h); break;
    case 92: A.quit = true; break;
    }
}

static void test_step(const char *dir, int frame)
{
    char p[1200];
    if (getenv("LIENZO_TEST_IMG1")) { test_img_tools(dir, frame); return; }
    if (getenv("LIENZO_TEST_MYDIR")) {
        // "Mis dibujos": la carpeta de pruebas, el panel y añadir dibujos
        switch (frame) {
        case 3: snprintf(g_myFolder, sizeof(g_myFolder), "%s", getenv("LIENZO_TEST_MYDIR")); A.panel = PANEL_CLIPART; A.panelOpen = true; g_clipTab = 1; break;
        case 120: test_shot(dir, "mis01_panel"); break;
        case 121: A.panelScroll = 700; break;
        case 130: test_shot(dir, "mis02_bajando"); A.panelScroll = 0; break;
        case 131: for (int i = 0; g_myLib && i < g_myLib->count; i++) if (strstr(g_myLib->items[i].title, "Lighthouse")) { add_my_drawing(i); break; } break;
        case 136: test_shot(dir, "mis03_pregunta"); A.modal = MODAL_NONE; { int id = asset_load_file(A.svgPath); add_image_asset(id, doc_center()); } break;
        case 140: for (int i = 0; g_myLib && i < g_myLib->count; i++) if (strstr(g_myLib->items[i].title, "Trampoline")) { add_my_drawing(i); break; } break;
        case 150: test_shot(dir, "mis04_anadidos"); break;
        case 151: g_myFolder[0] = 0; mydraw_rescan(); break;
        case 156: test_shot(dir, "mis05_sin_carpeta"); g_clipTab = 0; break;
        case 160: test_shot(dir, "mis06_incluidos"); A.quit = true; break;
        }
        return;
    }
    switch (frame) {
    case 20: test_shot(dir, "01_inicio"); break;
    case 22: if (g_templateCount > 0) open_template(0); break;
    case 30:
        for (int i = 0; i < A.doc.count; i++) if (A.doc.el[i].type == EL_TEXT) { A.sel = i; break; }
        break;
    case 40: test_shot(dir, "02_plantilla_texto"); break;
    case 41: A.panel = PANEL_LAYERS; break;
    case 42: A.sel = 3; break;
    case 50: test_shot(dir, "03_capas_estrella"); break;
    case 51: {
        Rectangle a = { 500, 120, 30, 28 };
        open_color(COLOR_FILL, a);
        break;
    }
    case 60: test_shot(dir, "04_color"); A.popup = POP_NONE; break;
    case 61:
        snprintf(p, sizeof(p), "%s/export.png", dir); export_png(&A.doc, p);
        snprintf(p, sizeof(p), "%s/export.pdf", dir); export_pdf(&A.doc, p);
        snprintf(p, sizeof(p), "%s/guardado.lienzo", dir); save_to(p);
        break;
    case 62: A.panel = PANEL_TEXT; A.sel = -1; add_text("Hola ñandú: ¡qué guay! €", 6, 0.08f); A.editing = true; A.caret = 5; break;
    case 70: test_shot(dir, "05_texto_nuevo"); break;
    case 71: cmd_undo(); cmd_undo(); break;
    case 72: {
        A.panel = PANEL_IMAGES;
        const char *jpg = getenv("LIENZO_TEST_JPG");
        if (jpg) add_image_asset(asset_load_file(jpg), doc_center());
        add_shape(EL_HEART);
        A.doc.el[A.sel].rotation = 20;
        break;
    }
    case 80: test_shot(dir, "06_elementos"); break;
    case 81: A.modal = MODAL_NEW; break;
    case 90: test_shot(dir, "07_nuevo"); A.modal = MODAL_NONE; break;
    case 91: snprintf(p, sizeof(p), "%s/guardado.lienzo", dir); open_path(p); A.panel = PANEL_DESIGN; break;
    case 100: test_shot(dir, "08_reabierto_diseno"); break;
    case 101: new_document(1080, 1080); A.panel = PANEL_TEXT; A.panelScroll = 380; break;
    case 102: {
        const char *names[] = { "Lobster", "Bungee", "Pacifico", "Bangers (cómic)", "Playfair" };
        int fx[] = { FX_RELIEF, FX_OUTLINE, FX_SHADOW, FX_NEON, FX_EMBOSS };
        Color cols[] = { { 255, 196, 40, 255 }, { 240, 70, 110, 255 }, { 31, 181, 166, 255 }, { 255, 255, 255, 255 }, { 200, 190, 230, 255 } };
        A.doc.bg = (Color){ 40, 36, 70, 255 };
        for (int i = 0; i < 5; i++) {
            add_text(i == 3 ? "¡Neón!" : i == 0 ? "Relieve 3D" : "Lienzo Casero", font_find(names[i]) >= 0 ? font_find(names[i]) : 0, 0.11f);
            Element *e = selected();
            e->fill = cols[i];
            e->effect = fx[i];
            e->effectColor = effect_default_color(e, fx[i]);
            e->effectAmount = 0.7f;
            e->w = 1000; e->x = 40;
            fix_text_height(e);
            e->y = 40 + i * 205;
        }
        A.sel = 0;
        break;
    }
    case 130: test_shot(dir, "09_fuentes_efectos"); break;
    case 131: { Rectangle a = { 900, 66, 86, 36 }; open_popup(POP_EFFECT, a); break; }
    case 140: test_shot(dir, "10_menu_efectos"); A.popup = POP_NONE; break;
    case 141: { Rectangle a = { 560, 66, 170, 36 }; A.fontScroll = 300; open_popup(POP_FONT, a); break; }
    case 170: test_shot(dir, "11_menu_fuentes"); A.popup = POP_NONE; break;
    case 171: {
        snprintf(p, sizeof(p), "%s/efectos.png", dir); export_png(&A.doc, p);
        const char *tf = getenv("LIENZO_TEST_FONT");
        if (tf) { int fi = font_install_file(tf); if (fi >= 0) { A.doc.el[0].font = fi; } }
        snprintf(p, sizeof(p), "%s/con_fuente.lienzo", dir); save_to(p);
        break;
    }
    case 172: new_document(1080, 1080); A.panel = PANEL_CLIPART; A.panelOpen = true; A.panelScroll = 0; break;
    case 190: clipart_init(); add_clip(0); add_clip(4); A.doc.el[1].x += 250; A.doc.el[1].rotation = 15; break;
    case 192: {
        const char *svg = getenv("LIENZO_TEST_SVG");
        if (svg) { int id = asset_load_file(svg); if (id >= 0) add_image_asset(id, (Vector2){ 300, 800 }); }
        break;
    }
    case 200: test_shot(dir, "12_dibujos"); break;
    case 202: {
        const char *svg = getenv("LIENZO_TEST_SVG2");
        if (!svg) { A.quit = true; break; }
        new_document(1754, 1240);
        if (is_vector_file(svg)) import_vector(svg, doc_center());
        else ask_svg(svg, doc_center());
        break;
    }
    case 205: test_shot(dir, "13_svg_pregunta"); A.modal = MODAL_NONE; break;
    case 206: { int id = asset_load_file(getenv("LIENZO_TEST_SVG2")); add_image_asset(id, doc_center()); break; }
    case 210: test_shot(dir, "14_svg_entero"); break;
    case 211: new_document(1754, 1240); import_svg_parts(getenv("LIENZO_TEST_SVG2"), 1, doc_center()); A.panel = PANEL_LAYERS; A.panelOpen = true; A.panelScroll = 0; break;
    case 212: {
        // Mover una parte y cambiar el color de otra
        for (int i = 0; i < A.doc.count; i++) if (A.doc.el[i].tint) { A.doc.el[i].fill = (Color){ 40, 170, 90, 255 }; break; }
        A.doc.el[A.doc.count - 1].x += 200;
        A.doc.el[A.doc.count - 1].y += 80;
        select_index(A.doc.count - 1);
        break;
    }
    case 216: test_shot(dir, "15_svg_partes"); { char p[1200]; snprintf(p, sizeof(p), "%s/partes.lienzo", dir); save_to(p); } break;
    case 217: { char p[1200]; snprintf(p, sizeof(p), "%s/partes.lienzo", dir); open_path(p); select_index(-1); break; }
    case 220: test_shot(dir, "16_svg_reabierto"); break;
    case 222: {
        const char *png = getenv("LIENZO_TEST_POSTER");
        if (!png) { A.quit = true; break; }
        Image im = LoadImage(png);
        new_document(im.width, im.height);
        UnloadImage(im);
        add_image_asset(asset_load_file(png), doc_center());
        Element *e = selected();
        e->x = 0; e->y = 0; e->w = (float)A.doc.w; e->h = (float)A.doc.h;
        break;
    }
    case 225: test_shot(dir, "17_lapiz"); break;
    case 226: {
        // Leer y rehacer el texto gris (3 renglones) y el título marrón
        if (getenv("LIENZO_TEST_OCRALL")) {
            select_index(0);
            ocr_scan(0);
            int big = -1;
            for (int b = 0; b < g_ocrNB; b++) {
                printf("BLOQUE %d (%.0f,%.0f %.0fx%.0f) %d renglones: ", b, g_ocrBlocks[b].x, g_ocrBlocks[b].y, g_ocrBlocks[b].w, g_ocrBlocks[b].h, g_ocrBlocks[b].n);
                for (int k = 0; k < g_ocrBlocks[b].n; k++) printf("[%s] ", g_ocrLines[g_ocrBlocks[b].idx[k]].text);
                printf("\n");
                if (big < 0 || g_ocrBlocks[b].h / g_ocrBlocks[b].n > g_ocrBlocks[big].h / g_ocrBlocks[big].n) big = b;
            }
            const char *use = getenv("LIENZO_TEST_OCRUSE");
            if (use) {
                for (const char *q = use; *q;) { int bi = atoi(q); ocr_use_block(bi); printf("TEXTO esp=%.3f fuente=%s tam=%.0f \"%s\"\n", A.doc.el[A.sel].letterSpacing, font_name(A.doc.el[A.sel].font), A.doc.el[A.sel].fontSize, A.doc.el[A.sel].text); while (*q && *q != ',') q++; if (*q == ',') q++; }
            } else if (big >= 0) ocr_use_block(big);
            break;
        }
        const char *clicks = getenv("LIENZO_TEST_CLICKS");
        if (clicks) {
            const char *q = clicks;
            float a, b;
            int used;
            while (sscanf(q, "%f,%f%n", &a, &b, &used) == 2) {
                select_index(0);
                wand_at(0, (Vector2){ a, b });
                q += used;
                if (*q == ';') q++;
            }
            for (int i = 0; i < A.doc.count; i++) printf("ELEMENTO %d tipo %d %.0f,%.0f %.0fx%.0f\n", i, A.doc.el[i].type, A.doc.el[i].x, A.doc.el[i].y, A.doc.el[i].w, A.doc.el[i].h);
            break;
        }
        const char *boxes = getenv("LIENZO_TEST_BOXES");
        if (boxes) {
            // "x0,y0,x1,y1;x0,y0,x1,y1..." para probar otras imágenes
            const char *q = boxes;
            float a, b, c, d;
            int used;
            while (sscanf(q, "%f,%f,%f,%f%n", &a, &b, &c, &d, &used) == 4) {
                A.boxStart = (Vector2){ a, b }; A.boxEnd = (Vector2){ c, d };
                select_index(0);
                edit_text_box(0);
                q += used;
                if (*q == ';') q++;
            }
        } else {
            A.boxStart = (Vector2){ 225, 362 }; A.boxEnd = (Vector2){ 1065, 535 };
            edit_text_box(0);
            A.boxStart = (Vector2){ 195, 190 }; A.boxEnd = (Vector2){ 1095, 310 };
            select_index(0);
            edit_text_box(0);
        }
        for (int i = 0; i < A.doc.count; i++) if (A.doc.el[i].type == EL_TEXT) printf("TEXTO esp=%.3f fuente=%s tam=%.0f interl=%.2f al=%d color=%02X%02X%02X \"%s\"\n", A.doc.el[i].letterSpacing, font_name(A.doc.el[i].font), A.doc.el[i].fontSize, A.doc.el[i].lineSpacing, A.doc.el[i].align, A.doc.el[i].fill.r, A.doc.el[i].fill.g, A.doc.el[i].fill.b, A.doc.el[i].text);
        stop_editing();
        select_index(0);
        // Separar la espiral de la izquierda y el teléfono
        select_index(0);
        A.boxStart = (Vector2){ 30, 555 }; A.boxEnd = (Vector2){ 108, 635 };
        wand_box(0, false);
        A.boxStart = (Vector2){ 680, 1505 }; A.boxEnd = (Vector2){ 990, 1585 };
        wand_box(0, false);
        break;
    }
    case 227: {
        // Mover lo separado
        for (int i = 0; i < A.doc.count; i++) if (A.doc.el[i].type == EL_IMAGE && A.doc.el[i].w < 120) { A.doc.el[i].x += 520; A.doc.el[i].y += 900; }
        for (int i = 0; i < A.doc.count; i++) if (A.doc.el[i].type == EL_IMAGE && A.doc.el[i].w > 200 && A.doc.el[i].w < 400) { A.doc.el[i].x -= 560; A.doc.el[i].y -= 60; }
        select_index(-1);
        break;
    }
    case 230: test_shot(dir, "18_lapiz_separado"); if (getenv("LIENZO_TEST_HIDETEXT")) for (int i = 0; i < A.doc.count; i++) if (A.doc.el[i].type == EL_TEXT) A.doc.el[i].visible = false; { char p[1200]; snprintf(p, sizeof(p), "%s/texto_editado.png", dir); export_png(&A.doc, p); } break;
    case 232: {
        const char *pdf = getenv("LIENZO_TEST_PDF");
        if (!pdf) { A.quit = true; break; }
        A.dirty = false;
        if (!import_pdf(pdf)) printf("PDF: no se ha podido importar\n");
        break;
    }
    case 236: test_shot(dir, "19_pdf"); { char p[1200]; snprintf(p, sizeof(p), "%s/pdf.png", dir); export_png(&A.doc, p); } break;
    case 237: A.panelOpen = false; select_index(-1); fit_view(); break;
    case 240: test_shot(dir, "20_pdf_lienzo"); break;
    case 241: A.quit = true; break;
    }
}

#endif

// ------------------------------------------------------------------ Programa principal

int main(int argc, char **argv)
{
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT);
    SetTraceLogLevel(LOG_WARNING);
    InitWindow(1440, 880, APP_NAME);
    SetWindowMinSize(1100, 660);
    SetExitKey(KEY_NULL);
    SetTargetFPS(60);
#if !defined(LIENZO_NO_MAXIMIZE)
    MaximizeWindow();
#endif

    if (getenv("LIENZO_VENTANA")) {   // para pruebas: tamaño de ventana "1366x768"
        int vw = 0, vh = 0;
        if (sscanf(getenv("LIENZO_VENTANA"), "%dx%d", &vw, &vh) == 2) { SetWindowMinSize(800, 500); SetWindowSize(vw, vh); }
    }
    fonts_load();
    load_settings();
    if (getenv("LIENZO_TEST")) g_uiSize = 0;   // las pruebas usan posiciones fijas
    if (getenv("LIENZO_TAMANO")) g_uiSize = atoi(getenv("LIENZO_TAMANO")) % 3;
    apply_ui_size();
    templates_install_defaults();
    templates_refresh();

    A.sel = -1;
    A.lastClickSel = -1;
    A.panel = PANEL_TEMPLATES;
    A.panelOpen = true;
    A.wandTol = 0.35f;
    strcpy(A.customW, "1080");
    strcpy(A.customH, "1080");
    new_document(1080, 1080);
    if (argc > 1 && plat_file_exists(argv[1])) {
        open_path(argv[1]);
        if (getenv("LIENZO_SEL")) select_index(atoi(getenv("LIENZO_SEL")));   // para pruebas
    }
    else toast("¡Hola! Elige una plantilla o empieza con el lienzo en blanco");

#if defined(LIENZO_TESTS)
    // Modo de prueba: LIENZO_TEST=carpeta hace capturas y exporta
    const char *testDir = getenv("LIENZO_TEST");
    int frame = 0;
#endif

    // Mirar en internet si hay una versión nueva (en segundo plano)
    if (!getenv("LIENZO_TEST") && !getenv("LIENZO_SIN_ACTUALIZAR")) update_check(APP_VERSION);

    bool firstFrame = true;
    while (!A.quit) {
        update_tick();
        if (IsWindowResized()) apply_ui_size();
#if defined(LIENZO_TESTS)
        if (testDir) test_step(testDir, frame++);
#endif
        if (WindowShouldClose()) {
            if (confirm_discard()) break;
            glfwSetWindowShouldClose(GetWindowHandle(), 0);
        }
        // Si cambia el tamaño de la zona del lienzo, mantener el dibujo centrado
        Rectangle cr = canvas_rect();
        if (firstFrame) { fit_view(); firstFrame = false; }
        if (cr.width != A.lastCanvas.width || cr.height != A.lastCanvas.height || cr.x != A.lastCanvas.x) {
            A.cam.offset.x += (cr.x + cr.width / 2) - (A.lastCanvas.x + A.lastCanvas.width / 2);
            A.cam.offset.y += (cr.y + cr.height / 2) - (A.lastCanvas.y + A.lastCanvas.height / 2);
            A.lastCanvas = cr;
        }

        ui_begin_frame();
        fonts_new_frame();
        // Ventanas emergentes: bloquean lo que hay debajo
        if (A.modal != MODAL_NONE) ui_set_blocker((Rectangle){ 0 }, true);
        else if (A.closingPopup) ui_set_blocker((Rectangle){ 0 }, true);
        else if (A.popup != POP_NONE) ui_set_blocker(A.popupRect, false);
        else ui_clear_blocker();

        if (A.popup != POP_NONE && A.modal == MODAL_NONE && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            Vector2 m = GetMousePosition();
            if (!CheckCollisionPointRec(m, A.popupRect) && !CheckCollisionPointRec(m, A.popupAnchor)) {
                A.popup = POP_NONE;
                A.closingPopup = true;
                ui_set_blocker((Rectangle){ 0 }, true);
            }
        }
        if (A.closingPopup && !IsMouseButtonDown(MOUSE_BUTTON_LEFT) && !IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) A.closingPopup = false;

        handle_drops();
        // Leer los textos de la imagen cuando ya se ha dibujado el aviso de "Leyendo..."
        if (A.ocrPending > 0 && --A.ocrPending == 0) ocr_scan(A.sel);
        shortcuts();
        canvas_input(cr);

        BeginDrawing();
        ui_apply_scale();
        ClearBackground(COL_BG);
        draw_canvas(cr);
        draw_toolbar();
        draw_bottombar();
        draw_panel();
        draw_rail();
        draw_topbar();
        if (A.modal == MODAL_NONE && !A.closingPopup) {
            if (A.popup != POP_NONE) ui_clear_blocker();
            draw_popup();
        }
        draw_modal();
        draw_toast();
        ui_draw_tooltip();
        EndDrawing();

        update_title();
    }

    fonts_unload();
    CloseWindow();
    // Versión nueva ya bajada: se instala ahora, sin ventanas (el programa ya está cerrado)
    if (update_state() == UPD_READY && !A.updateLaunched) install_update(false);
    return 0;
}
