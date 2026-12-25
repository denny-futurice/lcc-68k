struct s1 {char a;}; struct s2 {short a;}; struct s4 {int a;}; struct s6 {char c; int i;};
struct s8 {int a,b;}; struct s12 {int a,b,c;}; struct sd {double d;}; struct sf {float f;};
struct s1 r1(void){struct s1 x={1};return x;}
struct s4 r4(int v){struct s4 x;x.a=v;return x;}
struct s8 r8(int v){struct s8 x;x.a=v;x.b=v+1;return x;}
struct s12 r12(int v){struct s12 x;x.a=v;x.b=v;x.c=v;return x;}
struct sd rd(double v){struct sd x;x.d=v;return x;}
struct sf rf(float v){struct sf x;x.f=v;return x;}
int ctx(struct s6 a, struct s12 b, char c, short s, int i){return a.i+b.c+c+s+i;}
float fr(float a){return a+1;} double dr(double a){return a*2;} long double ldr(long double a){return a+1;}
long long llr(long long a, long long b){return a+b;}
char *pr(char *p){return p+1;} char cr(char c){return c;} short sr(short s){return s;}
int sum(int n, ...){__builtin_va_list ap;int t=0;__builtin_va_start(ap,n);while(n--)t+=__builtin_va_arg(ap,int);__builtin_va_end(ap);return t;}
double vd(int n, ...){__builtin_va_list ap;double t=0;__builtin_va_start(ap,n);while(n--)t+=__builtin_va_arg(ap,double);__builtin_va_end(ap);return t;}
int sz[] = {sizeof(char),sizeof(short),sizeof(int),sizeof(long),sizeof(long long),sizeof(float),sizeof(double),sizeof(long double),sizeof(void*),sizeof(struct s6),sizeof(struct s12),__alignof__(int),__alignof__(long long),__alignof__(double),__alignof__(long double),__alignof__(struct s6)};
void many(int*o,int a,int b,int c){int x1=a*3,x2=b*5,x3=c*7,x4=a+b,x5=b+c,x6=a+c,x7=a-b,x8=b-c;o[0]=x1;o[1]=x2;o[2]=x3;o[3]=x4;o[4]=x5;o[5]=x6;o[6]=x7;o[7]=x8;ctx((struct s6){0},(struct s12){0},0,0,0);o[8]=x1+x2+x3+x4+x5+x6+x7+x8;}
double manyf(double a,double b){double x=a*2,y=b*3,z=a+b,w=a-b,u=a/b,v=b/a;dr(1);return x+y+z+w+u+v;}
struct { char c:3; int i:5; unsigned u:20;} bf = {1,2,3};
int main(void){struct s12 b={1,2,3};struct s6 a={1,2};return ctx(a,b,1,2,3)+sum(2,1,2)+(int)vd(1,1.0);}
