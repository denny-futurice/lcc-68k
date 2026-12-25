extern int ext(int,int,int,int,int,int,int,int,int,int,int,int);
extern int *pp(void);
int manyregs(int *a,int *b,int *c,int *d,int *e,int *f){
  int i; int s=0;
  for(i=0;i<10;i++){ s+=*a++ + *b++ * *c++ + *d++ - *e++ + *f++; ext(s,i,0,0,0,0,0,0,0,0,0,0);}
  return s+*pp()+*a+*b+*c+*d+*e+*f;
}
signed char retc(int x){ return x; }
unsigned char retuc(int x){ return x; }
short rets(int x){ return x; }
unsigned short retus(int x){ return x; }
extern signed char getc_(void);
int useret(void){ return getc_() + 1; }
long double ldadd(long double a,long double b){ return a+b; }
long double ldcall(void){ return ldadd(1.5L,2.5L); }
double ldarg(int i,long double a,int j){ return a + i + j; }
struct bf {char c:3; int i:5; unsigned u:20;};
struct bf2 {int a:3; int b:30; char z;};
struct bf3 {unsigned a:4; unsigned :0; unsigned b:4;};
struct bf4 {char c; int a:4; char d;};
int sz[]={sizeof(struct bf),sizeof(struct bf2),sizeof(struct bf3),sizeof(struct bf4)};
