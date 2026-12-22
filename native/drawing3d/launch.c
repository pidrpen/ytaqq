/* Included by drawrec_ui.c. WIC runs off the UI thread. Only three integer
   ratios cross the message boundary. Never send paths or sheet pixels to HTML. */
#include "plate.h"
#define WM_DR_PLATE (WM_APP + 184)
typedef struct {
  HWND owner;
  wchar_t file[MAX_PATH];
  UINT frame;
} CpPlateJob;

static DWORD WINAPI cp_plate_worker(void *arg) {
  CpPlateJob *job = arg;
  IWICImagingFactory *f = NULL;
  DrImg src = {0}, small = {0};
  CpPlate p;
  WPARAM wh = 0;
  LPARAM pitch = 0;
  double dpi;
  HRESULT hr = CoInitializeEx(NULL, COINIT_MULTITHREADED);
  if (SUCCEEDED(hr)) {
    CoCreateInstance(&kTmClsidFactory, NULL, CLSCTX_INPROC_SERVER, &kTmIidFactory, (void **)&f);
    if (f && SUCCEEDED(dr_read(f, job->file, job->frame, &src, &dpi)) &&
        dr_img_part(&src, 0, 0, src.w, src.h, 1, 1800, &small)) {
      pitch = -1;
      if (cp_measure_plate(small.px, small.w, small.h, &p)) {
        wh = (WPARAM)MAKELONG((WORD)lround(p.width*10000), (WORD)lround(p.diameter*10000));
        pitch = (LPARAM)lround(p.pitch*10000);
      }
    }
    dr_img_free(&src);
    dr_img_free(&small);
    if (f) IWICImagingFactory_Release(f);
    CoUninitialize();
  }
  PostMessageW(job->owner, WM_DR_PLATE, wh, pitch);
  free(job);
  return 0;
}

static void cp_plate_open(WPARAM wh, LPARAM pitch) {
  wchar_t path[MAX_PATH], tmp[MAX_PATH];
  if (!g_dataDir[0] || wcslen(g_dataDir)+48 >= MAX_PATH) goto fail;
  /* Replace the self-contained page on each launch, even after an EXE-only update. */
  swprintf(path, MAX_PATH, L"%ls\\CursorPad-3D.html", g_dataDir);
  swprintf(tmp, MAX_PATH, L"%ls\\CursorPad-3D-%lu.tmp", g_dataDir, GetCurrentProcessId());
  HRSRC res = FindResourceW(g_inst, MAKEINTRESOURCEW(406), RT_RCDATA);
  if (!res) goto fail;
  HGLOBAL h = LoadResource(g_inst, res);
  DWORD size = SizeofResource(g_inst, res);
  const void *html = h ? LockResource(h) : NULL;
  if (!html || !size) goto fail;
  char header[180];
  int n = snprintf(header, sizeof header,
      "<!doctype html><html lang=ru><head><meta charset=utf-8><meta name=cp3d content=\"%u,%u,%ld\">",
      (unsigned)LOWORD(wh), (unsigned)HIWORD(wh), (long)pitch);
  if (n <= 0 || n >= (int)sizeof header) goto fail;
  HANDLE file = CreateFileW(tmp, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
  if (file == INVALID_HANDLE_VALUE) goto fail;
  DWORD wrote;
  BOOL ok = WriteFile(file, header, (DWORD)n, &wrote, NULL) && wrote == (DWORD)n &&
            WriteFile(file, html, size, &wrote, NULL) && wrote == size;
  CloseHandle(file);
  if (!ok || !MoveFileExW(tmp, path, MOVEFILE_REPLACE_EXISTING)) {
    DeleteFileW(tmp);
    goto fail;
  }
  if ((INT_PTR)ShellExecuteW(g_drWnd, L"open", path, NULL, NULL, SW_SHOWNORMAL) <= 32) goto fail;
  dr_status(pitch ? L"3D: в браузере укажите длину и толщину, проверьте восстановленные размеры" :
                    L"3D: открыт тестовый пример. Чтобы измерить свой лист, выберите его в списке");
  return;
fail:
  dr_status(L"3D: не удалось записать или открыть локальную страницу. Проверьте папку данных и браузер");
}

static void cp_plate_start(void) {
  int ids[2], n = dr_sel_items(ids, 2);
  if (!n) { cp_plate_open(0, 0); return; }
  if (n != 1 || g_drTab != DR_TAB_PAGES) {
    dr_status(L"3D: выделите один чертёж детали на вкладке «Листы»");
    return;
  }
  DrItem *it = &g_dri[ids[0]];
  if (it->busy || it->pg.type == DRT_SPEC || it->pg.type == DRT_TP) {
    dr_status(L"3D: выберите готовый лист детали, дождитесь окончания распознавания");
    return;
  }
  CpPlateJob *job = calloc(1, sizeof(*job));
  if (job) {
    job->owner = g_drWnd;
    job->frame = it->pg.frame;
    lstrcpynW(job->file, it->pg.path, MAX_PATH);
    HANDLE thread = CreateThread(NULL, 0, cp_plate_worker, job, 0, NULL);
    if (thread) {
      CloseHandle(thread);
      EnableWindow(GetDlgItem(g_drWnd, ID_DR_PLATE), FALSE);
      dr_status(L"3D: измеряю контуры выбранного листа…");
      return;
    }
    free(job);
  }
  dr_status(L"3D: не удалось начать измерение");
}
