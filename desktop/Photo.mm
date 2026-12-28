#import "Photo.h"
#import <CoreImage/CoreImage.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>
static const CGBitmapInfo format=(CGBitmapInfo)((unsigned)kCGImageAlphaPremultipliedLast|(unsigned)kCGBitmapByteOrder32Big);
@implementation Photo
+ (instancetype)read:(NSURL*)url limit:(NSUInteger)limit {
    return [self readURLs:@[url] limit:limit quality:luma::Quality::Instant];
}
+ (instancetype)readURLs:(NSArray<NSURL*>*)urls limit:(NSUInteger)limit quality:(luma::Quality)quality {
    NSURL *url=urls.firstObject;
    if(!url||!limit)return nil;
    NSString *ext=url.pathExtension.lowercaseString;
    BOOL dng=[ext isEqual:@"dng"];
    BOOL raw=dng || [[UTType typeWithFilenameExtension:ext] conformsToType:UTTypeRAWImage];
    NSString *path=@"SDR";
    CGImageRef image=nullptr;
    if(dng){
        try{
            auto load=[](NSURL *file){
                NSData *data=[NSData dataWithContentsOfURL:file options:NSDataReadingMappedIfSafe error:nullptr];
                return luma::decodeDNG((const uint8_t*)data.bytes,data.length);
            };
            auto sensor=load(url);
            if(urls.count>1){
                std::vector<float> weights;
                for(NSUInteger i=1;i<urls.count;i++){@autoreleasepool{
                    auto other=load(urls[i]);
                    luma::mergeRaw(sensor,other,weights);
                }}
            }
            auto frame=luma::develop(sensor,quality);
            Photo *p=[Photo new];p.width=frame.width;p.height=frame.height;
            auto owned=new std::vector<uint8_t>(std::move(frame.pixels));
            p.pixels=[[NSData alloc] initWithBytesNoCopy:owned->data() length:owned->size()
                deallocator:^(void*,NSUInteger){delete owned;}];
            path=urls.count==1?@"Luma RAW":[NSString stringWithFormat:@"RAW merge ×%lu",urls.count];
            p.pipeline=path;
            if(MAX(p.width,p.height)<=limit)return p;
            image=[p createImage];
        }catch(const std::exception& e){
            if(urls.count>1)return nil;
        }
    }
    if(urls.count>1 && !image)return nil;
    if(!image && raw){
        auto filter=[CIRAWFilter filterWithImageURL:url];
        if(!filter)return nil;
        filter.draftModeEnabled=quality==luma::Quality::Instant;
        auto ci=filter.outputImage;
        if(!ci)return nil;
        auto ctx=[CIContext contextWithOptions:nil];
        auto space=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        image=[ctx createCGImage:ci fromRect:ci.extent format:kCIFormatRGBA8 colorSpace:space];
        CGColorSpaceRelease(space);
        path=@"macOS RAW";
    }else if(!image){
        auto src=CGImageSourceCreateWithURL((__bridge CFURLRef)url,nullptr);
        if(!src)return nil;
        NSDictionary* opts=@{(id)kCGImageSourceCreateThumbnailFromImageAlways:@YES,
            (id)kCGImageSourceCreateThumbnailWithTransform:@YES,(id)kCGImageSourceThumbnailMaxPixelSize:@(limit)};
        image=CGImageSourceCreateThumbnailAtIndex(src,0,(__bridge CFDictionaryRef)opts);
        CFRelease(src);
    }
    if(!image)return nil;
    size_t w=CGImageGetWidth(image),h=CGImageGetHeight(image);
    if(MAX(w,h)>limit){
        double ratio=double(limit)/MAX(w,h);
        w=MAX(1,std::lround(w*ratio));h=MAX(1,std::lround(h*ratio));
    }
    NSMutableData *bytes=[NSMutableData dataWithLength:w*h*4];
    auto space=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    auto ctx=CGBitmapContextCreate(bytes.mutableBytes,w,h,8,w*4,space,format);
    CGColorSpaceRelease(space);
    if(!ctx){CGImageRelease(image);return nil;}
    if(raw)CGContextSetInterpolationQuality(ctx,kCGInterpolationHigh);
    CGContextSetRGBFillColor(ctx,1,1,1,1);
    CGContextFillRect(ctx,CGRectMake(0,0,w,h));
    CGContextDrawImage(ctx,CGRectMake(0,0,w,h),image);
    CGContextRelease(ctx); CGImageRelease(image);
    Photo *p=[Photo new]; p.pipeline=path;p.width=w;p.height=h;p.pixels=bytes;
    return p;
}
- (luma::Stats)statistics {
    return luma::analyze({(uint8_t*)_pixels.bytes,_width,_height,_width*4,_pixels.length});
}
- (Photo*)apply:(luma::Look)look {
    return [self apply:look snapshot:nullptr];
}
- (Photo*)map:(luma::View)view snapshot:(const luma::Diagnostics&)snapshot {
    NSMutableData *bytes=[_pixels mutableCopy];
    snapshot.drawMap({(uint8_t*)bytes.mutableBytes,_width,_height,_width*4,bytes.length},view);
    Photo *p=[Photo new];p.width=_width;p.height=_height;p.pixels=bytes;
    return p;
}
- (Photo*)apply:(luma::Look)look snapshot:(luma::Diagnostics*)snapshot {
    NSMutableData *bytes=[_pixels mutableCopy];
    luma::process({(uint8_t*)bytes.mutableBytes,_width,_height,_width*4,bytes.length},look,snapshot);
    Photo *p=[Photo new];p.width=_width;p.height=_height;p.pixels=bytes;
    return p;
}
- (CGImageRef)createImage {
    auto provider=CGDataProviderCreateWithCFData((__bridge CFDataRef)_pixels);
    auto space=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    auto img=CGImageCreate(_width,_height,8,32,_width*4,space,format,provider,nullptr,true,kCGRenderingIntentDefault);
    CGColorSpaceRelease(space);CGDataProviderRelease(provider);
    return img;
}
- (NSData*)png {
    return [self encode:@"png" quality:luma::Quality::Instant];
}
- (NSData*)encode:(NSString*)extension quality:(luma::Quality)quality {
    auto ext=extension.lowercaseString;
    CFStringRef type=nullptr;
    if([ext isEqual:@"jpg"]||[ext isEqual:@"jpeg"])type=CFSTR("public.jpeg");
    if([ext isEqual:@"heic"])type=CFSTR("public.heic");
    if([ext isEqual:@"png"])type=CFSTR("public.png");
    if(!type)return nil;
    NSMutableData* data=[NSMutableData data];
    auto dst=CGImageDestinationCreateWithData((__bridge CFMutableDataRef)data,type,1,nullptr);
    if(!dst) return nil;
    auto img=[self createImage];
    if(!img){CFRelease(dst);return nil;}
    const double factors[]={.90,.93,.96,.98};
    NSDictionary *opts=[ext isEqual:@"png"]?nil:@{(id)kCGImageDestinationLossyCompressionQuality:@(factors[int(quality)])};
    CGImageDestinationAddImage(dst,img,(__bridge CFDictionaryRef)opts);
    bool ok=CGImageDestinationFinalize(dst);
    CGImageRelease(img); CFRelease(dst);
    return ok?data:nil;
}
@end
