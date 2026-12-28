#import "desktop/Photo.h"
#include <fstream>
#include <iostream>
#include <chrono>
#include <sys/resource.h>
int main(int argc,char** argv){ @autoreleasepool {
    if(argc<4){std::cerr<<"grade INPUT LOOK OUTPUT.{jpg,heic,png} [instant|balanced|high|max] [additional DNG frames...]\n";return 2;}
    std::ifstream file(argv[2]);
    luma::Look p;
    try{p=luma::parse(std::string(std::istreambuf_iterator<char>(file),{}));}
    catch(std::exception& e){std::cerr<<e.what()<<"\n";return 2;}
    auto url=[](char* path){return [NSURL fileURLWithPath:[NSString stringWithUTF8String:path]];};
    NSString *mode=argc>=5?[NSString stringWithUTF8String:argv[4]]:@"instant";
    NSUInteger idx=[@[@"instant",@"balanced",@"high",@"max"] indexOfObject:mode];
    if(idx==NSNotFound||argc>12)return 2;
    auto quality=luma::Quality(idx);
    NSMutableArray *inputs=[NSMutableArray arrayWithObject:url(argv[1])];
    for(int j=5;j<argc;j++)[inputs addObject:url(argv[j])];
    auto start=std::chrono::steady_clock::now();
    Photo *image=[Photo readURLs:inputs limit:8192 quality:quality];
    if(!image){std::cerr<<"Cannot develop source or align frames. For bursts place the shortest exposure first.\n";return 3;}
    auto ms=[&](){return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();};
    std::cout<<image.pipeline.UTF8String<<" "<<image.width<<"x"<<image.height<<" decode "<<ms()<<" ms";
    Photo *result=[image apply:p];
    std::cout<<" + grade "<<ms()<<" ms cumulative\n";
    NSData *encoded=[result encode:url(argv[3]).pathExtension quality:quality];
    if(![encoded writeToURL:url(argv[3]) options:NSDataWritingWithoutOverwriting error:nullptr]){
        std::cerr<<"Cannot encode or save. Check format and choose a new path.\n";return 7;}
    rusage usage{};getrusage(RUSAGE_SELF,&usage);
    std::cout<<"Saved in "<<ms()<<" ms total, "<<usage.ru_maxrss/(1024.*1024)<<" MiB peak resident\n";return 0;
}}
