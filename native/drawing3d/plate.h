/* One orthographic outline, two circular cutouts. Measurements are ratios,
   not dimensions. Reject ambiguous drawings instead of guessing a scale. */
#ifndef CP_PLATE_H
#define CP_PLATE_H
#include <stdlib.h>
#include <math.h>

typedef struct {
  double x, y, w, h, stroke;
  int circle;
} CpOutline;

typedef struct {
  double width, diameter, pitch;
} CpPlate;

static int cp_measure_plate(unsigned char *gray, int w, int h, CpPlate *out) {
  if (!gray || !out || w < 32 || h < 32 || w > 2048 || h > 2048) return 0;
  int *queue = malloc((size_t)w * h * sizeof(int));
  if (!queue) return 0;
  CpOutline shapes[256];
  int count = 0;
  for (int i = 0; i < w*h; i++) {
    if (gray[i] >= 145) continue;
    int x0=w, y0=h, x1=0, y1=0, n=1;
    queue[0]=i;
    gray[i]=255;
    for (int j=0; j<n; j++) {
      int x=queue[j]%w, y=queue[j]/w;
      if (x<x0) x0=x;
      if (x>x1) x1=x;
      if (y<y0) y0=y;
      if (y>y1) y1=y;
      for (int v=y-1; v<=y+1; v++) for (int u=x-1; u<=x+1; u++) {
        if (v<0 || u<0 || v>=h || u>=w) continue;
        int pos=v*w+u;
        if (gray[pos]<145) {
          queue[n++]=pos;
          gray[pos]=255;
        }
      }
    }
    double a=x1-x0+1, b=y1-y0+1, cx=(x0+x1)*.5, cy=(y0+y1)*.5;
    if (a<12 || b<12 || n<40 || n>a*b*.45) continue;
    int corners=0, rim=0, ring=0;
    for (int j=0; j<n; j++) {
      double dx=fabs(queue[j]%w-cx)/a, dy=fabs(queue[j]/w-cy)/b;
      corners += dx>.42 && dy>.42;
      rim += dx>.43 || dy>.43;
      double d=dx*dx+dy*dy;
      ring += d>.15 && d<.28;
    }
    int circle=corners<.025*n && fabs(a-b)<.07*a && ring>.90*n;
    if (!circle && (corners<.06*n || rim<.94*n || a<w*.12 || n<1.8*(a+b))) continue;
    if (count==256) { free(queue); return 0; }
    shapes[count++]=(CpOutline){cx,cy,a,b,n/(2*(a+b)),circle};
  }
  free(queue);
  int found=0;
  for (int i=0; i<count; i++) {
    CpOutline p=shapes[i], holes[2]={{0}};
    if (p.circle) continue;
    int n=0;
    for (int j=0; j<count; j++) {
      CpOutline v=shapes[j];
      if (v.w<.035*p.w || fabs(v.x-p.x)+.5*v.w>=.5*p.w || fabs(v.y-p.y)+.5*v.h>=.5*p.h) continue;
      if (!v.circle || n>=2) { n=3; break; }
      holes[n++]=v;
    }
    if (n!=2) continue;
    CpOutline a=holes[0], b=holes[1];
    if (fabs(a.w-b.w)>.06*a.w || fabs(a.y-p.y)>.025*p.h || fabs(b.y-p.y)>.025*p.h ||
        fabs(a.x+b.x-2*p.x)>.02*p.w) continue;
    double pitch=fabs(b.x-a.x), dia=(a.w+a.h+b.w+b.h)/4;
    if (pitch<=dia) continue;
    double skew=fabs(a.y-b.y)/pitch, length=p.w-p.stroke-skew*p.h;
    double width=p.h-p.stroke-skew*p.w;
    if (pitch+dia>=length || dia>=width || width>6.5*length || skew>.035) continue;
    *out=(CpPlate){width/length,dia/length,pitch/length};
    found++;
  }
  return found==1;
}
#endif
