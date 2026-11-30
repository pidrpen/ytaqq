/* Browser addresses are data, never shell commands. Shared with the portable test. */
#ifndef CP_BROWSER_URL_H
#define CP_BROWSER_URL_H
#include <wchar.h>
#include <wctype.h>

static int br_prefix(const wchar_t *s, const wchar_t *prefix) {
  while (*prefix) {
    if (!*s || towlower(*s++) != towlower(*prefix++)) return 0;
  }
  return 1;
}

static int br_http_url(const wchar_t *s) {
  if (!s) return 0;
  const wchar_t *host = br_prefix(s, L"https://") ? s + 8 : br_prefix(s, L"http://") ? s + 7 : NULL;
  if (!host || !*host || *host == L'/' || *host == L'?' || *host == L'#' || *host == L':') return 0;
  int authority = 1;
  for (const wchar_t *p = host; *p; ++p) {
    if (*p <= 32 || iswspace(*p) || *p == 127 || *p == L'\\') return 0;
    if (*p == L'/' || *p == L'?' || *p == L'#') authority = 0;
    if (authority && *p == L'@') return 0; /* don't put credentials into an address */
  }
  return 1;
}

/* Bare host/path becomes HTTPS. Other schemes, whitespace in the middle and
   accidental Windows paths are not accepted. Ports can use an explicit scheme. */
static int br_normalize_url(const wchar_t *input, wchar_t *out, size_t cap) {
  if (!input || !out || cap < 9) return 0;
  while (iswspace(*input)) ++input;
  size_t n = wcslen(input);
  while (n && iswspace(input[n - 1])) --n;
  if (!n || n >= cap) return 0;
  if (br_prefix(input, L"https://") || br_prefix(input, L"http://")) {
    wmemcpy(out, input, n);
    out[n] = 0;
  } else {
    if (n + 8 >= cap) return 0;
    for (size_t i = 0; i < n && input[i] != L'/' && input[i] != L'?' && input[i] != L'#'; ++i)
      if (input[i] == L':') return 0;
    wmemcpy(out, L"https://", 8);
    wmemcpy(out + 8, input, n);
    out[n + 8] = 0;
  }
  return br_http_url(out);
}
#endif
