// Baseline 4:4:4 JPEG for an LED panel. One LED fills an 8x8 block.
// A constant block has only a DC term. Quantizing by eight gives exactly
// the centered channel value, with no transform workspace or chroma bleed.
#pragma once
#include "color.h"
#include <cstddef>
#include <cstdint>

namespace esphome::artpanel {
class PanelJpeg {
 public:
  // At most 13 bits per component, with no run of 16 ones between
  // zero EOB bits. Even the worst case fits with byte stuffing.
  static constexpr int PIXELS = W;
  static constexpr size_t CAPACITY = PIXELS * PIXELS * 8;
  size_t encode(const uint8_t *rows, size_t stride) {
    used_ = bits_ = count_ = 0;
    marker(0xd8);
    marker(0xdb); word(67); byte(0);
    for (int i=0;i<64;++i) byte(8);
    marker(0xc0); word(17); byte(8); word(PIXELS*8); word(PIXELS*8); byte(3);
    for (int i=1;i<=3;++i) { byte(i); byte(0x11); byte(0); }
    // Nine DC categories: codes 000,001,010,011,100,1010,...,1101.
    marker(0xc4); word(2+17+9+17+1); byte(0);
    for (int i=1;i<=16;++i) byte(i==3?5:i==4?4:0);
    for (int i=0;i<=8;++i) byte(i);
    byte(0x10);
    for (int i=1;i<=16;++i) byte(i==1);
    byte(0); // AC end-of-block
    marker(0xda); word(12); byte(3);
    for (int i=1;i<=3;++i) { byte(i); byte(0); }
    byte(0); byte(63); byte(0);
    int previous[3]={};
    for (int y=0;y<PIXELS;++y) {
      const auto *p=rows+y*stride;
      for (int x=0;x<PIXELS;++x,p+=3) {
        const int r=p[0],g=p[1],b=p[2];
        const int color[3]={(77*r+150*g+29*b+128)/256-128,
          (-43*r-85*g+128*b)/256,(128*r-107*g-21*b)/256};
        for (int c=0;c<3;++c) {
          const int d=color[c]-previous[c];
          previous[c]=color[c];
          unsigned n=0;
          for (int m=d<0?-d:d;m;m>>=1) ++n;
          put(n<5?n:n+5,n<5?3:4);
          put(d<0?(1<<n)-1+d:d,n);
          put(0,1);
        }
      }
    }
    if (count_) put((1u<<(8-count_))-1,8-count_);
    marker(0xd9);
    return used_<=CAPACITY?used_:0;
  }
  Pixels<CAPACITY> data;
 private:
  size_t used_=0;
  unsigned bits_=0,count_=0;
  void byte(unsigned b) { if (used_<CAPACITY) data[used_]=b; ++used_; }
  void word(unsigned n) { byte(n>>8); byte(n); }
  void marker(unsigned m) { byte(255); byte(m); }
  void put(unsigned value,unsigned length) {
    bits_=(bits_<<length)|value;
    count_+=length;
    if (count_>=8) {
      count_-=8;
      const uint8_t b=bits_>>count_;
      byte(b);
      if (b==255) byte(0);
    }
  }
};
}
