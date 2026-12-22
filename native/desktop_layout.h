/* Shared logical coordinates for drawing and hit targets. No Win32 dependencies. */
#ifndef CP_DESKTOP_LAYOUT_H
#define CP_DESKTOP_LAYOUT_H
enum { DESK_CLASSIC, DESK_PANEL, DESK_COMPACT, DESK_COUNT };
enum {
  DB_HOME, DB_FILES, DB_OCR, DB_EXPORT, DB_ROUTE, DB_MATCH, DB_MEMORY, DB_MORE, DB_SETTINGS,
  DB_DRAW, DB_3D, DB_PACKAGE, DB_CALC, DB_CHAT, DB_AVATAR, DB_HISTORY,
  DB_GO, DB_VIEW, DB_HIDE, DB_CLOSE, DB_PIN, DB_SOURCE, DB_COUNT,
  DE_NOTE = DB_COUNT, DE_QUERY, DE_CLIP, DE_COUNT
};
typedef struct { int x,y,w,h; } DeskBox;
typedef struct {
  int w,h,side,split;
  DeskBox box[DE_COUNT];
} DeskLayout;

static int desk_valid_view(int view) {
  return view >= 0 && view < DESK_COUNT ? view : DESK_CLASSIC;
}

/* Compact has a fixed size. Scale down the whole surface on small work areas. */
static DeskLayout desk_geometry(int panel, int w, int h) {
  DeskLayout d = {.w=w,.h=h};
  DeskBox *b = d.box;
  b[DB_CLOSE] = (DeskBox){w-44,10,32,32};
  b[DB_HIDE] = (DeskBox){w-78,10,32,32};
  if (!panel) {
    b[DB_PIN] = (DeskBox){w-186,10,102,32};
    b[DE_NOTE] = (DeskBox){14,54,w-28,h-154};
    b[DE_QUERY] = (DeskBox){23,h-84,w-116,24};
    b[DB_GO] = (DeskBox){w-82,h-88,68,32};
    int bar[] = {DB_VIEW,DB_3D,DB_CHAT,DB_MORE,DB_SETTINGS};
    for (int i=0;i<5;i++) {
      int x=6+(w-12)*i/5;
      b[bar[i]] = (DeskBox){x,h-41,6+(w-12)*(i+1)/5-x,36};
    }
    return d;
  }
  int side=d.side=w>=990?206:178;
  int left=side+24, right=w-24, available=right-left;
  int split=d.split=right-available*34/100;
  for (int i=0;i<=DB_MORE;i++) {
    int y=93+i*41+(i>=DB_EXPORT?32:0)+(i>=DB_MEMORY?32:0);
    b[i]=(DeskBox){12,y,side-24,38};
  }
  b[DB_SETTINGS]=(DeskBox){12,h-57,side-24,40};
  b[DB_VIEW]=(DeskBox){w-222,13,130,34};
  b[DE_QUERY]=(DeskBox){left+14,21,available-314,24};
  b[DB_GO]=(DeskBox){right-287,15,74,36};
  for (int i=0;i<4;i++) {
    int x=left+(available+12)*i/4;
    b[DB_DRAW+i]=(DeskBox){x,126,left+(available+12)*(i+1)/4-x-12,96};
  }
  b[DE_NOTE]=(DeskBox){left+14,294,split-left-44,h-398};
  b[DE_CLIP]=(DeskBox){left+14,h-78,split-left-138,24};
  b[DB_HISTORY]=(DeskBox){split-118,h-83,88,34};
  b[DB_CHAT]=(DeskBox){split+16,377,right-split-32,40};
  b[DB_AVATAR]=(DeskBox){split+16,425,right-split-32,34};
  b[DB_SOURCE]=(DeskBox){split,h-68,right-split,44};
  return d;
}
#endif
