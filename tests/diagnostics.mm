#import "Photo.h"
#import "Placement.h"
#include <stdexcept>
#include <chrono>
#include <iostream>

static void check(bool value){
    if(!value)throw std::runtime_error("preview diagnostic invariant failed");
}
static void geometry(){
    NSSize area=NSMakeSize(806,300),pixels=NSMakeSize(200,100);
    for(int side=0;side<2;side++){
        Placement fit(area,pixels,side,1,NSMakePoint(30,100));
        NSPoint q;
        check(!fit.hit(NSMakePoint(side*406+20,12),pixels,q));
        check(!fit.hit(NSMakePoint(402,120),pixels,q));
        check(fit.hit(NSMakePoint(side*406+.1,50.01),pixels,q)&&q.x==0&&q.y==0);
        check(fit.hit(NSMakePoint(side*406+399.9,249.9),pixels,q)&&q.x==199&&q.y==99);
        for(int zoom:{2,4})for(int pan:{-999,0,47,999}){
            Placement z(area,pixels,side,zoom,NSMakePoint(pan,-pan));
            for(int i=0;i<300;i+=7){
                NSPoint point=NSMakePoint(side*406+i,i);
                check(z.hit(point,pixels,q));
                auto center=z.center(q,pixels);
                NSPoint other;
                check(z.hit(center,pixels,other)&&other.x==q.x&&other.y==q.y);
            }
        }
    }
}

int main(int argc,char**argv){@autoreleasepool{
    geometry();
    auto p=luma::Look{0,0,0,1,.6,.35,.45,5};
    Photo *src=[Photo new];src.width=1;src.height=1;
    for(int code:{0,64,220,255}){
        uint8_t v=code;
        uint8_t q[]={v,v,v,255};
        src.pixels=[NSData dataWithBytes:q length:4];
        luma::Diagnostics d;
        Photo *result=[src apply:p snapshot:&d];
        auto trace=d.inspect(0,0,q);
        check(!memcmp(trace.after.data(),result.pixels.bytes,3));
        Photo *base=[src map:luma::View::Guided snapshot:d];
        Photo *heat=[src map:luma::View::LocalEV snapshot:d];
        auto color=(const uint8_t*)heat.pixels.bytes;
        auto gray=(const uint8_t*)base.pixels.bytes;
        check(gray[0]==gray[1]&&gray[1]==gray[2]&&gray[3]==255);
        if(code==64){
            check(gray[0]==64 && trace.after[0]==91 && color[0]>color[2]);
            check(fabs(trace.local-.352636)<.00001 && fabs(trace.automatic-.75)<.00001);
            check(trace.shoulder>trace.highlights && trace.lift==trace.highlights);
        }
        if(code==220)check(color[2]>color[0] && trace.local<0);
        if(!code)check(!color[0]&&!color[1]&&!color[2]);
        [src apply:luma::Look{} snapshot:&d];
        heat=[src map:luma::View::LocalEV snapshot:d];
        color=(const uint8_t*)heat.pixels.bytes;
        check(!color[0]&&!color[1]&&!color[2]&&color[3]==255);
    }
    if(argc<2)return 0;
    auto url=[](char* path){return [NSURL fileURLWithPath:[NSString stringWithUTF8String:path]];};
    src=[Photo read:url(argv[1]) limit:1600];check(src!=nil);
    auto start=std::chrono::steady_clock::now();
    luma::Diagnostics d;
    Photo *result=[src apply:p snapshot:&d];
    Photo *heat=[src map:luma::View::LocalEV snapshot:d];
    auto stats=[result statistics];
    check(stats.median>0);
    std::cout<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()<<" ms with heatmap and histogram\n";
    Photo *base=[src map:luma::View::Guided snapshot:d];
    check([result.pixels isEqual:[src apply:p].pixels]);
    auto original=(const uint8_t*)src.pixels.bytes;
    auto output=(const uint8_t*)result.pixels.bytes;
    for(size_t y=0;y<src.height;y++)for(size_t x=0;x<src.width;x++){
        size_t i=(y*src.width+x)*4;
        auto t=d.inspect(x,y,original+i);
        check(!memcmp(t.after.data(),output+i,3));
    }
    if(argc==4){
        check([base.png writeToURL:url(argv[2]) options:NSDataWritingWithoutOverwriting error:nullptr]);
        check([heat.png writeToURL:url(argv[3]) options:NSDataWritingWithoutOverwriting error:nullptr]);
    }
}}
