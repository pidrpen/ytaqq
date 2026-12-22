/* Three layouts of one CursorPad window. Editors, clipboard, undo, timers,
   dialogs and hotkeys stay attached to their original HWNDs. */
static const wchar_t *const kDeskLabels[DB_COUNT] = {
  L"Рабочий стол",L"Файлы и PDF",L"Чтение с экрана",L"Выгрузка PLM",L"Маршруты",
  L"Сверка с Союзом",L"Память ИИ",L"Все инструменты",L"Настройки",
  L"Чертежи",L"3D-модель",L"ЭСИ и ТП",L"Расчёты",L"Открыть чат",L"Призвать помощника",
  L"История",L"Найти",L"У курсора",L"–",L"×",L"Следовать",L"Где искать…"
};
static const wchar_t kDeskIcons[] = {
  0xE80F,0xE8B7,0xE7A8,0xE896,0xE8FD,0xE8AB,0xE8F1,0xE712,0xE713,
  0xE8B9,0xF158,0xE898,0xE8EF
};
static const COLORREF deskNav=RGB(26,31,50),deskViolet=RGB(99,84,229),deskWhite=RGB(255,255,255);
static COLORREF deskBg,deskPaper,deskInk,deskMuted,deskLilac,deskBorder,deskLink;
static void desk_colors(void) {
  deskBg=COL_PAPER_DARK;
  deskPaper=COL_PAPER;
  deskInk=COL_INK;
  deskMuted=COL_MUTED;
  deskLilac=blend_rgb(deskPaper,deskViolet,ui_theme_dark()?64:32);
  deskBorder=blend_rgb(deskPaper,deskInk,36);
  deskLink=ui_theme_dark()?RGB(204,199,255):RGB(72,59,178);
}
static int g_deskDpi=96;
static DeskLayout g_desk;
static int desk_px(int n) { return MulDiv(n,g_deskDpi,96); }
static RECT desk_rect(int x,int y,int w,int h) {
  return (RECT){desk_px(x),desk_px(y),desk_px(x+w),desk_px(y+h)};
}

static void desk_layout(void) {
  RECT r;
  GetClientRect(g_hwnd,&r);
  if (!r.right || !r.bottom) return;
  int w=MulDiv(r.right,96,g_deskDpi), h=MulDiv(r.bottom,96,g_deskDpi);
  g_desk=desk_geometry(g_desktopMode==DESK_PANEL,w,h);
  HWND editors[]={g_edit,g_searchEdit,g_clipEdit};
  for (int i=0;i<DE_COUNT;i++) {
    HWND c=i<DB_COUNT?g_deskBtns[i]:editors[i-DB_COUNT];
    if (!c) continue;
    DeskBox b=g_desk.box[i];
    if (!b.w) { ShowWindow(c,SW_HIDE); continue; }
    RECT a=desk_rect(b.x,b.y,b.w,b.h);
    SetWindowPos(c,NULL,a.left,a.top,a.right-a.left,a.bottom-a.top,
                 SWP_NOZORDER|SWP_NOACTIVATE|SWP_SHOWWINDOW);
  }
  note_margins();
}

static void desk_switch(int mode, BOOL save) {
  mode=desk_valid_view(mode);
  if (mode!=DESK_CLASSIC && !g_deskBtns[0]) {
    for (int i=0;i<DB_COUNT;i++) {
      g_deskBtns[i]=mk_btn(g_hwnd,kDeskLabels[i],ID_DESK_BASE+i);
      if (!g_deskBtns[i]) {
        for (int j=0;j<i;j++) { DestroyWindow(g_deskBtns[j]); g_deskBtns[j]=NULL; }
        mode=DESK_CLASSIC;
        break;
      }
    }
  }
  int theme=mode==DESK_CLASSIC?g_classicTheme:g_workspaceTheme;
  g_desktopChoice=g_desktopMode=mode;
  for (int i=0;i<DESK_COUNT;i++) set_mark(g_viewBtns[i],mode==i,kViews[i]);
  BOOL panel=mode==DESK_PANEL;
  g_follow=FALSE;
  g_overBot=FALSE;
  HWND legacy[]={g_pin,g_min,g_close,g_btnAsk,g_btnNotes,g_btnMore,g_btnSet,g_clipHistBtn,
                 g_clipEdit,g_searchGo,g_btnAi,g_btnPlm,g_btnFiles};
  for (unsigned i=0;i<sizeof(legacy)/sizeof(*legacy);i++)
    ShowWindow(legacy[i],mode==DESK_CLASSIC?SW_SHOWNA:SW_HIDE);
  if (mode==DESK_CLASSIC) {
    for (int i=0;i<DB_COUNT;i++) if (g_deskBtns[i]) ShowWindow(g_deskBtns[i],SW_HIDE);
  } else {
    SetWindowTextW(g_deskBtns[DB_VIEW],panel?L"У курсора":L"Панель");
    SetPropW(g_hwnd,L"CpUiHead",(HANDLE)(INT_PTR)ui_px(g_hwnd,52));
  }
  LONG_PTR style=GetWindowLongPtrW(g_hwnd,GWL_STYLE);
  LONG_PTR ex=GetWindowLongPtrW(g_hwnd,GWL_EXSTYLE);
  SetWindowLongPtrW(g_hwnd,GWL_STYLE,panel?style|WS_THICKFRAME:style&~WS_THICKFRAME);
  SetWindowLongPtrW(g_hwnd,GWL_EXSTYLE,(ex&~(WS_EX_APPWINDOW|WS_EX_TOOLWINDOW))|
                    (panel?WS_EX_APPWINDOW:WS_EX_TOOLWINDOW));
  POINT p;
  RECT wa;
  GetCursorPos(&p);
  get_work_area(p,&wa);
  int width=wa.right-wa.left, height=wa.bottom-wa.top;
  apply_dpi(g_hwnd);
  if (mode!=DESK_CLASSIC) {
    g_deskDpi=ui_dpi(g_hwnd);
    int fitW=(width-12)*96/(panel?880:456), fitH=(height-12)*96/(panel?600:322);
    if (g_deskDpi>fitW) g_deskDpi=fitW;
    if (g_deskDpi>fitH) g_deskDpi=fitH;
    if (g_deskDpi<1) g_deskDpi=1;
    g_ww=desk_px(panel?1080:456);
    g_hh=desk_px(panel?694:322);
    if (g_ww>width-12) g_ww=width-12;
    if (g_hh>height-12) g_hh=height-12;
    if (panel && g_acAvatarSkin==AC_SKIN_ROBOT) ac_avatar_load();
  }
  int x=panel?wa.left+(width-g_ww)/2:p.x+22;
  int y=panel?wa.top+(height-g_hh)/2:p.y+28;
  clamp_to_work(&x,&y,p);
  g_x=x; g_y=y;
  SetWindowPos(g_hwnd,pad_zorder(),x,y,g_ww,g_hh,SWP_FRAMECHANGED|SWP_NOACTIVATE);
  if (g_theme!=theme) {
    g_theme=theme;
    apply_theme();
    kit_theme_changed();
  } else layout_children();
  if (save) save_cursor_pref();
  apply_follow_state();
  if (mode==DESK_CLASSIC && g_padMode) SetFocus(g_searchEdit);
  RedrawWindow(g_hwnd,NULL,NULL,RDW_INVALIDATE|RDW_ALLCHILDREN);
}

static void desk_settings(void) {
  if (g_hidden) restore_from_tray();
  if (g_follow) toggle_follow();
  select_tab(2);
  if (!IsWindowVisible(g_setHwnd)) toggle_settings();
  SetForegroundWindow(g_setHwnd);
}

static void desk_popup(int i) {
  HMENU menu=CreatePopupMenu();
  if (!menu) return;
  if (i==DB_CALC) {
    AppendMenuW(menu,MF_STRING,1,kTools[0].title);
    AppendMenuW(menu,MF_STRING,4,kTools[3].title);
  } else {
    AppendMenuW(menu,MF_STRING,ID_ENG_AI,L"Спросить ИИ");
    AppendMenuW(menu,MF_STRING,ID_ENG_PLM,L"Искать в PLM");
    AppendMenuW(menu,MF_STRING,ID_ENG_FILES,L"Искать в файлах");
  }
  RECT r;
  GetWindowRect(g_deskBtns[i],&r);
  int cmd=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTALIGN,r.right,r.bottom,0,g_hwnd,NULL);
  DestroyMenu(menu);
  if (!cmd) return;
  if (i==DB_CALC) tools_run(cmd); else ask_command(cmd);
}

static void desk_run(int i) {
  switch (i) {
    case DB_HOME: SetFocus(g_edit); break;
    case DB_FILES: tools_run(MORE_CONVERT); break;
    case DB_OCR: tools_run(MORE_OCR); break;
    case DB_EXPORT: tools_run(MORE_EXPORT); break;
    case DB_ROUTE: tools_run(MORE_ROUTE); break;
    case DB_MATCH: tools_run(MORE_MATCH); break;
    case DB_MEMORY: tools_run(MORE_MEMORY); break;
    case DB_MORE: tools_menu(g_hwnd,g_deskBtns[i]); break;
    case DB_SETTINGS: desk_settings(); break;
    case DB_DRAW: tools_run(MORE_DRAWREC); break;
    case DB_3D: cp_plate_open(0,0); break;
    case DB_PACKAGE: tools_run(MORE_PACKAGE); break;
    case DB_CALC: case DB_SOURCE: desk_popup(i); break;
    case DB_CHAT: tools_run(MORE_AICHAT); break;
    case DB_AVATAR: tools_run(MORE_AVATAR); InvalidateRect(g_deskBtns[i],NULL,FALSE); break;
    case DB_HISTORY: clip_hist_menu(); break;
    case DB_GO: search_clipboard_or_edit(); break;
    case DB_VIEW: desk_switch(g_desktopMode==DESK_PANEL?DESK_COMPACT:DESK_PANEL,TRUE); break;
    case DB_HIDE: hide_to_tray(); break;
    case DB_CLOSE: PostMessageW(g_hwnd,WM_CLOSE,0,0); break;
    case DB_PIN: toggle_follow(); break;
  }
}

static void desk_fill(HDC dc, RECT r, COLORREF color) {
  SetDCBrushColor(dc,color);
  FillRect(dc,&r,(HBRUSH)GetStockObject(DC_BRUSH));
}

static void desk_text(HDC dc, RECT r, const wchar_t *s, int px, int weight, COLORREF color, UINT align) {
  HFONT f=CreateFontW(-desk_px(px),0,0,0,weight,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
  HGDIOBJ old=SelectObject(dc,f);
  SetTextColor(dc,color);
  SetBkMode(dc,TRANSPARENT);
  DrawTextW(dc,s,-1,&r,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX|align);
  SelectObject(dc,old);
  DeleteObject(f);
}

static BOOL desk_draw_button(const DRAWITEMSTRUCT *dis) {
  int i=(int)dis->CtlID-ID_DESK_BASE;
  if (i<0 || i>=DB_COUNT) return FALSE;
  HDC dc=dis->hDC;
  RECT r=dis->rcItem, t=r;
  BOOL panel=g_desktopMode==DESK_PANEL;
  BOOL bar=!panel && (i==DB_VIEW || i==DB_3D || i==DB_MORE || i==DB_CHAT || i==DB_SETTINGS);
  BOOL nav=panel && i<=DB_SETTINGS, card=panel && i>=DB_DRAW && i<=DB_CALC;
  int hot=dis->itemState&ODS_SELECTED?255:ui_hover_level(dis->hwndItem);
  COLORREF base=nav||bar?deskNav:panel?deskBg:deskPaper;
  if (panel && (i==DB_CHAT || i==DB_AVATAR)) base=deskLilac;
  if (i==DB_HISTORY) base=deskPaper;
  COLORREF fill=base, ink=deskInk;
  const wchar_t *label=kDeskLabels[i];
  if (nav || bar) {
    ink=RGB(229,233,248);
    if (i==DB_HOME || (bar && i==DB_VIEW)) { fill=deskViolet; ink=deskWhite; }
    if (bar) {
      if (i==DB_VIEW) label=L"Панель";
      if (i==DB_3D) label=L"3D";
      if (i==DB_MORE) label=L"Ещё";
      if (i==DB_CHAT) label=L"Чат ИИ";
    }
  } else if (card) {
    static const COLORREF colors[]={RGB(37,94,189),RGB(97,68,198),RGB(13,116,95),RGB(162,82,12)};
    ink=colors[i-DB_DRAW];
    if (ui_theme_dark()) ink=blend_rgb(ink,deskWhite,145);
    fill=blend_rgb(deskPaper,ink,ui_theme_dark()?53:27);
  } else if (i==DB_CHAT || i==DB_GO) {
    fill=deskViolet; ink=deskWhite;
  } else if (i==DB_CLOSE || i==DB_HIDE) {
    ink=deskMuted;
  } else {
    fill=i==DB_SOURCE?deskPaper:deskLilac;
    ink=deskLink;
    if (i==DB_AVATAR) label=g_acAvatarMenuText;
    if (i==DB_PIN && g_follow) label=g_hkName[HK_TOGGLE][0]?g_hkName[HK_TOGGLE]:L"В трее";
  }
  desk_fill(dc,r,base);
  COLORREF over=i==DB_CLOSE?RGB(235,65,84):nav||bar?deskWhite:deskViolet;
  fill=blend_rgb(fill,over,hot/(card?7:9));
  if (hot && (i==DB_CHAT || i==DB_GO) && !bar) fill=blend_rgb(fill,deskInk,hot/5);
  ui_round_fill(dc,r,desk_px(card?15:9),fill,i==DB_SOURCE?deskBorder:fill);
  if (card || nav) {
    HFONT icons=ui_icon_font(desk_px(card?24:17));
    if (icons) {
      RECT ic=desk_rect(13,card?13:0,26,card?30:38);
      HGDIOBJ old=SelectObject(dc,icons);
      SetBkMode(dc,TRANSPARENT);
      SetTextColor(dc,ink);
      DrawTextW(dc,kDeskIcons+i,1,&ic,DT_SINGLELINE|DT_CENTER|DT_VCENTER);
      SelectObject(dc,old);
    }
    t.left=desk_px(card || !icons?14:46);
    t.right-=desk_px(6);
    if (card) {
      t.top=desk_px(45);
      RECT mark=r;
      mark.right-=desk_px(14); mark.bottom=desk_px(49);
      desk_text(dc,mark,i==DB_3D?L"ТЕСТ":L"↗",i==DB_3D?11:17,600,ink,DT_RIGHT);
    }
    desk_text(dc,t,label,card?17:14,600,card?deskInk:ink,DT_LEFT);
  } else {
    int size=(i==DB_HIDE || i==DB_CLOSE)?20:bar?13:14;
    desk_text(dc,t,label,size,600,ink,DT_CENTER);
  }
  if (dis->itemState&ODS_FOCUS) { InflateRect(&r,-3,-3); DrawFocusRect(dc,&r); }
  return TRUE;
}

static void desk_panel_paint(HDC dc) {
  int w=g_desk.w,h=g_desk.h,side=g_desk.side;
  int left=side+24,split=g_desk.split,right=w-24;
  desk_fill(dc,desk_rect(0,0,side,h+1),deskNav);
  ui_round_fill(dc,desk_rect(21,20,32,32),desk_px(9),deskViolet,deskViolet);
  desk_text(dc,desk_rect(21,20,32,32),L"↖",22,600,deskWhite,DT_CENTER);
  desk_text(dc,desk_rect(63,14,side-68,44),L"CursorPad",20,700,deskWhite,DT_LEFT);
  const wchar_t *groups[]={L"РАБОЧАЯ ОБЛАСТЬ",L"ИНЖЕНЕРИЯ",L"ЛИЧНОЕ"};
  int pos[]={DB_HOME,DB_EXPORT,DB_MEMORY};
  for (int j=0;j<3;j++)
    desk_text(dc,desk_rect(24,g_desk.box[pos[j]].y-26,side-28,22),groups[j],11,600,RGB(151,161,190),DT_LEFT);
  int end=g_desk.box[DB_GO].x;
  ui_round_fill(dc,desk_rect(left,13,end-left-8,40),desk_px(11),COL_PAPER_DARK,deskBorder);
  desk_text(dc,desk_rect(left,69,250,42),L"Рабочий стол",28,700,deskInk,DT_LEFT);
  desk_text(dc,desk_rect(left+254,74,right-left-254,34),g_statusOn?g_status:L"Ctrl + K   Поиск",13,500,deskMuted,DT_RIGHT);
  int nw=split-left-16;
  ui_round_fill(dc,desk_rect(left,242,nw,h-266),desk_px(16),deskPaper,deskBorder);
  desk_text(dc,desk_rect(left+16,254,182,32),L"Быстрая заметка",18,600,deskInk,DT_LEFT);
  desk_text(dc,desk_rect(left+197,254,nw-213,32),g_dirty?L"Изменено":L"Автосохранение",12,400,deskMuted,DT_RIGHT);
  ui_round_fill(dc,desk_rect(left+10,290,nw-20,h-390),desk_px(8),COL_PAPER,COL_PAPER);
  ui_round_fill(dc,desk_rect(left+10,h-83,nw-119,34),desk_px(8),COL_PAPER_DARK,COL_PAPER_DARK);
  int rw=right-split;
  ui_round_fill(dc,desk_rect(split,242,rw,230),desk_px(16),deskLilac,deskLilac);
  desk_text(dc,desk_rect(split+14,254,rw-28,32),L"Помощник",18,600,deskInk,DT_LEFT);
  if (g_acAvatarAtlas) {
    HDC src=CreateCompatibleDC(dc);
    HGDIOBJ old=SelectObject(src,g_acAvatarAtlas);
    AlphaBlend(dc,desk_px(split+(rw-104)/2),desk_px(274),desk_px(104),desk_px(104),
               src,0,0,AC_AVATAR_FRAME,AC_AVATAR_FRAME,(BLENDFUNCTION){AC_SRC_OVER,0,255,AC_SRC_ALPHA});
    SelectObject(src,old);
    DeleteDC(src);
  } else {
    desk_text(dc,desk_rect(split,290,rw,70),L"ИИ",38,700,deskViolet,DT_CENTER);
  }
  if (h>=625)
    desk_text(dc,desk_rect(split,480,rw,h-556),L"Поиск по ИИ, PLM и файлам",13,400,deskMuted,DT_CENTER);
}

static LRESULT desk_paint(HWND hwnd) {
  PAINTSTRUCT ps;
  HDC target=BeginPaint(hwnd,&ps);
  RECT rc;
  GetClientRect(hwnd,&rc);
  HDC mem=CreateCompatibleDC(target);
  HBITMAP bmp=CreateCompatibleBitmap(target,rc.right,rc.bottom);
  HGDIOBJ old=mem && bmp?SelectObject(mem,bmp):NULL;
  HDC dc=old?mem:target;
  if (g_desktopMode==DESK_PANEL) {
    desk_fill(dc,rc,deskBg);
    desk_panel_paint(dc);
  } else {
    int w=g_desk.w,h=g_desk.h;
    desk_fill(dc,rc,deskPaper);
    desk_text(dc,desk_rect(16,10,w-212,32),g_statusOn?g_status:g_follow?L"За курсором · закрепить":L"Быстрая заметка",
              g_statusOn?13:17,600,deskInk,DT_LEFT);
    ui_round_fill(dc,desk_rect(10,50,w-20,h-146),desk_px(9),COL_PAPER,COL_PAPER);
    ui_round_fill(dc,desk_rect(14,h-88,w-106,32),desk_px(8),COL_PAPER_DARK,deskBorder);
    desk_fill(dc,desk_rect(0,h-46,w+1,47),deskNav);
  }
  if (old) {
    BitBlt(target,ps.rcPaint.left,ps.rcPaint.top,ps.rcPaint.right-ps.rcPaint.left,
           ps.rcPaint.bottom-ps.rcPaint.top,dc,ps.rcPaint.left,ps.rcPaint.top,SRCCOPY);
    SelectObject(mem,old);
  }
  if (bmp) DeleteObject(bmp);
  if (mem) DeleteDC(mem);
  EndPaint(hwnd,&ps);
  return 0;
}
