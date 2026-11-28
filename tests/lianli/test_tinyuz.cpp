// TrapShack RGB test: Lian Li upload compression must match the vendor format byte for byte (reference fixtures from lian-li-linux, MIT).
// Part of the TrapShack RGB project. SPDX-License-Identifier: GPL-2.0-or-later
#include "LianLiTinyuz.h"
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
using V=std::vector<uint8_t>;
V rep(int n, std::initializer_list<uint8_t> c){V v;for(int i=0;i<n;i++)v.insert(v.end(),c);return v;}
int check(const char* name, V raw){
  std::ifstream f(std::string(FIXTURE_DIR "/")+name+".yuz",std::ios::binary);
  V exp((std::istreambuf_iterator<char>(f)),{}); V out; bool ok=LianLiTinyuzCompress(raw,out);
  bool m = ok && out==exp; printf("%-22s %s (%zu vs %zu)\n",name,m?"MATCH":"DIFF",out.size(),exp.size()); return m?0:1;}
int main(){int e=0;
 e+=check("01_static_16led",rep(16,{255,128,0}));
 e+=check("02_static_40led",rep(40,{0,255,0}));
 {V v;for(int i=0;i<40;i++){if(i%2==0)v.insert(v.end(),{255,0,0});else v.insert(v.end(),{0,0,255});} e+=check("03_breathing_40led",v);}
 {uint8_t p[16][3]={{255,0,0},{0,255,0},{0,0,255},{255,255,0},{255,0,255},{0,255,255},{128,0,0},{0,128,0},{0,0,128},{128,128,0},{128,0,128},{0,128,128},{64,64,64},{192,192,192},{255,255,255},{0,0,0}};V v;for(auto&c:p)v.insert(v.end(),c,c+3);e+=check("04_palette_16",v);}
 {V v;for(int f=0;f<6;f++)for(int i=0;i<40;i++)v.insert(v.end(),{(uint8_t)(f*40),128,(uint8_t)(255-f*40)});e+=check("05_slv3_group",v);}
 {V v;for(int f=0;f<5;f++)for(int i=0;i<44;i++)v.insert(v.end(),{(uint8_t)(f*50),200,55});e+=check("06_slinf_group",v);}
 {V v;for(int i=0;i<80;i++)v.insert(v.end(),{(uint8_t)i,(uint8_t)(i*2),(uint8_t)(255-i)});e+=check("07_gradient_80",v);}
 e+=check("08_black",V(240,0)); e+=check("09_white",V(240,255));
 {V v;for(int f=0;f<4;f++)for(int l=0;l<26;l++)v.insert(v.end(),{(uint8_t)(f*60+l),100,(uint8_t)(f*30+l)});e+=check("10_tl_flex",v);}
 return e;}
