#include "engine.h"
#include <vector>
#include <iostream>
#include <chrono>
#include <stdexcept>
using namespace luma;
void require(bool ok){if(!ok) throw std::runtime_error("test failed");}
int main(){
    std::vector<uint8_t> a(2056,255);
    for(int i=0;i<256;i++) for(int k=0;k<3;k++) a[i*4+k]=i;
    Frame f{a.data(),256,2,1028,a.size()};
    auto b=a;
    process(f,parse("v1 0 0 0 1"));
    require(a==b);
    auto p=parse("v1 .1 .38 .12 1.04");
    process(f,p);
    for(int i=0;i<1024;i+=4)
        require(a[i]==a[i+1] && a[i]==a[i+2] && a[i+3]==255 && (!i||a[i]>=a[i-4]));
    require(a[0]==0 && a[1020]==255 && a[128]>32 && a[1024]==255);
    for(auto s:{"v2 0 0 0 1","v1 3 0 0 1","v1 0 0 0 1 extra","v1 nan"}){
        try{parse(s);require(false);}catch(const std::invalid_argument&){}
    }
    try{process({a.data(),256,2,1028,2055},p);require(false);}catch(const std::invalid_argument&){}
    a.resize(1920*1080*4);
    for(size_t i=0;i<a.size();i++) a[i]=i%4==3?255:(i*71+i/127)%256;
    b=a;
    auto start=std::chrono::steady_clock::now();
    for(int i=0;i<10;i++){
        std::copy(b.begin(),b.end(),a.begin());
        process({a.data(),1920,1080,7680,a.size()},p);
    }
    std::cout<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()/10<<" ms/frame incl copy (host)\n";
}
