/*
 * CPU benchmark behind the "What the exploit would buy" table in README.md.
 * The same source runs in both guests. Times are whole milliseconds because
 * blink as built for the iPad has no x87, so printf("%f") kills the program.
 *
 *   zig cc -target x86-linux-musl    -mcpu=pentium3 -O2 -static -s -o bench32 bench.c   # v86 (32-bit PC)
 *   zig cc -target x86_64-linux-musl -mcpu=x86_64   -O2 -static -s \
 *       -Wl,-z,common-page-size=65536,-z,max-page-size=65536 -o bench64 bench.c         # blink (64-bit only)
 *
 * blink: jart/blink 5d4016b, ./configure --disable-jit --disable-sockets --disable-vfs --disable-x87
 *        (the flags in journal.md), then: gmake MODE=opt o/opt/blink/blink; o/opt/blink/blink -m bench64 1
 *        The "JIT on" row is a build without --disable-jit, run without -m. With -m it takes 240, 95 and 58 ms.
 * v86:   tar bench32, pad the tar to 1 MiB, pass it to linux.html's V86({...}) as hda: { url: 'bench.tar' },
 *        then in the page: cd /tmp; tar xf /dev/sda; ./bench32 1
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
static long now(void){static struct timespec z;struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);if(!z.tv_sec)z=t;return (t.tv_sec-z.tv_sec)*1000L+(t.tv_nsec-z.tv_nsec)/1000000L;}
#define R(x,n) (((x)>>(n))|((x)<<(32-(n))))
static const uint32_t K[64]={0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,0xe49b69c1,0xefbe4786,0xfc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x6ca6351,0x14292967,0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
static void block(uint32_t*h,const uint8_t*p){
  uint32_t w[64],a=h[0],b=h[1],c=h[2],d=h[3],e=h[4],f=h[5],g=h[6],i=h[7];
  for(int t=0;t<16;t++)w[t]=p[4*t]<<24|p[4*t+1]<<16|p[4*t+2]<<8|p[4*t+3];
  for(int t=16;t<64;t++)w[t]=(R(w[t-2],17)^R(w[t-2],19)^w[t-2]>>10)+w[t-7]+(R(w[t-15],7)^R(w[t-15],18)^w[t-15]>>3)+w[t-16];
  for(int t=0;t<64;t++){uint32_t x=i+(R(e,6)^R(e,11)^R(e,25))+((e&f)^(~e&g))+K[t]+w[t],y=(R(a,2)^R(a,13)^R(a,22))+((a&b)^(a&c)^(b&c));i=g;g=f;f=e;e=d+x;d=c;c=b;b=a;a=x+y;}
  h[0]+=a;h[1]+=b;h[2]+=c;h[3]+=d;h[4]+=e;h[5]+=f;h[6]+=g;h[7]+=i;}
static int fib(int n){return n<2?n:fib(n-1)+fib(n-2);}
int main(int c,char**v){
  int s=c>1?atoi(v[1]):1;long t;
  uint32_t h[8]={0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
  static uint8_t buf[1<<20];memset(buf,'a',sizeof buf);
  // self-check: sha256("abc")
  uint8_t m[64]={'a','b','c',0x80};m[63]=24;uint32_t q[8];memcpy(q,h,32);block(q,m);
  if(q[0]!=0xba7816bf||q[7]!=0xf20015ad){puts("SELFTEST FAIL");return 1;}
  t=now();for(int k=0;k<s*4;k++)for(size_t o=0;o<sizeof buf;o+=64)block(h,buf+o);
  printf("sha256 %d MB %ld ms (%08x)\n",s*4,now()-t,(unsigned)h[0]);fflush(stdout);
  t=now();int f=0;volatile int N=30;for(int k=0;k<s;k++)f+=fib(N);printf("fib30 x%d %ld ms (%d)\n",s,now()-t,f);fflush(stdout);
  static uint8_t z[2000000];t=now();int n=0;for(int k=0;k<s;k++){memset(z,0,sizeof z);n=0;for(int j=2;j<2000000;j++)if(!z[j]){n++;for(long l=(long)j*2;l<2000000;l+=j)z[l]=1;}}
  printf("sieve2M x%d %ld ms (%d)\n",s,now()-t,n);
  return 0;}
