#pragma once
#include "engine.h"
#include "rows.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace luma {
struct DetailSample {
    std::array<uint8_t,3> result{};
    float noise=0,sharp=0,texture=0,clarity=0;
};
class DetailField {
public:
    std::vector<DetailSample> samples;
};

namespace detail {
inline int luma8(const uint8_t* c){
    return (54*c[0]+183*c[1]+19*c[2]+128)/256;
}
inline void clean(Frame f,size_t x,size_t y,double amount,uint8_t* dst){
    auto center=f.rgba+y*f.stride+x*4;
    if(!amount){std::copy_n(center,3,dst);return;}
    int sum[3]={},weight=0;
    for(size_t j=y?y-1:0;j<std::min(y+2,f.height);j++){
        for(size_t i=x?x-1:0;i<std::min(x+2,f.width);i++){
            auto q=f.rgba+j*f.stride+i*4;
            int d=std::max({std::abs(q[0]-center[0]),std::abs(q[1]-center[1]),std::abs(q[2]-center[2])});
            if(d>=32)continue;
            int w=(32-d)*(32-d)*(i==x?2:1)*(j==y?2:1);
            weight+=w;
            for(int k=0;k<3;k++)sum[k]+=w*q[k];
        }
    }
    for(int k=0;k<3;k++)
        dst[k]=uint8_t(std::floor(center[k]+amount*(double(sum[k])/weight-center[k])+.5));
}
inline double band(double d,double threshold,double knee){
    double v=std::copysign(std::max(0.,std::abs(d)-threshold),d);
    return v/(1+(v/knee)*(v/knee));
}
inline void apply(Frame f,Look p,DetailField* field){
    const size_t W=f.width,H=f.height;
    std::vector<uint8_t> filtered(W*H*3);
    if(field)field->samples.resize(W*H);
    rows(H,[&](size_t y){
        for(size_t x=0;x<W;x++)clean(f,x,y,p.noise,filtered.data()+(y*W+x)*3);
    });
    constexpr size_t block=16;
    const size_t radius=p.clarity?16:p.texture?4:p.sharpen?1:0;
    rows((H+block-1)/block,[&](size_t tile){
        size_t start=tile*block,end=std::min(H,start+block);
        size_t top=start>=radius?start-radius:0,bottom=std::min(H,end+radius);
        const size_t stride=W+1;
        std::vector<uint64_t> prefix;
        if(radius){
            prefix.resize((bottom-top+1)*stride);
            for(size_t j=top;j<bottom;j++){
                auto row=prefix.data()+(j-top+1)*stride;
                uint64_t sum=0;
                for(size_t x=0;x<W;x++){
                    sum+=luma8(&filtered[(j*W+x)*3]);
                    row[x+1]=sum+(row-stride)[x+1];
                }
            }
        }
        for(size_t y=start;y<end;y++)for(size_t x=0;x<W;x++){
            auto mean=[&](size_t r){
                size_t l=x>=r?x-r:0,u=y>=r?y-r:0;
                size_t b=std::min(y+r+1,H),right=std::min(x+r+1,W);
                auto hi=prefix.data()+(b-top)*stride,lo=prefix.data()+(u-top)*stride;
                return double((hi[right]-hi[l])-(lo[right]-lo[l]))/((b-u)*(right-l));
            };
            auto q=f.rgba+y*f.stride+x*4;
            auto c=&filtered[(y*W+x)*3];
            int lum=luma8(c),change=lum-luma8(q);
            double a=radius?mean(1):lum,b=radius>=4?mean(4):a;
            double sharp=p.sharpen*1.6*band(lum-a,1.5,12);
            double texture=p.texture*band(a-b,1,18);
            double clarity=p.clarity?.8*p.clarity*band(b-mean(16),0,26):0;
            auto bounds=std::minmax_element(c,c+3);
            int delta=int(std::floor(sharp+texture+clarity+.5));
            delta=std::clamp(delta,-int(*bounds.first),255-int(*bounds.second));
            for(int k=0;k<3;k++)q[k]=uint8_t(c[k]+delta);
            if(field)field->samples[y*W+x]={{q[0],q[1],q[2]},float(change),float(sharp),float(texture),float(clarity)};
        }
    });
}
}
}
