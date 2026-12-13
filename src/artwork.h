/* The portable shell draws its own banners and slide collection. System
   icons are resolved on the running PC and never packed in the executable. */
#pragma once

static BOOL jade_surface(Img *out, int w, int h)
{
    out->px = calloc((size_t)w*h, sizeof(uint32_t));
    if (!out->px) return FALSE;
    out->w = w;
    out->h = h;
    return TRUE;
}

static BOOL jade_scene(Img *out, int scene, BOOL band)
{
    static const uint32_t colors[][3] = {
        {0xFF0A244E,0xFF4A9EBC,0xFFA0FFE6}, {0xFF201457,0xFF4448A8,0xFF97DBFF},
        {0xFF0A3845,0xFF399C93,0xFFE3F9A3}, {0xFF40275F,0xFFBE6383,0xFFFFE0A0},
        {0xFF162B70,0xFF317CD2,0xFFC5F9FF}, {0xFF113B6F,0xFF167277,0xFFA9FFF7}
    };
    int w = band ? 1185 : scene ? 320 : 960, h = band ? 100 : scene ? 192 : 540;
    if (!jade_surface(out,w,h)) return FALSE;
    const uint32_t *p = colors[scene % ARRAYSIZE(colors)];
    for (int x=0;x<w;x++) {
        double u = (double)x/w, a = scene*1.77;
        double curve = .53+.26*sin(5*u+a)+.09*cos(9*u-a);
        double crest = .42+.34*cos(3.7*u+a*.4);
        for (int y=0;y<h;y++) {
            double v=(double)y/h, d=v-curve, e=v-crest;
            int sky = (int)(190*v + 55*u);
            uint32_t rgb = lerp_argb(p[0], p[1], sky);
            int light = (int)(123/(1+90*d*d)+78/(1+180*e*e));
            if (d>0) light /= 2;
            if (e>0) light += 24;
            rgb = lerp_argb(rgb,p[2],light);
            if (band) rgb = lerp_argb(rgb,0xFF305AA5,100+(int)(156*u*u));
            out->px[y*w+x] = rgb;
        }
    }
    return TRUE;
}

static BOOL jade_symbol(Img *out, const wchar_t *name)
{
    if (!jade_surface(out,64,64)) return FALSE;
    Canvas c = { .w=64, .h=64, .px=out->px };
    if (!wcscmp(name,L"ex-taskarrow") || !wcscmp(name,L"allprograms")) {
        fill_disc(&c,32,32,28,0xFF184C88);
        fill_disc(&c,32,30,25,0xFF328BCD);
        draw_line(&c,25,17,41,31,7,0xFFFFFFFF,TRUE);
        draw_line(&c,41,31,25,45,7,0xFFFFFFFF,TRUE);
    } else if (!wcscmp(name,L"ex-viewglyph")) {
        for (int i=0;i<3;i++) {
            fill_rect(&c,5,6+20*i,12,12,0xFF346693);
            fill_rect(&c,22,8+20*i,36,8,0xFF346693);
        }
    } else {
        fill_rrect(&c,3,8,57,38,11,0xFFD9ECFA);
        fill_tri(&c,16,41,12,58,34,41,0xFFD9ECFA);
        for(int i=0;i<3;i++) fill_disc(&c,18+i*13,27,4,0xFF345981);
    }
    return TRUE;
}

static BOOL pack_art(const wchar_t *name,Img *out);

static BOOL img_load(const wchar_t *name, Img *out)
{
    memset(out,0,sizeof(*out));
    if (!name || !*name) return FALSE;
    if (pack_art(name,out)) return TRUE;
    if (!wcscmp(name,L"ex-band")) return jade_scene(out,4,TRUE);
    if (!wcscmp(name,L"aurora")) return jade_scene(out,0,FALSE);
    if (!wcsncmp(name,L"slide",5)) return jade_scene(out,_wtoi(name+5),FALSE);
    if (!wcsncmp(name,L"cal-",4)) return jade_scene(out,20+_wtoi(name+4),FALSE);
    if (!wcscmp(name,L"boot4074")) return FALSE;
    if (!wcscmp(name,L"logoff-dlg")) {
        if (!jade_surface(out,315,201)) return FALSE;
        Canvas c={.w=315,.h=201,.px=out->px};
        const Stop stops[]={{0,0xFF4688AA},{1000,0xFF143867}};
        fill_vgrad(&c,0,0,315,201,stops,2);
        fill_rect(&c,2,44,311,115,0xFFF1F7FD);
        return TRUE;
    }
    if (!wcscmp(name,L"ex-taskarrow") || !wcscmp(name,L"allprograms") ||
        !wcscmp(name,L"ex-viewglyph") || !wcsncmp(name,L"bubble",6) || !wcscmp(name,L"t-msg"))
        return jade_symbol(out,name);
    HICON gem=LoadIconW(GetModuleHandleW(NULL),MAKEINTRESOURCEW(1));
    if (wcsstr(name,L"flag") || wcsstr(name,L"longhorn")) return icon_to_img(gem,64,out);
    static const struct { const wchar_t *part; SHSTOCKICONID id; } map[] = {
        {L"folder",SIID_FOLDER},{L"explorer",SIID_FOLDEROPEN},{L"search",SIID_FIND},
        {L"computer",SIID_DESKTOPPC},{L"hardware",SIID_PRINTER},{L"showdesk",SIID_DESKTOPPC},
        {L"print",SIID_PRINTER},{L"recycle",SIID_RECYCLER},{L"internet",SIID_INTERNET},
        {L"t-ie",SIID_WORLD},{L"net",SIID_MYNETWORK},{L"security",SIID_SHIELD},
        {L"sounds",SIID_AUDIOFILES},{L"music",SIID_AUDIOFILES},{L"vol",SIID_DEVICEAUDIOPLAYER},
        {L"media",SIID_VIDEOFILES},{L"wmp",SIID_VIDEOFILES},{L"photo",SIID_IMAGEFILES},
        {L"paint",SIID_IMAGEFILES},{L"appearance",SIID_IMAGEFILES},{L"documents",SIID_DOCASSOC},
        {L"note",SIID_DOCNOASSOC},{L"mail",SIID_SHARE},{L"help",SIID_HELP},
        {L"users",SIID_USERS},{L"contact",SIID_USERS},{L"switch",SIID_USERS},
        {L"key",SIID_KEY},{L"logoff",SIID_LOCK},{L"about",SIID_INFO},
        {L"access",SIID_INFO},{L"performance",SIID_DRIVEFIXED},{L"parental",SIID_SHIELD},
        {L"addremove",SIID_SOFTWARE},{L"classic",SIID_DESKTOPPC},{L"other",SIID_FOLDEROPEN},
        {L"update",SIID_SHIELD},{L"app",SIID_APPLICATION},{L"recent",SIID_STACK},
        {L"games",SIID_SOFTWARE},{L"run",SIID_APPLICATION},{L"cmd",SIID_APPLICATION},
        {L"clock",SIID_SLOWFILE},{L"time",SIID_SLOWFILE},{L"standby",SIID_LOCK}
    };
    SHSTOCKICONID id = SIID_APPLICATION;
    for (size_t i=0;i<ARRAYSIZE(map);i++) if (wcsstr(name,map[i].part)) { id=map[i].id; break; }
    SHSTOCKICONINFO info = { .cbSize=sizeof(info) };
    if (SUCCEEDED(SHGetStockIconInfo(id,SHGSI_ICON|SHGSI_LARGEICON,&info)) && info.hIcon) {
        BOOL ok=icon_to_img(info.hIcon,32,out);
        DestroyIcon(info.hIcon);
        if (ok) return TRUE;
    }
    /* Some compatibility layers only expose the older stock IDs. */
    if (id == SIID_DESKTOPPC || id == SIID_MOBILEPC) id = SIID_SERVER;
    else if (id == SIID_IMAGEFILES || id == SIID_AUDIOFILES || id == SIID_STACK) id = SIID_FOLDER;
    else if (id == SIID_SHARE || id == SIID_DEVICEAUDIOPLAYER) id = SIID_DOCASSOC;
    else id = SIID_APPLICATION;
    info.hIcon = NULL;
    if (SUCCEEDED(SHGetStockIconInfo(id,SHGSI_ICON|SHGSI_LARGEICON,&info)) && info.hIcon) {
        BOOL ok=icon_to_img(info.hIcon,32,out);
        DestroyIcon(info.hIcon);
        if (ok) return TRUE;
    }
    return icon_to_img(gem,32,out);
}
