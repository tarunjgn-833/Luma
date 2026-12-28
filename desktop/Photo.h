#import <Foundation/Foundation.h>
#import <ImageIO/ImageIO.h>
#include "engine.h"
#include "raw.h"
@interface Photo : NSObject
@property(copy) NSString *pipeline;
@property NSUInteger width,height;
@property(strong) NSData *pixels;
+ (instancetype)read:(NSURL*)url limit:(NSUInteger)limit;
+ (instancetype)readURLs:(NSArray<NSURL*>*)urls limit:(NSUInteger)limit quality:(luma::Quality)quality;
- (NSData*)encode:(NSString*)extension quality:(luma::Quality)quality;
- (luma::Stats)statistics;
- (Photo*)apply:(luma::Look)look;
- (Photo*)apply:(luma::Look)look snapshot:(luma::Diagnostics*)snapshot;
- (Photo*)map:(luma::View)view snapshot:(const luma::Diagnostics&)snapshot;
- (CGImageRef)createImage CF_RETURNS_RETAINED;
- (NSData*)png;
@end
