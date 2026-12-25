extern void ext(void);
int clob(int x){ __asm__ volatile("":::"a3","a4","a5","a6"); ext(); return x;}
void f2(int); void g(void){ int a[3]; f2(a[0]); }
