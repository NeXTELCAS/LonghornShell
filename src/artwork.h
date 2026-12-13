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

/* Local artwork for commands without a reliable Windows stock icon. */
static BOOL command_icon(const wchar_t *name, Img *out)
{
    static const wchar_t *keys[]={L"sm-email",L"sm-wmp",L"sm-settings",L"sm-notepad",L"sm-paint",
        L"pl-controlpanel",L"pl-defaults",L"pl-run",L"pl-games",L"cp-datetime",L"cp-access",L"cp-addremove",L"ug-update",L"pl-hardware",L"logoff",L"standby",L"cp-performance",L"cp-hardware"};
    int i=0;
    while (i<(int)ARRAYSIZE(keys) && wcscmp(name,keys[i])) ++i;
    if (i==ARRAYSIZE(keys) || !jade_surface(out,64,64)) return FALSE;
    Canvas c={.w=64,.h=64,.px=out->px};
    const uint32_t navy=0xFF194467, sky=0xFF3899CE, ice=0xFFDBF5FF, white=0xFFFFFFFF;
    const Stop blue[]={{0,0xFF98E7FC},{500,0xFF3996D1},{1000,0xFF194D89}};
    switch (i) {
    case 0:
        fill_rrect(&c,2,11,60,43,5,navy);
        fill_rrect(&c,5,14,54,37,4,ice);
        fill_tri(&c,4,14,60,14,32,41,sky);
        fill_tri(&c,6,14,58,14,32,35,white);
        break;
    case 1:
        fill_disc(&c,32,32,29,navy); fill_disc(&c,32,31,26,sky);
        fill_disc(&c,32,31,21,white); fill_disc(&c,32,31,18,0xFFE47C22);
        fill_tri(&c,26,19,26,43,45,31,white); break;
    case 2:
        for(int j=0;j<8;j++) {
            double a=j*3.141592653589793/4;
            draw_line(&c,32,32,32+25*cos(a),32+25*sin(a),11,navy,TRUE);
        }
        fill_disc(&c,32,32,23,navy); fill_disc(&c,32,31,18,sky);
        fill_disc(&c,32,32,13,ice); fill_disc(&c,32,32,9,navy); break;
    case 3:
        fill_rrect(&c,8,6,48,54,4,navy); fill_rect(&c,11,17,42,40,white);
        fill_rect(&c,11,9,42,9,sky);
        for (int j=0;j<5;j++) {
            fill_rect(&c,16+7*j,3,3,11,navy);
            fill_rect(&c,16,24+6*j,32,2,sky);
        }
        break;
    case 4:
        fill_disc(&c,27,32,25,0xFFC78035); fill_disc(&c,27,31,22,0xFFFFDE91);
        fill_disc(&c,15,24,5,0xFFD04832); fill_disc(&c,29,17,5,sky);
        fill_disc(&c,16,39,5,0xFF369344);
        draw_line(&c,28,47,58,9,7,navy,TRUE); draw_line(&c,27,48,35,38,8,white,TRUE);
        fill_tri(&c,16,60,24,45,32,51,navy); break;
    case 5: case 6: case 7: case 13: case 17:
        fill_rrect_vgrad(&c,3,9,58,46,5,blue,3); fill_rect(&c,7,20,50,31,ice);
        if (i==7) {
            fill_rect(&c,12,29,40,12,white); fill_tri(&c,14,23,14,47,31,35,0xFF2B9841);
        } else if (i==13 || i==17) {
            fill_rect(&c,10,23,44,24,navy); fill_rect(&c,14,27,36,16,sky);
            fill_rrect(&c,16,50,32,7,2,navy);
        } else for (int j=0;j<3;j++) {
            fill_rect(&c,12,25+9*j,40,3,navy);
            fill_rect(&c,16+10*j,22+9*j,6,9,i==5?sky:0xFF389547);
        }
        break;
    case 8:
        fill_rrect(&c,2,16,60,34,13,navy);
        fill_disc(&c,15,42,13,navy); fill_disc(&c,49,42,13,navy);
        fill_rect(&c,9,29,18,6,ice); fill_rect(&c,15,23,6,18,ice);
        fill_disc(&c,40,35,5,0xFF76CC53); fill_disc(&c,51,27,5,0xFFFFA232); break;
    case 9:
        fill_disc(&c,32,32,29,navy); fill_disc(&c,32,32,25,ice);
        draw_line(&c,32,12,32,32,5,navy,TRUE); draw_line(&c,32,32,46,39,5,sky,TRUE); break;
    case 10:
        fill_disc(&c,32,32,29,sky); fill_disc(&c,32,16,6,white);
        draw_line(&c,13,24,51,24,5,white,TRUE); fill_rect(&c,27,25,10,11,white);
        for(int j=-1;j<=1;j+=2) draw_line(&c,32,33,32+10*j,50,6,white,TRUE);
        break;
    case 11:
        for(int j=0;j<4;j++) fill_rrect(&c,5+28*(j%2),5+28*(j/2),25,25,4,j==1?0xFF5FB251:sky);
        break;
    case 14:
        fill_rrect(&c,5,5,54,54,9,0xFFDA7C1B);
        fill_rect(&c,13,13,19,38,white); fill_rect(&c,18,18,14,28,0xFF9A4C16);
        fill_rect(&c,25,28,18,8,white); fill_tri(&c,39,17,56,32,39,47,white); break;
    case 15:
        fill_disc(&c,32,32,28,sky); fill_disc(&c,32,33,19,white);
        fill_disc(&c,32,33,13,sky); fill_rect(&c,22,9,20,17,sky);
        fill_rrect(&c,28,9,8,25,4,white); break;
    case 16:
        fill_disc(&c,32,32,29,navy); fill_disc(&c,32,32,24,ice);
        for (int j=0;j<3;j++) fill_rect(&c,16+12*j,33-8*j,8,12+8*j,j==2?0xFF399A50:sky);
        break;
    case 12:
        fill_disc(&c,32,32,28,0xFF369344); fill_disc(&c,32,32,20,white);
        fill_tri(&c,16,33,32,14,48,33,sky); fill_rect(&c,26,31,12,16,sky); break;
    }
    return TRUE;
}

static BOOL pack_art(const wchar_t *name,Img *out);

static BOOL img_load(const wchar_t *name, Img *out)
{
    memset(out,0,sizeof(*out));
    if (!name || !*name) return FALSE;
    if (pack_art(name,out) || command_icon(name,out)) return TRUE;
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
    HICON gem=(HICON)LoadImageW(GetModuleHandleW(NULL),MAKEINTRESOURCEW(1),IMAGE_ICON,64,64,LR_SHARED);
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
