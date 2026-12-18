
// ================================================================================
// Telegram community:
// Bot: @imguisource_bot
// ImGui Source: @ImGui_Source_FIXNEY
// shit src 🧨: @il2cpp_src
// ================================================================================

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
static uint32_t msk(uint32_t v){
  const uint32_t K=0xB93527C9u;
  if((v&0x7C000000u)==0x14000000u) return v&0x94000000u;
  uint32_t a=v&(K^0xA63527C9u);
  if(a==0x10000000u) return v&0x9000001Fu;
  if((v&0xFF000010u)==0x54000000u) return v&0x5400000Fu;
  if((v&0x7E000000u)==0x36000000u) return v&0xB7F8001Fu;
  if((v&0x7E000000u)==0x34000000u) return v&0xB500001Fu;
  uint32_t b=v&(K^0x823527C9u);
  if(b==402653184u) return v&0xDC00001Fu;
  if(b==956301312u||a==285212672u) return v&0xFFC003FFu;
  return v;
}
int main(int c,char**v){
  FILE*f=fopen(v[1],"rb");fseek(f,0,SEEK_END);long n=ftell(f);rewind(f);
  uint32_t*w=malloc(n);fread(w,1,n,f);fclose(f);
  uint64_t base=strtoull(v[2],0,16); long N=n/4;
  uint32_t*m=malloc(n); for(long i=0;i<N;i++) m[i]=msk(w[i]);
  FILE*d=fopen(v[3],"r"); uint64_t a,h;int len;unsigned w0,w1;
  while(fscanf(d,"%lx %lx %d %x %x",&a,&h,&len,&w0,&w1)==5){
    int found=0;
    for(long i=0;i+len<=N;i++){
      if(w0&&m[i]!=w0) continue; if(len>1&&w1&&m[i+1]!=w1) continue;
      uint64_t x=0xCBF29CE484222325ULL;
      for(int j=0;j<len;j++){uint32_t q=m[i+j];
        x=(x^(q&255))*0x100000001B3ULL;x=(x^((q>>8)&255))*0x100000001B3ULL;x=(x^((q>>16)&255))*0x100000001B3ULL;x=(x^(q>>24))*0x100000001B3ULL;}
      if(x==h){printf("desc %lx -> RVA 0x%lx\n",a,(unsigned long)(base+i*4));found++;}
    }
    if(!found)printf("desc %lx -> no match\n",a);
  }
}
