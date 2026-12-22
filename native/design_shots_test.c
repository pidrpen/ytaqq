/* design_shots_test.c — снимки окон CursorPad для разбора оформления (стенд, в CI не входит).
   Как minichat_test.c: окна создаются на отдельном невидимом рабочем столе и рисуются
   настоящим кодом, беседа выдуманная, модель не вызывается. Данные — в папке стенда
   (SHGetFolderPath подменён), системные курсоры и горячие клавиши не трогаются,
   MessageBox не показывается. Слоистые окна (помощник, его меню и пузырь) кладутся
   на светлый и тёмный фон; блокнот — ещё и с его прозрачностью «пока следует за курсором».
   Из корня репозитория (Git Bash, WinLibs; native/CursorPadOcr.exe — после build.sh):
     (cd native && windres cursorpad.rc -O coff -o ../build/design_shots_test.res)
     gcc -O2 -Wall -Werror -Wno-unknown-pragmas -finput-charset=UTF-8 -o build/design_shots_test.exe \
       native/design_shots_test.c build/design_shots_test.res -luser32 -lgdi32 -lshell32 -lole32 -loleaut32 \
       -luuid -lcomctl32 -lwinhttp -ladvapi32 -lodbc32 -lcrypt32 -lcomdlg32 -lmsimg32 \
       -Wl,--subsystem,windows -municode -static
     build/design_shots_test.exe build/design_shots [all]   → снимки *.png и report.txt */
#include <windows.h>
#include <shlobj.h>
#include <commctrl.h>

static wchar_t g_dstRoot[MAX_PATH];
static int WINAPI dst_msgbox(HWND h, LPCWSTR t, LPCWSTR c, UINT f) { (void)h; (void)t; (void)c; (void)f; return IDOK; }
static BOOL WINAPI dst_hotkey(HWND h, int id, UINT m, UINT vk) {
  (void)h; (void)id; (void)m; (void)vk;
  SetLastError(ERROR_HOTKEY_ALREADY_REGISTERED);
  return FALSE;
}
static BOOL WINAPI dst_setcur(HCURSOR c, DWORD id) { (void)c; (void)id; return TRUE; }
static BOOL WINAPI dst_spi(UINT a, UINT b, PVOID c, UINT d) {
  if (a == SPI_SETCURSORS) return TRUE;
  return SystemParametersInfoW(a, b, c, d);
}
static HRESULT WINAPI dst_folder(HWND h, int csidl, HANDLE tok, DWORD fl, LPWSTR out) {
  (void)h; (void)csidl; (void)tok; (void)fl;
  lstrcpynW(out, g_dstRoot, MAX_PATH);
  return S_OK;
}
#define MessageBoxW(h, t, c, f) dst_msgbox(h, t, c, f)
#define RegisterHotKey(h, i, m, v) dst_hotkey(h, i, m, v)
#define SetSystemCursor(c, i) dst_setcur(c, i)
#define SystemParametersInfoW(a, b, c, d) dst_spi(a, b, c, d)
#define SHGetFolderPathW(h, c, t, f, o) dst_folder(h, c, t, f, o)
#define wWinMain cursorpad_wWinMain
#include "cursorpad.c"
#undef wWinMain

static const wchar_t *g_dstDir;
static wchar_t g_dstReport[16000];

static void dst_log(const wchar_t *line) {
  size_t n = wcslen(g_dstReport);
  _snwprintf(g_dstReport + n, 16000 - n, L"%ls\r\n", line);
}

static void dst_pump(int ms) {
  DWORD until = GetTickCount() + (DWORD)ms;
  for (;;) {
    MSG m;
    while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) {
      TranslateMessage(&m);
      DispatchMessageW(&m);
    }
    if ((LONG)(GetTickCount() - until) >= 0) break;
    Sleep(5);
  }
}

static void dst_write(const wchar_t *name, const void *data, DWORD len) {
  wchar_t path[MAX_PATH];
  _snwprintf(path, MAX_PATH, L"%ls\\%ls", g_dstDir, name);
  HANDLE h = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
  if (h == INVALID_HANDLE_VALUE) return;
  DWORD wr = 0;
  WriteFile(h, data, len, &wr, NULL);
  CloseHandle(h);
}

/* GUID_WICPixelFormat32bppBGR: без wincodecsdk его нет в ссылке (как в ai_chat.c) */
static const GUID kDstBgr = {0x6fddc324, 0x4e03, 0x4bfe, {0xb1, 0x85, 0x3d, 0x77, 0x76, 0x8d, 0xc9, 0x0e}};

/* BGRA-буфер W×H (альфа не нужна) — в PNG */
static void dst_png(const wchar_t *name, const BYTE *bgra, int W, int H) {
  IWICImagingFactory *f = ac_factory();
  IWICBitmap *wb = NULL;
  BYTE *png = NULL;
  DWORD len = 0;
  if (f && SUCCEEDED(f->lpVtbl->CreateBitmapFromMemory(f, (UINT)W, (UINT)H, &kDstBgr, (UINT)W * 4,
                                                       (UINT)W * H * 4, (BYTE *)bgra, &wb)) &&
      ac_png(f, (IWICBitmapSource *)wb, (UINT)W, (UINT)H, &png, &len)) {
    dst_write(name, png, len);
    free(png);
  }
  wchar_t line[300];
  _snwprintf(line, 300, L"%ls %ls %d×%d", len ? L"ok  " : L"FAIL", name, W, H);
  dst_log(line);
  if (wb) wb->lpVtbl->Release(wb);
  if (f) f->lpVtbl->Release(f);
}

/* premultiplied BGRA поверх цвета фона */
static BYTE *dst_over(const BYTE *pm, int W, int H, COLORREF bg) {
  BYTE *out = (BYTE *)malloc((size_t)W * H * 4);
  if (!out) return NULL;
  BYTE b = GetBValue(bg), g = GetGValue(bg), r = GetRValue(bg);
  for (size_t i = 0; i < (size_t)W * H; i++) {
    const BYTE *s = pm + i * 4;
    BYTE *d = out + i * 4;
    int ia = 255 - s[3];
    d[0] = (BYTE)(s[0] + b * ia / 255);
    d[1] = (BYTE)(s[1] + g * ia / 255);
    d[2] = (BYTE)(s[2] + r * ia / 255);
    d[3] = 255;
  }
  return out;
}

static const COLORREF kLight = RGB(242, 242, 242), kDark = RGB(34, 36, 42);

static void dst_png_both(const wchar_t *base, const BYTE *pm, int W, int H) {
  wchar_t name[200];
  BYTE *o = dst_over(pm, W, H, kLight);
  if (o) { _snwprintf(name, 200, L"%ls-light.png", base); dst_png(name, o, W, H); free(o); }
  o = dst_over(pm, W, H, kDark);
  if (o) { _snwprintf(name, 200, L"%ls-dark.png", base); dst_png(name, o, W, H); free(o); }
}

/* окно целиком (с дочерними) — в BGRA-буфер; PrintWindow с полным содержимым, иначе WM_PRINT */
static BYTE *dst_grab(HWND w, int *W, int *H) {
  if (!w) return NULL;
  RedrawWindow(w, NULL, NULL, RDW_INVALIDATE | RDW_UPDATENOW | RDW_ALLCHILDREN);
  dst_pump(60);
  RECT r;
  GetWindowRect(w, &r);
  int cw = r.right - r.left, ch = r.bottom - r.top;
  if (cw <= 0 || ch <= 0) return NULL;
  BITMAPINFO bi;
  memset(&bi, 0, sizeof(bi));
  bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
  bi.bmiHeader.biWidth = cw;
  bi.bmiHeader.biHeight = -ch;
  bi.bmiHeader.biPlanes = 1;
  bi.bmiHeader.biBitCount = 32;
  bi.bmiHeader.biCompression = BI_RGB;
  void *bits = NULL;
  HDC mem = CreateCompatibleDC(NULL);
  HBITMAP bmp = mem ? CreateDIBSection(mem, &bi, DIB_RGB_COLORS, &bits, NULL, 0) : NULL;
  if (!bmp) { if (mem) DeleteDC(mem); return NULL; }
  HGDIOBJ old = SelectObject(mem, bmp);
  RECT all = {0, 0, cw, ch};
  FillRect(mem, &all, (HBRUSH)GetStockObject(BLACK_BRUSH));
  BOOL ok = PrintWindow(w, mem, 2 /* PW_RENDERFULLCONTENT */);
  GdiFlush();
  /* пусто (один цвет) — окно не отрисовано композитором скрытого стола: просим само */
  BOOL blank = TRUE;
  const DWORD *px = (const DWORD *)bits;
  for (size_t i = 1; i < (size_t)cw * ch && blank; i += 7)
    if ((px[i] & 0xFFFFFF) != (px[0] & 0xFFFFFF)) blank = FALSE;
  if (!ok || blank) {
    SendMessageW(w, WM_PRINT, (WPARAM)mem, PRF_CLIENT | PRF_CHILDREN | PRF_ERASEBKGND | PRF_NONCLIENT | PRF_OWNED);
    GdiFlush();
    dst_log(ok ? L"  (PrintWindow дал пустое — WM_PRINT)" : L"  (PrintWindow не удался — WM_PRINT)");
  }
  SelectObject(mem, old);
  BYTE *out = (BYTE *)malloc((size_t)cw * ch * 4);
  if (out) memcpy(out, bits, (size_t)cw * ch * 4);
  DeleteObject(bmp);
  DeleteDC(mem);
  *W = cw;
  *H = ch;
  return out;
}

static void dst_shot(HWND w, const wchar_t *name) {
  int W, H;
  BYTE *b = dst_grab(w, &W, &H);
  if (!b) { wchar_t line[200]; _snwprintf(line, 200, L"FAIL %ls (нет окна)", name); dst_log(line); return; }
  dst_png(name, b, W, H);
  free(b);
}

/* снимок окна с его прозрачностью (alpha 0..255) на светлом и тёмном фоне */
static void dst_shot_alpha(HWND w, const wchar_t *base, int alpha) {
  int W, H;
  BYTE *b = dst_grab(w, &W, &H);
  if (!b) return;
  for (size_t i = 0; i < (size_t)W * H; i++) {
    BYTE *p = b + i * 4;
    p[0] = (BYTE)(p[0] * alpha / 255);
    p[1] = (BYTE)(p[1] * alpha / 255);
    p[2] = (BYTE)(p[2] * alpha / 255);
    p[3] = (BYTE)alpha;
  }
  dst_png_both(base, b, W, H);
  free(b);
}

/* эффект при нажатии kind: кадры frames[] полосой на светлом и тёмном (как visual_test.c) */
static void dst_fx_strip(int kind, const wchar_t *base, const int *frames, int n) {
  const int S = 170;
  BYTE *pm = (BYTE *)calloc((size_t)S * n * S, 4);
  if (!pm) return;
  for (int k = 0; k < n; k++) {
    FxWin f;
    memset(&f, 0, sizeof(f));
    f.kind = kind;
    f.W = f.H = S;
    f.bits = (BYTE *)calloc((size_t)S * S, 4);
    if (!f.bits) break;
    g_fxScale = 1.0f;
    g_fxSeed = 777;
    fx_seed_new(&f, kind, S);
    for (f.frame = 0; f.frame < frames[k]; f.frame++) fx_step_new(&f);
    fx_paint_new(&f);
    for (int y = 0; y < S; y++) memcpy(pm + ((size_t)y * S * n + (size_t)k * S) * 4, f.bits + (size_t)y * S * 4, (size_t)S * 4);
    free(f.bits);
  }
  dst_png_both(base, pm, S * n, S);
  free(pm);
}

static void dst_settings(int tab, const wchar_t *name) {
  SetCursorPos(2, 2); /* мышь не над кнопками: наведённая в снимке выходила пустой плашкой */
  g_tab = tab;
  g_setScroll = 0;
  if (!IsWindowVisible(g_setHwnd)) toggle_settings();
  place_settings();
  dst_pump(200);
  dst_shot(g_setHwnd, name);
  /* вкладка выше окна (с 2026.10.29 окно не растёт) — второй снимок, прокрученный до конца */
  RECT rc;
  GetClientRect(g_setHwnd, &rc);
  if (g_setContentH > rc.bottom) {
    wchar_t end[200];
    lstrcpynW(end, name, 190);
    wchar_t *dot = wcsrchr(end, L'.');
    if (dot) lstrcpyW(dot, L"-end.png");
    scroll_settings(g_setContentH);
    dst_pump(500); /* показанные прокруткой элементы успевают нарисоваться */
    RedrawWindow(g_setHwnd, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
    dst_pump(200);
    dst_shot(g_setHwnd, end);
    scroll_settings(0);
  }
}

/* «Современный» набор (cursor_kit.c): все 16 видов стиля st рядами 32, 48 и 64 точки
   на светлом и тёмном; плюс 32 точки, увеличенные вчетверо без сглаживания, — видно,
   чёткий ли край */
static void dst_kit_gallery(const wchar_t *base) {
  static const int sizes[3] = {32, 48, 64};
  const int cell = 80, W = cell * ST_SLOTS, H = cell * 3;
  BYTE *pm = (BYTE *)calloc((size_t)W * H, 4);
  BYTE *img = (BYTE *)malloc(64 * 64 * 4);
  if (!pm || !img) { free(pm); free(img); return; }
  for (int r = 0; r < 3; r++)
    for (int i = 0; i < ST_SLOTS; i++) {
      int N = sizes[r];
      kit_draw(i, 2, N, img);
      int ox = i * cell + (cell - N) / 2, oy = r * cell + (cell - N) / 2;
      for (int y = 0; y < N; y++)
        for (int x = 0; x < N; x++) {
          const BYTE *sp = img + ((size_t)y * N + x) * 4;
          BYTE *d = pm + ((size_t)(oy + y) * W + ox + x) * 4;
          d[0] = (BYTE)(sp[0] * sp[3] / 255), d[1] = (BYTE)(sp[1] * sp[3] / 255), d[2] = (BYTE)(sp[2] * sp[3] / 255);
          d[3] = sp[3];
        }
    }
  dst_png_both(base, pm, W, H);
  free(pm);
  /* увеличение: 8 видов по 32 точки, ×4 */
  const int Z = 4, N = 32, zc = N * Z + 8, ZW = zc * 8, ZH = zc;
  static const int zs[8] = {0, 2, 1, 14, 3, 4, 6, 10};
  BYTE *zp = (BYTE *)calloc((size_t)ZW * ZH, 4);
  if (zp) {
    for (int i = 0; i < 8; i++) {
      kit_draw(zs[i], 2, N, img);
      for (int y = 0; y < N * Z; y++)
        for (int x = 0; x < N * Z; x++) {
          const BYTE *sp = img + ((size_t)(y / Z) * N + x / Z) * 4;
          BYTE *d = zp + ((size_t)(4 + y) * ZW + i * zc + 4 + x) * 4;
          d[0] = (BYTE)(sp[0] * sp[3] / 255), d[1] = (BYTE)(sp[1] * sp[3] / 255), d[2] = (BYTE)(sp[2] * sp[3] / 255);
          d[3] = sp[3];
        }
    }
    wchar_t name[200];
    _snwprintf(name, 200, L"%ls-zoom", base);
    dst_png_both(name, zp, ZW, ZH);
    free(zp);
  }
  free(img);
}

/* курсоры «в деле»: стрелка, рука и текст каждого стиля поверх настоящего блокнота
   в светлой и тёмной теме — строки по стилям, столбцы по темам */
static void dst_kit_context(const wchar_t *name, int N) {
  static const int th[2] = {0, 6};
  BYTE *win[2] = {NULL, NULL};
  int ww = 0, wh = 0;
  for (int i = 0; i < 2; i++) {
    set_theme(th[i]);
    set_pad_mode(0);
    dst_pump(200);
    win[i] = dst_grab(g_hwnd, &ww, &wh);
  }
  set_theme(0);
  if (!win[0] || !win[1]) { free(win[0]); free(win[1]); return; }
  int W = (ww + 8) * 2, H = (wh + 8) * KIT_STYLES;
  BYTE *out = (BYTE *)calloc((size_t)W * H, 4);
  BYTE *img = (BYTE *)malloc((size_t)N * N * 4);
  int keep = g_kitStyle;
  if (out && img)
    for (int st = 0; st < KIT_STYLES; st++)
      for (int t = 0; t < 2; t++) {
        int ox = t * (ww + 8), oy = st * (wh + 8);
        for (int y = 0; y < wh; y++) memcpy(out + ((size_t)(oy + y) * W + ox) * 4, win[t] + (size_t)y * ww * 4, (size_t)ww * 4);
        g_kitStyle = st;
        /* стрелка над строкой заметок, рука над кнопкой «Поиск», текст в поле */
        static const int slot[3] = {0, 2, 1};
        int px[3] = {ww * 30 / 100, ww * 46 / 100, ww * 62 / 100}, py[3] = {wh * 60 / 100, wh * 22 / 100, wh * 72 / 100};
        for (int c = 0; c < 3; c++) {
          kit_draw(slot[c], 2, N, img);
          kpv_blend(out, W, H, img, N, ox + px[c], oy + py[c]);
        }
      }
  g_kitStyle = keep;
  if (out) {
    for (size_t i = 0; i < (size_t)W * H; i++) out[i * 4 + 3] = 255;
    dst_png(name, out, W, H);
  }
  free(out);
  free(img);
  free(win[0]);
  free(win[1]);
}

/* все стили и главные сочетания переключателей; карточка «Курсор» в Настройках */
static void dst_kit_all(void) {
  static const wchar_t *const kSt[KIT_STYLES] = {L"svetly", L"temny", L"akcent", L"steklo"};
  g_kitOutline = g_kitShadow = g_kitThemeAcc = TRUE;
  for (int s = 0; s < KIT_STYLES; s++) {
    g_kitStyle = s;
    wchar_t name[200];
    _snwprintf(name, 200, L"kit-%ls", kSt[s]);
    dst_kit_gallery(name);
  }
  g_kitStyle = 0;
  g_kitOutline = FALSE;
  g_kitShadow = FALSE;
  dst_kit_gallery(L"kit-svetly-bare"); /* без обводки и тени */
  g_kitOutline = g_kitShadow = TRUE;
  g_kitThemeAcc = FALSE;
  dst_kit_gallery(L"kit-svetly-blue"); /* значки синим, не цветом темы */
  g_kitThemeAcc = TRUE;
  { /* «Волна»: четыре момента */
    static const int frames[4] = {2, 7, 14, 24};
    dst_fx_strip(17, L"fx-wave", frames, 4);
  }
  /* карточка: набор стоит, в нескольких темах */
  set_skin(SKIN_KIT);
  { /* крутящиеся виды — из своих .ani: файл записан и Windows его читает */
    for (int sl = 14; sl <= 15; sl++) {
      HCURSOR c = kit_ani_load(sl);
      wchar_t path[MAX_PATH], line[400];
      kit_ani_path(sl, path);
      WIN32_FILE_ATTRIBUTE_DATA fa;
      DWORD sz = GetFileAttributesExW(path, GetFileExInfoStandard, &fa) ? fa.nFileSizeLow : 0;
      _snwprintf(line, 400, L"%ls kit_%ls.ani: %lu байт, LoadImage %ls", c ? L"ok  " : L"FAIL", kRias[sl].name,
                 (unsigned long)sz, c ? L"читает" : L"не читает");
      dst_log(line);
      if (c) DestroyCursor(c);
    }
  }
  static const int th[5] = {0, 5, 6, 7, 8};
  static const wchar_t *const thn[5] = {L"obychnaya", L"steklo", L"grafit", L"sinka", L"tseh"};
  for (int i = 0; i < 5; i++) {
    set_theme(th[i]);
    dst_pump(150);
    wchar_t name[200];
    _snwprintf(name, 200, L"kit-card-%ls.png", thn[i]); /* с 2026.10.29 карточка — на вкладке «Курсор» */
    dst_settings(0, name);
  }
  /* крупный размер: карточка с просмотром */
  set_theme(0);
  g_kitSize = 2;
  dst_settings(0, L"kit-card-krupny.png");
  g_kitSize = 0;
  if (IsWindowVisible(g_setHwnd)) toggle_settings();
  set_theme(0);
  dst_kit_context(L"kit-context-32.png", 32);
  dst_kit_context(L"kit-context-48.png", 48);
}

/* окна модулей: открыть, снять всё, что появилось нового, спрятать */
static HWND g_dstSeen[64];
static int g_dstSeenN;
static BOOL CALLBACK dst_seen_cb(HWND h, LPARAM lp) {
  (void)lp;
  if (IsWindowVisible(h) && g_dstSeenN < 64) g_dstSeen[g_dstSeenN++] = h;
  return TRUE;
}
static BOOL CALLBACK dst_new_cb(HWND h, LPARAM lp) {
  const wchar_t *base = (const wchar_t *)lp;
  if (!IsWindowVisible(h) || h == g_hwnd) return TRUE;
  for (int i = 0; i < g_dstSeenN; i++)
    if (g_dstSeen[i] == h) return TRUE;
  wchar_t cls[64], name[200];
  GetClassNameW(h, cls, 64);
  _snwprintf(name, 200, L"%ls-%ls.png", base, cls);
  dst_shot(h, name);
  ShowWindow(h, SW_HIDE);
  return TRUE;
}
static void dst_module(void (*show)(void), const wchar_t *base) {
  g_dstSeenN = 0;
  EnumThreadWindows(GetCurrentThreadId(), dst_seen_cb, 0);
  show();
  dst_pump(400);
  EnumThreadWindows(GetCurrentThreadId(), dst_new_cb, (LPARAM)base);
}
static void dst_pkg(void) { package_show(FALSE); }
static void dst_modules(const wchar_t *tn) {
  struct { void (*f)(void); const wchar_t *n; } m[] = {
      {drawrec_show, L"drawrec"}, {drs_show, L"drsort"}, {export_show, L"export"}, {match_show, L"match"},
      {dst_pkg, L"package"}, {route_show, L"route"}, {szm_show, L"szm"}, {cutting_show, L"cutting"},
      {paint_show, L"paint"}, {mm_show, L"memory"}, {tiffmerge_show, L"tiff"}, {nu_open, L"norms"}, {cvx_show, L"cvx"}};
  for (size_t i = 0; i < sizeof(m) / sizeof(m[0]); i++) {
    wchar_t b[100];
    _snwprintf(b, 100, L"%ls-mod-%ls", tn, m[i].n);
    dst_module(m[i].f, b);
  }
}

/* меню «Ещё» картинкой: пункты рисует настоящий tools_menu_draw, колонки — как у
   TrackPopupMenu (у «Чертежа» со раздела «ИИ» — вторая колонка через черту) */
static void dst_more_menu(const wchar_t *name) {
  ac_avatar_menu_label();
  int n = (int)(sizeof(kMore) / sizeof(kMore[0]));
  int colOf[64], w[2] = {0, 0}, h[2] = {0, 0}, ih[64], col = 0;
  for (int k = 0; k < n && k < 64; k++) {
    const MoreItem *it = &kMore[k];
    if (chertezh_on() && it->kind == 1 && it->text && !wcscmp(it->text, L"ИИ")) col = 1;
    MEASUREITEMSTRUCT mi;
    memset(&mi, 0, sizeof(mi));
    mi.itemData = (ULONG_PTR)it;
    if (it->cmd < 0) mi.itemHeight = 9, mi.itemWidth = 40;
    else tools_menu_measure(&mi);
    colOf[k] = col;
    ih[k] = (int)mi.itemHeight;
    if ((int)mi.itemWidth > w[col]) w[col] = (int)mi.itemWidth;
    h[col] += ih[k];
  }
  int cols = col + 1, bar = cols > 1 ? 1 : 0, W = w[0] + (cols > 1 ? w[1] + bar : 0) + 2, H = (h[0] > h[1] ? h[0] : h[1]) + 2;
  HDC scr = GetDC(NULL), mem = CreateCompatibleDC(scr);
  HBITMAP bm = CreateCompatibleBitmap(scr, W, H);
  ReleaseDC(NULL, scr);
  HGDIOBJ old = SelectObject(mem, bm);
  RECT all = {0, 0, W, H};
  FillRect(mem, &all, g_paper);
  int y[2] = {1, 1};
  for (int k = 0; k < n && k < 64; k++) {
    int c = colOf[k], x = 1 + (c ? w[0] + bar : 0);
    RECT r = {x, y[c], x + w[c], y[c] + ih[k]};
    if (kMore[k].cmd < 0) {
      HBRUSH l = CreateSolidBrush(COL_LINE);
      RECT m = {r.left + 4, (r.top + r.bottom) / 2, r.right - 4, (r.top + r.bottom) / 2 + 1};
      FillRect(mem, &m, l);
      DeleteObject(l);
    } else {
      DRAWITEMSTRUCT di;
      memset(&di, 0, sizeof(di));
      di.CtlType = ODT_MENU;
      di.hDC = mem;
      di.rcItem = r;
      di.itemData = (ULONG_PTR)&kMore[k];
      di.itemState = k == 2 ? ODS_SELECTED : 0; /* второй пункт — как под мышью */
      tools_menu_draw(&di);
    }
    y[c] += ih[k];
  }
  HBRUSH frame = CreateSolidBrush(chertezh_on() ? COL_INK : COL_LINE);
  FrameRect(mem, &all, frame);
  if (bar) {
    RECT b = {1 + w[0], 1, 2 + w[0], H - 1};
    FillRect(mem, &b, frame);
  }
  DeleteObject(frame);
  BITMAPINFO bi;
  memset(&bi, 0, sizeof(bi));
  bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
  bi.bmiHeader.biWidth = W;
  bi.bmiHeader.biHeight = -H;
  bi.bmiHeader.biPlanes = 1;
  bi.bmiHeader.biBitCount = 32;
  BYTE *px = (BYTE *)malloc((size_t)W * H * 4);
  SelectObject(mem, old);
  if (px && GetDIBits(mem, bm, 0, (UINT)H, px, &bi, DIB_RGB_COLORS)) dst_png(name, px, W, H);
  free(px);
  DeleteObject(bm);
  DeleteDC(mem);
}

/* значок программы так, как его берёт Проводник: PrivateExtractIconsW из exe, каждого
   размера отдельно; на светлом и тёмном фоне, на панели задач, ярлыком и «крупными значками» */
static void dst_fill(BYTE *px, int W, int x0, int y0, int w, int h, COLORREF c) {
  for (int y = y0; y < y0 + h; y++)
    for (int x = x0; x < x0 + w; x++) {
      BYTE *p = px + ((size_t)y * W + x) * 4;
      p[0] = GetBValue(c), p[1] = GetGValue(c), p[2] = GetRValue(c), p[3] = 255;
    }
}

static int dst_icon_at(HDC mem, const wchar_t *exe, int sz, int x, int y) {
  HICON ic = NULL;
  UINT got = PrivateExtractIconsW(exe, 0, sz, sz, &ic, NULL, 1, 0);
  if (!got || !ic) return 0;
  DrawIconEx(mem, x, y, ic, sz, sz, 0, NULL, DI_NORMAL);
  DestroyIcon(ic);
  return 1;
}

static void dst_icon_sheet(const wchar_t *exe) {
  static const int sizes[8] = {16, 20, 24, 32, 40, 48, 64, 256};
  const int W = 1180, H = 760;
  BITMAPINFO bi;
  memset(&bi, 0, sizeof(bi));
  bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
  bi.bmiHeader.biWidth = W;
  bi.bmiHeader.biHeight = -H;
  bi.bmiHeader.biPlanes = 1;
  bi.bmiHeader.biBitCount = 32;
  void *bits = NULL;
  HDC mem = CreateCompatibleDC(NULL);
  HBITMAP bm = CreateDIBSection(mem, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
  if (!bm) return;
  HGDIOBJ old = SelectObject(mem, bm);
  BYTE *px = (BYTE *)bits;
  dst_fill(px, W, 0, 0, W, H, RGB(255, 255, 255));
  dst_fill(px, W, 0, 0, W, 300, RGB(243, 243, 243));
  dst_fill(px, W, 0, 300, W, 300, RGB(32, 32, 32));
  GdiFlush();
  int ok = 0, x = 20;
  for (int i = 0; i < 8; i++) { /* все размеры из exe: светлый и тёмный ряд */
    int sz = sizes[i];
    ok += dst_icon_at(mem, exe, sz, x, 280 - sz);
    dst_icon_at(mem, exe, sz, x, 580 - sz);
    x += sz + 24;
  }
  /* панель задач: светлая и тёмная полоса 48, значок 24 и черта открытого окна */
  dst_fill(px, W, 20, 620, 260, 48, RGB(243, 243, 243));
  dst_fill(px, W, 300, 620, 260, 48, RGB(32, 32, 32));
  GdiFlush();
  for (int t = 0; t < 2; t++) {
    int bx = 20 + t * 280;
    for (int k = 0; k < 4; k++) {
      int ix = bx + 40 + k * 52;
      if (k == 2) {
        dst_icon_at(mem, exe, 24, ix, 630);
        GdiFlush();
        dst_fill(px, W, ix + 5, 662, 14, 3, t ? RGB(167, 171, 177) : RGB(91, 95, 102));
      } else {
        GdiFlush();
        dst_fill(px, W, ix + 1, 631, 22, 22, t ? RGB(74, 77, 82) : RGB(196, 199, 204));
      }
    }
  }
  /* ярлык на рабочем столе: 48 и подпись */
  GdiFlush();
  dst_fill(px, W, 580, 610, 140, 140, RGB(47, 88, 102));
  dst_icon_at(mem, exe, 48, 626, 630);
  SetBkMode(mem, TRANSPARENT);
  HFONT f = CreateFontW(-12, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
  HGDIOBJ of = SelectObject(mem, f);
  SetTextColor(mem, RGB(0, 0, 0));
  RECT tr = {581, 687, 721, 707};
  DrawTextW(mem, L"CursorPad", -1, &tr, DT_CENTER | DT_SINGLELINE);
  SetTextColor(mem, RGB(255, 255, 255));
  OffsetRect(&tr, -1, -1);
  DrawTextW(mem, L"CursorPad", -1, &tr, DT_CENTER | DT_SINGLELINE);
  /* Проводник, «крупные значки»: 96 (из 256) и подпись «CursorPad.exe» */
  GdiFlush();
  dst_fill(px, W, 740, 610, 160, 140, RGB(255, 255, 255));
  dst_icon_at(mem, exe, 96, 772, 616);
  SetTextColor(mem, RGB(0, 0, 0));
  RECT er = {740, 716, 900, 736};
  DrawTextW(mem, L"CursorPad.exe", -1, &er, DT_CENTER | DT_SINGLELINE);
  /* окну — значок программы (WM_SETICON в ui_chrome_once): у Настроек, они настоящие и в стенде */
  if (!IsWindowVisible(g_setHwnd)) toggle_settings();
  dst_pump(200);
  HICON win = g_setHwnd ? (HICON)SendMessageW(g_setHwnd, WM_GETICON, ICON_SMALL, 0) : NULL;
  if (win) DrawIconEx(mem, 940, 640, win, 16, 16, 0, NULL, DI_NORMAL);
  BOOL own = win && win == app_icon(TRUE);
  RECT lr = {964, 636, 1176, 660};
  DrawTextW(mem, own ? L"← окно Настроек: значок программы" : L"← окно Настроек: НЕ тот значок", -1, &lr, DT_LEFT | DT_SINGLELINE);
  {
    wchar_t ln[120];
    _snwprintf(ln, 120, L"%ls значок окна Настроек — значок программы", own ? L"ok  " : L"FAIL");
    dst_log(ln);
  }
  SelectObject(mem, of);
  DeleteObject(f);
  GdiFlush();
  for (size_t i = 0; i < (size_t)W * H; i++) px[i * 4 + 3] = 255;
  dst_png(L"icon-sheet.png", px, W, H);
  wchar_t line[200];
  _snwprintf(line, 200, L"%ls значок из exe: %d из 8 размеров", ok == 8 ? L"ok  " : L"FAIL", ok);
  dst_log(line);
  SelectObject(mem, old);
  DeleteObject(bm);
  DeleteDC(mem);
}

static void dst_chat_fill(void) {
  if (g_acN) return;
  ac_push(0, L"Посмотри чертёж вала и скажи, как его обрабатывать");
  ac_push(1, L"## Маршрут обработки вала\n\n"
             L"1. **Заготовка** — прокат круглый Ø65 мм, сталь 40Х ГОСТ 4543, длина 412 мм с припуском на подрезку торцов.\n"
             L"2. **Токарная черновая** — подрезать торцы в размер 405 мм, зацентровать, точить ступени с припуском 1,5 мм на сторону.\n"
             L"3. **Термообработка** — улучшение до 269…302 HB, после неё проверить твёрдость на двух шейках.\n"
             L"4. **Токарная чистовая** — точить шейки под подшипники Ø40k6 с припуском 0,3 мм под шлифование, фаски 1×45°.\n"
             L"5. **Фрезерная** — шпоночный паз 12N9 на длине 56 мм, глубина 5 мм, симметричность 0,03 относительно оси.\n"
             L"6. **Шлифовальная** — шейки Ø40k6, Ra 0,8; биение относительно оси центров не более 0,016 мм.\n\n"
             L"Что не прочиталось на листе — допуск на длину ступени Ø52 и покрытие: уточните, и я поправлю маршрут. "
             L"Если вал идёт партией, черновую токарную и фрезерную лучше вынести на станки с ЧПУ.");
  ac_push(0, L"А какие нормы времени по этому маршруту?");
  /* как пишет nm_text_brief (norms.c): строка на операцию, « · » между Тпз и Тшт, строка режимов */
  ac_push(1, L"Нормы времени (ОМН; проверяет технолог):\n"
             L"010 Токарная черновая: Тпз 18 мин · Тшт 12,4 мин\n"
             L"020 Токарная чистовая: Тпз 16 мин · Тшт ≈ 9,8 мин (неполная)\n"
             L"025 Фрезерная: Тпз 14 мин · Тшт 6,1 мин\n"
             L"030 Шлифовальная: Тпз — · Тшт ≥ 3,2 мин без машинного То\n"
             L"Режимы: 010 V 125 · S 0,45 · t 2,5 · i 1; 025 V 20 · Sz 0,08 · t 5 · i 1 — изменить · подробно");
  ac_redraw();
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, LPWSTR cmd, int show) {
  (void)prev;
  (void)cmd;
  (void)show;
  int argc = 0;
  LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);
  if (!argv || argc < 2) return 2;
  g_dstDir = argv[1];
  BOOL all = argc >= 3 && !wcscmp(argv[2], L"all");
  CreateDirectoryW(g_dstDir, NULL);
  _snwprintf(g_dstRoot, MAX_PATH, L"%ls\\appdata", g_dstDir);
  CreateDirectoryW(g_dstRoot, NULL);
  /* свой рабочий стол: окна стенда не мелькают у человека на экране */
  HDESK desk = CreateDesktopW(L"CursorPadDesignShots", NULL, NULL, 0, GENERIC_ALL, NULL);
  if (!desk || !SetThreadDesktop(desk)) return 3;
  OleInitialize(NULL);
  g_inst = inst;
  enable_dpi();
  INITCOMMONCONTROLSEX icc = {sizeof(icc), ICC_STANDARD_CLASSES | ICC_BAR_CLASSES | ICC_LISTVIEW_CLASSES | ICC_PROGRESS_CLASS};
  InitCommonControlsEx(&icc);
  /* настройки стенда: курсор Windows (системные курсоры не трогать), помощника не звать при старте */
  {
    wchar_t folder[MAX_PATH], path[MAX_PATH];
    _snwprintf(folder, MAX_PATH, L"%ls\\CursorPad", g_dstRoot);
    CreateDirectoryW(folder, NULL);
    _snwprintf(path, MAX_PATH, L"%ls\\cursor.txt", folder);
    const char *pref = "system 180 250 ai 0 0\n";
    HANDLE h = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE) { DWORD wr; WriteFile(h, pref, (DWORD)strlen(pref), &wr, NULL); CloseHandle(h); }
    _snwprintf(path, MAX_PATH, L"%ls\\ai_avatar.ini", folder);
    WritePrivateProfileStringW(L"Avatar", L"Visible", L"0", path);
    _snwprintf(path, MAX_PATH, L"%ls\\notes.txt", folder);
    const char *notes = "Вал 40Х — уточнить допуск на длину ступени Ø52\r\n"
                        "Заявка на резку: лист 10 мм, 3 шт., до пятницы\r\n"
                        "Позвонить в ОГТ насчёт нормы на шлифовку\r\n";
    h = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE) { DWORD wr; WriteFile(h, notes, (DWORD)strlen(notes), &wr, NULL); CloseHandle(h); }
  }

  WNDCLASSEXW wc;
  memset(&wc, 0, sizeof(wc));
  wc.cbSize = sizeof(wc);
  wc.style = CS_DBLCLKS | CS_HREDRAW | CS_VREDRAW;
  wc.lpfnWndProc = WndProc;
  wc.hInstance = inst;
  wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
  wc.hbrBackground = CreateSolidBrush(COL_PAPER);
  wc.lpszClassName = L"CursorPadWindow";
  if (!RegisterClassExW(&wc)) return 1;
  SetCursorPos(300, 300);
  HWND hwnd = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED, L"CursorPadWindow", L"CursorPad",
                              WS_POPUP | WS_CLIPCHILDREN, 320, 330, WND_W, WND_H, NULL, NULL, inst, NULL);
  if (!hwnd) return 1;
  apply_dpi(hwnd);
  g_aiUiThread = GetCurrentThreadId();
  SetWindowPos(hwnd, HWND_TOPMOST, 320, 330, g_ww, g_hh, SWP_NOACTIVATE);
  ShowWindow(hwnd, SW_SHOWNOACTIVATE);
  UpdateWindow(hwnd);
  KillTimer(hwnd, TIMER_FOLLOW); /* не ездить за курсором стенда */
  dst_pump(300);
  if (g_follow) toggle_follow(); /* закреплено: кнопки живые, как при работе в окне */
  dst_pump(100);

  if (argc >= 3 && !wcscmp(argv[2], L"desktop")) {
    /* Real commands and real edit controls. The harness redirects AppData to its own directory. */
    if (g_desktopChoice != DESK_PANEL) return 20;
    set_theme(1);
    set_pad_mode(0);
    HWND original = g_edit;
    SetWindowTextW(g_edit, L"CursorPad");
    SendMessageW(g_edit, EM_SETSEL, 9, 9);
    SendMessageW(g_edit, EM_REPLACESEL, TRUE, (LPARAM)L" 3D");
    SendMessageW(g_edit, EM_SETSEL, 1, 5);
    int modes[] = {DESK_PANEL, DESK_COMPACT, DESK_CLASSIC};
    const wchar_t *names[] = {L"panel.png", L"compact.png", L"classic.png"};
    for (int i = 0; i < 3; i++) {
      desk_settings();
      dst_pump(150);
      if (!IsWindowVisible(g_viewBtns[modes[i]])) return 21;
      SendMessageW(g_viewBtns[modes[i]], BM_CLICK, 0, 0);
      if (!i) dst_shot(g_setHwnd, L"view-settings.png");
      ShowWindow(g_setHwnd, SW_HIDE);
      dst_pump(100);
      if (g_desktopMode != modes[i] || g_follow || g_edit != original || !IsWindowVisible(g_edit)) return 22;
      if (g_theme != (i == 2 ? 1 : THEME_DESKTOP)) return 23;
      if (IsWindowVisible(g_btnSet) != (i == 2) || IsWindowVisible(g_deskBtns[DB_SETTINGS]) != (i != 2)) return 24;
      DWORD start = 0, end = 0;
      SendMessageW(g_edit, EM_GETSEL, (WPARAM)&start, (LPARAM)&end);
      if (start != 1 || end != 5 || !SendMessageW(g_edit, EM_CANUNDO, 0, 0)) return 25;
      dst_shot(hwnd, names[i]);
    }
    SendMessageW(g_edit, EM_UNDO, 0, 0);
    wchar_t result[64];
    GetWindowTextW(g_edit, result, 64);
    if (wcscmp(result, L"CursorPad")) return 26;
    g_desktopChoice = DESK_PANEL;
    g_theme = 0;
    load_cursor_pref();
    if (g_desktopChoice != DESK_CLASSIC || g_theme != 1 || g_workspaceTheme != THEME_DESKTOP) return 27;
    LocalFree(argv);
    return 0;
  }

  if (argc >= 3 && !wcscmp(argv[2], L"icon")) { /* значок из exe (по умолчанию build/dev/CursorPad.exe) */
    dst_icon_sheet(argc >= 4 ? argv[3] : L"build\\dev\\CursorPad.exe");
    char rep[8000];
    int kk = WideCharToMultiByte(CP_UTF8, 0, g_dstReport, -1, rep, sizeof(rep), NULL, NULL);
    dst_write(L"report.txt", rep, kk > 0 ? (DWORD)kk - 1 : 0);
    LocalFree(argv);
    return 0;
  }
  if (argc >= 3 && !wcscmp(argv[2], L"mods")) { /* окна модулей в светлой и четырёх темах «Кастомизации» */
    static const int th[6] = {0, 3, 5, 6, 7, 8};
    static const wchar_t *const thn[6] = {L"obychnaya", L"chertezh", L"steklo", L"grafit", L"sinka", L"tseh"};
    for (int i = 0; i < 6; i++) {
      set_theme(th[i]);
      dst_pump(150);
      dst_modules(thn[i]);
    }
    char rep[48000];
    int kk = WideCharToMultiByte(CP_UTF8, 0, g_dstReport, -1, rep, sizeof(rep), NULL, NULL);
    dst_write(L"report.txt", rep, kk > 0 ? (DWORD)kk - 1 : 0);
    LocalFree(argv);
    return 0;
  }
  if (argc >= 3 && !wcscmp(argv[2], L"kit")) { /* только «Современный» набор и его карточка */
    dst_kit_all();
    char rep[48000];
    int kk = WideCharToMultiByte(CP_UTF8, 0, g_dstReport, -1, rep, sizeof(rep), NULL, NULL);
    dst_write(L"report.txt", rep, kk > 0 ? (DWORD)kk - 1 : 0);
    LocalFree(argv);
    return 0;
  }
  static const wchar_t *const kThemeFile[THEME_COUNT] = {L"obychnaya", L"bumaga", L"myagkaya", L"chertezh", L"rytsarskaya",
                                                         L"steklo", L"grafit", L"sinka", L"tseh", L"iris"};
  for (int t = 0; t < THEME_COUNT; t++) {
    if (t && !all) break;
    set_theme(t);
    dst_pump(200);
    wchar_t name[200];
    const wchar_t *tn = kThemeFile[t];
    /* блокнот: режим заметок и режим поиска; «следует за курсором» — с прозрачностью 180 */
    set_pad_mode(0);
    dst_pump(100);
    _snwprintf(name, 200, L"%ls-pad-notes.png", tn);
    dst_shot(hwnd, name);
    _snwprintf(name, 200, L"%ls-pad-notes-follow", tn);
    dst_shot_alpha(hwnd, name, g_alphaFollow);
    set_pad_mode(1);
    dst_pump(100);
    _snwprintf(name, 200, L"%ls-pad-search.png", tn);
    dst_shot(hwnd, name);
    set_pad_mode(0);
    /* Настройки: все вкладки; на «Курсоре» выбрана «Тяночка» (системные курсоры стенд не трогает) */
    if (!t) set_skin(SKIN_K8);
    for (int s = 0; s < SEC_COUNT; s++) {
      if (!t || t >= 5 || s == 0 || s == 2) { /* четыре темы с «Кастомизации» — все вкладки */
        _snwprintf(name, 200, L"%ls-settings-%d-%ls.png", tn, s, kSecNames[s]);
        dst_settings(s, name);
      }
    }
    if (IsWindowVisible(g_setHwnd)) toggle_settings();
    /* окна из окна курсора и клавиш: ответ поиска, карточка PLM, распознанный текст, горячие клавиши */
    if (!t || t >= 5) {
      wchar_t wn[200];
      show_answer_text(L"Вал 40Х — сталь конструкционная легированная, ГОСТ 4543-2016.\r\n"
                       L"Улучшение: закалка 860 °C, отпуск 500 °C, 269…302 HB.\r\n"
                       L"Заменители: 45Х, 38ХА, 40ХН, 40ХС.");
      dst_pump(200);
      dst_shot(g_answer, (_snwprintf(wn, 200, L"%ls-answer.png", tn), wn));
      if (g_answer) ShowWindow(g_answer, SW_HIDE);
      show_card_text(L"АБВГ.715221.004  Вал\r\n"
                     L"Материал      Круг 65 ГОСТ 2590-2006 / 40Х ГОСТ 4543-2016\r\n"
                     L"Масса         3,42 кг\r\n"
                     L"Применяемость АБВГ.301234.001 СБ (2 шт.)\r\n"
                     L"Изменение     Изв. 1247 от 12.09.2026");
      dst_pump(200);
      dst_shot(g_card, (_snwprintf(wn, 200, L"%ls-card.png", tn), wn));
      if (g_card) ShowWindow(g_card, SW_HIDE);
      show_ocr_text(L"Неуказанные предельные отклонения размеров: H14, h14, ±IT14/2.\r\n"
                    L"Покрытие Хим.Окс.прм. Твёрдость 269…302 HB.\r\n"
                    L"* Размер для справок.");
      dst_pump(200);
      dst_shot(g_ocrWnd, (_snwprintf(wn, 200, L"%ls-ocr.png", tn), wn));
      if (g_ocrWnd) ShowWindow(g_ocrWnd, SW_HIDE);
      hk_show();
      dst_pump(200);
      dst_shot(g_hkWnd, (_snwprintf(wn, 200, L"%ls-hotkeys.png", tn), wn));
      if (g_hkWnd) ShowWindow(g_hkWnd, SW_HIDE);
    }
    /* чат с мини-ИИ: полный и мини-чат у помощника */
    aichat_show_full();
    dst_chat_fill();
    ac_status(L"Enter — отправить · Shift+Enter — новая строка");
    dst_pump(300);
    if (g_acLog) SendMessageW(g_acLog, WM_VSCROLL, SB_BOTTOM, 0); /* к последнему ответу — нормы видны */
    dst_pump(100);
    _snwprintf(name, 200, L"%ls-chat.png", tn);
    dst_shot(g_acWnd, name);
    ac_mini_show();
    dst_pump(300);
    _snwprintf(name, 200, L"%ls-minichat.png", tn);
    dst_shot(g_amWnd, name);
    if (!t) { /* ИИ думает: «Стоп» в обоих окнах, точки в ленте */
      g_acId = 1;
      ac_busy(TRUE);
      ac_status(L"Думаю… первый ответ после запуска модели может грузиться до минуты");
      dst_pump(300);
      dst_shot(g_amWnd, L"obychnaya-minichat-busy.png");
      aichat_show_full();
      dst_pump(300);
      dst_shot(g_acWnd, L"obychnaya-chat-busy.png");
      g_acId = 0;
      ac_busy(FALSE);
      ac_status(L"");
    }
    ac_mini_close();
    if (g_acWnd) ShowWindow(g_acWnd, SW_HIDE);
  }
  set_theme(0);
  dst_pump(100);
  dst_more_menu(L"obychnaya-menu-more.png");
  set_theme(THEME_CHERTEZH);
  dst_pump(100);
  dst_more_menu(L"chertezh-menu-more.png");
  set_theme(0);
  dst_pump(100);

  /* помощник: кадры робота и кошки, меню, пузыри — слоистые окна поверх светлого и тёмного */
  ac_avatar_summon();
  dst_pump(900);
  for (int skin = 0; skin < 2; skin++) {
    ac_avatar_set_skin(skin ? AC_SKIN_CAT : AC_SKIN_ROBOT);
    g_acHopAt = 0;
    dst_pump(500);
    ac_avatar_present();
    if (g_acAvatarFramePixels)
      dst_png_both(skin ? L"avatar-cat" : L"avatar-robot", g_acAvatarFramePixels, g_acAvatarSize, g_acAvatarSize);
  }
  ac_avatar_set_skin(AC_SKIN_ROBOT);
  dst_pump(300);
  ac_avatar_menu(g_acAvatar);
  dst_pump(300);
  if (g_acMenuPix) dst_png_both(L"avatar-menu", g_acMenuPix, g_acMenuBmpW, g_acMenuBmpH);
  ac_menu_close();
  dst_pump(100);
  g_acAvatarBusy = TRUE;
  ac_avatar_bubble(L"Читаю «Ведомость материалов.xlsx»", TRUE, 0);
  dst_pump(300);
  ac_bubble_update();
  if (g_acBubblePixels) dst_png_both(L"avatar-bubble-thought", g_acBubblePixels, g_acBubbleW, g_acBubbleH);
  g_acAvatarBusy = FALSE;
  ac_avatar_bubble(L"Маршрут готов: 6 операций, нормы по ОМН посчитаны. Открыть чат?", FALSE, 60000);
  dst_pump(300);
  ac_bubble_update();
  if (g_acBubblePixels) dst_png_both(L"avatar-bubble-say", g_acBubblePixels, g_acBubbleW, g_acBubbleH);

  { /* эффект «Лепестки» (kind 16): четыре момента */
    static const int frames[4] = {3, 10, 22, 38};
    dst_fx_strip(16, L"fx-petals", frames, 4);
  }

  char out[48000];
  int k = WideCharToMultiByte(CP_UTF8, 0, g_dstReport, -1, out, sizeof(out), NULL, NULL);
  dst_write(L"report.txt", out, k > 0 ? (DWORD)k - 1 : 0);
  LocalFree(argv);
  return 0;
}
