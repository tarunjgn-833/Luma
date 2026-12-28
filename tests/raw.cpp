#include "raw.h"
#include <algorithm>
#include <iostream>
#include <fstream>
#include <stdexcept>
#include <cmath>
using namespace luma;
void expect(bool ok){if(!ok)throw std::runtime_error("RAW test failure");}
template<typename F>void reject(F fn){
    try{fn();}catch(const std::invalid_argument&){return;}
    throw std::runtime_error("Invalid input accepted");
}
using Bytes=std::vector<uint8_t>;
void put(Bytes& b,int i,uint32_t v,int n=4){for(int j=0;j<n;j++)b[i+j]=uint8_t(v>>(8*j));}
Bytes fixture(){
    Bytes data(1024);
    data[0]=data[1]='I';put(data,2,42,2);put(data,4,8);
    int p=10;
    auto tag=[&](int k,int t,int n,int v){
        put(data,p,k,2);put(data,p+2,t,2);put(data,p+4,n);put(data,p+8,v);p+=12;
    };
    tag(256,4,1,8);tag(257,4,1,6);tag(258,3,1,16);tag(259,3,1,1);
    tag(262,3,1,32803);tag(273,4,1,512);tag(274,3,1,6);tag(278,4,1,6);
    tag(279,4,1,96);tag(33421,3,2,0x20002);tag(33422,1,4,0x02010100);
    tag(50706,1,4,0x401);tag(50714,3,1,64);tag(50717,4,1,1023);
    tag(50721,10,9,300);tag(50728,5,3,400);put(data,8,(p-10)/12,2);
    for(int i=0;i<9;i++){put(data,300+i*8,i%4==0);put(data,304+i*8,1);}
    for(int i=0;i<3;i++){put(data,400+i*8,1);put(data,404+i*8,1);}
    for(int i=0;i<48;i++)put(data,512+2*i,64+i*20,2);
    return data;
}
int main(int argc,char**argv){
    auto data=fixture();
    Raw small=decodeDNG(data.data(),data.size());
    expect(small.w==8 && small.h==6 && small.mosaic[0]==0 && small.mosaic[47]>.97);
    for(int length:{0,8,128,400,607})reject([&]{decodeDNG(data.data(),length);});
    put(data,10+5*12+8,0xfffffffc);
    reject([&]{decodeDNG(data.data(),data.size());});
    auto portrait=develop(small,Quality::Instant);
    expect(portrait.width==6&&portrait.height==8&&portrait.pixels.size()==192);
    for(int i=1;i<=8;i++){
        small.orientation=i;auto frame=develop(small,Quality::Max);
        for(int j=3;j<192;j+=4)expect(frame.pixels[j]==255);
    }
    Raw a=small;
    a.w=256;a.h=192;a.orientation=1;a.iso=200;a.exposure=.01;
    a.mosaic.resize(a.w*a.h);
    for(int y=0;y<a.h;y++)for(int x=0;x<a.w;x++)
        a.mosaic[y*a.w+x]=float(.05+.001*((x*37+y*11+x*y*7)%370));
    Raw b=a;b.exposure*=2;
    for(int y=0;y<a.h;y++)for(int x=0;x<a.w;x++)
        b.mosaic[y*a.w+x]=x>=6&&y+4<a.h?2*a.mosaic[(y+4)*a.w+x-6]:0;
    int target=100*a.w+120,match=target-4*a.w+6;
    b.mosaic[match]=1;b.mosaic[match+1]=0;
    b.mosaic[match+2]+=.003;
    auto original=a.mosaic;
    std::vector<float> weights;
    auto motion=mergeRaw(a,b,weights);
    expect(motion.dx==6&&motion.dy==-4&&motion.ratio==2);
    expect(a.mosaic[target]==original[target] && a.mosaic[target+1]==original[target+1]);
    expect(a.mosaic[target+2]>original[target+2] && a.mosaic[target+2]<original[target+2]+.0015);
    b.exposure=.001;reject([&]{mergeRaw(a,b,weights);});
    b.exposure=.01;b.model="different";reject([&]{mergeRaw(a,b,weights);});
    if(argc>1){
        std::ifstream stream(argv[1],std::ios::binary);
        Bytes file(std::istreambuf_iterator<char>{stream},{});
        auto sensor=decodeDNG(file.data(),file.size());
        expect(sensor.w==4096 && sensor.h==3072 && sensor.orientation==6 && sensor.iso==1000);
        expect(sensor.model.find("OnePlus 13")!=std::string::npos);
        auto result=develop(sensor,Quality::Instant);
        expect(result.width==3072 && result.height==4096);
        std::cout<<"OnePlus 13 sensor and orientation OK\n";
    }
}
