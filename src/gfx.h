/*
 * gfx.h - the small software renderer of the Longhorn shell.
 *
 * Everything is drawn into 32-bit premultiplied BGRA canvases (DIB sections) and handed to UpdateLayeredWindow, so the
 * taskbar, Start menu and Sidebar get real per-pixel alpha (the 4074 glass) without any graphics library: gradients
 * with hard stops (the Start pill is a stack of flat bands), anti-aliased rounded rectangles, discs, rings and lines
 * (the Sidebar clock), bilinear images, GDI text turned into alpha coverage (with glow and shadow) and HICONs.
 */
#pragma once
#include <windows.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <wchar.h>
#include <stdio.h>

/* ---------------------------------------------------------------------------------------------------- scale */
static double g_s = 1.0; /* device pixels per logical pixel (DPI / 96) */
static int S(double v) { return (int)floor(v * g_s + 0.5); }
static double SF(double v) { return v * g_s; }

/* ---------------------------------------------------------------------------------------------------- canvas */
typedef struct { int w, h; uint32_t *px; HBITMAP bmp; HDC dc; HGDIOBJ old; } Canvas;
typedef struct { int w, h; uint32_t *px; } Img;

static BOOL canvas_make(Canvas *c, int w, int h)
{
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    if (c->dc && c->w == w && c->h == h) return TRUE;
    if (c->dc) { SelectObject(c->dc, c->old); DeleteObject(c->bmp); DeleteDC(c->dc); memset(c, 0, sizeof(*c)); }
    BITMAPINFO bi;
    memset(&bi, 0, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    HDC screen = GetDC(NULL);
    void *bits = NULL;
    c->bmp = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    c->dc = CreateCompatibleDC(screen);
    ReleaseDC(NULL, screen);
    if (!c->bmp || !c->dc) return FALSE;
    c->old = SelectObject(c->dc, c->bmp);
    c->px = (uint32_t *)bits;
    c->w = w;
    c->h = h;
    return TRUE;
}

static void canvas_free(Canvas *c)
{
    if (c->dc) { SelectObject(c->dc, c->old); DeleteObject(c->bmp); DeleteDC(c->dc); }
    memset(c, 0, sizeof(*c));
}

static void canvas_clear(Canvas *c) { if (c->px) memset(c->px, 0, (size_t)c->w * c->h * 4); }

/* colours are written 0xAARRGGBB (straight alpha); pixels are premultiplied */
static uint32_t premul(uint32_t argb)
{
    uint32_t a = argb >> 24, r = (argb >> 16) & 255, g = (argb >> 8) & 255, b = argb & 255;
    return (a << 24) | ((r * a + 127) / 255 << 16) | ((g * a + 127) / 255 << 8) | ((b * a + 127) / 255);
}

static inline uint32_t blend_px(uint32_t d, uint32_t s)
{
    uint32_t a = s >> 24;
    if (a == 255) return s;
    if (a == 0) return d;
    uint32_t ia = 255 - a;
    uint32_t rb = (d & 0x00FF00FF) * ia + 0x00800080;
    rb = ((rb + ((rb >> 8) & 0x00FF00FF)) >> 8) & 0x00FF00FF;
    uint32_t ag = ((d >> 8) & 0x00FF00FF) * ia + 0x00800080;
    ag = ((ag + ((ag >> 8) & 0x00FF00FF)) >> 8) & 0x00FF00FF;
    return s + (rb | (ag << 8));
}

static inline uint32_t scale_px(uint32_t s, uint32_t k) /* k 0..256 */
{
    uint32_t rb = ((s & 0x00FF00FF) * k >> 8) & 0x00FF00FF;
    uint32_t ag = (((s >> 8) & 0x00FF00FF) * k) & 0xFF00FF00;
    return rb | ag;
}

static uint32_t lerp_argb(uint32_t a, uint32_t b, int t /*0..256*/)
{
    uint32_t r = 0;
    for (int sh = 0; sh < 32; sh += 8) {
        int ca = (a >> sh) & 255, cb = (b >> sh) & 255;
        r |= (uint32_t)((ca + ((cb - ca) * t >> 8)) & 255) << sh;
    }
    return r;
}

static uint32_t with_alpha(uint32_t rgb, double a)
{
    int v = (int)(a * 255 + 0.5);
    if (v < 0) v = 0;
    if (v > 255) v = 255;
    return ((uint32_t)v << 24) | (rgb & 0xFFFFFF);
}

static void fill_rect(Canvas *c, int x, int y, int w, int h, uint32_t argb)
{
    uint32_t s = premul(argb);
    if (!(s >> 24)) return;
    int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y, x1 = x + w > c->w ? c->w : x + w, y1 = y + h > c->h ? c->h : y + h;
    for (int j = y0; j < y1; j++) {
        uint32_t *p = c->px + (size_t)j * c->w;
        if ((s >> 24) == 255) for (int i = x0; i < x1; i++) p[i] = s;
        else for (int i = x0; i < x1; i++) p[i] = blend_px(p[i], s);
    }
}

/* replaces pixels (no blending) - used to punch the canvas back to transparent */
static void set_rect(Canvas *c, int x, int y, int w, int h, uint32_t argb)
{
    uint32_t s = premul(argb);
    int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y, x1 = x + w > c->w ? c->w : x + w, y1 = y + h > c->h ? c->h : y + h;
    for (int j = y0; j < y1; j++) for (int i = x0; i < x1; i++) c->px[(size_t)j * c->w + i] = s;
}

static void frame_rect(Canvas *c, int x, int y, int w, int h, uint32_t argb)
{
    if (w <= 0 || h <= 0) return;
    fill_rect(c, x, y, w, 1, argb);
    if (h > 1) fill_rect(c, x, y + h - 1, w, 1, argb);
    if (h > 2) { fill_rect(c, x, y + 1, 1, h - 2, argb); if (w > 1) fill_rect(c, x + w - 1, y + 1, 1, h - 2, argb); }
}

/* gradient stops: pos in 0..1000 of the span; two stops at the same pos make a hard edge (CSS "a 0 1px, b 1px") */
typedef struct { int pos; uint32_t argb; } Stop;

static uint32_t grad_at(const Stop *st, int n, int p)
{
    if (p <= st[0].pos) return st[0].argb;
    for (int k = 0; k < n - 1; k++) {
        if (p < st[k + 1].pos || (p == st[k + 1].pos && k + 1 == n - 1)) {
            int span = st[k + 1].pos - st[k].pos;
            if (span <= 0) return st[k + 1].argb;
            return lerp_argb(st[k].argb, st[k + 1].argb, (p - st[k].pos) * 256 / span);
        }
    }
    return st[n - 1].argb;
}

static void fill_vgrad(Canvas *c, int x, int y, int w, int h, const Stop *st, int n)
{
    for (int j = 0; j < h; j++) {
        int p = h > 1 ? (int)((j + 0.5) * 1000 / h) : 0;
        fill_rect(c, x, y + j, w, 1, grad_at(st, n, p));
    }
}

static void fill_hgrad(Canvas *c, int x, int y, int w, int h, const Stop *st, int n)
{
    for (int i = 0; i < w; i++) {
        int p = w > 1 ? (int)((i + 0.5) * 1000 / w) : 0;
        fill_rect(c, x + i, y, 1, h, grad_at(st, n, p));
    }
}

/* the colour of row j (0-based, device px) of a CSS gradient written in logical px: bands[] = {from_px, argb} with
   hard steps; used for the taskbar and the Start pill, which are stacks of flat 1-7 px bands */
typedef struct { double from; uint32_t argb; BOOL blend_to_next; } Band;
static uint32_t band_at(const Band *b, int n, double y_logical)
{
    int k = 0;
    while (k + 1 < n && y_logical >= b[k + 1].from) k++;
    if (b[k].blend_to_next && k + 1 < n) {
        double span = b[k + 1].from - b[k].from;
        int t = span > 0 ? (int)((y_logical - b[k].from) / span * 256) : 0;
        if (t < 0) t = 0;
        if (t > 256) t = 256;
        return lerp_argb(b[k].argb, b[k + 1].argb, t);
    }
    return b[k].argb;
}

/* ---------------------------------------------------------------------------------------------------- shapes */
static inline void plot_cov(Canvas *c, int x, int y, uint32_t argb, double cov)
{
    if (x < 0 || y < 0 || x >= c->w || y >= c->h || cov <= 0) return;
    if (cov > 1) cov = 1;
    uint32_t a = (uint32_t)((argb >> 24) * cov + 0.5);
    if (!a) return;
    c->px[(size_t)y * c->w + x] = blend_px(c->px[(size_t)y * c->w + x], premul((a << 24) | (argb & 0xFFFFFF)));
}

/* signed distance of (px,py) to a rounded rectangle with per-corner radii (tl, tr, br, bl); negative inside */
static double rrect_sd(double px, double py, double x, double y, double w, double h, double tl, double tr, double br, double bl)
{
    double cx, cy, r;
    if (px < x + tl && py < y + tl) { cx = x + tl; cy = y + tl; r = tl; }
    else if (px > x + w - tr && py < y + tr) { cx = x + w - tr; cy = y + tr; r = tr; }
    else if (px > x + w - br && py > y + h - br) { cx = x + w - br; cy = y + h - br; r = br; }
    else if (px < x + bl && py > y + h - bl) { cx = x + bl; cy = y + h - bl; r = bl; }
    else {
        double dx = fmax(x - px, px - (x + w)), dy = fmax(y - py, py - (y + h));
        return fmax(dx, dy);
    }
    return hypot(px - cx, py - cy) - r;
}

/* fills a rounded rectangle (device px) with a vertical gradient given as a row colour function */
typedef uint32_t (*RowColor)(void *ctx, int row);
static void fill_rrect_fn(Canvas *c, int x, int y, int w, int h, double tl, double tr, double br, double bl, RowColor fn, void *ctx)
{
    for (int j = 0; j < h; j++) {
        int yy = y + j;
        if (yy < 0 || yy >= c->h) continue;
        uint32_t col = fn(ctx, j);
        for (int i = 0; i < w; i++) {
            int xx = x + i;
            if (xx < 0 || xx >= c->w) continue;
            double d = rrect_sd(xx + 0.5, yy + 0.5, x, y, w, h, tl, tr, br, bl);
            double cov = 0.5 - d;
            if (cov <= 0) continue;
            plot_cov(c, xx, yy, col, cov);
        }
    }
}

static uint32_t rowc_solid(void *ctx, int row) { (void)row; return *(uint32_t *)ctx; }
typedef struct { const Stop *st; int n, h; } VGradCtx;
static uint32_t rowc_vgrad(void *ctx, int row)
{
    VGradCtx *g = (VGradCtx *)ctx;
    return grad_at(g->st, g->n, g->h > 1 ? (int)((row + 0.5) * 1000 / g->h) : 0);
}

static void fill_rrect(Canvas *c, int x, int y, int w, int h, double r, uint32_t argb)
{
    fill_rrect_fn(c, x, y, w, h, r, r, r, r, rowc_solid, &argb);
}

static void fill_rrect_vgrad(Canvas *c, int x, int y, int w, int h, double r, const Stop *st, int n)
{
    VGradCtx g = { st, n, h };
    fill_rrect_fn(c, x, y, w, h, r, r, r, r, rowc_vgrad, &g);
}

/* a 1-device-px outline along the inside of a rounded rectangle */
static void stroke_rrect(Canvas *c, int x, int y, int w, int h, double r, uint32_t argb)
{
    for (int j = 0; j < h; j++) {
        int yy = y + j;
        if (yy < 0 || yy >= c->h) continue;
        for (int i = 0; i < w; i++) {
            if (j > r + 1 && j < h - r - 2 && i > 1 && i < w - 2) { i = w - 3; continue; }
            int xx = x + i;
            double d = rrect_sd(xx + 0.5, yy + 0.5, x, y, w, h, r, r, r, r);
            double cov = fmin(0.5 - d, 1.0) - fmax(0.0, fmin(0.5 - (d + 1.0), 1.0));
            if (cov > 0) plot_cov(c, xx, yy, argb, cov);
        }
    }
}

/* disc with a colour function of the pixel (for radial and linear gradients) */
typedef uint32_t (*PixColor)(void *ctx, double x, double y);
static void fill_disc_fn(Canvas *c, double cx, double cy, double r, PixColor fn, void *ctx)
{
    int x0 = (int)floor(cx - r - 1), x1 = (int)ceil(cx + r + 1), y0 = (int)floor(cy - r - 1), y1 = (int)ceil(cy + r + 1);
    for (int y = y0; y <= y1; y++) {
        if (y < 0 || y >= c->h) continue;
        for (int x = x0; x <= x1; x++) {
            if (x < 0 || x >= c->w) continue;
            double d = hypot(x + 0.5 - cx, y + 0.5 - cy) - r;
            double cov = 0.5 - d;
            if (cov <= 0) continue;
            plot_cov(c, x, y, fn(ctx, x + 0.5, y + 0.5), cov);
        }
    }
}

static uint32_t pixc_solid(void *ctx, double x, double y) { (void)x; (void)y; return *(uint32_t *)ctx; }
static void fill_disc(Canvas *c, double cx, double cy, double r, uint32_t argb) { fill_disc_fn(c, cx, cy, r, pixc_solid, &argb); }

/* a circle outline of width lw centred on radius r */
static void stroke_circle(Canvas *c, double cx, double cy, double r, double lw, uint32_t argb)
{
    double ro = r + lw / 2, ri = r - lw / 2;
    int x0 = (int)floor(cx - ro - 1), x1 = (int)ceil(cx + ro + 1), y0 = (int)floor(cy - ro - 1), y1 = (int)ceil(cy + ro + 1);
    for (int y = y0; y <= y1; y++) {
        if (y < 0 || y >= c->h) continue;
        for (int x = x0; x <= x1; x++) {
            if (x < 0 || x >= c->w) continue;
            double d = hypot(x + 0.5 - cx, y + 0.5 - cy);
            double cov = fmin(1, fmax(0, ro - d + 0.5)) - fmin(1, fmax(0, ri - d + 0.5));
            if (cov > 0) plot_cov(c, x, y, argb, cov);
        }
    }
}

/* a straight line of width lw with butt ends (round = TRUE gives round caps) */
static void draw_line(Canvas *c, double x0, double y0, double x1, double y1, double lw, uint32_t argb, BOOL round)
{
    double dx = x1 - x0, dy = y1 - y0, len = hypot(dx, dy);
    if (len < 1e-6) return;
    double ux = dx / len, uy = dy / len, hw = lw / 2;
    int bx0 = (int)floor(fmin(x0, x1) - hw - 2), bx1 = (int)ceil(fmax(x0, x1) + hw + 2);
    int by0 = (int)floor(fmin(y0, y1) - hw - 2), by1 = (int)ceil(fmax(y0, y1) + hw + 2);
    for (int y = by0; y <= by1; y++) {
        if (y < 0 || y >= c->h) continue;
        for (int x = bx0; x <= bx1; x++) {
            if (x < 0 || x >= c->w) continue;
            double px = x + 0.5 - x0, py = y + 0.5 - y0;
            double t = px * ux + py * uy;          /* along the line */
            double n = fabs(-px * uy + py * ux);   /* across */
            double cov;
            if (round) {
                double tc = t < 0 ? 0 : (t > len ? len : t);
                double d = hypot(px - tc * ux, py - tc * uy) - hw;
                cov = 0.5 - d;
            } else {
                double along = fmin(t + 0.5, len - t + 0.5);
                cov = fmin(fmin(1, hw - n + 0.5), fmin(1, along));
            }
            if (cov > 0) plot_cov(c, x, y, argb, cov);
        }
    }
}

/* a filled triangle, 4x4 supersampled (menu arrows, glyphs) */
static void fill_tri(Canvas *c, double ax, double ay, double bx, double by, double cx, double cy, uint32_t argb)
{
    int x0 = (int)floor(fmin(ax, fmin(bx, cx))), x1 = (int)ceil(fmax(ax, fmax(bx, cx)));
    int y0 = (int)floor(fmin(ay, fmin(by, cy))), y1 = (int)ceil(fmax(ay, fmax(by, cy)));
    double area = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
    if (fabs(area) < 1e-9) return;
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            int in = 0;
            for (int sy = 0; sy < 4; sy++)
                for (int sx = 0; sx < 4; sx++) {
                    double px = x + (sx + 0.5) / 4, py = y + (sy + 0.5) / 4;
                    double w0 = (bx - ax) * (py - ay) - (by - ay) * (px - ax);
                    double w1 = (cx - bx) * (py - by) - (cy - by) * (px - bx);
                    double w2 = (ax - cx) * (py - cy) - (ay - cy) * (px - cx);
                    if (area > 0 ? (w0 >= 0 && w1 >= 0 && w2 >= 0) : (w0 <= 0 && w1 <= 0 && w2 <= 0)) in++;
                }
            if (in) plot_cov(c, x, y, argb, in / 16.0);
        }
}

/* ---------------------------------------------------------------------------------------------------- images */
static void draw_img(Canvas *c, const Img *im, int dx, int dy, int dw, int dh, int sx, int sy, int sw, int sh, int opacity)
{
    if (!im || !im->px || dw <= 0 || dh <= 0 || sw <= 0 || sh <= 0 || opacity <= 0) return;
    uint32_t k = (uint32_t)opacity + (opacity >> 7);
    int x0 = dx < 0 ? 0 : dx, y0 = dy < 0 ? 0 : dy;
    int x1 = dx + dw > c->w ? c->w : dx + dw, y1 = dy + dh > c->h ? c->h : dy + dh;
    if (sx<0 || sy<0 || sx>im->w-sw || sy>im->h-sh || x0>=x1 || y0>=y1) return;
    if (dw == sw && dh == sh) {
        for (int j = y0; j < y1; j++) {
            const uint32_t *s = im->px + (size_t)(sy + j - dy) * im->w + sx;
            uint32_t *d = c->px + (size_t)j * c->w;
            for (int i = x0; i < x1; i++) {
                uint32_t p = s[i-dx];
                if (opacity < 255) p = scale_px(p, k);
                d[i] = blend_px(d[i], p);
            }
        }
        return;
    }
    /* Average premultiplied channels so small icons retain thin strokes and transparent edges. */
    if (sw<=256 && sh<=256 && sw>=2*dw && sh>=2*dh) {
        for (int j=y0;j<y1;j++) for (int i=x0;i<x1;i++) {
            int l=sx+(i-dx)*sw/dw, r=sx+(i+1-dx)*sw/dw;
            int t=sy+(j-dy)*sh/dh, b=sy+(j+1-dy)*sh/dh;
            int n=(b-t)*(r-l), a=n/2, red=a, green=a, blue=a;
            for (int y=t;y<b;y++) for (int x=l;x<r;x++) {
                uint32_t p=im->px[y*im->w+x];
                a+=p>>24; red+=(p>>16)&255; green+=(p>>8)&255; blue+=p&255;
            }
            uint32_t p=((uint32_t)(a/n)<<24)|((red/n)<<16)|((green/n)<<8)|(blue/n);
            uint32_t *d=&c->px[j*c->w+i];
            *d=blend_px(*d,opacity<255?scale_px(p,k):p);
        }
        return;
    }
    int64_t fx = ((int64_t)sw << 16) / dw, fy = ((int64_t)sh << 16) / dh;
    for (int j = y0; j < y1; j++) {
        int64_t v = (int64_t)(j - dy) * fy + fy / 2 - 32768;
        if (v < 0) v = 0;
        int vy = (int)(v >> 16), ty = (int)((v >> 8) & 255);
        int ya = sy + vy, yb = ya + 1;
        if (ya > sy + sh - 1) ya = sy + sh - 1;
        if (yb > sy + sh - 1) yb = sy + sh - 1;
        const uint32_t *ra = im->px + (size_t)ya * im->w, *rb = im->px + (size_t)yb * im->w;
        uint32_t *d = c->px + (size_t)j * c->w;
        for (int i = x0; i < x1; i++) {
            int64_t u = (int64_t)(i - dx) * fx + fx / 2 - 32768;
            if (u < 0) u = 0;
            int ux = (int)(u >> 16), tx = (int)((u >> 8) & 255);
            int xa = sx + ux, xb = xa + 1;
            if (xa > sx + sw - 1) xa = sx + sw - 1;
            if (xb > sx + sw - 1) xb = sx + sw - 1;
            uint32_t top = lerp_argb(ra[xa], ra[xb], tx), bot = lerp_argb(rb[xa], rb[xb], tx);
            uint32_t p = lerp_argb(top, bot, ty);
            if (opacity < 255) p = scale_px(p, k);
            d[i] = blend_px(d[i], p);
        }
    }
}

static void draw_img_at(Canvas *c, const Img *im, int x, int y, int w, int h, int opacity)
{
    if (im && im->px) draw_img(c, im, x, y, w, h, 0, 0, im->w, im->h, opacity);
}

/* an image drawn as a solid colour through its alpha (glyph tinting) */
static void draw_img_tint(Canvas *c, const Img *im, int x, int y, int w, int h, uint32_t argb)
{
    if (!im || !im->px) return;
    Canvas tmp;
    memset(&tmp, 0, sizeof(tmp));
    if (!canvas_make(&tmp, w, h)) return;
    canvas_clear(&tmp);
    draw_img_at(&tmp, im, 0, 0, w, h, 255);
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) plot_cov(c, x + i, y + j, argb, (tmp.px[(size_t)j * w + i] >> 24) / 255.0);
    canvas_free(&tmp);
}

static void img_free(Img *im) { free(im->px); memset(im, 0, sizeof(*im)); }

/* HICON -> premultiplied image: drawn once on black and once on white, alpha = 255 - (white - black) */
static BOOL icon_to_img(HICON hi, int size, Img *out)
{
    memset(out, 0, sizeof(*out));
    if (!hi) return FALSE;
    Canvas b, w;
    memset(&b, 0, sizeof(b));
    memset(&w, 0, sizeof(w));
    if (!canvas_make(&b, size, size) || !canvas_make(&w, size, size)) { canvas_free(&b); canvas_free(&w); return FALSE; }
    for (int i = 0; i < size * size; i++) { b.px[i] = 0xFF000000; w.px[i] = 0xFFFFFFFF; }
    DrawIconEx(b.dc, 0, 0, hi, size, size, 0, NULL, DI_NORMAL);
    DrawIconEx(w.dc, 0, 0, hi, size, size, 0, NULL, DI_NORMAL);
    GdiFlush();
    out->px = (uint32_t *)malloc((size_t)size * size * 4);
    if (out->px) {
        out->w = out->h = size;
        BOOL any = FALSE;
        for (int i = 0; i < size * size; i++) {
            uint32_t pb = b.px[i], pw = w.px[i];
            int diff=0;
            for (int shift=0;shift<=16;shift+=8)
                diff+=(int)((pw>>shift)&255)-(int)((pb>>shift)&255);
            int a=255-(diff+1)/3;
            if (a < 0) a = 0;
            if (a > 255) a = 255;
            uint32_t r = (pb >> 16) & 255, g = (pb >> 8) & 255, bl = pb & 255;
            if (r > (uint32_t)a) r = a;
            if (g > (uint32_t)a) g = a;
            if (bl > (uint32_t)a) bl = a;
            out->px[i] = ((uint32_t)a << 24) | (r << 16) | (g << 8) | bl;
            if (a) any = TRUE;
        }
        if (!any) { free(out->px); memset(out, 0, sizeof(*out)); }
    }
    canvas_free(&b);
    canvas_free(&w);
    return out->px != NULL;
}

/* ---------------------------------------------------------------------------------------------------- text */
typedef struct { wchar_t face[32]; int px, weight, ul; HFONT f; } FontEntry;
static FontEntry g_fonts[256];
static int g_nfonts;
static wchar_t g_ui_font[32] = L"Segoe UI";

static HFONT font_px(const wchar_t *face, int p, int weight, BOOL ul)
{
    for (int i = 0; i < g_nfonts; i++)
        if (g_fonts[i].px == p && g_fonts[i].weight == weight && g_fonts[i].ul == ul && !wcscmp(g_fonts[i].face, face)) return g_fonts[i].f;
    HFONT f = CreateFontW(-p, 0, 0, 0, weight, FALSE, ul, FALSE, DEFAULT_CHARSET, OUT_TT_ONLY_PRECIS, CLIP_DEFAULT_PRECIS,
                          ui_zh ? CLEARTYPE_NATURAL_QUALITY : ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, face);
    if (g_nfonts < (int)ARRAYSIZE(g_fonts)) {
        FontEntry *e = &g_fonts[g_nfonts++];
        wcsncpy(e->face, face, 31);
        e->px = p;
        e->weight = weight;
        e->ul = ul;
        e->f = f;
    }
    return f;
}
static HFONT font(double px, int weight) { return font_px(g_ui_font, S(ui_zh && px<13 ? 13 : px), weight, FALSE); }
static HFONT font_u(double px, int weight) { return font_px(g_ui_font, S(ui_zh && px<13 ? 13 : px), weight, TRUE); }

static Canvas g_mask;
#define TF_PREFIX 0x40000000u /* text_fx/text_measure: draw "&x" as an underlined access key */

static SIZE text_measure(HFONT f, const wchar_t *s, int maxw, UINT fmt)
{
    canvas_make(&g_mask, g_mask.w > 64 ? g_mask.w : 64, g_mask.h > 64 ? g_mask.h : 64);
    HGDIOBJ o = SelectObject(g_mask.dc, f);
    RECT r = { 0, 0, maxw > 0 ? maxw : 20000, 0 };
    UINT pre = (fmt & TF_PREFIX) ? 0 : DT_NOPREFIX;
    DrawTextW(g_mask.dc, s, -1, &r, (fmt & ~TF_PREFIX) | DT_CALCRECT | pre | ((fmt & DT_WORDBREAK) ? DT_EDITCONTROL : 0));
    SelectObject(g_mask.dc, o);
    SIZE sz = { r.right, r.bottom };
    return sz;
}

static void box_blur(uint8_t *a, int w, int h, int r)
{
    if (r <= 0 || w <= 0 || h <= 0) return;
    uint8_t *tmp = (uint8_t *)malloc((size_t)w * h);
    if (!tmp) return;
    for (int pass = 0; pass < 2; pass++) {
        for (int y = 0; y < h; y++) {
            int sum = 0;
            uint8_t *row = a + (size_t)y * w, *out = tmp + (size_t)y * w;
            for (int x = -r; x <= r; x++) sum += row[x < 0 ? 0 : (x >= w ? w - 1 : x)];
            for (int x = 0; x < w; x++) {
                out[x] = (uint8_t)(sum / (2 * r + 1));
                int xo = x - r, xi = x + r + 1;
                sum += row[xi >= w ? w - 1 : xi] - row[xo < 0 ? 0 : xo];
            }
        }
        for (int x = 0; x < w; x++) {
            int sum = 0;
            for (int y = -r; y <= r; y++) sum += tmp[(size_t)(y < 0 ? 0 : (y >= h ? h - 1 : y)) * w + x];
            for (int y = 0; y < h; y++) {
                a[(size_t)y * w + x] = (uint8_t)(sum / (2 * r + 1));
                int yo = y - r, yi = y + r + 1;
                sum += tmp[(size_t)(yi >= h ? h - 1 : yi) * w + x] - tmp[(size_t)(yo < 0 ? 0 : yo) * w + x];
            }
        }
    }
    free(tmp);
}

static void coverage_paint(Canvas *c, const uint8_t *cov, int w, int h, int ox, int oy, uint32_t argb, int boost)
{
    uint32_t base = premul(argb);
    for (int j = 0; j < h; j++) {
        int y = oy + j;
        if (y < 0 || y >= c->h) continue;
        uint32_t *d = c->px + (size_t)y * c->w;
        const uint8_t *s = cov + (size_t)j * w;
        for (int i = 0; i < w; i++) {
            int x = ox + i;
            if (x < 0 || x >= c->w || !s[i]) continue;
            int v = s[i] * boost / 16;
            if (v > 255) v = 255;
            d[x] = blend_px(d[x], scale_px(base, (uint32_t)v + (v >> 7)));
        }
    }
}

/* text effects */
typedef struct {
    uint32_t glow; int glow_r; int glow_boost;   /* blurred halo */
    uint32_t shadow; int sdx, sdy, shadow_r;     /* offset shadow, optionally blurred */
} TextFx;

static void text_fx(Canvas *c, HFONT f, const wchar_t *s, RECT r, UINT fmt, uint32_t argb, const TextFx *fx)
{
    if (!s || !*s) return;
    int extra = ui_zh ? S(5) : 2;
    if (fx) {
        int g = fx->glow ? fx->glow_r * 2 + 1 : 0;
        int sh = fx->shadow ? fx->shadow_r * 2 + (abs(fx->sdx) > abs(fx->sdy) ? abs(fx->sdx) : abs(fx->sdy)) + 1 : 0;
        extra += g > sh ? g : sh;
    }
    int rw = r.right - r.left, rh = r.bottom - r.top;
    int pad = extra, w = rw + 2 * pad + S(14), h = rh + 2 * pad;
    if (rw <= 0 || rh <= 0) return;
    if (g_mask.w < w || g_mask.h < h) canvas_make(&g_mask, w > g_mask.w ? w : g_mask.w, h > g_mask.h ? h : g_mask.h);
    for (int j = 0; j < h; j++) memset(g_mask.px + (size_t)j * g_mask.w, 0, (size_t)w * 4);
    HGDIOBJ o = SelectObject(g_mask.dc, f);
    SetBkMode(g_mask.dc, TRANSPARENT);
    SetTextColor(g_mask.dc, RGB(255, 255, 255));
    RECT mr = { pad, pad, pad + rw, pad + rh };
    UINT clip = DT_NOCLIP;   /* one line: let overhanging glyphs show */
    if (fmt & DT_WORDBREAK) {
        /* wrapped text: as many whole lines as fit, the last one ending in "..." if the text goes on. Without the clip
           DrawText draws every line, also those below the box; DT_EDITCONTROL leaves out a partly visible one. */
        TEXTMETRICW tm;
        if (GetTextMetricsW(g_mask.dc, &tm) && tm.tmHeight > 0) {
            int lines = rh / tm.tmHeight;
            mr.bottom = mr.top + (lines > 0 ? lines : 1) * tm.tmHeight;
        }
        clip = DT_EDITCONTROL;
    }
    DrawTextW(g_mask.dc, s, -1, &mr, (fmt & ~TF_PREFIX) | ((fmt & TF_PREFIX) ? 0 : DT_NOPREFIX) | clip);
    SelectObject(g_mask.dc, o);
    GdiFlush();
    uint8_t *cov = (uint8_t *)malloc((size_t)w * h);
    if (!cov) return;
    for (int j = 0; j < h; j++) {
        uint32_t *p = g_mask.px + (size_t)j * g_mask.w;
        for (int i = 0; i < w; i++) {
            uint32_t v = p[i];
            cov[(size_t)j * w + i] = ui_zh ? (uint8_t)(v >> 8) : (uint8_t)((((v >> 16) & 255) + ((v >> 8) & 255) + (v & 255)) / 3);
        }
    }
    int ox = r.left - pad, oy = r.top - pad;
    if (fx && fx->glow && fx->glow_r > 0) {
        uint8_t *g = (uint8_t *)malloc((size_t)w * h);
        if (g) {
            memcpy(g, cov, (size_t)w * h);
            box_blur(g, w, h, fx->glow_r);
            coverage_paint(c, g, w, h, ox, oy, fx->glow, fx->glow_boost ? fx->glow_boost : 40);
            free(g);
        }
    }
    if (fx && fx->shadow) {
        if (fx->shadow_r > 0) {
            uint8_t *g = (uint8_t *)malloc((size_t)w * h);
            if (g) {
                memcpy(g, cov, (size_t)w * h);
                box_blur(g, w, h, fx->shadow_r);
                coverage_paint(c, g, w, h, ox + fx->sdx, oy + fx->sdy, fx->shadow, 24);
                free(g);
            }
        } else coverage_paint(c, cov, w, h, ox + fx->sdx, oy + fx->sdy, fx->shadow, 16);
    }
    coverage_paint(c, cov, w, h, ox, oy, argb, 16);
    free(cov);
}

static void text_at(Canvas *c, HFONT f, const wchar_t *s, int x, int y, int w, int h, UINT fmt, uint32_t argb)
{
    RECT r = { x, y, x + w, y + h };
    text_fx(c, f, s, r, fmt, argb, NULL);
}

/* ---------------------------------------------------------------------------------------------------- layered windows */
static void layered_update(HWND hwnd, Canvas *c, int x, int y, BYTE alpha)
{
    POINT dst = { x, y }, src = { 0, 0 };
    SIZE sz = { c->w, c->h };
    BLENDFUNCTION bf = { AC_SRC_OVER, 0, alpha, AC_SRC_ALPHA };
    HDC screen = GetDC(NULL);
    UpdateLayeredWindow(hwnd, screen, &dst, &sz, c->dc, &src, 0, &bf, ULW_ALPHA);
    ReleaseDC(NULL, screen);
}

/* /shots: a canvas written as a 32-bit BMP (premultiplied alpha kept), to check the UI without a screen grabber */
static void save_canvas_bmp(const Canvas *c, const wchar_t *path)
{
    BITMAPFILEHEADER bf;
    BITMAPV4HEADER bi;
    memset(&bf, 0, sizeof(bf));
    memset(&bi, 0, sizeof(bi));
    bi.bV4Size = sizeof(bi);
    bi.bV4Width = c->w;
    bi.bV4Height = -c->h;
    bi.bV4Planes = 1;
    bi.bV4BitCount = 32;
    bi.bV4V4Compression = BI_BITFIELDS;
    bi.bV4RedMask = 0x00FF0000;
    bi.bV4GreenMask = 0x0000FF00;
    bi.bV4BlueMask = 0x000000FF;
    bi.bV4AlphaMask = 0xFF000000;
    bf.bfType = 0x4D42;
    bf.bfOffBits = sizeof(bf) + sizeof(bi);
    bf.bfSize = bf.bfOffBits + (DWORD)c->w * c->h * 4;
    HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return;
    DWORD wr;
    WriteFile(f, &bf, sizeof(bf), &wr, NULL);
    WriteFile(f, &bi, sizeof(bi), &wr, NULL);
    WriteFile(f, c->px, (DWORD)c->w * c->h * 4, &wr, NULL);
    CloseHandle(f);
}

#include "artwork.h"
