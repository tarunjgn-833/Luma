#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include "rows.h"

namespace luma {
class GuidedBase {
    struct Pair {
        double a=0,b=0;
        Pair operator+(Pair p) const {return {a+p.a,b+p.b};}
        Pair operator-(Pair p) const {return {a-p.a,b-p.b};}
        Pair operator*(double s) const {return {a*s,b*s};}
    };
    size_t w,h;
    std::vector<Pair> grid;
    void average(int r) {
        std::vector<Pair> out(w*h);
        for(int pass=0;pass<2;pass++){
            int length=int(pass?h:w), lines=int(pass?w:h);
            for(int j=0;j<lines;j++){
                auto at=[&](int i){return pass?i*w+j:j*w+i;};
                Pair sum;
                int lo=0,hi=0;
                for(int i=0;i<length;i++){
                    while(hi<length && hi<=i+r)sum=sum+grid[at(hi++)];
                    while(lo<i-r)sum=sum-grid[at(lo++)];
                    out[at(i)]=sum*(1./(hi-lo));
                }
            }
            grid.swap(out);
        }
    }
    double sx,sy;
public:
    template<class Read>
    GuidedBase(size_t width,size_t height,double percent,Read read) {
        double scale=std::min(1.,320./std::max(width,height));
        w=std::max<size_t>(1,std::round(width*scale));
        h=std::max<size_t>(1,std::round(height*scale));
        sx=double(w)/width;sy=double(h)/height;
        grid.resize(w*h);
        rows(h,[&](size_t j){
          for(size_t i=0;i<w;i++){
            Pair sum;
            size_t n=0;
            for(size_t y=j*height/h;y<(j+1)*height/h;y++)
                for(size_t x=i*width/w;x<(i+1)*width/w;x++){
                    double v=read(x,y);
                    sum=sum+Pair{v,v*v};++n;
                }
            grid[j*w+i]=sum*(1./n);
          }
        });
        int r=std::max(1,int(std::round(percent*.01*std::max(w,h))));
        average(r);
        for(auto &p:grid){
            double var=std::max(0.,p.b-p.a*p.a);
            double a=var/(var+1.0);
            p={a,(1-a)*p.a};
        }
        average(r);
    }
    double sample(size_t x,size_t y,double v) const {
        double u=std::max(0.,(x+.5)*sx-.5),t=std::max(0.,(y+.5)*sy-.5);
        size_t i=size_t(u),j=size_t(t);
        u-=i;t-=j;
        auto row=[&](size_t k){
            return grid[k*w+i]*(1-u)+grid[k*w+std::min(w-1,i+1)]*u;
        };
        Pair p=row(j)*(1-t)+row(std::min(h-1,j+1))*t;
        return p.a*v+p.b;
    }
};
}
