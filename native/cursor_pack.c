/* Only extract the known slots. Never derive output paths from archive entries.
   Keep the existing .ani paths and the cursors/ fallback for standalone .cur. */
static void extract_cursor_pack(void) {
  HRSRC res = FindResourceW(g_inst, MAKEINTRESOURCEW(407), RT_RCDATA);
  HGLOBAL data = res ? LoadResource(g_inst, res) : NULL;
  XrZip zip;
  if (!data || !xr_zip_open(&zip, LockResource(data), SizeofResource(g_inst, res))) return;
  if (wcslen(g_dataDir) + 48 >= MAX_PATH) return;
  wchar_t dir[MAX_PATH], path[MAX_PATH];
  swprintf(dir, MAX_PATH, L"%ls\\cursors", g_dataDir);
  CreateDirectoryW(dir, NULL);
  for (int skin = 2; skin <= 8; ++skin) {
    for (int i = 0; i < RIAS_SLOTS; ++i) {
      BOOL ani = skin >= 7 || kRias[i].ocr == OCR_WAIT_ID || kRias[i].ocr == OCR_APPSTARTING_ID;
      char name[48];
      snprintf(name, sizeof(name), "k%d_%ls.%s", skin, kRias[i].name, ani ? "ani" : "cur");
      size_t n;
      unsigned char *buf = xr_zip_get(&zip, name, &n);
      if (!buf) continue;
      swprintf(path, MAX_PATH, L"%ls\\k%d_%ls.%ls", ani ? g_dataDir : dir, skin, kRias[i].name, ani ? L"ani" : L"cur");
      HANDLE file = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
      if (file != INVALID_HANDLE_VALUE) {
        DWORD wrote = 0;
        BOOL ok = WriteFile(file, buf, (DWORD)n, &wrote, NULL);
        CloseHandle(file);
        if (!ok || wrote != n) DeleteFileW(path);
      }
      free(buf);
    }
  }
}
