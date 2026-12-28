#include "raw.h"
#include "rows.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <stdexcept>

namespace luma {
namespace {
void require(bool ok){if(!ok)throw std::invalid_argument("Unsupported or incomplete Bayer DNG");}
struct Field {size_t offset=0,count=0;int type=0;};
using Tags=std::map<int,Field>;
struct Reader {
    const uint8_t* data;size_t bytes;bool little;
    uint32_t get(size_t pos,int n=4)const{
        require(pos<=bytes && size_t(n)<=bytes-pos);
        uint32_t v=0;
        for(int i=0;i<n;i++)v=(v<<8)|data[pos+(little?n-1-i:i)];
        return v;
    }
    int unit(int k)const{
        switch(k){
            case 1:case 2:case 7:return 1;
            case 3:return 2;
            case 4:case 9:case 13:return 4;
            case 5:case 10:return 8;
            default:return 0;
        }
    }
    Tags directory(size_t off)const{
        Tags t;
        auto n=get(off,2);require(n<=2048);
        for(size_t i=0;i<n;i++){
            size_t p=off+2+i*12;
            int tag=get(p,2),kind=get(p+2,2),size=unit(kind);
            size_t count=get(p+4);
            if(!size || !count)continue;
            require(count<=bytes/size);
            size_t start=count*size<=4?p+8:get(p+8);
            require(start<=bytes && count*size<=bytes-start);
            t[tag]={start,count,kind};
        }
        return t;
    }
    double read(Field f,size_t i=0)const{
        require(i<f.count);
        int n=unit(f.type);
        size_t pos=f.offset+i*n;
        auto v=get(pos,std::min(n,4));
        if(n<8)return v;
        auto den=get(pos+4);require(den!=0);
        return f.type==10?double(int32_t(v))/int32_t(den):double(v)/den;
    }
    uint32_t integer(Field f,size_t i=0)const{
        require(f.type==1||f.type==3||f.type==4||f.type==13);
        return uint32_t(read(f,i));
    }
};
}
Raw decodeDNG(const uint8_t* data,size_t length){
    require(data && length>=8 && data[0]==data[1] && (data[0]=='I'||data[0]=='M'));
    Reader r{data,length,data[0]=='I'};
    require(r.get(2,2)==42);
    auto root=r.directory(r.get(4));require(root.count(50706));
    Tags raw;
    auto choose=[&](Tags tags){
        if(tags.count(262)&&r.integer(tags[262])==32803 &&
           (!tags.count(254)||!(r.integer(tags[254])&1)))raw=tags;
    };
    choose(root);
    if(root.count(330)){
        auto subs=root.at(330);require(subs.count<=32);
        for(size_t i=0;i<subs.count;i++)choose(r.directory(r.integer(subs,i)));
    }
    require(!raw.empty());
    auto field=[&](int k){return raw.count(k)?raw.at(k):root.count(k)?root.at(k):Field{};};
    auto scalar=[&](int k,double fallback){auto f=field(k);return f.count?r.read(f):fallback;};
    require(scalar(259,1)==1 && scalar(258,0)==16 && scalar(277,1)==1);
    require(!field(50712).count && !field(50715).count && !field(50716).count);
    Raw out;
    auto w=r.integer(raw[256]),h=r.integer(raw[257]);
    require(w>=4 && h>=4 && !(w%2||h%2) && w<=16384 && h<=16384 && size_t(w)*h<=64000000);
    out.w=int(w);out.h=int(h);
    double orientation=scalar(274,1);require(orientation>=1&&orientation<=8);
    out.orientation=int(orientation);
    auto active=field(50829);
    if(active.count)require(r.read(active)==0&&r.read(active,1)==0&&r.read(active,2)==h&&r.read(active,3)==w);
    if(field(50720).count)require(r.read(field(50720))==w&&r.read(field(50720),1)==h);
    auto model=field(272);
    if(model.count)out.model.assign((const char*)data+model.offset,std::min<size_t>(128,model.count));
    out.exposure=scalar(33434,0);out.iso=scalar(34855,0);out.aperture=scalar(33437,0);
    if(root.count(34665)){
        auto exif=r.directory(r.integer(root.at(34665)));
        if(exif.count(33434))out.exposure=r.read(exif[33434]);
        if(exif.count(34855))out.iso=r.read(exif[34855]);
        if(exif.count(33437))out.aperture=r.read(exif[33437]);
    }
    require(r.integer(field(33421))==2&&r.integer(field(33421),1)==2);
    double white=scalar(50717,65535),black[4];
    require(white>0&&white<=65535);
    auto blacks=field(50714);
    require(!blacks.count||blacks.count==1||blacks.count==4);
    for(int k=0;k<4;k++){
        out.cfa[k]=r.integer(field(33422),k);
        require(out.cfa[k]>=0 && out.cfa[k]<=2);
        black[k]=blacks.count?r.read(blacks,k%blacks.count):0;
        require(black[k]>=0 && white-black[k]>=1);
    }
    require(out.cfa[0]+out.cfa[3]==2&&out.cfa[1]+out.cfa[2]==2&&
            std::count(out.cfa.begin(),out.cfa.end(),1)==2);
    for(int k=0;k<3;k++){
        if(field(50710).count)require(r.integer(field(50710),k)==unsigned(k));
        out.neutral[k]=r.read(field(50728),k);
        require(out.neutral[k]>.01 && out.neutral[k]<10);
    }
    int index=scalar(50779,0)==21?1:0;
    auto matrix=field(50721+index),cal=field(50723+index);
    for(int k=0;k<9;k++){
        double m=0;
        for(int j=0;j<3;j++)
            m+=(cal.count?r.read(cal,(k/3)*3+j):double(k/3==j))*r.read(matrix,j*3+k%3);
        require(std::abs(m)<10);out.matrix[k]=m;
    }
    auto offsets=raw[273],sizes=raw[279];
    size_t strip=raw.count(278)?r.integer(raw[278]):h;
    require(strip>0 && offsets.count==(h+strip-1)/strip && sizes.count==offsets.count);
    std::vector<const uint8_t*> lines(h);
    for(size_t i=0;i<offsets.count;i++){
        size_t o=r.integer(offsets,i),n=r.integer(sizes,i),height=std::min(strip,h-i*strip);
        require(o<=length && n<=length-o && n>=height*w*2);
        for(size_t y=0;y<height;y++)lines[i*strip+y]=data+o+y*w*2;
    }
    out.mosaic.resize(size_t(w)*h);
    rows(h,[&](size_t y){
        auto src=lines[y];
        for(size_t x=0;x<w;x++){
            double b=black[2*(y&1)+(x&1)];
            int v=r.little?src[2*x]+256*src[2*x+1]:256*src[2*x]+src[2*x+1];
            out.mosaic[y*w+x]=float(std::clamp((v-b)/(white-b),0.,1.));
        }
    });
    return out;
}
}
