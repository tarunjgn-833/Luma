#include "engine.h"
#include "detail.h"
#include "guided.h"
#include "rows.h"

#include <algorithm>
#include <cmath>
#include <sstream>
#include <stdexcept>
namespace luma {
static void validate(Look p) {
    if (!(std::abs(p.ev)<=2 && p.lift>=0 && p.lift<=1 &&
          std::abs(p.contrast)<=.5 && p.saturation>=0 && p.saturation<=2 &&
          p.automatic>=0 && p.automatic<=1 && p.highlights>=0 && p.highlights<=1 &&
          p.local>=0 && p.local<=1 && p.radius>=1 && p.radius<=20 &&
          p.whiteBalance>=0 && p.whiteBalance<=1 && std::abs(p.temperature)<=1 &&
          std::abs(p.tint)<=1 && std::abs(p.vibrance)<=1 &&
          p.noise>=0 && p.noise<=1 && p.sharpen>=0 && p.sharpen<=1 &&
          std::abs(p.texture)<=1 && std::abs(p.clarity)<=1))
        throw std::invalid_argument("Invalid look values");
}
static bool hasDetail(Look p){return p.noise || p.sharpen || p.texture || p.clarity;}
std::string serialize(Look p) {
    validate(p);
    std::ostringstream s;
    s.imbue(std::locale::classic());
    s.precision(17);
    bool v4=hasDetail(p);
    bool v3=v4 || p.whiteBalance || p.temperature || p.tint || p.vibrance;
    bool v2=v3 || p.automatic || p.highlights || p.local || p.radius!=5;
    s<<(v4?"v4 ":v3?"v3 ":v2?"v2 ":"v1 ")<<p.ev<<" "<<p.lift<<" "<<p.contrast<<" "<<p.saturation;
    if(v2)s<<" "<<p.automatic<<" "<<p.highlights<<" "<<p.local<<" "<<p.radius;
    if(v3)s<<" "<<p.whiteBalance<<" "<<p.temperature<<" "<<p.tint<<" "<<p.vibrance;
    if(v4)s<<" "<<p.noise<<" "<<p.sharpen<<" "<<p.texture<<" "<<p.clarity;
    s<<"\n";
    return s.str();
}
Look parse(const std::string& text) {
    std::istringstream s(text);
    s.imbue(std::locale::classic());
    Look p;
    std::string token;
    if (!(s>>token>>p.ev>>p.lift>>p.contrast>>p.saturation) ||
        (token!="v1" && token!="v2" && token!="v3" && token!="v4") ||
        (token!="v1" && !(s>>p.automatic>>p.highlights>>p.local>>p.radius)) ||
        ((token=="v3" || token=="v4") && !(s>>p.whiteBalance>>p.temperature>>p.tint>>p.vibrance)) ||
        (token=="v4" && !(s>>p.noise>>p.sharpen>>p.texture>>p.clarity)) ||
        s>>token) throw std::invalid_argument("Invalid profile");
    validate(p);
    return p;
}
static double clamp(double x) { return std::clamp(x,0.,1.); }
struct Tables {
    double linear[256];
    uint8_t encoded[65536];
    Tables() {
        for(int i=0;i<256;i++) {
            double x=i/255.;
            linear[i]=x<=.04045?x/12.92:std::pow((x+.055)/1.055,2.4);
        }
        for(int i=0;i<65536;i++) {
            double x=i/65535.;
            encoded[i]=std::lround(255*(x<=.0031308?12.92*x:1.055*std::pow(x,1/2.4)-.055));
        }
    }
};
static const Tables t;
static void check(Frame f) {
    if (!f.rgba || !f.width || !f.height || f.width>f.stride/4 ||
        f.height>f.bytes/f.stride) throw std::invalid_argument("Invalid frame");
}
static double luminance(const uint8_t* q){
    return .2126*t.linear[q[0]]+.7152*t.linear[q[1]]+.0722*t.linear[q[2]];
}
Stats analyze(Frame f){
    check(f);
    Stats stats;
    uint64_t clipped=0;
    for(size_t j=0;j<f.height;j++){
        auto q=f.rgba+j*f.stride;
        for(size_t i=0;i<f.width;i++,q+=4){
            ++stats.histogram[t.encoded[int(clamp(luminance(q))*65535+.5)]];
            clipped+=q[0]==255 || q[1]==255 || q[2]==255;
        }
    }
    double n=double(f.width)*f.height;
    auto percentile=[&](double fraction){
        uint64_t count=0;
        for(int i=0;i<256;i++)
            if((count+=stats.histogram[i])>=fraction*n)return t.linear[i];
        return 1.;
    };
    stats.median=percentile(.50);
    stats.p99=percentile(.99);
    stats.clipped=clipped/n;
    if(stats.median>.002 && stats.median<.98){
        double headroom=std::clamp((.99-stats.p99)/.25,0.,1.);
        stats.suggestedEV=std::clamp(std::log2(.18/stats.median),-.75,.45+.8*headroom);
    }
    return stats;
}

static Balance estimate(Frame f,size_t x0,size_t y0,size_t x1,size_t y1,bool automatic){
    double r=0,g=0,b=0;
    size_t n=0;
    for(size_t y=y0;y<y1;y++){
        auto q=f.rgba+y*f.stride+x0*4;
        for(size_t x=x0;x<x1;x++,q+=4){
            double a=t.linear[q[0]],m=t.linear[q[1]],c=t.linear[q[2]];
            double hi=std::max({a,m,c}),lo=std::min({a,m,c});
            if(lo<.01 || hi>.92 || (automatic && lo<.5*hi))continue;
            r+=a;g+=m;b+=c;++n;
        }
    }
    if(!n || (automatic && n<.01*f.width*f.height))return {};
    double limit=automatic?.35:1.;
    return {std::clamp(.5*std::log2(b/r),-limit,limit),
            std::clamp(std::log2(g/std::sqrt(r*b)),-limit,limit),n};
}
Balance neutralPatch(Frame f,size_t x,size_t y){
    check(f);
    if(x>=f.width || y>=f.height)throw std::invalid_argument("Invalid patch center");
    return estimate(f,x>2?x-2:0,y>2?y-2:0,std::min(f.width,x+3),std::min(f.height,y+3),false);
}
static std::array<double,3> channelGains(Frame f,Look p){
    Balance wb;
    if(p.whiteBalance)wb=estimate(f,0,0,f.width,f.height,true);
    double temp=p.temperature+p.whiteBalance*wb.temperature;
    double tint=p.tint+p.whiteBalance*wb.tint;
    return {std::exp2(temp),std::exp2(-tint),std::exp2(-temp)};
}

static double logY(double y){return std::log2(std::max(y,.001));}
static double localShift(double y,double light,double strength){
    double shift=std::clamp((std::log2(.18)-light)*.50,-.85,1.35);
    return strength*shift*y/(y+.008);
}
static bool neutral(Look p){
    return !p.ev && !p.lift && !p.contrast && p.saturation==1 &&
           !p.automatic && !p.highlights && !p.local &&
           !p.whiteBalance && !p.temperature && !p.tint && !p.vibrance;
}
static void grade(uint8_t* q,Look p,double gain,double y,double local,const std::array<double,3>& gains,Trace* trace){
    if(y==0)return;
    if(p.local)gain*=std::exp2(local);
    double z=gain*y/(1+(gain-1)*y);
    if(trace)trace->shoulder=z;
    z-=p.highlights*1.4*z*z*z*(1-z);
    if(trace)trace->highlights=z;
    z+=p.lift*z*(1-z)/(1+10*z);
    if(trace)trace->lift=z;
    z=clamp(z+p.contrast*z*(1-z)*(2*z-1));
    if(trace)trace->contrast=z;

    double c[]={t.linear[q[0]],t.linear[q[1]],t.linear[q[2]]};
    if(p.whiteBalance || p.temperature || p.tint){
        for(int k=0;k<3;k++)c[k]*=gains[k];
        double factor=y/(.2126*c[0]+.7152*c[1]+.0722*c[2]);
        for(double& v:c)v*=factor;
    }
    double scale=p.saturation*z/y;
    if(p.vibrance || trace){
        auto ends=std::minmax_element(c,c+3);
        double muted=*ends.first / *ends.second;
        double factor=1+p.vibrance*muted*muted;
        scale*=factor;
        if(trace){trace->chroma=1-muted;trace->vibranceFactor=factor;}
    }
    if(trace && neutral(p))return;
    for(double v:c){
        if(v>y)scale=std::min(scale,(1-z)/(v-y));
        if(v<y)scale=std::min(scale,z/(y-v));
    }
    for(int k=0;k<3;k++)
        q[k]=t.encoded[int(clamp(z+scale*(c[k]-y))*65535+.5)];
}
Trace Diagnostics::inspect(size_t x,size_t y,const uint8_t* original) const {
    if(!guide || !original || x>=width || y>=height)
        throw std::invalid_argument("Invalid preview coordinate");
    Trace out;
    std::copy_n(original,3,out.before.begin());
    out.after=out.before;
    out.input=luminance(original);
    out.base=guide->sample(x,y,logY(out.input));
    out.automatic=bias;out.gains=gains;
    out.local=localShift(out.input,out.base,look.local);
    grade(out.after.data(),look,std::exp2(look.ev+bias),out.input,out.local,gains,&out);
    if(detailField){
        const auto& sample=detailField->samples[y*width+x];
        out.after=sample.result;
        out.noise=sample.noise;out.sharp=sample.sharp;
        out.texture=sample.texture;out.clarity=sample.clarity;
    }
    out.output=luminance(out.after.data());
    return out;
}
void process(Frame f,Look p,Diagnostics* snapshot){
    validate(p);check(f);
    bool identity=neutral(p);
    if(identity && !snapshot && !hasDetail(p))return;
    double bias=p.automatic?analyze(f).suggestedEV*p.automatic:0;
    double gain=std::exp2(p.ev+bias);
    auto gains=channelGains(f,p);
    std::shared_ptr<const GuidedBase> guide;
    if(p.local || snapshot)
        guide=std::make_shared<GuidedBase>(f.width,f.height,p.radius,[&](size_t x,size_t y){
            return logY(luminance(f.rgba+y*f.stride+x*4));
        });
    if(snapshot){
        snapshot->detailField.reset();
        snapshot->guide=guide;
        snapshot->look=p;
        snapshot->bias=bias;
        snapshot->gains=gains;
        snapshot->width=f.width;
        snapshot->height=f.height;
    }
    if(!identity)rows(f.height,[&](size_t row){
        auto q=f.rgba+row*f.stride;
        for(size_t x=0;x<f.width;x++,q+=4){
            double y=luminance(q);
            double local=p.local?localShift(y,guide->sample(x,row,logY(y)),p.local):0;
            grade(q,p,gain,y,local,gains,nullptr);
        }
    });
    if(hasDetail(p)){
        auto field=snapshot?std::make_shared<DetailField>():nullptr;
        detail::apply(f,p,field.get());
        if(snapshot)snapshot->detailField=field;
    }
}
void Diagnostics::drawMap(Frame f,View view) const {
    check(f);
    if(!guide || f.width!=width || f.height!=height || view==View::Result)
        throw std::invalid_argument("Expected a matching preview copy and a map mode");
    rows(height,[&](size_t row){
        auto q=f.rgba+row*f.stride;
        for(size_t x=0;x<width;x++,q+=4){
            double y=luminance(q);
            double light=guide->sample(x,row,logY(y));
            if(view==View::Guided){
                double v=clamp(std::exp2(light));
                double code=v<=.0031308?12.92*v:1.055*std::pow(v,1/2.4)-.055;
                q[0]=q[1]=q[2]=uint8_t(std::lround(255*code));
            }else{
                double local=localShift(y,light,look.local);
                double m=clamp(std::abs(local)/1.35);
                q[0]=std::lround(m*(local>0?255:75));
                q[1]=std::lround(m*(local>0?172:169));
                q[2]=std::lround(m*(local>0?57:255));
            }
        }
    });
}
}
