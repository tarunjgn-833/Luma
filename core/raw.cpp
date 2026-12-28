#include "raw.h"
#include "rows.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace luma {
namespace {
using Mat=std::array<double,9>;
Mat color(const Raw& raw){
    auto [a,b,c,d,e,f,g,h,i]=raw.matrix;
    Mat inv={e*i-f*h,c*h-b*i,b*f-c*e,f*g-d*i,a*i-c*g,c*d-a*f,d*h-e*g,b*g-a*h,a*e-b*d};
    double det=a*inv[0]+b*inv[3]+c*inv[6];
    if(std::abs(det)<1e-8)throw std::invalid_argument("Singular camera matrix");
    constexpr Mat rgb={3.24045,-1.53714,-.49853,-.96927,1.87601,.04156,.05564,-.20403,1.05723};
    const double white[]={.95047,1,1.08883};
    Mat m{};
    for(int k=0;k<9;k++){
        double scale=0;
        for(int j=0;j<3;j++){
            scale+=raw.matrix[3*(k%3)+j]*white[j];
            m[k]+=rgb[(k/3)*3+j]*inv[j*3+k%3]/det;
        }
        m[k]*=scale*raw.neutral[1]/raw.neutral[k%3];
        if(std::abs(m[k])>80 || !std::isfinite(m[k]))throw std::invalid_argument("Invalid camera matrix");
    }
    return m;
}
void validate(const Raw& r){
    if(r.w<4||r.h<4||r.w>16384||r.h>16384||r.w%2||r.h%2||r.mosaic.size()!=size_t(r.w)*r.h ||
       r.orientation<1||r.orientation>8)throw std::invalid_argument("Invalid sensor dimensions");
    for(int k:r.cfa)if(k<0||k>2)throw std::invalid_argument("Invalid filter pattern");
}
struct Encoding {
    uint8_t srgb[65536];
    Encoding(){
        for(int i=0;i<65536;i++){
            double v=i/65535.;
            srgb[i]=std::lround(255*(v<.0031308?12.92*v:1.055*std::pow(v,1/2.4)-.055));
        }
    }
};
}
Render develop(const Raw& raw,Quality quality){
    validate(raw);
    const int w=raw.w,h=raw.h,o=raw.orientation;
    const auto m=color(raw);
    const auto& src=raw.mosaic;
    const bool edge=quality!=Quality::Instant;
    const int passes=quality==Quality::Max?2:quality==Quality::High?1:0;
    std::vector<float> clean,work;
    auto input=src.data();
    for(int n=0;n<passes;n++){
        work.resize(src.size());
        double noise=std::clamp(raw.iso/1000.,.10,3.);
        rows(h,[&](size_t row){
            int y=int(row);
            for(int x=0;x<w;x++){
                int idx=y*w+x;
                double v=input[idx],sum=2*v,total=2;
                double cutoff=(.000004+.001*v)*noise*(n?3.:8.);
                for(int j=y-2;j<=y+2;j+=2)for(int k=x-2;k<=x+2;k+=2){
                    if((j==y&&k==x)||j<0||j>=h||k<0||k>=w)continue;
                    double q=input[j*w+k],diff=q-v;
                    double weight=std::max(0.,1-diff*diff/cutoff);
                    total+=weight;sum+=weight*q;
                }
                work[idx]=float(sum/total);
            }
        });
        clean.swap(work);input=clean.data();
    }
    int bins[1024]={},count=0;
    for(int y=0;y<h;y+=8)for(int x=0;x<w;x+=8){
        int j=x+(raw.cfa[0]==1?0:1);
        bins[int(std::clamp(input[y*w+j],0.f,1.f)*1023)]++;count++;
    }
    int peak=0,acc=0;
    while(peak<1023 && (acc+=bins[peak])<count*.995)++peak;
    double exposure=std::clamp(1.6*1023/std::max(1,peak),1.6,4.2);
    static const Encoding enc;
    Render out{o>=5?h:w,o>=5?w:h,std::vector<uint8_t>(size_t(w)*h*4)};
    rows(h,[&](size_t row){
        int y=int(row),up=(y?y-1:y+1)*w,down=(y+1<h?y+1:y-1)*w;
        for(int x=0;x<w;x++){
            int l=x?x-1:x+1,r=x+1<w?x+1:x-1;
            double left=input[y*w+l],right=input[y*w+r],top=input[up+x],bottom=input[down+x];
            double horizontal=(left+right)*.5,vertical=(top+bottom)*.5;
            int phase=(y%2)*2+x%2,channel=raw.cfa[phase];
            double cam[3]={};
            cam[channel]=input[y*w+x];
            if(channel==1){
                cam[raw.cfa[phase^1]]=horizontal;
                cam[raw.cfa[phase^2]]=vertical;
            }else{
                double a=edge?std::abs(top-bottom)+.002:1,b=edge?std::abs(left-right)+.002:1;
                cam[1]=(horizontal*a+vertical*b)/(a+b);
                cam[2-channel]=(input[up+l]+input[up+r]+input[down+l]+input[down+r])*.25;
            }
            double c[3];
            for(int k=0;k<3;k++)c[k]=m[3*k]*cam[0]+m[3*k+1]*cam[1]+m[3*k+2]*cam[2];
            double lum=std::max(0.,.2126*c[0]+.7152*c[1]+.0722*c[2]);
            double xLight=exposure*lum;
            double z=xLight*(xLight+.07)/((xLight+.13)*(xLight+.79));
            double scale=lum>0?.99*z/lum:0;
            for(double v:c){
                if(v>lum)scale=std::min(scale,(1-z)/(v-lum));
                if(v<lum)scale=std::min(scale,z/(lum-v));
            }
            int u=o>=5?y:x,v=o>=5?x:y;
            if(o==2||o==3||o==6||o==7)u=out.width-1-u;
            if(o==3||o==4||o==7||o==8)v=out.height-1-v;
            auto q=out.pixels.data()+4*(v*out.width+u);
            for(int k=0;k<3;k++)q[k]=enc.srgb[int(std::clamp(z+scale*(c[k]-lum),0.,1.)*65535+.5)];
            q[3]=255;
        }
    });
    if(raw.iso>=400){
        const auto source=out.pixels;
        int radius=quality==Quality::Max?3:quality==Quality::High?2:1;
        const int width=out.width,height=out.height;
        auto luma=[](const uint8_t* v){return (54*v[0]+183*v[1]+19*v[2])>>8;};
        rows(height,[&](size_t y){
            for(int x=0;x<width;x++){
                int offset=(int(y)*width+x)*4;
                int center=luma(source.data()+offset);
                int sum[3]={},weight=0;
                for(int j=std::max(0,int(y)-radius);j<=std::min(height-1,int(y)+radius);j++)
                    for(int k=std::max(0,x-radius);k<=std::min(width-1,x+radius);k++){
                        auto p=source.data()+4*(j*width+k);
                        int l=luma(p),w=std::max(0,32-std::abs(l-center));
                        for(int c=0;c<3;c++)sum[c]+=(p[c]-l)*w;
                        weight+=w;
                    }
                double amount=std::min(.90,raw.iso/1000.);
                for(int c=0;c<3;c++){
                    double v=source[offset+c];
                    out.pixels[offset+c]=uint8_t(std::clamp(v+amount*(center+double(sum[c])/weight-v)+.5,0.,255.));
                }
            }
        });
    }
    return out;
}
}

namespace luma {
Registration mergeRaw(Raw& ref,const Raw& other,std::vector<float>& weights){
    validate(ref);validate(other);
    if(ref.w!=other.w || ref.h!=other.h || ref.orientation!=other.orientation ||
       ref.model!=other.model || ref.cfa!=other.cfa || ref.matrix!=other.matrix ||
       ref.aperture!=other.aperture || ref.iso<=0 || other.iso<=0 ||
       ref.exposure<=0 || other.exposure<=0 ||
       (!weights.empty()&&weights.size()!=ref.mosaic.size()))
        throw std::invalid_argument("Incompatible burst frames");
    const double ratio=(other.exposure*other.iso)/(ref.exposure*ref.iso);
    if(!(ratio>=.999 && ratio<=16))throw std::invalid_argument("Use shortest equivalent exposure first");
    const int w=ref.w,h=ref.h;
    auto score=[&](int dx,int dy){
        double cost=0;int n=0;
        int stride=2*std::max(1,std::min(w,h)/96);
        for(int y=2;y<h-2;y+=stride)for(int x=2+(ref.cfa[0]==1?0:1);x<w-2;x+=stride){
            if(y+dy<0||x+dx<0||x+dx>=w||y+dy>=h)continue;
            double a=ref.mosaic[y*w+x],b=other.mosaic[(y+dy)*w+x+dx];
            if(a*ratio>.90||b>.96)continue;
            cost+=std::min(.5,std::abs(a-b/ratio)/(.02+a+b/ratio));n++;
        }
        return n<128?1.:cost/n;
    };
    double best=score(0,0);int bx=0,by=0;
    for(int dy=-16;dy<=16;dy+=2)for(int dx=-16;dx<=16;dx+=2){
        double s=score(dx,dy);
        if(s<best){bx=dx;by=dy;best=s;}
    }
    if(best>.145)throw std::invalid_argument("Registration failed");
    if(weights.empty())weights.assign(ref.mosaic.size(),1);
    rows(h,[&](size_t row){
        int y=int(row),j=y+by;
        if(j<0||j>=h)return;
        for(int x=0;x<w;x++){
            if(x+bx<0||x+bx>=w)continue;
            int pos=y*w+x;
            double v=other.mosaic[j*w+x+bx],a=ref.mosaic[pos],b=v/ratio;
            if(v>=.97 || a*ratio>=.97)continue;
            double threshold=.012+3*std::sqrt(.001*(a+b));
            double conf=std::max(0.,1-std::abs(a-b)/threshold);
            double wt=conf*conf*std::min(8.,ratio);
            ref.mosaic[pos]=float((a*weights[pos]+b*wt)/(weights[pos]+wt));
            weights[pos]+=float(wt);
        }
    });
    return {bx,by,ratio};
}
}
