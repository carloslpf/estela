#include <stdio.h>
#include <stdlib.h>
#include "estela_cancion.h"
static esc_cancion c;
static int ab(int x){return x<0?-x:x;}
int main(int argc,char**argv){
  int var=atoi(argv[1]); esc_mel3=1; unsigned s=999;
  double st[3]={0},lp[3]={0},rp[3]={0}; int na[3]={0};
  double pu[4]={0},si[4]={0},nn[4]={0},du[4]={0}; int nr[4]={0};
  double resp[7]={0},ini[7]={0}; int fallback=0;
  for(int i=0;i<1000;i++){ s=s*1664525u+1013904223u; esc_generar(s,ESC_PERFIL(i%5,var),0,&c);
    if(!c.melcar) continue; int alt=(c.melcar-1)%3, rit=(c.melcar-1)/3;
    for(int r=0;r<2;r++){ const esc_frase*f=&c.per[r]; int k=0,steps=0,leaps=0,reps=0,ps=0,sc=0,prev=0,totd=0,n=0;
      if(f->puntos<-50) fallback++;
      for(int j=0;j<f->n;j++){ if(f->nt[j].liga) continue; int g=f->nt[j].g; if(k){int a=ab(g-prev); if(a==1)steps++; else if(!a)reps++; else if(a>=2)leaps++;} prev=g; k++;
        int d=f->nt[j].dur; if(d==3||d==6||d==12||d==24) ps=1; if(f->nt[j].ini%4 && d>=4) sc++; totd+=d; n++; }
      st[alt]+=(double)steps/(k-1); lp[alt]+=(double)leaps/(k-1); rp[alt]+=(double)reps/(k-1); na[alt]++;
      pu[rit]+=ps; si[rit]+=sc; nn[rit]+=n; du[rit]+=(double)totd/n; nr[rit]++; }
  }
  const char*A[3]={"PASOS","SALTOS","RECITADO"},*R[4]={"PUNTILLO","LLANO","SINCOPA","LARGO"};
  for(int a=0;a<3;a++) if(na[a]) printf("%-9s frases %4d  pasos %2.0f%%  saltos(3a+) %2.0f%%  repetidas %2.0f%%\n",A[a],na[a],st[a]*100/na[a],lp[a]*100/na[a],rp[a]*100/na[a]);
  for(int r=0;r<4;r++) if(nr[r]) printf("%-9s frases %4d  con puntillo %3.0f%%  sincopas/frase %.2f  notas/frase %.1f  dur media %.1f\n",R[r],nr[r],pu[r]*100/nr[r],si[r]/nr[r],nn[r]/nr[r],du[r]/nr[r]);
  printf("reserva %d\n",fallback);
}
