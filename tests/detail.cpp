#include "engine.h"
#include <cmath>
#include <iostream>
#include <chrono>
#include <stdexcept>
#include <vector>
using namespace luma;
using Bytes=std::vector<uint8_t>;
void check(bool ok){if(!ok)throw std::runtime_error("detail regression");}
int main(){
    Look p=parse("v4 0 0 0 1 0 0 0 5 0 0 0 0 0.45 0.3 0.2 0.15");
    check(serialize(p)==serialize(parse(serialize(p))));
    for(auto suffix:{"-1 0 0 0","0 1.2 0 0","0 0 -2 0","0 0 0 2","1 1 1"}){
        try{parse(std::string("v4 0 0 0 1 0 0 0 5 0 0 0 0 ")+suffix);check(false);}
        catch(const std::invalid_argument&){}
    }
    for(int size:{1,2,15,16,17,49}){
        Bytes flat(size*size*4,119);auto original=flat;
        process({flat.data(),size_t(size),size_t(size),size_t(size*4),flat.size()},p);
        check(flat==original);
    }
    constexpr size_t W=131,H=65,S=W*4+7;
    Bytes a(S*H,239);
    auto fill=[&](auto value){
        for(size_t y=0;y<H;y++)for(size_t x=0;x<W;x++)
            for(int k=0;k<3;k++)a[y*S+x*4+k]=value(x,y);
    };
    auto apply=[&](Look look){
        Bytes copy=a;Diagnostics d;
        process({copy.data(),W,H,S,copy.size()},look,&d);
        for(size_t y=0;y<H;y++){
            for(size_t x=0;x<W;x++){
                auto i=y*S+4*x;auto t=d.inspect(x,y,&a[i]);
                for(int k=0;k<3;k++)check(t.after[k]==copy[i+k]);
                check(copy[i+3]==239);
            }
            for(size_t j=W*4;j<S;j++)check(copy[y*S+j]==239);
        }
        return copy;
    };
    fill([](int x,int y){return 128+(x*19+y*5+x*y*3)%15-7;});
    Look v;v.noise=1;
    auto smoothed=apply(v);
    auto energy=[](const Bytes& b){
        double sum=0;
        for(size_t y=0;y<H;y++)for(size_t x=0;x<W;x++)
            sum+=std::pow(b[y*S+x*4]-128.,2);
        return sum;
    };
    check(energy(smoothed)<.6*energy(a));
    std::cout<<"Noise RMS "<<sqrt(energy(a)/(W*H))<<" -> "<<sqrt(energy(smoothed)/(W*H))<<" codes\n";
    fill([](int x,int){return x<64?50:200;});
    check(apply(v)==a);
    v={};v.sharpen=1;
    fill([](int x,int){return x==64?150:128;});
    check(apply(v)[64*4]>150);
    for(int scale:{4,16}){
        fill([&](int x,int){return 128+16*std::cos((x-64)*3.14159265/scale);});
        v={};double& control=scale==4?v.texture:v.clarity;
        control=1;check(apply(v)[64*4]>a[64*4]);
        control=-1;check(apply(v)[64*4]<a[64*4]);
    }
    p.temperature=.25;p.local=.55;p.automatic=.7;
    apply(p);
    Bytes large(1440*960*4,255);
    for(size_t i=0;i<large.size();i++)if(i%4!=3)large[i]=uint8_t((i/4)%200+20);
    auto start=std::chrono::steady_clock::now();
    for(int i=0;i<5;i++){
        auto q=large;Diagnostics d;
        Frame f{q.data(),1440,960,5760,q.size()};
        process(f,p,&d);check(analyze(f).median>0);
    }
    std::cout<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()/5<<" ms with snapshot + histogram\n";
}
