#include <windows.h>
#include <cstdio>
#include <cstdlib>
int main(int c,char**v){HMODULE h=LoadLibraryA("ViceHook.dll");const int part=atoi(v[1]);if(h)((void(*)(int))GetProcAddress(h,"prepare"))(part);HMODULE m=LoadLibraryA("UndressTest.asi");if(part==15&&!LoadLibraryA("second.asi"))return 2;if(!h||!m){printf("load %lu\n",GetLastError());return 1;}((void(*)(int))GetProcAddress(h,"run"))(atoi(v[1]));}
