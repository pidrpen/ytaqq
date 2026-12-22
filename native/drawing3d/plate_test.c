#include "plate.h"
#include <stdio.h>
#include <assert.h>
#include <string.h>
static unsigned char sheet[400*240];
static void draw(int n) {
  for (int y=0;y<240;y++) for (int x=0;x<400;x++) {
    int ink=((x==20 || x==380) && y>=10 && y<=230) || ((y==10 || y==230) && x>=20 && x<=380);
    for (int j=0;j<n;j++) {
      int dx=x-80-120*(j==1?2:j==2?1:0), dy=y-120;
      int r=dx*dx+dy*dy;
      if (r>=360 && r<=400) ink=1;
    }
    sheet[y*400+x]=ink?0:255;
  }
}
int main(int argc, char **argv) {
  CpPlate p;
  for (int n=0;n<4;n++) {
    draw(n);
    assert(cp_measure_plate(sheet,400,240,&p)==(n==2));
    if (n==2) {
      assert(round(p.width*180)==110 && round(p.pitch*180)==120);
      assert(fabs(p.diameter*180-20)<1);
    }
  }
  draw(2);
  for(int x=20;x<=380;x++) sheet[120*400+x]=0;
  assert(!cp_measure_plate(sheet,400,240,&p));
  assert(!cp_measure_plate(sheet,0,240,&p));
  if (argc==3) {
    int w=atoi(argv[1]), h=atoi(argv[2]);
    assert(w>0 && w<=2048 && h>0 && h<=2048);
    unsigned char *a=malloc(w*h);
    assert(a && fread(a,1,w*h,stdin)==(size_t)w*h);
    assert(cp_measure_plate(a,w,h,&p));
    printf("L=180 W=%.3f D=%.3f P=%.3f\n",p.width*180,p.diameter*180,p.pitch*180);
    free(a);
  }
  puts("plate: ok");
  return 0;
}
