#include "browser_url.h"
#include <assert.h>
#include <stdio.h>

int main(void) {
  wchar_t url[2048];
  assert(br_normalize_url(L" lasthavens.com/play ", url, 2048));
  assert(!wcscmp(url, L"https://lasthavens.com/play"));
  assert(br_normalize_url(L"https://lasthavens.com/#realm", url, 2048));
  assert(!wcscmp(url, L"https://lasthavens.com/#realm"));
  assert(br_normalize_url(L"HTTP://localhost:8080/test", url, 2048));
  assert(br_normalize_url(L"https://[::1]:8080/test", url, 2048));
  assert(!br_normalize_url(L"file:///C:/x", url, 2048));
  assert(!br_normalize_url(L"javascript:alert(1)", url, 2048));
  assert(!br_normalize_url(L"ms-settings:", url, 2048));
  assert(!br_normalize_url(L"data:text/html,test", url, 2048));
  assert(!br_normalize_url(L"https://", url, 2048));
  assert(!br_normalize_url(L"https:///x", url, 2048));
  assert(!br_normalize_url(L"https://user:password@example.com", url, 2048));
  assert(!br_normalize_url(L"https://example.com/a b", url, 2048));
  assert(!br_normalize_url(L"https://example.com\\x", url, 2048));
  assert(!br_normalize_url(L"C:\\test", url, 2048));
  assert(!br_normalize_url(L"example.com", url, 12));
  assert(!br_http_url(L"about:blank"));
  assert(!br_http_url(L"https://user@example.com"));
  puts("browser_url_test: OK");
  return 0;
}
