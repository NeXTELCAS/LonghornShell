/* Export a sample desktop with the real painters and example account data.
   This path has no global keyboard hooks, appbars, or wallpaper changes. */
static void preview_layer(Canvas *dest, Canvas *src, int x, int y)
{
    Img image = { src->w, src->h, src->px };
    draw_img_at(dest, &image, x, y, src->w, src->h, 255);
}

static int preview_render(const wchar_t *path)
{
    Canvas c = {0};
    Img back = {0};
    if (!canvas_make(&c,g_scr_w,g_scr_h)) return 1;
    if ((!pack.nw || !pack_image(pack.walls[0],c.w,c.h,&back)) && !jade_scene(&back,0,FALSE)) return 1;
    int sw=min(back.w,back.h*c.w/c.h), sh=min(back.h,back.w*c.h/c.w);
    draw_img(&c,&back,0,0,c.w,c.h,(back.w-sw)/2,(back.h-sh)/2,sw,sh,255);
    img_free(&back);
    fake_tasks();
    g_slide_at = 0;
    g_feed_at = 2;
    apply_layout();
    preview_layer(&c, &g_wm_cv, g_wm_x, g_wm_y);
    preview_layer(&c, &g_sbv.cv, g_sbv.x, g_sbv.y);
    preview_layer(&c, &g_tb_cv, g_tb_x, g_tb_y);
    g_ex_shots = TRUE;
    ExWin *e = ex_open(NULL, LK_SETTINGS, SP_HOME);
    if (!e) return 1;
    SetWindowPos(e->h, NULL, 0, 0, 734, 568, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOMOVE);
    ex_relayout(e);
    ex_render(e);
    preview_layer(&c, &e->cv, 410, 62);
    g_t0 = 0;
    sm_open();
    g_sm_anim = 256;
    sm_paint();
    preview_layer(&c, &g_sm_cv, g_sm_x, g_sm_y);
    GdiFlush();
    save_canvas_bmp(&c, path);
    canvas_free(&c);
    return file_exists(path) ? 0 : 1;
}
