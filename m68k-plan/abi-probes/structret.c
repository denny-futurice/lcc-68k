struct c3{char a[3];}; struct c5{char a[5];}; struct c7{char a[7];}; struct h2{short a,b;}; struct p{char*p;};
struct fd{float a; double b;}; struct ff{float a,b;}; struct s6 {char c; int i;}; struct u {int i; float f;}; struct dd{double a,b;};
struct c3 f3(void){struct c3 x={{1,2,3}};return x;}
struct c5 f5(void){struct c5 x={{1,2,3,4,5}};return x;}
struct c7 f7(void){struct c7 x={{1,2,3,4,5,6,7}};return x;}
struct h2 fh(void){struct h2 x={1,2};return x;}
struct p fp(char*q){struct p x;x.p=q;return x;}
struct fd ffd(void){struct fd x={1,2};return x;}
struct ff fff(void){struct ff x={1,2};return x;}
struct s6 f6(void){struct s6 x={1,2};return x;}
struct u fu(void){struct u x={1,2};return x;}
struct dd fdd(void){struct dd x={1,2};return x;}
