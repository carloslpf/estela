#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "estela_cancion.h"
static esc_cancion c;
#define N 400
typedef struct { int n; int iv[16]; int du[16]; int g0, gq, ga, steps, leaps, rep, tipo, amb, nq; } F;
static F fs[2][N];
static int ab(int x){return x<0?-x:x;}
static void sig(const esc_frase *f, F *o){
  int i,k=0; o->tipo=f->tipo; o->nq=f->nq; o->steps=o->leaps=o->rep=0; int mn=99,mx=-99;
  for(i=0;i<f->n;i++){ if(f->nt[i].liga) continue; if(f->nt[i].g<mn)mn=f->nt[i].g; if(f->nt[i].g>mx)mx=f->nt[i].g;
    o->du[k]=f->nt[i].dur; o->iv[k]= k? f->nt[i].g - o->iv[15] : 0; o->iv[15]=f->nt[i].g; k++; }
  // recompute intervals properly
  k=0; int prev=0;
  for(i=0;i<f->n;i++){ if(f->nt[i].liga) continue; int g=f->nt[i].g; o->iv[k]= k? g-prev:0; if(k){int a=ab(g-prev); if(a==1)o->steps++; else if(a==0)o->rep++; else if(a>=3)o->leaps++;} prev=g; k++; }
  o->n=k; o->amb=mx-mn; o->g0=((f->nt[0].g%7)+7)%7; o->gq=((f->nt[f->nq-1].g%7)+7)%7; o->ga=((f->nt[f->n-1].g%7)+7)%7;
}
static float dist(const F*a,const F*b){ // edit distance on (interval, dur)
  int d[17][17],i,j; for(i=0;i<=a->n;i++)d[i][0]=i; for(j=0;j<=b->n;j++)d[0][j]=j;
  for(i=1;i<=a->n;i++)for(j=1;j<=b->n;j++){int eq=a->iv[i-1]==b->iv[j-1]&&a->du[i-1]==b->du[j-1]; int v=d[i-1][j-1]+!eq; if(d[i-1][j]+1<v)v=d[i-1][j]+1; if(d[i][j-1]+1<v)v=d[i][j-1]+1; d[i][j]=v;}
  return (float)d[a->n][b->n]/(a->n>b->n?a->n:b->n);
}
static float distc(const F*a,const F*b){ // contour only (sign of interval) + rhythm
  int d[17][17],i,j; for(i=0;i<=a->n;i++)d[i][0]=i; for(j=0;j<=b->n;j++)d[0][j]=j;
  for(i=1;i<=a->n;i++)for(j=1;j<=b->n;j++){int sa=(a->iv[i-1]>0)-(a->iv[i-1]<0), sb=(b->iv[j-1]>0)-(b->iv[j-1]<0); int eq=sa==sb&&a->du[i-1]==b->du[j-1]; int v=d[i-1][j-1]+!eq; if(d[i-1][j]+1<v)v=d[i-1][j]+1; if(d[i][j-1]+1<v)v=d[i][j-1]+1; d[i][j]=v;}
  return (float)d[a->n][b->n]/(a->n>b->n?a->n:b->n);
}
int main(int argc,char**argv){
  int var = argc>1?atoi(argv[1]):1; esc_mel3 = argc>2?atoi(argv[2]):0; unsigned s=12345; int estx_count[5]={0};
  for(int i=0;i<N;i++){ s=s*1664525u+1013904223u; int e=i%5; esc_generar(s,ESC_PERFIL(e,var),0,&c); estx_count[e]++;
    sig(&c.per[0],&fs[0][i]); sig(&c.per[1],&fs[1][i]); }
  const char*nm[2]={"ESTROFA","ESTRIBILLO"};
  for(int r=0;r<2;r++){
    double nn=0,nnc=0; int cerca=0, cercac=0; int tipo[3]={0}; double st=0,lp=0,rp=0,amb=0; int g0[7]={0},gq[7]={0},ga[7]={0}; int durh[33]={0}; int tot=0;
    for(int i=0;i<N;i++){ F*a=&fs[r][i]; float m=9,mc=9; for(int j=0;j<N;j++){ if(j==i)continue; float d=dist(a,&fs[r][j]); if(d<m)m=d; d=distc(a,&fs[r][j]); if(d<mc)mc=d;} nn+=m; nnc+=mc; if(m<=0.34f)cerca++; if(mc<=0.34f)cercac++;
      tipo[a->tipo%3]++; int ni=a->n-1; st+=(double)a->steps/ni; lp+=(double)a->leaps/ni; rp+=(double)a->rep/ni; amb+=a->amb; g0[a->g0]++; gq[a->gq]++; ga[a->ga]++; for(int k=0;k<a->n;k++){durh[a->du[k]>32?32:a->du[k]]++;tot++;} }
    printf("%s (variedad %d, %d canciones)\n",nm[r],var,N);
    printf("  distancia media a la mas parecida: notas+ritmo %.2f, contorno+ritmo %.2f\n",nn/N,nnc/N);
    printf("  con otra casi igual (<=1/3 distinto): notas+ritmo %d%%, contorno+ritmo %d%%\n",cerca*100/N,cercac*100/N);
    printf("  tipo opuesta/celula/secuencia: %d %d %d\n",tipo[0],tipo[1],tipo[2]);
    printf("  intervalos: pasos %.0f%% saltos(>=3a) %.0f%% repetidas %.0f%%, ambito medio %.1f grados\n",st*100/N,lp*100/N,rp*100/N,amb/N);
    printf("  primera nota (grado): "); for(int k=0;k<7;k++)printf("%d:%d%% ",k+1,g0[k]*100/N); printf("\n");
    printf("  fin pregunta: "); for(int k=0;k<7;k++)printf("%d:%d%% ",k+1,gq[k]*100/N); printf("\n");
    printf("  fin respuesta: "); for(int k=0;k<7;k++)printf("%d:%d%% ",k+1,ga[k]*100/N); printf("\n");
    printf("  duraciones (semicorcheas): "); for(int k=1;k<=32;k++) if(durh[k]) printf("%d:%d%% ",k,durh[k]*100/tot); printf("\n");
  }
}
