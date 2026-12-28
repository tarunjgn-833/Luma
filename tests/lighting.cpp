#include "engine.h"
#include <algorithm>
#include <vector>
#include <numeric>
#include <stdexcept>
#include <iostream>
#include <chrono>
using namespace luma;
void check(bool ok){if(!ok)throw std::runtime_error("lighting check failed");}
int main(){
    auto p=parse("v2 0 0 0 1 .6 .35 .45 5");
    check(serialize(parse(serialize(p)))==serialize(p));
    check(serialize({}).substr(0,2)=="v1");
    for(auto s:{"v2 0 0 0 1 0 0 1 0","v2 0 0 0 1 1 1 1 21","v2 0 0 0 1 2 0 0 5"}){
        try{parse(s);check(false);}catch(const std::invalid_argument&){}
    }
    for(int v:{0,1,64,128,220,255}){
        uint8_t q[8]={(uint8_t)v,(uint8_t)v,(uint8_t)v,250,11,12,13,14};
        Frame f{q,1,1,8,8};
        auto stats=analyze(f);
        check(stats.histogram[v]==1 && stats.clipped==(v==255));
        process(f,p);
        check(q[0]==q[1] && q[1]==q[2] && q[3]==250 && q[4]==11);
        if(!v||v==255)check(q[0]==v);
        if(v==64)check(q[0]>64);
        if(v==220)check(q[0]<220);
    }
    std::vector<uint8_t> image(256*4,255);
    Frame f{image.data(),256,1,1024,1024};
    for(int i=0;i<256;i++)std::fill_n(image.data()+4*i,3,i);
    auto stats=analyze(f);
    check(stats.histogram[127]==1 && stats.median>.21 && stats.median<.22 && stats.p99>.97);
    Look highlights;highlights.highlights=1;
    process(f,highlights);
    check(image[800]<200 && image[1020]==255);
    for(int i=1;i<256;i++)check(image[i*4]>=image[i*4-4]);
    for(int i=0;i<256;i++)std::fill_n(image.data()+4*i,3,i<128?65:175);
    for(int i:{64,192})std::fill_n(image.data()+4*i,3,110);
    Look local;local.local=1;
    process(f,local);
    check(image[64*4]>image[192*4]);
    int w=1440,h=960;
    std::vector<uint8_t> pixels(w*h*4);
    for(size_t i=0;i<pixels.size();i++)pixels[i]=i%4==3?255:(i*53+i/401)%256;
    auto start=std::chrono::steady_clock::now();
    for(int i=0;i<8;i++){
        auto copy=pixels;
        Frame frame{copy.data(),size_t(w),size_t(h),size_t(w)*4,copy.size()};
        process(frame,p);
        check(analyze(frame).median>0);
    }
    std::cout<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()/8<<" ms adaptive + copy + histogram\n";
}
