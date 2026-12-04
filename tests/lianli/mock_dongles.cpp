// TrapShack RGB test: Simulated TX/RX dongles and wireless devices (implements the libusb calls the driver uses).
// Part of the TrapShack RGB project. SPDX-License-Identifier: GPL-2.0-or-later
// Mock libusb + simulated Lian Li TX/RX dongles and wireless devices
#include <libusb.h>
#include <cstring>
#include <deque>
#include <vector>
#include <map>
#include <mutex>
#include <cstdio>
#include <cstdarg>
#include <array>
extern "C" {
#include "tinyuz/decompress/tuz_dec.h"
}
std::mutex g;
struct Dev { uint8_t mac[6], master[6]; uint8_t type, fans, fantype, ch, rx, seq; bool mb; uint8_t eff[4]; int uploads=0, mbcmds=0, binds=0; bool on=true; std::vector<uint8_t> payload; std::vector<uint8_t> hdr; std::vector<uint8_t> raw; uint8_t pwm[4]={0,0,0,0}; int pwm_frames=0; uint8_t slot=0; };
std::vector<Dev> devs; std::vector<std::array<uint8_t,6>> foreign_masters;
uint8_t MASTER[6]={0xAA,0xBB,0xCC,0x01,0x02,0x03};
std::deque<std::vector<uint8_t>> txq, rxq;
std::vector<uint8_t> rfbuf; int rfchunks=0; int rf_frames=0;
static int tx_tag=1, rx_tag=2;
void LogAppend(int, const char* fmt, ...){ va_list a; va_start(a,fmt); vprintf(fmt,a); va_end(a); printf("\n"); }
Dev* find(const uint8_t* m){ for(auto&d:devs) if(!memcmp(d.mac,m,6)) return &d; return nullptr; }
void handle_rf(const std::vector<uint8_t>& f){
  rf_frames++;
  Dev* d=find(&f[2]); if(!d) return;
  if(f[1]==0x10){ memcpy(d->master,&f[8],6); d->rx=f[14]; d->ch=f[15]; d->binds++; d->slot=f[16]; memcpy(d->pwm,&f[17],4); d->pwm_frames++; return; }
  if(f[1]==0x27){ d->mbcmds++; d->mb=f[20]!=0; d->seq=f[17]; return; }
  if(f[1]==0x20){
    int idx=f[18], total=f[19];
    if(idx==0){ d->hdr.assign(f.begin(),f.end()); d->payload.clear(); return; }
    if(d->hdr.empty()|| memcmp(&d->hdr[14],&f[14],4)) return;
    d->payload.insert(d->payload.end(), f.begin()+20, f.end());
    if(idx==total-1){
      uint32_t size=(d->hdr[20]<<24)|(d->hdr[21]<<16)|(d->hdr[22]<<8)|d->hdr[23];
      d->payload.resize(size);
      size_t want=((d->hdr[25]<<8)|d->hdr[26])*d->hdr[27]*3; std::vector<uint8_t> out(want); tuz_size_t osz=(tuz_size_t)want;
      tuz_TResult r=tuz_decompress_mem(d->payload.data(),size,out.data(),&osz);
      if(r==tuz_STREAM_END && osz==want){ d->raw=out; memcpy(d->eff,&d->hdr[14],4); d->uploads++; }
      else printf("MOCK: decompress failed r=%d\n",(int)r);
    }
  }
}
extern "C" {
int LIBUSB_CALL libusb_init(libusb_context** c){ *c=(libusb_context*)0x1; return 0;}
void LIBUSB_CALL libusb_exit(libusb_context*){}
ssize_t LIBUSB_CALL libusb_get_device_list(libusb_context*, libusb_device*** l){ static libusb_device* arr[3]={(libusb_device*)&tx_tag,(libusb_device*)&rx_tag,nullptr}; *l=arr; return 2;}
void LIBUSB_CALL libusb_free_device_list(libusb_device**, int){}
int LIBUSB_CALL libusb_get_device_descriptor(libusb_device* d, struct libusb_device_descriptor* desc){ memset(desc,0,sizeof(*desc)); desc->idVendor=0x0416; desc->idProduct=(d==(libusb_device*)&tx_tag)?0x8040:0x8041; return 0;}
int LIBUSB_CALL libusb_open(libusb_device* d, libusb_device_handle** h){ *h=(libusb_device_handle*)d; return 0;}
void LIBUSB_CALL libusb_close(libusb_device_handle*){}
int LIBUSB_CALL libusb_set_auto_detach_kernel_driver(libusb_device_handle*, int){return 0;}
int LIBUSB_CALL libusb_claim_interface(libusb_device_handle*, int){return 0;}
int LIBUSB_CALL libusb_release_interface(libusb_device_handle*, int){return 0;}
const char* LIBUSB_CALL libusb_error_name(int){ return "MOCK_ERROR"; }
int LIBUSB_CALL libusb_get_active_config_descriptor(libusb_device*, struct libusb_config_descriptor** c){ *c=nullptr; return LIBUSB_ERROR_NOT_FOUND;}
void LIBUSB_CALL libusb_free_config_descriptor(struct libusb_config_descriptor*){}
uint8_t LIBUSB_CALL libusb_get_bus_number(libusb_device*){return 1;}
uint8_t LIBUSB_CALL libusb_get_port_number(libusb_device*){return 2;}
int LIBUSB_CALL libusb_interrupt_transfer(libusb_device_handle*, unsigned char, unsigned char*, int, int*, unsigned int){ return LIBUSB_ERROR_IO; }
int LIBUSB_CALL libusb_bulk_transfer(libusb_device_handle* h, unsigned char ep, unsigned char* data, int len, int* tr, unsigned int){
  std::lock_guard<std::mutex> l(g); bool is_tx = h==(libusb_device_handle*)&tx_tag; *tr=0;
  if(ep==0x01){ *tr=len;
    if(is_tx){ if(data[0]==0x11){ std::vector<uint8_t> r(64,0); r[0]=0x11; memcpy(&r[1],MASTER,6); r[10]=50; r[12]=3; txq.push_back(r);} 
      else if(data[0]==0x10){ if(data[1]==0){rfbuf.clear();} rfbuf.insert(rfbuf.end(),data+4,data+64); if(data[1]==3 && rfbuf.size()==240) handle_rf(rfbuf);} }
    else if(data[0]==0x10){ std::vector<uint8_t> r(4+devs.size()*42+42,0); r[0]=0x10; r[1]=(uint8_t)devs.size()+1; r[2]=0x80;
      // a master record first
      uint8_t* m=&r[4]; memcpy(m,MASTER,6); m[18]=0xFF; m[41]=0x1C;
      size_t nrec=1; std::vector<uint8_t> rr(4+42*(1+devs.size()+foreign_masters.size()),0); rr[0]=0x10; rr[2]=0x80; memcpy(&rr[4],MASTER,6); rr[4+18]=0xFF; rr[4+41]=0x1C;
      for(auto&fm:foreign_masters){ uint8_t* p=&rr[4+42*nrec]; memcpy(p,fm.data(),6); p[18]=0xFF; p[41]=0x1C; nrec++; }
      for(size_t i=0;i<devs.size();i++){ auto&d=devs[i]; if(!d.on) continue; uint8_t* p=&rr[4+42*nrec]; nrec++; memcpy(p,d.mac,6); memcpy(p+6,d.master,6); p[12]=d.ch; p[13]=d.rx; p[18]=d.type; p[19]=d.fans; memcpy(p+20,d.eff,4); for(int k=0;k<d.fans&&k<4;k++) p[24+k]=d.fantype; for(int k=0;k<4;k++){ unsigned rpm=d.pwm[k]*8u; p[28+k*2]=(uint8_t)((rpm>>8)&0x0F); p[29+k*2]=(uint8_t)(rpm&0xFF); p[36+k]=d.pwm[k]; } p[28]|=d.mb?0x40:0; p[40]=d.seq; p[41]=0x1C; }
      rr[1]=(uint8_t)nrec; rr.resize(4+42*nrec); r=rr;
      for(size_t o=0;o<r.size();o+=64){ rxq.push_back(std::vector<uint8_t>(r.begin()+o, r.begin()+std::min(r.size(),o+64))); } }
    return 0; }
  auto& q = is_tx?txq:rxq; if(q.empty()) return LIBUSB_ERROR_TIMEOUT; auto v=q.front(); q.pop_front(); int n=std::min<int>(len,v.size()); memcpy(data,v.data(),n); *tr=n; return 0; }
}
