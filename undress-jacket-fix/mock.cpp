// Stand-in for ViceHook and the game: its list of clothing is built from the two game files in tools/data, the way the game builds it.
#include <windows.h>
#include <psapi.h>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <vector>
#include <string>
#include <initializer_list>
static const int Z6[]={26,31,84,128,129,143};
typedef uint64_t u64; typedef uint32_t u32; typedef uint8_t u8;
#define X extern "C" __declspec(dllexport)
static void(*mainf)(),(*main2)(); static int part; static DWORD t0; static int fails; static u64 id, ret[8], model=111; static u8*G; static volatile u32 version=0x6AF783D4;
static std::string all;
static std::vector<u8> rd(const char*f){FILE*h=fopen(f,"rb");fseek(h,0,2);std::vector<u8>v(ftell(h));rewind(h);fread(v.data(),1,v.size(),h);fclose(h);return v;}
static u64 fixAt=0;
struct Img{u8*p;size_t n;std::vector<u64>at;std::vector<u32>len,ty;};
template<class T>static T g(const u8*p){T v;memcpy(&v,p,sizeof v);return v;}
static Img load(const char*f,bool cat,bool fixit){ auto v=rd(f); Img m; m.n=v.size(); m.p=(u8*)VirtualAlloc((void*)fixAt,m.n,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE); if(!m.p){printf("no memory at the place\n");ExitProcess(9);} memcpy(m.p,v.data(),m.n);
 if(cat){m.ty.push_back(g<u32>(m.p+8));m.len.push_back(g<u32>(m.p+12));size_t o=0x10;while(g<u64>(m.p+o)==0xAAAAAAAAAAAAAAAAull){m.ty.push_back(g<u32>(m.p+o+8));m.len.push_back(g<u32>(m.p+o+12));o+=16;}u64 p=o;for(u32 l:m.len){m.at.push_back(p);p=(p+l+15)&~15ull;}m.at.resize(28);m.len.resize(28);m.ty.resize(28);}
 else{u64 o=g<u64>(m.p+0x38)-0x50000000;for(int i=0;i<21;i++,o+=16){m.ty.push_back(g<u32>(m.p+o));m.len.push_back(g<u32>(m.p+o+4));m.at.push_back(g<u64>(m.p+o+8)-0x50000000);}}
 if(!fixit)return m;
 auto fx=[&](u8*q){u64 r=g<u64>(q);u32 k=r&0xFFFFF;if(k&&k<=m.at.size()){u64 a=(u64)m.p+m.at[k-1]+(r>>20);memcpy(q,&a,8);}};
 for(size_t b=0;b<m.at.size();b++){u8*s=m.p+m.at[b],*e=s+m.len[b];
  if(m.ty[b]==0xF795E8BA)for(;s+0x58<=e;s+=0x58){fx(s+0x10);fx(s+0x30);}
  else if(m.ty[b]==0x37E52277)for(;s+0xB8<=e;s+=0xB8){for(int o:{0x30,0x50,0x60,0x78,0xA8})fx(s+o);}
  else if(m.ty[b]==0x105)for(;s+0x20<=e;s+=0x20)fx(s+0x10);}
 return m;}
static std::vector<u8*> ways(Img&m,u64 k){std::vector<u8*>r; if(k==0x77770031C2662762ull){r.push_back(m.p+(m.n>2000000?0x5A4648:0x3F740));return r;}
 for(size_t b=0;b<m.at.size();b++)if(m.ty[b]==0x37E52277)for(u8*s=m.p+m.at[b],*e=s+m.len[b];s+0xB8<=e;s+=0xB8)if(g<u64>(s+8)==k)r.push_back(s);return r;}
static int body(u8*s){int n=0;u8*l=g<u8*>(s+0x60);for(int i=0;i<g<uint16_t>(s+0x68);i++)if(g<u32>(l+i*36)==0xB4D9D470)for(int j=0;j<32;j++)n+=__builtin_popcount(l[i*36+4+j]);return n;}
static int body2(u8*s){int n=0;u8*l=g<u8*>(s+0x78);for(int i=0;i<g<uint16_t>(s+0x80);i++)if(g<u32>(l+i*32)==0xB4D9D470){u8*it=g<u8*>(l+i*32+16);for(int k=0;k<g<uint16_t>(l+i*32+24);k++)for(int j=0;j<32;j++)n+=__builtin_popcount(it[k*36+4+j]);}return n;}
static void ck(const char*w,bool ok){printf("%6.2f  -- %-64s %s\n",(GetTickCount()-t0)/1000.0,w,ok?"OK":"FAIL");if(!ok)fails++;}
static Img C,L,raw; static std::vector<u8> before; static const u64 BK=0x77770031C2662762ull,DN=0xFE34DCECE3898CBEull;
static int onlyWays(Img&m,std::vector<u8>&b){int bad=0;auto w=ways(m,BK);for(size_t i=0;i<m.n;i++)if(m.p[i]!=b[i]){bool in=false;for(u8*s:w){size_t o=m.p+i-s;if((o>=0x60&&o<0x6C)||(o>=0x78&&o<0x84))in=true;}if(!in)bad++;}return bad;}
static int six(u8*s){int n=0;u8*l=g<u8*>(s+0x60);for(int i=0;i<g<uint16_t>(s+0x68);i++)if(g<u32>(l+i*36)==0xB4D9D470)for(int z:Z6)n+=l[i*36+4+((z-1)>>3)]>>((z-1)&7)&1;return n;}
static u8*dn(Img&m){return m.p+0x5A3C38;}
static bool good(Img&m){auto w=ways(m,BK);for(u8*s:w)if(body(s)!=82||six(s)||body2(s)!=24||g<uint16_t>(s+0x6A)!=11)return false;return !w.empty();}
// the cropped tanks' entry, two ways of wearing: how many zones it hides now, 11 in the second list as in the game, and nothing else changed than its first list
static const u64 TK=0x61E58D8EF92D6FDCull; static u8 origT[2][0xB8];
static std::vector<u8*> tk(Img&m){std::vector<u8*>r;for(u8*s:ways(m,TK))if(g<uint16_t>(s+0x68))r.push_back(s);return r;}
static bool zone(u8*s,int z){return g<u8*>(s+0x60)[4+((z-1)>>3)]>>((z-1)&7)&1;}
static bool tank(Img&m,int n){auto v=tk(m);if(v.size()!=2)return false;for(u8*s:v)if(body(s)!=n||body2(s)!=11||g<uint16_t>(s+0x68)!=1||(n<62&&(zone(s,19)||zone(s,137)||zone(s,255)))||(n<32&&(zone(s,143)||zone(s,245)))||!zone(s,117)||!zone(s,36))return false;return true;}
static int others(Img&m,std::vector<u8>&b){int bad=0;auto w=ways(m,BK),v=tk(m);for(u8*s:ways(m,DN))w.push_back(s);for(size_t i=0;i<m.n;i++)if(m.p[i]!=b[i]){bool in=false;for(u8*s:w){size_t o=m.p+i-s;if((o>=0x60&&o<0x6C)||(o>=0x78&&o<0x84))in=true;}for(u8*s:v){size_t o=m.p+i-s;if(o>=0x60&&o<0x6C)in=true;}if(!in)bad++;}return bad;}
static bool goodAll(Img&m){return good(m)&&tank(m,32);}
static int step; static u8 orig[0xB8]; static double nextT; static double now(){return (GetTickCount()-t0)/1000.0;} static void nx(double s){nextT=now()+s;step++;}
static void endp(){printf("PART %d: %d failed\n",part,fails);fflush(stdout);ExitProcess(fails);}
static std::string ev(){FILE*f=fopen("undressjacketfix_events.txt","rb");if(!f)return "";std::string r;char b[4096];size_t n;while((n=fread(b,1,4096,f))>0)r.append(b,n);fclose(f);return r;}
static size_t cnt(const std::string&s,const char*x){size_t n=0,i=(size_t)-1;while((i=s.find(x,i+1))!=s.npos)n++;return n;}
static bool has(const char*x){return all.find(x)!=all.npos;}
// ---- the list, as 0x3E4A090 fills it: records of their own, their ways stay where they are. +0xC items, +0x10 records, +0x18 groups, +0x20 table, +0x28 ready
static u8*S; static u32 groups; static u8*tab,*rec;
static void insert(u32 id,u32 k){u32 g_=(id>>7)&(groups-1);for(;;g_=(g_+1)&(groups-1)){u8*x=tab+g_*0xD0;for(int i=0;i<16;i++)if(x[i]==0x80){*(u32*)(x+20+12*i)=k;*(u32*)(x+24+12*i)=1;*(u32*)(x+16+12*i)=id;x[i]=id&0x7F;return;}}}
static void table(u32 n){u8*old=tab;u32 og=groups;u8*t=(u8*)VirtualAlloc(0,n*0xD0,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);for(u32 i=0;i<n;i++)memset(t+i*0xD0,0x80,16);tab=t;groups=n;*(u32*)(S+0x18)=n;*(u8**)(S+0x20)=t;
 if(old){for(u32 i=0;i<og;i++)for(int j=0;j<16;j++)if(old[i*0xD0+j]!=0x80)insert(*(u32*)(old+i*0xD0+16+12*j),*(u32*)(old+i*0xD0+20+12*j));VirtualFree(old,0,MEM_RELEASE);}}
static void stores(u32 n){*(u64*)(G+0xAB566C0)=(u64)S;*(volatile u32*)(G+0xAB566BC)=n;}
static void ready(int r){S[0x28]=r;}
static void fill(Img&m,bool slowly){ // slowly: the plugin looks while it grows
 stores(0);ready(0);if(rec)VirtualFree(rec,0,MEM_RELEASE);if(tab)VirtualFree(tab,0,MEM_RELEASE);rec=tab=0;groups=0;*(u32*)(S+0xC)=0;
 rec=(u8*)VirtualAlloc(0,35000*0x58,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);*(u8**)(S+0x10)=rec;table(slowly?64:2048);if(slowly)stores(2);u32 n=0;
 std::vector<bool> have; for(size_t b=0;b<m.at.size();b++)if(m.ty[b]==0xF795E8BA)for(u8*s=m.p+m.at[b],*e=s+m.len[b];s+0x58<=e;s+=0x58){
  if(slowly&&n==groups*14)table(groups*2); memcpy(rec+n*0x58,s,0x58);insert(g<u32>(s),n);*(u32*)(S+0xC)=++n;if(slowly&&n%400==0)Sleep(20);}
 printf("%6.2f  -- %u items in the list\n",now(),n);stores(2);}
static void fresh(Img&m){before=rd("c");Img E=load("c",true,true);ptrdiff_t off=m.p-E.p;for(size_t a=0;a+8<=E.n;a+=8){u64 v;memcpy(&v,E.p+a,8);if(v>=(u64)E.p&&v<(u64)E.p+E.n){v+=off;memcpy(E.p+a,&v,8);}}before.assign(E.p,E.p+E.n);VirtualFree(E.p,0,MEM_RELEASE);}
static void come(){C=load("c",true,true);fresh(C);fill(C,false);ready(1);}
static void run1(){static Img D;switch(step){ // main menu with the game's scripts running (another port), then loading, then loading a save again
 case 0:ck("main menu: nothing said to be changed, no complaint",!has("changed the entry")&&!has("NOTE"));nx(16);break;
 case 1:{FILETIME a,b,k,u;GetProcessTimes(GetCurrentProcess(),&a,&b,&k,&u);printf("        processor time after %.0f s: %.0f ms\n",now(),(k.dwLowDateTime+u.dwLowDateTime)/1e4);ck("a long wait in it: hardly any work, no complaint",(k.dwLowDateTime+u.dwLowDateTime)/1e4<now()*30&&!has("NOTE")&&ev().empty());}
  C=load("c",true,true);fresh(C);ck("it hid 108 before",body(ways(C,BK)[0])==108);fill(C,false);nx(.6);break;
 case 2:ck("the entry hides 82 zones now, none of the six, second list 24",good(C));ck("changed before the list was marked as ready",S[0x28]==0);ck("denim jacket itself untouched",body(dn(C))==88);ck("nothing else in the catalogue changed",onlyWays(C,before)==0);ready(1);nx(1);break;
 case 3:D=C;C=load("c",true,true);fresh(C);stores(0);VirtualFree(D.p,0,MEM_RELEASE);nx(1);break;
 case 4:ck("the list gone, its memory too: no crash, nothing said",!has("gone"));fill(C,false);ready(1);nx(1.5);break;
 case 5:ck("loaded again elsewhere: changed again, nothing in the events file",good(C)&&onlyWays(C,before)==0&&ev().empty());nx(12);break;
 case 6:ck("Dev=1: watching",has("watching from now on"));D=C;C=load("c",true,true);fresh(C);fill(C,false);ready(1);VirtualFree(D.p,0,MEM_RELEASE);nx(2.5);break;
 case 7:ck("and once more while watching",good(C)&&has("loaded again")&&ev().empty());nx(.1);break;default:endp();}}
static void run2(){switch(step){ // the denim jacket's lists differ
 case 0:C=load("c",true,true);for(u8*s:ways(C,DN))if(g<uint16_t>(s+0x68))g<u8*>(s+0x60)[10]^=1;before.assign(C.p,C.p+C.n);fill(C,false);ready(1);nx(13);break;
 case 1:ck("denim lists not as expected: nothing touched",!memcmp(C.p,before.data(),C.n));ck("said once",cnt(all,"NOTE")==1&&has("denim (other contents")&&cnt(ev(),"other contents")==1);nx(.1);break;default:endp();}}
static void run3(){switch(step){ // another mod gave it lists before
 case 0:C=load("c",true,true);{u8*s=ways(C,BK)[0];u64 a=(u64)C.p;memcpy(s+0x60,&a,8);u32 n=0x10001;memcpy(s+0x68,&n,4);}before.assign(C.p,C.p+C.n);fill(C,false);ready(1);nx(13);break;
 case 1:ck("entry already changed by another mod: left alone",!memcmp(C.p,before.data(),C.n)&&has("bomber (other contents"));nx(.1);break;default:endp();}}
static void run5(){switch(step){case 0:come();nx(1.5);break;
 case 1:if(has("s: off (undressjacketfix.ini)"))ck("switched off: nothing touched",!memcmp(C.p,before.data(),C.n));
  else if(!has("cropped tanks: off")){int n=has("cropped tanks: 2")?18:32;ck(n==18?"CroppedTank=2: both ways hide 18, no bust zones":"CroppedTank=1: both ways hide 32, as the white tank",tank(C,n));ck("the biker jackets as before",good(C));ck("nothing else changed",others(C,before)==0);}
  else if(has("TEST")){auto w=ways(C,BK);ck("Hide=0: no body zones in either list, 12 entries kept",body(w[0])==0&&body2(w[0])==0&&g<uint16_t>(w[0]+0x68)==12);ck("nothing else changed",onlyWays(C,before)==0);}
  else{auto w=ways(C,BK);if(has("denim jackets: on")){ck("CroppedDenim=1: both hide 82, none of the six",good(C)&&body(dn(C))==82&&!six(dn(C))&&body2(dn(C))==24);u8*x=dn(C);int bad=0;for(size_t i=0;i<C.n;i++)if(C.p[i]!=before[i]){size_t o=C.p+i-x,o2=C.p+i-w[0];auto in=[](size_t o){return(o>=0x60&&o<0x6C)||(o>=0x78&&o<0x84);};if(!in(o)&&!in(o2))bad++;}ck("nothing else changed",!bad);}
   else if(has("0 zones stay"))ck("ShowZones empty: 88 as in 0.2",body(w[0])==88&&six(w[0])==6);else ck("SecondList=0: first list only",body(w[0])==82&&body2(w[0])==32);}nx(.1);break;default:endp();}}
static bool before_=false;static double took;
static void run7(){switch(step){ // the usual start: loads at 3 s, scripts at 8 s
 case 0:ck("changed before the game's scripts started",before_);ck("within 0.3 s",before_&&took<.3);nx(6);break;
 case 1:ck("still right later, nothing else changed",good(C)&&onlyWays(C,before)==0);ck("no events file, no places file",ev().empty()&&!fopen("undressjacketfix_places.txt","r"));nx(.1);break;default:endp();}}
static void run9(){switch(step){ // list and contents come in piece by piece
 case 0:ck("changed before the game's scripts started",before_);ck("nothing else changed",good(C)&&onlyWays(C,before)==0);nx(12);break;
 case 1:ck("no complaint",!has("NOTE")&&ev().empty()&&good(C));nx(.1);break;default:endp();}}
static size_t len0;static void run15(){switch(step){ // normal mode: finished 10 s after the scripts started
 case 0:ck("no events file when all went well",ev().empty());memcpy(orig,before.data()+0x5A4648,0xB8);nx(11);break;
 case 1:len0=all.size();ck("changed, and says done",good(C)&&has("s: done"));memcpy(ways(C,BK)[0],orig,0xB8);model=222;nx(5);break;
 case 2:ck("change undone by the game: left, nothing logged, no file",body(ways(C,BK)[0])==108&&all.size()==len0&&ev().empty());nx(.1);break;default:endp();}}
static void run16(){switch(step){ // dev: undone by the game again and again, then taken over by another mod
 case 0:ck("no events file yet",ev().empty());memcpy(orig,before.data()+0x5A4648,0xB8);model=0xE472B687;nx(12);break;
 case 1:memcpy(ways(C,BK)[0],orig,0xB8);nx(2);break;
 case 2:ck("changed again, and in the file",good(C)&&cnt(ev(),"the game's own list is back. changed again")==1&&cnt(ev(),"Playing Lucia")==1);nx(.1);break;
 case 3:case 4:case 5:case 6:case 7:case 8:case 9:case 10:case 11:memcpy(ways(C,BK)[0],orig,0xB8);nx(1.3);break;
 case 12:ck("ten times: only two entries",cnt(ev(),"own list is back")==2&&cnt(ev(),"happened 10 times")==1);{u8*s=ways(C,BK)[0];u64 a=(u64)C.p;memcpy(s+0x60,&a,8);}nx(4);break;
 case 13:ck("another mod took it over: left alone",cnt(ev(),"left alone")==1&&g<u64>(ways(C,BK)[0]+0x60)==(u64)C.p);printf("%s",ev().c_str());nx(.1);break;default:endp();}}
static void run17(){switch(step){ // the bomber's contents differ (game update), the tank isn't in the list
 case 0:C=load("c",true,true);{u8*s=ways(C,BK)[0];g<u8*>(s+0x60)[10]^=1;}before.assign(C.p,C.p+C.n);{u32 id=0x38F08F13;for(size_t b=0;b<C.at.size();b++)if(C.ty[b]==0xF795E8BA)for(u8*s=C.p+C.at[b],*e=s+C.len[b];s+0x58<=e;s+=0x58)if(g<u32>(s)==id)*(u32*)s=0x12345678;}before.assign(C.p,C.p+C.n);fill(C,false);ready(1);nx(13);break;
 case 1:ck("different contents, one missing: the right ones changed, both said",has("bomber (other contents than expected), tank (not in the game's list)")&&body(dn(C))==82);ck("in the file, once",cnt(ev(),"Not everything could be changed")==1);
  {auto w=ways(C,BK)[0];ck("the bomber's entry isn't touched",!memcmp(w,before.data()+(w-C.p),0xB8));}printf("%s",ev().c_str());nx(.1);break;default:endp();}}
static void run18(){switch(step){ // default settings
 case 0:ck("jackets and tanks changed before the game's scripts started",before_);ck("nothing else changed",others(C,before)==0);model=0xE472B687;nx(12);break;
 case 1:for(int i=0;i<2;i++)memcpy(origT[i],before.data()+(tk(C)[i]-C.p),0xB8);{auto v=tk(C);for(int i=0;i<2;i++)memcpy(v[i],origT[i],0xB8);}nx(2.5);break;
 case 2:ck("the game's lists back in both: changed again",goodAll(C)&&cnt(ev(),"cropped tanks: the change was gone, the game's own list is back. changed again")==1);for(u8*s:tk(C)){u64 a=(u64)C.p;memcpy(s+0x60,&a,8);}nx(3);break;
 case 3:ck("another mod takes the tanks over: left alone, jackets stay",g<u64>(tk(C)[0]+0x60)==(u64)C.p&&good(C)&&cnt(ev(),"left alone")==1);printf("%s",ev().c_str());nx(.1);break;default:endp();}}
static void run20(){switch(step){ // another game version
 case 0:come();nx(7);break;
 case 1:ck("unknown version: nothing touched, said once",!memcmp(C.p,before.data(),C.n)&&cnt(all,"unknown game version (00001234)")==1&&cnt(ev(),"Unknown game version")==1&&!has("s: done"));nx(.1);break;default:endp();}}
static void run21(){switch(step){ // ViceHook knows the version only later
 case 0:come();nx(2);break;case 1:ck("version not known yet: nothing touched, no complaint",!memcmp(C.p,before.data(),C.n)&&!has("NOTE"));version=0x6AF783D4;nx(1);break;
 case 2:ck("known: changed",good(C)&&ev().empty());nx(.1);break;default:endp();}}
static void run22(){switch(step){ // loaded twice
 case 0:come();nx(2);break;case 1:ck("the second copy says so and does nothing",cnt(all,"loaded twice, this copy does nothing")==1&&cnt(all,"started")==1&&cnt(all,"changed the entry")==1&&good(C)&&!main2);nx(.1);break;default:endp();}}
X void scriptRegister(HMODULE,void(*m)()){(mainf?main2:mainf)=m;} X void scriptUnregister(HMODULE){} X u32 getGameVersion(){return version;} X void*getGameBase(){return G;}
static CRITICAL_SECTION cs;
X void logLine(const char*s){EnterCriticalSection(&cs);all+=s;all+='\n';printf("%6.2f  %s\n",now(),s);fflush(stdout);LeaveCriticalSection(&cs);}
X void nativeInit(u64 i){id=i;} X void nativePush64(u64){} X u64*nativeCall(){memset(ret,0,sizeof ret);ret[0]=id==0x6DEF2C9A2589560Cull?model:5;return ret;}
static void early(){ // main menu, the clothing arrives after 3 s, the scripts start at 8 s
 Sleep(3000);
 if(part==9){C=load("c",true,false);Img D=load("c",true,true);ptrdiff_t off=C.p-D.p; // records first, their pointers lead nowhere; then the pointers from top to bottom
  std::vector<u8*> r;for(size_t b=0;b<C.at.size();b++)if(C.ty[b]==0xF795E8BA)for(u8*s=C.p+C.at[b],*e=s+C.len[b];s+0x58<=e;s+=0x58)r.push_back(s);
  auto fx=[&](size_t a){u64 v;memcpy(&v,D.p+a,8);if(v>=(u64)D.p&&v<(u64)D.p+D.n)v+=off;memcpy(C.p+a,&v,8);};
  for(u8*s:r){fx(s+0x10-C.p);fx(s+0x30-C.p);}fill(C,true);size_t n=0;for(size_t a=0;a+8<=C.n;a+=8)if(memcmp(C.p+a,D.p+a,8)){fx(a);if(++n%4000==0)Sleep(10);}VirtualFree(D.p,0,MEM_RELEASE);printf("pointers done after %.2f s, %d of them\n",now(),(int)n);}
 else{C=load("c",true,true);if(part>=18)before=rd("c");fresh(C);fill(C,false);}
 double at=now();while(now()<8){if(!before_&&(part>=18?goodAll(C):good(C))){before_=true;took=now()-at;printf("%6.2f  -- entry right %.0f ms after the list was there\n",now(),took*1000);}if(now()>6)ready(1);Sleep(1);}
 fresh(C);}
X void scriptWait(DWORD ms){Sleep(ms<10?10:ms>100?100:ms);if(now()<2||now()<nextT)return;switch(part){case 1:run1();break;case 2:run2();break;case 3:run3();break;case 5:run5();break;case 9:run9();break;case 15:run15();break;case 16:run16();break;case 17:run17();break;case 18:run18();break;case 20:run20();break;case 21:run21();break;case 22:run22();break;default:run7();}}
X void prepare(int p){part=p;InitializeCriticalSection(&cs);setvbuf(stdout,0,_IONBF,0);t0=GetTickCount();G=(u8*)VirtualAlloc(0,0xB070000,MEM_RESERVE,PAGE_READWRITE);VirtualAlloc(G+0xAB56000,0x2000,MEM_COMMIT,PAGE_READWRITE);S=G+0xAB566C8;if(p==20)version=0x1234;if(p==21)version=0;}
X void run(int p){if(p==7||p==9||p==15||p==16||p==18)early();mainf();}
