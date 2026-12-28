#import "Photo.h"
int main(){@autoreleasepool{
    Photo *src=[Photo new];
    src.width=3;src.height=1;
    unsigned char buf[]={38,69,131,255,80,86,90,255,255,235,203,255};
    src.pixels=[NSData dataWithBytes:buf length:sizeof(buf)];
    luma::Look p={.1,.38,.12,1.04};
    auto roundtrip=luma::parse(luma::serialize(p));
    Photo *preview=[src apply:p];
    Photo *exported=[src apply:roundtrip];
    if([preview.pixels isEqual:src.pixels] || ![preview.pixels isEqual:exported.pixels]) return 1;
    NSURL *file=[NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:NSUUID.UUID.UUIDString]];
    if(![exported.png writeToURL:file atomically:YES]) return 2;
    Photo *read=[Photo read:file limit:1600];
    [[NSFileManager defaultManager] removeItemAtURL:file error:nullptr];
    if(![read.pixels isEqual:preview.pixels])return 3;
    NSData *jpeg=[exported encode:@"jpg" quality:luma::Quality::Instant];
    if(!jpeg || ![jpeg writeToURL:file atomically:YES])return 4;
    Photo *round=[Photo read:file limit:1600];
    [[NSFileManager defaultManager] removeItemAtURL:file error:nullptr];
    if(round.width!=3||round.height!=1)return 5;
    return [exported encode:@"txt" quality:luma::Quality::Instant]?6:0;
}}
