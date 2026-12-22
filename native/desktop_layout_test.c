#include <assert.h>
#include <stdio.h>
#include "desktop_layout.h"
static void check(int panel, int w, int h) {
  DeskLayout d=desk_geometry(panel,w,h);
  assert(d.box[DB_SETTINGS].w && d.box[DB_VIEW].w && d.box[DE_QUERY].w && d.box[DE_NOTE].h>=100);
  for (int i=0;i<DE_COUNT;i++) {
    DeskBox a=d.box[i];
    if (!a.w) { assert(!panel || i==DB_PIN); continue; }
    assert(a.x>=0 && a.y>=0 && a.w>0 && a.h>0 && a.x+a.w<=w && a.y+a.h<=h);
    for (int j=0;j<i;j++) {
      DeskBox b=d.box[j];
      if (b.w) assert(a.x+a.w<=b.x || b.x+b.w<=a.x || a.y+a.h<=b.y || b.y+b.h<=a.y);
    }
  }
}
int main(void) {
  for (int i=0;i<DESK_COUNT;i++) assert(desk_valid_view(i)==i);
  assert(desk_valid_view(-1)==DESK_CLASSIC && desk_valid_view(3)==DESK_CLASSIC);
  check(0,456,322);
  for(int w=840;w<=2000;w++) {
    check(1,w,560);
    check(1,w,900);
  }
  puts("CursorPad desktop layout OK");
}
