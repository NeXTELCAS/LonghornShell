/*
 * ui.c - widgets of the Longhorn programs, drawn with gfx.h: a one-line text field (caret, selection, clipboard,
 * IME input through WM_CHAR), the 4074 scroll bar, pane canvases and the system icon cache.
 * Part of LonghornShell.exe; included by main.c.
 */

/* ---------------------------------------------------------------------------------------------------- canvases */
/* copies a pane into the window canvas, preserving per-pixel alpha */
static void canvas_blit(Canvas *dst, const Canvas *src, int dx, int dy)
{
    if (!src->px || !dst->px) return;
    for (int j = 0; j < src->h; j++) {
        int y = dy + j;
        if (y < 0 || y >= dst->h) continue;
        int x0 = dx < 0 ? -dx : 0, x1 = src->w;
        if (dx + x1 > dst->w) x1 = dst->w - dx;
        if (x1 <= x0) continue;
        memcpy(dst->px + (size_t)y * dst->w + dx + x0, src->px + (size_t)j * src->w + x0, (size_t)(x1 - x0) * 4);
    }
}

/* blends a translucent canvas */
static void canvas_blend(Canvas *dst, const Canvas *src, int dx, int dy)
{
    if (!src->px || !dst->px) return;
    for (int j = 0; j < src->h; j++) {
        int y = dy + j;
        if (y < 0 || y >= dst->h) continue;
        uint32_t *d = dst->px + (size_t)y * dst->w;
        const uint32_t *s = src->px + (size_t)j * src->w;
        for (int i = 0; i < src->w; i++) {
            int x = dx + i;
            if (x < 0 || x >= dst->w) continue;
            d[x] = blend_px(d[x], s[i]);
        }
    }
}

static int text_width(HFONT f, const wchar_t *s, int n)
{
    static HDC dc;
    if (n <= 0 || !s) return 0;
    if (!dc) dc = CreateCompatibleDC(NULL);
    HGDIOBJ o = SelectObject(dc, f);
    SIZE sz = { 0, 0 };
    GetTextExtentPoint32W(dc, s, n, &sz);
    SelectObject(dc, o);
    return sz.cx;
}

/* ---------------------------------------------------------------------------------------------------- text field */
typedef struct {
    wchar_t s[520];
    int n, caret, anchor, scroll;
    RECT r;                 /* the text area, device px in the window */
    BOOL focus, readonly;
    double size;
    int weight;
    uint32_t ink;
    const wchar_t *hint;    /* grey text while empty and not focused ("Filter by") */
    DWORD blink;            /* GetTickCount() of the last caret move: the caret shows for 530 ms after it */
} TextField;

static HFONT tf_font(const TextField *t) { return font(t->size > 0 ? t->size : 12, t->weight ? t->weight : FW_NORMAL); }

static void tf_set(TextField *t, const wchar_t *s)
{
    str_copy(t->s, s ? s : L"", 520);
    t->n = (int)wcslen(t->s);
    t->caret = t->anchor = t->n;
    t->scroll = 0;
    t->blink = GetTickCount();
}

static void tf_select_all(TextField *t) { t->anchor = 0; t->caret = t->n; t->blink = GetTickCount(); }

static int tf_x(const TextField *t, int i) { return text_width(tf_font(t), t->s, i); }

static int tf_hit(const TextField *t, int x)
{
    int px = x - t->r.left + t->scroll;
    if (px <= 0) return 0;
    HFONT f = tf_font(t);
    int best = t->n, prev = 0;
    for (int i = 1; i <= t->n; i++) {
        int w = text_width(f, t->s, i);
        if (w >= px) { best = (px - prev < w - px) ? i - 1 : i; break; }
        prev = w;
    }
    return best;
}

static void tf_scroll_to_caret(TextField *t)
{
    int cx = tf_x(t, t->caret), w = t->r.right - t->r.left - S(2);
    if (cx - t->scroll > w) t->scroll = cx - w;
    if (cx - t->scroll < 0) t->scroll = cx;
    int total = tf_x(t, t->n);
    if (total - t->scroll < w && t->scroll > 0) t->scroll = total - w > 0 ? total - w : 0;
}

static BOOL tf_has_sel(const TextField *t) { return t->caret != t->anchor; }

static void tf_delete_sel(TextField *t)
{
    int a = t->anchor < t->caret ? t->anchor : t->caret, b = t->anchor < t->caret ? t->caret : t->anchor;
    if (a == b) return;
    memmove(t->s + a, t->s + b, (size_t)(t->n - b + 1) * sizeof(wchar_t));
    t->n -= b - a;
    t->caret = t->anchor = a;
}

static void tf_insert(TextField *t, const wchar_t *s, int len)
{
    if (t->readonly) return;
    tf_delete_sel(t);
    if (len > 519 - t->n) len = 519 - t->n;
    if (len <= 0) return;
    memmove(t->s + t->caret + len, t->s + t->caret, (size_t)(t->n - t->caret + 1) * sizeof(wchar_t));
    memcpy(t->s + t->caret, s, (size_t)len * sizeof(wchar_t));
    t->n += len;
    t->caret += len;
    t->anchor = t->caret;
}

static BOOL clipboard_copy_text(HWND owner,const wchar_t *text,size_t length)
{
    HGLOBAL data=GlobalAlloc(GMEM_MOVEABLE,(length+1)*sizeof(wchar_t));
    if (!data) return FALSE;
    wchar_t *dest=GlobalLock(data);
    if (!dest) { GlobalFree(data); return FALSE; }
    wmemcpy(dest,text,length);
    dest[length]=0;
    GlobalUnlock(data);
    BOOL ok=FALSE;
    if (OpenClipboard(owner)) {
        ok=EmptyClipboard() && SetClipboardData(CF_UNICODETEXT,data)!=NULL;
        CloseClipboard();
    }
    if (!ok) GlobalFree(data);
    return ok;
}

static void tf_copy(const TextField *t, HWND h)
{
    int a = t->anchor < t->caret ? t->anchor : t->caret, b = t->anchor < t->caret ? t->caret : t->anchor;
    if (a!=b) clipboard_copy_text(h,t->s+a,(size_t)(b-a));
}

static void tf_paste(TextField *t, HWND h)
{
    if (!OpenClipboard(h)) return;
    HANDLE g = GetClipboardData(CF_UNICODETEXT);
    if (g) {
        const wchar_t *p = (const wchar_t *)GlobalLock(g);
        if (p) {
            int len = 0;
            while (p[len] && p[len] != L'\r' && p[len] != L'\n' && len < 512) len++;
            tf_insert(t, p, len);
            GlobalUnlock(g);
        }
    }
    CloseClipboard();
}

static BOOL is_word_ch(wchar_t c) { return iswalnum(c) || c == L'_'; }

/* WM_KEYDOWN; returns 1 when the text changed, 0 when only the caret moved or the key was not for the field */
static int tf_key(TextField *t, HWND h, WPARAM vk)
{
    BOOL shift = GetKeyState(VK_SHIFT) < 0, ctrl = GetKeyState(VK_CONTROL) < 0;
    int old_n = t->n;
    wchar_t before[520];
    memcpy(before, t->s, sizeof(before));
    switch (vk) {
    case VK_LEFT: case VK_RIGHT: {
        int d = vk == VK_LEFT ? -1 : 1, c = t->caret;
        if (!shift && tf_has_sel(t)) c = d < 0 ? (t->caret < t->anchor ? t->caret : t->anchor) : (t->caret > t->anchor ? t->caret : t->anchor);
        else if (ctrl) {
            if (d < 0) { while (c > 0 && !is_word_ch(t->s[c - 1])) c--; while (c > 0 && is_word_ch(t->s[c - 1])) c--; }
            else { while (c < t->n && is_word_ch(t->s[c])) c++; while (c < t->n && !is_word_ch(t->s[c])) c++; }
        } else c += d;
        if (c < 0) c = 0;
        if (c > t->n) c = t->n;
        t->caret = c;
        if (!shift) t->anchor = c;
        break;
    }
    case VK_HOME: t->caret = 0; if (!shift) t->anchor = 0; break;
    case VK_END: t->caret = t->n; if (!shift) t->anchor = t->n; break;
    case VK_BACK:
        if (t->readonly) break;
        if (!tf_has_sel(t)) {
            int c = t->caret;
            if (ctrl) { while (c > 0 && !is_word_ch(t->s[c - 1])) c--; while (c > 0 && is_word_ch(t->s[c - 1])) c--; }
            else if (c > 0) c--;
            t->anchor = c;
        }
        tf_delete_sel(t);
        break;
    case VK_DELETE:
        if (t->readonly) break;
        if (!tf_has_sel(t)) {
            int c = t->caret;
            if (ctrl) { while (c < t->n && is_word_ch(t->s[c])) c++; while (c < t->n && !is_word_ch(t->s[c])) c++; }
            else if (c < t->n) c++;
            t->anchor = c;
        }
        tf_delete_sel(t);
        break;
    case 'A': if (!ctrl) return 0; tf_select_all(t); break;
    case 'C': if (!ctrl) return 0; tf_copy(t, h); break;
    case 'X': if (!ctrl) return 0; if (!t->readonly) { tf_copy(t, h); tf_delete_sel(t); } break;
    case 'V': if (!ctrl) return 0; tf_paste(t, h); break;
    case VK_INSERT:
        if (ctrl) tf_copy(t, h);
        else if (shift) tf_paste(t, h);
        break;
    default: return 0;
    }
    t->blink = GetTickCount();
    tf_scroll_to_caret(t);
    return (t->n != old_n || memcmp(before, t->s, sizeof(before))) ? 1 : 0;
}

/* WM_CHAR (IME results arrive here too); returns 1 when the text changed */
static int tf_char(TextField *t, wchar_t ch)
{
    if (ch < 32 || ch == 127 || t->readonly) return 0;
    if (GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_MENU) >= 0) return 0;
    tf_insert(t, &ch, 1);
    t->blink = GetTickCount();
    tf_scroll_to_caret(t);
    return 1;
}

static void tf_mouse_down(TextField *t, int x, BOOL dbl)
{
    int i = tf_hit(t, x);
    if (dbl) {
        int a = i, b = i;
        while (a > 0 && is_word_ch(t->s[a - 1])) a--;
        while (b < t->n && is_word_ch(t->s[b])) b++;
        t->anchor = a;
        t->caret = b;
    } else {
        t->caret = i;
        if (GetKeyState(VK_SHIFT) >= 0) t->anchor = i;
    }
    t->blink = GetTickCount();
}

static void tf_mouse_drag(TextField *t, int x)
{
    t->caret = tf_hit(t, x);
    tf_scroll_to_caret(t);
    t->blink = GetTickCount();
}

/* places the IME composition window at the caret */
static void tf_ime_pos(const TextField *t, HWND h)
{
    HIMC imc = ImmGetContext(h);
    if (!imc) return;
    COMPOSITIONFORM cf;
    memset(&cf, 0, sizeof(cf));
    cf.dwStyle = CFS_POINT;
    cf.ptCurrentPos.x = t->r.left + tf_x(t, t->caret) - t->scroll;
    cf.ptCurrentPos.y = t->r.top;
    ImmSetCompositionWindow(imc, &cf);
    LOGFONTW lf;
    if (GetObjectW(tf_font(t), sizeof(lf), &lf)) ImmSetCompositionFontW(imc, &lf);
    ImmReleaseContext(h, imc);
}

static BOOL tf_caret_on(const TextField *t) { return t->focus && ((GetTickCount() - t->blink) % 1060) < 530; }

/* draws the text (clipped to the field), the selection and the caret */
static void tf_paint(TextField *t, Canvas *c)
{
    static Canvas tmp;
    int w = t->r.right - t->r.left, h = t->r.bottom - t->r.top;
    if (w <= 0 || h <= 0 || !canvas_make(&tmp, w, h)) return;
    canvas_clear(&tmp);
    HFONT f = tf_font(t);
    if (!t->n && !t->focus && t->hint)
        text_at(&tmp, f, t->hint, S(1), 0, w - S(2), h, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS, 0xFF6D6D6D);
    else {
        int a = t->anchor < t->caret ? t->anchor : t->caret, b = t->anchor < t->caret ? t->caret : t->anchor;
        if (t->focus && a != b) {
            int xa = tf_x(t, a) - t->scroll, xb = tf_x(t, b) - t->scroll;
            fill_rect(&tmp, S(1) + xa, S(2), xb - xa, h - S(4), 0xFF3874D8);
        }
        int tw = tf_x(t, t->n) + S(4);
        text_at(&tmp, f, t->s, S(1) - t->scroll, 0, tw, h, DT_SINGLELINE | DT_VCENTER, t->ink ? t->ink : 0xFF000000);
        if (t->focus && a != b) {
            /* the selected part again in white, clipped to the highlight */
            static Canvas sel;
            int xa = tf_x(t, a) - t->scroll, xb = tf_x(t, b) - t->scroll;
            if (canvas_make(&sel, w, h)) {
                canvas_clear(&sel);
                text_at(&sel, f, t->s, S(1) - t->scroll, 0, tf_x(t, t->n) + S(4), h, DT_SINGLELINE | DT_VCENTER, 0xFFFFFFFF);
                for (int j = S(2); j < h - S(2); j++)
                    for (int i = S(1) + xa; i < S(1) + xb && i < w; i++)
                        if (i >= 0) tmp.px[(size_t)j * w + i] = blend_px(0xFF3874D8, sel.px[(size_t)j * w + i]);
            }
        }
        if (tf_caret_on(t)) fill_rect(&tmp, S(1) + tf_x(t, t->caret) - t->scroll, S(2), S(1) > 0 ? S(1) : 1, h - S(4), 0xFF000000);
    }
    canvas_blend(c, &tmp, t->r.left, t->r.top);
}

/* the 4074 sunken text box: darker top and left, a soft inner shadow (web CSS .ex-filterbox) */
static void sunken_box(Canvas *c, int x, int y, int w, int h, BOOL focus)
{
    fill_rect(c, x, y, w, h, 0xFFFFFFFF);
    if (focus) { frame_rect(c, x, y, w, h, 0xFF3F7FC6); return; }
    fill_rect(c, x, y, w, 1, 0xFF8F8F8F);
    fill_rect(c, x, y + h - 1, w, 1, 0xFFB6B6B6);
    fill_rect(c, x, y, 1, h, 0xFFBDBDBD);
    fill_rect(c, x + w - 1, y, 1, h, 0xFFB2B2B2);
    fill_rect(c, x + 1, y + 1, w - 2, 1, 0xFF989898);
    fill_rect(c, x + 1, y + 1, 1, h - 2, 0xFF939393);
    fill_rect(c, x + 1, y + h - 2, w - 2, 1, 0xFFC0C0C0);
    fill_rect(c, x + w - 2, y + 1, 1, h - 2, 0xFFC3C3C3);
    fill_rect(c, x + 2, y + 2, w - 4, 1, 0xFFE2E2E2);
    fill_rect(c, x + 2, y + 2, 1, h - 4, 0xFFE2E2E2);
    fill_rect(c, x + 3, y + 3, w - 6, 1, 0xFFF4F4F4);
    fill_rect(c, x + 3, y + 3, 1, h - 6, 0xFFF4F4F4);
}

/* ---------------------------------------------------------------------------------------------------- scroll bar */
typedef struct {
    int pos, total, page;   /* device px */
    RECT r;                 /* where it is (pane coordinates) */
    int hot, down;          /* 1 up arrow, 2 down arrow, 3 thumb, 4 track above, 5 track below */
    int drag_off;
} ScrollBar;

static int sb_line(void) { return S(40); }

static void sb_clamp(ScrollBar *b)
{
    int max = b->total - b->page;
    if (max < 0) max = 0;
    if (b->pos > max) b->pos = max;
    if (b->pos < 0) b->pos = 0;
}

static BOOL sb_needed(const ScrollBar *b) { return b->total > b->page; }

static RECT sb_thumb(const ScrollBar *b)
{
    int bw = b->r.right - b->r.left, arrow = bw;
    int track = (b->r.bottom - b->r.top) - 2 * arrow;
    RECT t = b->r;
    if (!sb_needed(b) || track <= 0) { SetRectEmpty(&t); return t; }
    int th = (int)((double)track * b->page / b->total);
    if (th < S(18)) th = S(18);
    if (th > track) th = track;
    int max = b->total - b->page;
    int y = b->r.top + arrow + (max > 0 ? (int)((double)(track - th) * b->pos / max) : 0);
    t.top = y;
    t.bottom = y + th;
    return t;
}

static int sb_hit(const ScrollBar *b, int x, int y)
{
    if (!sb_needed(b) || !pt_in(&b->r, x, y)) return 0;
    int arrow = b->r.right - b->r.left;
    if (y < b->r.top + arrow) return 1;
    if (y >= b->r.bottom - arrow) return 2;
    RECT t = sb_thumb(b);
    if (y < t.top) return 4;
    if (y >= t.bottom) return 5;
    return 3;
}

static void sb_paint(const ScrollBar *b, Canvas *c)
{
    if (!sb_needed(b)) return;
    int x = b->r.left, y = b->r.top, w = b->r.right - b->r.left, h = b->r.bottom - b->r.top;
    fill_rect(c, x, y, w, h, 0xFFF4F4F4);
    fill_rect(c, x, y, 1, h, 0xFFE0E0E0);
    /* arrows: bare navy triangles, a light box under the pointer */
    for (int k = 0; k < 2; k++) {
        int ay = k ? y + h - w : y;
        if (b->hot == k + 1 || b->down == k + 1) {
            fill_rrect(c, x + S(1), ay + S(1), w - S(2), w - S(2), S(2), b->down == k + 1 ? 0xFFC4DEF6 : 0xFFE6F0FB);
            stroke_rrect(c, x + S(1), ay + S(1), w - S(2), w - S(2), S(2), 0xFFB9D3EE);
        }
        double cx = x + w / 2.0, cy = ay + w / 2.0, s = SF(3.5);
        if (k == 0) fill_tri(c, cx - s, cy + s * 0.55, cx + s, cy + s * 0.55, cx, cy - s * 0.65, 0xFF0D1F43);
        else fill_tri(c, cx - s, cy - s * 0.55, cx + s, cy - s * 0.55, cx, cy + s * 0.65, 0xFF0D1F43);
    }
    RECT t = sb_thumb(b);
    if (!IsRectEmpty(&t)) {
        int tx = x + S(2), tw = w - S(4), ty = t.top + S(1), th = t.bottom - t.top - S(2);
        BOOL hot = b->hot == 3 || b->down == 3;
        static const Stop st[] = { { 0, 0xFFFFFFFF }, { 500, 0xFFF3F4F6 }, { 1000, 0xFFDDE1E5 } };
        static const Stop sh[] = { { 0, 0xFFF7FBFF }, { 500, 0xFFE6F0FB }, { 1000, 0xFFCFE0F3 } };
        fill_rrect_fn(c, tx, ty, tw, th, S(3), S(3), S(3), S(3), rowc_vgrad, &(VGradCtx){ hot ? sh : st, 3, th });
        stroke_rrect(c, tx, ty, tw, th, S(3), hot ? 0xFF7DA2CE : 0xFF8C96A1);
        if (th > S(14)) {
            /* the round grip in the middle (4074 scroll thumbs carry a small knob) */
            double cx = tx + tw / 2.0, cy = ty + th / 2.0;
            fill_disc(c, cx, cy, SF(3), 0xFFD5DADF);
            stroke_circle(c, cx, cy, SF(3), SF(1), 0xFFA7AFB7);
            fill_disc(c, cx - SF(0.8), cy - SF(0.8), SF(1.2), 0xFFFFFFFF);
        }
    }
}

/* mouse on the bar; returns TRUE when it took the event. *changed: the position moved */
static BOOL sb_mouse(ScrollBar *b, UINT msg, int x, int y, BOOL *changed)
{
    *changed = FALSE;
    int old = b->pos;
    switch (msg) {
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: {
        int k = sb_hit(b, x, y);
        if (!k) return FALSE;
        b->down = k;
        if (k == 1) b->pos -= sb_line();
        else if (k == 2) b->pos += sb_line();
        else if (k == 4) b->pos -= b->page;
        else if (k == 5) b->pos += b->page;
        else { RECT t = sb_thumb(b); b->drag_off = y - t.top; }
        break;
    }
    case WM_MOUSEMOVE:
        if (b->down == 3) {
            int arrow = b->r.right - b->r.left, track = (b->r.bottom - b->r.top) - 2 * arrow;
            RECT t = sb_thumb(b);
            int th = t.bottom - t.top, max = b->total - b->page;
            if (track - th > 0) b->pos = (int)((double)(y - b->drag_off - b->r.top - arrow) * max / (track - th));
        } else {
            int k = sb_hit(b, x, y);
            if (k != b->hot) { b->hot = k; *changed = TRUE; }
            if (!b->down) return k != 0;
        }
        break;
    case WM_LBUTTONUP:
        if (!b->down) return FALSE;
        b->down = 0;
        *changed = TRUE;
        break;
    default: return FALSE;
    }
    sb_clamp(b);
    if (b->pos != old) *changed = TRUE;
    return TRUE;
}

/* ---------------------------------------------------------------------------------------------------- system icons */
static HIMAGELIST g_sil[4];
static int g_sil_px[4];
typedef struct { Img *img; int n; } IconRow;
static IconRow g_icache[4][4];   /* [image list][size class] */
static const GUID IID_IImageList_ = { 0x46EB5926, 0x582E, 0x4017, { 0x9F, 0xDF, 0xE8, 0x99, 0x8D, 0xAA, 0x09, 0x50 } };

static void sysicons_init(void)
{
    static const int which[4] = { 1 /* SHIL_SMALL */, 0 /* SHIL_LARGE */, 2 /* SHIL_EXTRALARGE */, 4 /* SHIL_JUMBO */ };
    for (int i = 0; i < 4; i++) {
        if (g_sil[i]) continue;
        if (SUCCEEDED(SHGetImageList(which[i], &IID_IImageList_, (void **)&g_sil[i])) && g_sil[i]) {
            int cx = 0, cy = 0;
            ImageList_GetIconSize(g_sil[i], &cx, &cy);
            g_sil_px[i] = cx;
        }
    }
}

/* the icon idx of the system image list at size px (device), rendered once */
static Img *sysicon(int idx, int px)
{
    if (idx < 0) return NULL;
    sysicons_init();
    int list = 3;
    for (int i = 0; i < 4; i++) if (g_sil[i] && g_sil_px[i] >= px) { list = i; break; }
    while (list > 0 && !g_sil[list]) list--;
    if (!g_sil[list]) return NULL;
    int cls = px <= 20 ? 0 : px <= 36 ? 1 : px <= 56 ? 2 : 3;
    IconRow *row = &g_icache[list][cls];
    if (idx >= row->n) {
        int n = idx + 64;
        Img *p = (Img *)realloc(row->img, (size_t)n * sizeof(Img));
        if (!p) return NULL;
        memset(p + row->n, 0, (size_t)(n - row->n) * sizeof(Img));
        row->img = p;
        row->n = n;
    }
    Img *im = &row->img[idx];
    if (!im->px || im->w != px) {
        img_free(im);
        HICON hi = ImageList_GetIcon(g_sil[list], idx, ILD_TRANSPARENT);
        if (hi) { icon_to_img(hi, px, im); DestroyIcon(hi); }
    }
    return im->px ? im : NULL;
}

/* the system icon index of an absolute PIDL */
static int pidl_icon(PCIDLIST_ABSOLUTE pidl, BOOL open)
{
    SHFILEINFOW sfi;
    memset(&sfi, 0, sizeof(sfi));
    if (SHGetFileInfoW((LPCWSTR)pidl, 0, &sfi, sizeof(sfi), SHGFI_PIDL | SHGFI_SYSICONINDEX | (open ? SHGFI_OPENICON : 0)))
        return sfi.iIcon;
    return -1;
}

/* a 32-bit HBITMAP (menu item bitmaps, thumbnails) as an image; bitmaps without any alpha become opaque */
static BOOL hbitmap_to_img(HBITMAP hb, Img *out, BOOL premultiplied)
{
    memset(out, 0, sizeof(*out));
    BITMAP bm;
    if (!hb || !GetObjectW(hb, sizeof(bm), &bm) || bm.bmWidth <= 0 || bm.bmHeight == 0) return FALSE;
    int w = bm.bmWidth, h = bm.bmHeight < 0 ? -bm.bmHeight : bm.bmHeight;
    BITMAPINFO bi;
    memset(&bi, 0, sizeof(bi));
    bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
    bi.bmiHeader.biWidth = w;
    bi.bmiHeader.biHeight = -h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    out->px = (uint32_t *)malloc((size_t)w * h * 4);
    if (!out->px) return FALSE;
    HDC dc = GetDC(NULL);
    int got = GetDIBits(dc, hb, 0, (UINT)h, out->px, &bi, DIB_RGB_COLORS);
    ReleaseDC(NULL, dc);
    if (!got) { free(out->px); out->px = NULL; return FALSE; }
    out->w = w;
    out->h = h;
    BOOL any_alpha = FALSE;
    for (int i = 0; i < w * h; i++) if (out->px[i] >> 24) { any_alpha = TRUE; break; }
    for (int i = 0; i < w * h; i++) {
        uint32_t p = out->px[i];
        if (!any_alpha) out->px[i] = p | 0xFF000000;
        else if (!premultiplied) out->px[i] = premul(p);
    }
    return TRUE;
}

#include "wic.h"
static BOOL wic_load_cover(const wchar_t *path, int w, int h, Img *out)
{
    return wic_cover(path,NULL,w,h,out);
}
