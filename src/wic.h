/* a picture file (JPEG, PNG, ...) read with WIC and scaled so that it covers w x h (the aspect kept); premultiplied */
static const GUID LH_CLSID_WICImagingFactory = { 0xcacaf262, 0x9370, 0x4615, { 0xa1, 0x3b, 0x9f, 0x55, 0x39, 0xda, 0x4c, 0x0a } };
static const GUID LH_IID_IWICImagingFactory = { 0xec5ec8a9, 0xc395, 0x4314, { 0x9c, 0x77, 0x54, 0xd7, 0xa9, 0x35, 0xff, 0x70 } };
static const GUID LH_WICPixelFormat32bppPBGRA = { 0x6fddc324, 0x4e03, 0x4bfe, { 0xb1, 0x85, 0x3d, 0x77, 0x76, 0x8d, 0xc9, 0x10 } };

static BOOL wic_cover(const wchar_t *path, IStream *data, int w, int h, Img *out)
{
    memset(out, 0, sizeof(*out));
    IWICImagingFactory *fac = NULL;
    IWICBitmapDecoder *dec = NULL;
    IWICBitmapFrameDecode *fr = NULL;
    IWICBitmapScaler *sc = NULL;
    IWICFormatConverter *cv = NULL;
    BOOL ok = FALSE;
    if (FAILED(CoCreateInstance(&LH_CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, &LH_IID_IWICImagingFactory, (void **)&fac)) || !fac) return FALSE;
    HRESULT result = data ? IWICImagingFactory_CreateDecoderFromStream(fac, data, NULL, WICDecodeMetadataCacheOnDemand, &dec)
                          : IWICImagingFactory_CreateDecoderFromFilename(fac, path, NULL, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &dec);
    UINT index=0, frames=0;
    if (SUCCEEDED(result) && dec && path && !_wcsicmp(PathFindExtensionW(path),L".ico") &&
        SUCCEEDED(IWICBitmapDecoder_GetFrameCount(dec,&frames))) {
        UINT best=UINT_MAX;
        for (UINT i=0;i<frames && i<64;i++) {
            IWICBitmapFrameDecode *candidate=NULL;
            if (FAILED(IWICBitmapDecoder_GetFrame(dec,i,&candidate)) || !candidate) continue;
            UINT x=0,y=0;
            if (SUCCEEDED(IWICBitmapFrameDecode_GetSize(candidate,&x,&y)) && x==y && x && x<=4096) {
                UINT score=x>=(UINT)w?x-w:4096+w-x;
                if (score<best) { best=score; index=i; }
            }
            IWICBitmapFrameDecode_Release(candidate);
        }
    }
    if (SUCCEEDED(result) && dec &&
        SUCCEEDED(IWICBitmapDecoder_GetFrame(dec, index, &fr)) && fr) {
        UINT iw = 0, ih = 0;
        IWICBitmapFrameDecode_GetSize(fr, &iw, &ih);
        if (iw && ih && iw<=16384 && ih<=16384 && (UINT64)iw*ih<=64000000 &&
            w>0 && h>0 && w<=16384 && h<=16384) {
            double k = (double)w / iw > (double)h / ih ? (double)w / iw : (double)h / ih;
            UINT sw = (UINT)(iw * k + .5), sh = (UINT)(ih * k + .5);
            if (sw < 1) sw = 1;
            if (sh < 1) sh = 1;
            if (sw<=16384 && sh<=16384 && (UINT64)sw*sh<=16777216 &&
                SUCCEEDED(IWICImagingFactory_CreateBitmapScaler(fac, &sc)) && sc &&
                SUCCEEDED(IWICBitmapScaler_Initialize(sc, (IWICBitmapSource *)fr, sw, sh, WICBitmapInterpolationModeFant)) &&
                SUCCEEDED(IWICImagingFactory_CreateFormatConverter(fac, &cv)) && cv &&
                SUCCEEDED(IWICFormatConverter_Initialize(cv, (IWICBitmapSource *)sc, &LH_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, NULL, 0, WICBitmapPaletteTypeCustom))) {
                out->px = (uint32_t *)malloc((size_t)sw * sh * 4);
                if (out->px && SUCCEEDED(IWICFormatConverter_CopyPixels(cv, NULL, sw * 4, sw * sh * 4, (BYTE *)out->px))) {
                    out->w = (int)sw;
                    out->h = (int)sh;
                    ok = TRUE;
                } else { free(out->px); out->px = NULL; }
            }
        }
    }
    if (cv) IWICFormatConverter_Release(cv);
    if (sc) IWICBitmapScaler_Release(sc);
    if (fr) IWICBitmapFrameDecode_Release(fr);
    if (dec) IWICBitmapDecoder_Release(dec);
    IWICImagingFactory_Release(fac);
    return ok;
}
