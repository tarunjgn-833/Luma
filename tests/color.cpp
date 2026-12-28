#include "engine.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>
using namespace luma;
static void check(bool b){if(!b)throw std::runtime_error("color regression");}
static Trace sample(std::array<uint8_t,4> q,Look p){
    auto original=q;
    Diagnostics d;
    process({q.data(),1,1,4,4},p,&d);
    auto v=d.inspect(0,0,original.data());
    check(std::equal(v.after.begin(),v.after.end(),q.begin()) && q[3]==original[3]);
    check(std::abs(v.input-v.output)<.005);
    return v;
}
int main(){
    Look p;
    p.temperature=.5;
    auto q=sample({128,128,128,255},p);
    check(q.after[0]>q.after[1] && q.after[1]>q.after[2]);
    p.temperature=0;p.tint=.5;
    q=sample({128,128,128,255},p);
    check(q.after[0]==q.after[2] && q.after[1]<q.after[0]);
    p={};p.whiteBalance=1;
    q=sample({150,140,130,255},p);
    check(q.after[0]==q.after[1] && q.after[1]==q.after[2]);
    check(sample({255,0,0,255},p).gains[0]==1);
    check(sample({0,0,0,255},p).after[0]==0);
    std::vector<uint8_t> pixels(7*32,255);
    for(int y=0;y<7;y++)for(int x=0;x<7;x++){
        auto ptr=pixels.data()+y*32+x*4;
        ptr[0]=180;ptr[1]=140;ptr[2]=120;
    }
    auto b=neutralPatch({pixels.data(),7,7,32,pixels.size()},0,0);
    check(b.samples==9);
    p={};p.temperature=b.temperature;p.tint=b.tint;
    auto gray=sample({180,140,120,255},p);
    check(gray.after[0]==gray.after[1] && gray.after[1]==gray.after[2]);
    p={};p.vibrance=1;
    auto muted=sample({155,135,130,255},p),bold=sample({230,90,70,255},p);
    check(muted.vibranceFactor>bold.vibranceFactor && muted.after[0]>155);
    check(sample({128,128,128,255},p).after[1]==128);
    p.vibrance=-1;
    check(sample({155,135,130,255},p).after[0]<155);
    p=parse("v3 .1 .2 .3 .9 .6 .35 .45 5 .7 -.3 .12 .5");
    check(serialize(parse(serialize(p)))==serialize(p));
    for(auto s:{"v3 0 0 0 1 0 0 0 5 0 0 0","v3 0 0 0 1 0 0 0 5 0 1.1 0 0","v3 0 0 0 1 0 0 0 5 -1 0 0 0"}){
        try{parse(s);check(false);}catch(const std::invalid_argument&){}
    }
}
