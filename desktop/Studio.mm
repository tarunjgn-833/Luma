#import <AppKit/AppKit.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#import "Photo.h"
#include <cmath>
#import "Placement.h"

static NSColor *gray(CGFloat v){return [NSColor colorWithWhite:v alpha:1];}
static NSColor *accent(){return [NSColor colorWithSRGBRed:.64 green:.88 blue:.73 alpha:1];}
static NSImage *display(Photo *photo){
    auto img=[photo createImage];
    if(!img) return nil;
    NSImage *result=[[NSImage alloc] initWithCGImage:img size:NSZeroSize];
    CGImageRelease(img);
    return result;
}
@interface Histogram : NSView {
    luma::Stats stats;
}
- (void)showStats:(const luma::Stats&)data;
@end
@implementation Histogram
- (void)showStats:(const luma::Stats&)data {
    stats=data; self.needsDisplay=YES;
}
- (void)drawRect:(NSRect)dirty {
    [gray(.11) setFill];NSRectFill(self.bounds);
    double peak=1;
    for(auto count:stats.histogram)peak=std::max(peak,double(count));
    CGFloat dx=self.bounds.size.width/256.;
    [accent() setFill];
    for(int i=0;i<256;i++){
        CGFloat height=self.bounds.size.height*sqrt(stats.histogram[i]/peak);
        NSRectFill(NSMakeRect(i*dx,0,dx+.35,height));
    }
}
@end
@interface PairView : NSView <NSDraggingDestination>
@property(strong) NSImage *left,*right;
@property NSSize pixels;
@property NSPoint sample,down;
@property BOOL pinned,dragging;
@property(strong) NSTrackingArea *tracking;
@property(copy) void (^inspect)(void);
@property CGFloat zoom;
@property NSPoint offset;
@property(copy) void (^open)(NSURL*);
@end
@implementation PairView
- (BOOL)isFlipped{return YES;}
- (void)drawRect:(NSRect)dirty{
    [gray(.065) setFill]; NSRectFill(self.bounds);
    CGFloat w=(self.bounds.size.width-6)/2,h=self.bounds.size.height;
    for(int i=0;i<2;i++){
        NSRect pane=NSMakeRect(i*(w+6),0,w,h);
        [gray(.105) setFill];NSRectFill(pane);
        NSImage *img=i?_right:_left;
        if(!img){
            NSString *msg=i?(_left?@"Rendering…":@"Live preview"):@"Drop a photo here";
            NSDictionary *attrs=@{NSFontAttributeName:[NSFont systemFontOfSize:17 weight:NSFontWeightMedium],NSForegroundColorAttributeName:gray(.6)};
            [msg drawAtPoint:NSMakePoint(NSMidX(pane)-[msg sizeWithAttributes:attrs].width/2,h/2-10) withAttributes:attrs];
            continue;
        }
        Placement placement(self.bounds.size,_pixels,i,_zoom,_offset);
        _offset=placement.pan;
        [NSGraphicsContext saveGraphicsState];NSRectClip(pane);
        [img drawInRect:placement.image fromRect:NSZeroRect operation:NSCompositingOperationCopy
               fraction:1 respectFlipped:YES hints:nil];
        NSPoint center=placement.center(_sample,_pixels);
        if(NSPointInRect(center,pane)){
            NSBezierPath *mark=[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(center.x-7,center.y-7,14,14)];
            [NSColor.blackColor setStroke];mark.lineWidth=4;[mark stroke];
            [(_pinned?accent():NSColor.whiteColor) setStroke];mark.lineWidth=2;[mark stroke];
        }
        [NSGraphicsContext restoreGraphicsState];
    }
}
- (void)updateTrackingAreas{
    [super updateTrackingAreas];
    if(_tracking)[self removeTrackingArea:_tracking];
    _tracking=[[NSTrackingArea alloc] initWithRect:NSZeroRect
        options:NSTrackingMouseMoved|NSTrackingActiveInKeyWindow|NSTrackingInVisibleRect
        owner:self userInfo:nil];
    [self addTrackingArea:_tracking];
}
- (void)sampleEvent:(NSEvent*)event pin:(BOOL)pin{
    if(!_left)return;
    NSPoint p=[self convertPoint:event.locationInWindow fromView:nil];
    for(int side=0;side<2;side++){
        Placement placement(self.bounds.size,_pixels,side,_zoom,_offset);
        if(placement.hit(p,_pixels,_sample)){
            _pinned=pin;
            self.needsDisplay=YES;
            _inspect();
            return;
        }
    }
}
- (void)mouseMoved:(NSEvent*)event{
    if(!_pinned)[self sampleEvent:event pin:NO];
}
- (void)mouseDown:(NSEvent*)event{
    _down=event.locationInWindow;_dragging=NO;
}
- (void)mouseUp:(NSEvent*)event{
    if(!_dragging)[self sampleEvent:event pin:YES];
}
- (void)mouseDragged:(NSEvent*)event{
    NSPoint p=event.locationInWindow;
    if(!_dragging && hypot(p.x-_down.x,p.y-_down.y)<3)return;
    _dragging=YES;
    _offset.x+=p.x-_down.x;_offset.y-=(p.y-_down.y);
    _down=p;self.needsDisplay=YES;
}
- (NSDragOperation)draggingEntered:(id<NSDraggingInfo>)sender{return NSDragOperationCopy;}
- (BOOL)performDragOperation:(id<NSDraggingInfo>)sender{
    NSURL *url=[NSURL URLFromPasteboard:sender.draggingPasteboard];
    if(!url.isFileURL)return NO;
    _open(url);return YES;
}
@end

@interface Studio : NSView <NSApplicationDelegate>{
    NSWindow *window;
    PairView *pair;
    NSTextField *brand,*status,*before,*profile,*titles[16],*values[16],*meter[2],*hint;
    NSSlider *sliders[16];
    NSButton *enabled[3],*adaptive;
    Histogram *hist[2];
    luma::Stats inputStats;
    NSArray<NSString*> *tips;
    NSButton *load,*save,*choose,*exportButton,*reset,*soft;
    NSSegmentedControl *zoom,*viewMode,*panelMode;
    NSTextField *pixelReadout,*steps,*legend;
    NSButton *follow,*sampleWB,*clearColor,*bypass,*resetDetail;
    std::shared_ptr<luma::Diagnostics> model;
    NSArray<NSURL*> *sources;
    NSPopUpButton *modePicker,*formatPicker;
    NSButton *naturalButton;
    BOOL exporting;
    Photo *preview;
    NSUInteger revision,request;
    BOOL busy;
}
@end
@implementation Studio
- (BOOL)isFlipped{return YES;}
- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication*)app{return YES;}
- (NSTextField*)label:(NSString*)s size:(CGFloat)n color:(NSColor*)color{
    NSTextField *t=[NSTextField labelWithString:s];
    t.textColor=color;t.font=[NSFont systemFontOfSize:n weight:NSFontWeightMedium];
    t.lineBreakMode=NSLineBreakByTruncatingMiddle;
    [self addSubview:t];return t;
}
- (NSButton*)button:(NSString*)name action:(SEL)action{
    NSButton *b=[NSButton buttonWithTitle:name target:self action:action];
    [self addSubview:b];return b;
}
- (void)applicationDidFinishLaunching:(NSNotification*)note{
    NSApp.appearance=[NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    NSMenu *menu=[NSMenu new];
    NSMenuItem *app=[NSMenuItem new];[menu addItem:app];app.submenu=[NSMenu new];
    [app.submenu addItemWithTitle:@"Quit Luma" action:@selector(terminate:) keyEquivalent:@"q"];
    NSMenuItem *file=[NSMenuItem new];[menu addItem:file];file.submenu=[[NSMenu alloc] initWithTitle:@"File"];
    [file.submenu addItemWithTitle:@"Open photo…" action:@selector(choose:) keyEquivalent:@"o"].target=self;
    [file.submenu addItemWithTitle:@"Add DNGs to burst…" action:@selector(addBurst:) keyEquivalent:@"b"].target=self;
    [file.submenu addItemWithTitle:@"Use first image only" action:@selector(single:) keyEquivalent:@""].target=self;
    [file.submenu addItemWithTitle:@"Export…" action:@selector(export:) keyEquivalent:@"e"].target=self;
    [file.submenu addItemWithTitle:@"Save profile…" action:@selector(save:) keyEquivalent:@"s"].target=self;
    [file.submenu addItemWithTitle:@"Close" action:@selector(performClose:) keyEquivalent:@"w"];
    NSMenuItem *style=[NSMenuItem new];[menu addItem:style];
    style.submenu=[[NSMenu alloc] initWithTitle:@"Style"];
    [style.submenu addItemWithTitle:@"Natural" action:@selector(natural:) keyEquivalent:@""].target=self;
    [style.submenu addItemWithTitle:@"Learn from current settings" action:@selector(learn:) keyEquivalent:@""].target=self;
    [style.submenu addItemWithTitle:@"Apply personal style" action:@selector(personal:) keyEquivalent:@""].target=self;
    [style.submenu addItemWithTitle:@"Forget personal style…" action:@selector(forget:) keyEquivalent:@""].target=self;
    NSApp.mainMenu=menu;
    NSRect rect=NSMakeRect(0,0,MIN(1280,NSScreen.mainScreen.visibleFrame.size.width-60),MIN(820,NSScreen.mainScreen.visibleFrame.size.height-80));
    window=[[NSWindow alloc] initWithContentRect:rect styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskResizable|NSWindowStyleMaskMiniaturizable backing:NSBackingStoreBuffered defer:NO];
    window.acceptsMouseMovedEvents=YES;window.releasedWhenClosed=NO;window.title=@"Luma   /   Photo lab";
    window.contentMinSize=NSMakeSize(960,610);window.backgroundColor=gray(.065);
    brand=[self label:@"L U M A" size:18 color:accent()];
    choose=[self button:@"Open photo…" action:@selector(choose:)];
    naturalButton=[self button:@"Natural" action:@selector(natural:)];
    modePicker=[[NSPopUpButton alloc] initWithFrame:NSZeroRect pullsDown:NO];
    [modePicker addItemsWithTitles:@[@"Instant",@"Balanced",@"High",@"Max"]];
    modePicker.toolTip=@"RAW development quality and JPEG/HEIC compression quality";
    modePicker.target=self;modePicker.action=@selector(changeQuality:);[self addSubview:modePicker];
    formatPicker=[[NSPopUpButton alloc] initWithFrame:NSZeroRect pullsDown:NO];
    [formatPicker addItemsWithTitles:@[@"JPEG",@"HEIC",@"PNG"]];[self addSubview:formatPicker];
    exportButton=[self button:@"Export…" action:@selector(export:)];exportButton.enabled=NO;
    load=[self button:@"Load profile…" action:@selector(load:)];
    save=[self button:@"Save profile…" action:@selector(save:)];
    reset=[self button:@"Reset" action:@selector(reset:)];
    soft=[self button:@"Soft" action:@selector(soft:)];
    profile=[self label:@"Neutral" size:14 color:accent()];
    before=[self label:@"01    ORIGINAL" size:11 color:gray(.74)];
    status=[self label:@"Open a local photo or drag it into either pane." size:12 color:gray(.7)];
    zoom=[NSSegmentedControl segmentedControlWithLabels:@[@"Fit",@"2×",@"4×"] trackingMode:NSSegmentSwitchTrackingSelectOne target:self action:@selector(zoom:)];
    zoom.selectedSegment=0;[self addSubview:zoom];
    pair=[PairView new];pair.zoom=1;
    __weak Studio *weak=self;
    pair.inspect=^{[weak showSample];};
    viewMode=[NSSegmentedControl segmentedControlWithLabels:@[@"Result",@"Guided base",@"Local EV"]
        trackingMode:NSSegmentSwitchTrackingSelectOne target:self action:@selector(changeMode:)];
    viewMode.selectedSegment=0;[self addSubview:viewMode];
    pixelReadout=[self label:@"Hover over either pane to inspect a pixel. Click to pin it." size:12 color:accent()];
    steps=[self label:@"" size:12 color:gray(.85)];
    for(NSTextField *label in @[pixelReadout,steps])
        label.font=[NSFont monospacedDigitSystemFontOfSize:12 weight:NSFontWeightMedium];
    legend=[self label:@"" size:11 color:gray(.77)];
    follow=[self button:@"Unpin" action:@selector(unpin:)];
    follow.enabled=NO;
    panelMode=[NSSegmentedControl segmentedControlWithLabels:@[@"Light",@"Color",@"Detail"]
        trackingMode:NSSegmentSwitchTrackingSelectOne target:self action:@selector(panelChanged:)];
    panelMode.selectedSegment=0;[self addSubview:panelMode];
    panelMode.segmentStyle=NSSegmentStyleRounded;
    panelMode.controlSize=NSControlSizeSmall;
    bypass=[self button:@"Bypass detail" action:@selector(bypassDetail:)];
    [bypass setButtonType:NSButtonTypeToggle];
    resetDetail=[self button:@"Reset detail" action:@selector(resetDetail:)];
    sampleWB=[self button:@"Set gray" action:@selector(pickGray:)];
    sampleWB.toolTip=@"Pin a known neutral patch with a click. Set gray samples 5 × 5 original preview pixels.";
    clearColor=[self button:@"Reset color" action:@selector(clearColor:)];
    pair.open=^(NSURL *url){[weak read:url];};
    [pair registerForDraggedTypes:@[NSPasteboardTypeFileURL]];[self addSubview:pair];
    adaptive=[self button:@"Adaptive" action:@selector(adaptive:)];
    hint=[self label:@"Choose Adaptive or move a slider to explore lighting." size:12 color:accent()];
    for(int i=0;i<2;i++){
        hist[i]=[Histogram new]; [self addSubview:hist[i]];
        hist[i].toolTip=@"Left to right • black to white. Height shows square-root pixel count, normalized to each peak.";
        meter[i]=[self label:@"Luminance histogram" size:11 color:gray(.73)];
    }
    tips=@[@"Exposure shifts the whole image while holding black and white fixed.",
           @"Shadow lift brightens dark tones with less change in bright areas.",
           @"Contrast separates tones around 50% linear light.",
           @"Saturation changes color intensity while preserving target luminance.",
           @"Auto exposure moves the median toward 18% gray with a smaller boost near bright highlights.",
           @"Highlights darkens bright tones to reveal differences near white. Clipped whites stay white.",
           @"Local light lifts shaded regions and tones down bright regions using an edge-aware guide.",
           @"Radius sets neighborhood size as a percentage of the long edge. Inspect Guided base to see the neighborhood.",
           @"Auto WB estimates a neutral balance from moderately colored midtones. Reduce it to preserve intentional casts.",
           @"Temperature • left cools toward blue, right warms toward amber. Relative stops, not kelvin.",
           @"Tint • left adds green, right adds magenta.",
           @"Vibrance changes muted colors most. Compare it with Saturation.",
           @"Noise reduction averages similar neighbors in a 3 × 3 patch. Watch flat shadows and fine hair.",
           @"Sharpening increases fine edge contrast. Check lettering and bright outlines at 4×.",
           @"Texture adjusts medium detail. Move left to soften or right to emphasize fabric and foliage.",
           @"Clarity adjusts broad local contrast. Look for halos along the horizon."];
    double lo[]={-2,0,-.5,0,0,0,0,1,0,-1,-1,-1,0,0,-1,-1},hi[]={2,1,.5,2,1,1,1,20,1,1,1,1,1,1,1,1};
    for(int i=0;i<16;i++){
        NSString *title=@[@"Exposure (EV)",@"Shadow lift",@"Contrast",@"Saturation",@"Auto exposure",@"Highlights",@"Local light",@"Radius (%)",@"Auto WB",@"Temperature",@"Tint",@"Vibrance",@"Noise reduction",@"Sharpening",@"Texture",@"Clarity"][i];
        if(i>=4 && i<=6){
            NSButton *b=[NSButton checkboxWithTitle:title target:self action:@selector(toggleStage:)];
            b.tag=i;b.toolTip=tips[i];enabled[i-4]=b;[self addSubview:b];
        }else titles[i]=[self label:title size:13 color:gray(.88)];
        values[i]=[self label:@"" size:13 color:accent()];values[i].alignment=NSTextAlignmentRight;
        values[i].font=[NSFont monospacedDigitSystemFontOfSize:13 weight:NSFontWeightMedium];
        sliders[i]=[NSSlider sliderWithValue:0 minValue:lo[i] maxValue:hi[i] target:self action:@selector(edit:)];
        sliders[i].tag=i;sliders[i].toolTip=tips[i];[sliders[i] setAccessibilityLabel:title];
        sliders[i].continuous=YES;sliders[i].trackFillColor=accent();[self addSubview:sliders[i]];
    }
    [self natural:nil];
    [self panelChanged:nil];
    window.contentView=self;[window center];[window makeKeyAndOrderFront:nil];
    [NSApp activateIgnoringOtherApps:YES];
}
- (void)layout{
    [super layout];
    CGFloat w=self.bounds.size.width,h=self.bounds.size.height;
    brand.frame=NSMakeRect(20,18,82,28);choose.frame=NSMakeRect(102,14,118,34);
    naturalButton.frame=NSMakeRect(222,14,90,34);
    profile.frame=NSMakeRect(318,21,w-870,24);
    modePicker.frame=NSMakeRect(w-549,15,111,31);
    load.frame=NSMakeRect(w-435,14,116,34);save.frame=NSMakeRect(w-317,14,116,34);
    formatPicker.frame=NSMakeRect(w-198,15,86,31);
    exportButton.frame=NSMakeRect(w-110,14,96,34);
    before.frame=NSMakeRect(22,69,180,20);
    zoom.frame=NSMakeRect(w-165,60,145,27);
    viewMode.frame=NSMakeRect(w/2+4,59,282,29);
    legend.frame=NSMakeRect(135,68,w/2-148,19);
    pair.frame=NSMakeRect(20,93,w-40,h-378);
    pixelReadout.frame=NSMakeRect(22,h-278,w-134,20);
    steps.frame=NSMakeRect(22,h-256,w-134,20);
    follow.frame=NSMakeRect(w-108,h-276,88,34);
    for(int i=0;i<2;i++){
        CGFloat x=22+i*(w/2-16);
        hist[i].frame=NSMakeRect(x,h-224,168,36);
        meter[i].frame=NSMakeRect(x+180,h-215,w/2-205,21);
    }
    panelMode.frame=NSMakeRect(w-183,h-180,171,29);
    sampleWB.frame=NSMakeRect(w-132,h-151,116,31);
    clearColor.frame=NSMakeRect(w-132,h-123,116,31);
    bypass.frame=NSMakeRect(w-165,h-151,148,31);
    resetDetail.frame=NSMakeRect(w-165,h-123,148,31);
    CGFloat slot=(w-190)/4;
    for(int i=0;i<16;i++){
        CGFloat x=22+(i%4)*slot,y=h-(i>=4?174:112);
        NSRect labelFrame=NSMakeRect(x,y,slot-62,22);
        if(i>=4 && i<=6)enabled[i-4].frame=labelFrame;
        else titles[i].frame=labelFrame;
        values[i].frame=NSMakeRect(x+slot-65,y,48,22);
        sliders[i].frame=NSMakeRect(x,y+22,slot-20,25);
    }
    adaptive.frame=NSMakeRect(w-130,h-151,114,31);
    soft.frame=NSMakeRect(w-130,h-123,114,31);
    reset.frame=NSMakeRect(w-130,h-95,114,31);
    hint.frame=NSMakeRect(22,h-56,w-44,21);
    status.frame=NSMakeRect(22,h-32,w-44,21);
}
- (void)panelChanged:(id)sender{
    NSInteger tab=panelMode.selectedSegment;
    BOOL color=tab==1;
    for(int i=4;i<16;i++){
        BOOL hide=(i-4)/4!=tab;
        sliders[i].hidden=hide;values[i].hidden=hide;
        if(i<=6)enabled[i-4].hidden=hide;
        else titles[i].hidden=hide;
    }
    sampleWB.hidden=clearColor.hidden=!color;
    adaptive.hidden=soft.hidden=tab!=0;
    bypass.hidden=resetDetail.hidden=tab!=2;
    hint.stringValue=color?@"Click a neutral patch, then Set gray. Temperature goes cool to warm. Tint goes green to magenta.":@"Toggle lighting stages to compare their effects. Color settings stay active.";
    if(tab==2)hint.stringValue=@"Compare at 2× or 4×. Detail is measured in preview pixels. Check the exported image at full size.";
    [self showSample];
}
- (void)bypassDetail:(id)sender{
    hint.stringValue=bypass.state?@"Detail bypassed for preview, export and saved profiles. Click again to restore.":@"Detail restored.";
    [self updatePreview];
}
- (void)resetDetail:(id)sender{
    for(int i=12;i<16;i++)sliders[i].doubleValue=0;
    bypass.state=NSControlStateValueOff;
    profile.stringValue=@"Custom";hint.stringValue=@"Detail reset. Lighting and color retained.";[self updatePreview];
}
- (void)pickGray:(id)sender{
    if(!preview || !pair.pinned)return;
    auto balance=luma::neutralPatch({(uint8_t*)preview.pixels.bytes,preview.width,preview.height,
        preview.width*4,preview.pixels.length},pair.sample.x,pair.sample.y);
    if(!balance.samples){
        hint.stringValue=@"No usable samples. Pin a lighter, unclipped neutral patch.";return;
    }
    sliders[8].doubleValue=0;
    sliders[9].doubleValue=balance.temperature;sliders[10].doubleValue=balance.tint;
    hint.stringValue=[NSString stringWithFormat:@"Set gray used %zu original pixels. Auto WB is off. Adjust temperature and tint to taste.",balance.samples];
    profile.stringValue=@"Custom";[self updatePreview];
}
- (void)clearColor:(id)sender{
    for(int i=8;i<12;i++)sliders[i].doubleValue=0;
    sliders[3].doubleValue=1;
    profile.stringValue=@"Custom";hint.stringValue=@"Color and saturation reset. Lighting retained.";[self updatePreview];
}
- (void)changeMode:(id)sender{
    pair.right=nil;pair.needsDisplay=YES;
    [self updatePreview];
}
- (void)unpin:(id)sender{
    pair.pinned=NO;pair.needsDisplay=YES;
    [self showSample];
}
- (void)showSample{
    follow.enabled=pair.pinned;sampleWB.enabled=pair.pinned && preview!=nil;
    if(!model || !preview)return;
    NSUInteger x=pair.sample.x,y=pair.sample.y;
    const auto *q=(const uint8_t*)preview.pixels.bytes+4*(y*preview.width+x);
    auto v=model->inspect(x,y,q);
    pixelReadout.stringValue=[NSString stringWithFormat:
        @"%@  (%lu, %lu)     RGB  (%d, %d, %d) → (%d, %d, %d)     Y  %.4f → %.4f     Base  %.3f stops     Local  %+.3f EV",
        pair.pinned?@"Pinned":@"Pixel",x,y,v.before[0],v.before[1],v.before[2],
        v.after[0],v.after[1],v.after[2],v.input,v.output,v.base,v.local];
    steps.stringValue=[NSString stringWithFormat:
        @"Auto  %+.3f EV      Linear Y     Shoulder  %.4f    →    Highlights  %.4f    →    Lift  %.4f    →    Contrast  %.4f",
        v.automatic,v.shoulder,v.highlights,v.lift,v.contrast];
    if(panelMode.selectedSegment==1)
        steps.stringValue=[NSString stringWithFormat:@"WB gains    R %.3f    G %.3f    B %.3f        Relative chroma %.3f        Vibrance multiplier ×%.3f",
            v.gains[0],v.gains[1],v.gains[2],v.chroma,v.vibranceFactor];
    if(panelMode.selectedSegment==2)
        steps.stringValue=[NSString stringWithFormat:@"Detail · code values      Denoise %+.0f       Sharp %+.2f       Texture %+.2f       Clarity %+.2f     (before final limit)",
            v.noise,v.sharp,v.texture,v.clarity];
}
- (void)zoom:(id)sender{
    pair.zoom=1<<zoom.selectedSegment;pair.offset=NSZeroPoint;pair.needsDisplay=YES;
}
- (luma::Look)look{
    return {sliders[0].doubleValue,sliders[1].doubleValue,sliders[2].doubleValue,sliders[3].doubleValue,
        enabled[0].state?sliders[4].doubleValue:0,
        enabled[1].state?sliders[5].doubleValue:0,
        enabled[2].state?sliders[6].doubleValue:0,sliders[7].doubleValue,
        sliders[8].doubleValue,sliders[9].doubleValue,sliders[10].doubleValue,sliders[11].doubleValue,
        bypass.state?0:sliders[12].doubleValue,bypass.state?0:sliders[13].doubleValue,
        bypass.state?0:sliders[14].doubleValue,bypass.state?0:sliders[15].doubleValue};
}
- (void)setLook:(luma::Look)p name:(NSString*)name{
    double v[]={p.ev,p.lift,p.contrast,p.saturation,p.automatic,p.highlights,p.local,p.radius,p.whiteBalance,p.temperature,p.tint,p.vibrance,p.noise,p.sharpen,p.texture,p.clarity};
    bypass.state=NSControlStateValueOff;
    for(int i=0;i<3;i++) enabled[i].state=v[i+4]>0;
    hint.stringValue=@"Toggle a stage to compare its effect. Sliders show the strength used when enabled.";
    for(int i=0;i<16;i++) sliders[i].doubleValue=v[i];
    profile.stringValue=name;[self updatePreview];
}
- (void)natural:(id)sender{
    [self setLook:luma::Look{0,.06,.08,1,.14,.10,.12,5,.12,0,0,.06} name:@"Natural"];
}
- (void)learn:(id)sender{
    NSUserDefaults *prefs=NSUserDefaults.standardUserDefaults;
    NSArray *prior=[prefs arrayForKey:@"LumaPersonal"];
    double count=prior.count==17?MIN(1000000,MAX(0,[prior[0] doubleValue])):0;
    NSMutableArray *next=[NSMutableArray arrayWithObject:@(count+1)];
    for(int i=0;i<16;i++){
        double v=sliders[i].doubleValue;
        if((i>=4&&i<=6&&!enabled[i-4].state)||(i>=12&&bypass.state))v=0;
        double old=count?[prior[i+1] doubleValue]:0;
        [next addObject:@(old+(v-old)/(count+1))];
    }
    [prefs setObject:next forKey:@"LumaPersonal"];
    status.stringValue=[NSString stringWithFormat:@"Personal style updated locally • %.0f example(s). Only average settings stored.",count+1];
}
- (void)personal:(id)sender{
    NSArray *p=[NSUserDefaults.standardUserDefaults arrayForKey:@"LumaPersonal"];
    if(p.count!=17){status.stringValue=@"Choose Style → Learn from current settings first.";return;}
    for(int i=0;i<16;i++)sliders[i].doubleValue=[p[i+1] doubleValue];
    for(int i=0;i<3;i++)enabled[i].state=sliders[i+4].doubleValue>0;
    bypass.state=NSControlStateValueOff;profile.stringValue=@"Personal";[self updatePreview];
}
- (void)forget:(id)sender{
    NSAlert *alert=[NSAlert new];alert.messageText=@"Forget your local style averages?";
    [alert addButtonWithTitle:@"Cancel"];[alert addButtonWithTitle:@"Forget"];
    if([alert runModal]==NSAlertSecondButtonReturn){
        [NSUserDefaults.standardUserDefaults removeObjectForKey:@"LumaPersonal"];
        status.stringValue=@"Personal style cleared. Current sliders unchanged.";
    }
}
- (void)reset:(id)sender{[self setLook:luma::Look{} name:@"Neutral"];}
- (void)soft:(id)sender{[self setLook:luma::Look{.1,.38,.12,1.04} name:@"Soft"];}
- (void)adaptive:(id)sender{
    auto p=[self look];
    p.ev=p.lift=p.contrast=0;
    p.automatic=.6;p.highlights=.35;p.local=.45;p.radius=5;
    BOOL off=bypass.state;
    p.noise=sliders[12].doubleValue;p.sharpen=sliders[13].doubleValue;
    p.texture=sliders[14].doubleValue;p.clarity=sliders[15].doubleValue;
    [self setLook:p name:@"Adaptive lighting"];
    if(off){bypass.state=NSControlStateValueOn;[self updatePreview];}
}
- (void)toggleStage:(NSButton*)sender{
    int i=(int)sender.tag;
    if(sender.state && sliders[i].doubleValue==0)sliders[i].doubleValue=.5;
    hint.stringValue=tips[i];profile.stringValue=@"Custom";[self updatePreview];
}
- (void)edit:(NSSlider*)sender{
    NSInteger i=sender.tag;
    if(i>=12)bypass.state=NSControlStateValueOff;
    hint.stringValue=tips[i];
    sender.doubleValue=round(sender.doubleValue*100)/100;
    if(i>=4 && i<=6)enabled[i-4].state=sender.doubleValue>0;
    profile.stringValue=@"Custom";[self updatePreview];
}
- (void)updatePreview{
    for(int i=0;i<16;i++)values[i].stringValue=[NSString stringWithFormat:@"%.2f",sliders[i].doubleValue];
    for(int i=0;i<3;i++)values[i+4].textColor=enabled[i].state?accent():gray(.55);
    legend.stringValue=@[@"Hover to inspect  ·  Click to pin  ·  Drag to pan",
        @"Grayscale lighting estimate  ·  Adjust Radius",
        enabled[2].state?@"Amber lifts  ·  Blue darkens  ·  Black is unchanged":@"Enable Local light to see its EV map"][viewMode.selectedSegment];
    if(bypass.state)legend.stringValue=@"Detail bypassed · preview and export";
    revision++;
    if(!busy && preview)[self render];
}
- (void)render{
    busy=YES;
    auto ticket=revision;
    Photo *base=preview;
    auto original=inputStats;
    auto look=[self look];
    auto mode=static_cast<luma::View>(viewMode.selectedSegment);
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{@autoreleasepool{
        auto snapshot=std::make_shared<luma::Diagnostics>();
        Photo *result=[base apply:look snapshot:snapshot.get()];
        Photo *shown=mode==luma::View::Result?result:[base map:mode snapshot:*snapshot];
        auto output=[result statistics];
        dispatch_async(dispatch_get_main_queue(),^{
            self->busy=NO;
            if(base==self->preview && (NSInteger)mode==self->viewMode.selectedSegment){
                self->model=snapshot;
                [self showSample];
                [self->hist[1] showStats:output];
                self->meter[1].stringValue=[NSString stringWithFormat:@"Auto %+.2f EV    ·    Median %.1f%%    ·    Clip %.2f%%",original.suggestedEV*look.automatic,output.median*100,output.clipped*100];
                self->pair.right=display(shown);self->pair.needsDisplay=YES;
            }
            if(ticket!=self->revision)[self render];
        });
    }});
}
- (void)choose:(id)sender{
    NSOpenPanel *panel=[NSOpenPanel openPanel];panel.allowedContentTypes=@[UTTypeImage,UTTypeRAWImage];
    if(panel.runModal==NSModalResponseOK)[self read:panel.URL];
}
- (void)addBurst:(id)sender{
    if(!sources.count||![sources.firstObject.pathExtension.lowercaseString isEqual:@"dng"]){
        status.stringValue=@"Open the shortest exposure DNG first, then add frames.";return;
    }
    NSOpenPanel *p=[NSOpenPanel openPanel];p.allowsMultipleSelection=YES;
    p.allowedContentTypes=@[[UTType typeWithFilenameExtension:@"dng"]];
    p.message=@"Select matching DNG captures. Use the same lens and framing. Limit 8 frames total.";
    if(p.runModal!=NSModalResponseOK)return;
    NSArray *list=[sources arrayByAddingObjectsFromArray:p.URLs];
    if(list.count>8||[NSSet setWithArray:list].count!=list.count){
        status.stringValue=@"Use up to eight unique DNGs.";return;
    }
    [self loadImages:list];
}
- (void)single:(id)sender{if(sources.count)[self read:sources.firstObject];}
- (void)changeQuality:(id)sender{if(sources.count)[self loadImages:sources];}
- (void)read:(NSURL*)url{[self loadImages:@[url]];}
- (void)loadImages:(NSArray<NSURL*>*)list{
    NSURL *url=list.firstObject;
    NSUInteger ticket=++request;
    auto quality=luma::Quality(modePicker.indexOfSelectedItem);
    modePicker.enabled=NO;exportButton.enabled=NO;
    status.stringValue=list.count>1?@"Aligning RAW frames…":@"Opening photo…";
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{
        Photo *image=[Photo readURLs:list limit:1600 quality:quality];
        luma::Stats stats{};
        if(image)stats=[image statistics];
        dispatch_async(dispatch_get_main_queue(),^{
            if(ticket!=self->request)return;
            self->modePicker.enabled=YES;
            if(!image){
                self->status.stringValue=list.count>1?@"Burst failed. Check alignment, metadata and shortest exposure first.":@"Decode failed. Try a supported Bayer DNG, JPEG, PNG or HEIC.";
                self->exportButton.enabled=self->preview&&!self->exporting;return;
            }
            self->sources=list;self->preview=image;
            self->inputStats=stats;
            [self->hist[0] showStats:stats];
            [self->hist[1] showStats:luma::Stats{}];
            self->meter[0].stringValue=[NSString stringWithFormat:@"Median %.1f%%    ·    P99 %.1f%%    ·    Clip %.2f%%",stats.median*100,stats.p99*100,stats.clipped*100];
            self->meter[1].stringValue=@"Rendering…";
            self->model.reset();
            self->pair.pixels=NSMakeSize(image.width,image.height);
            self->pair.sample=NSMakePoint(image.width/2,image.height/2);
            self->pair.pinned=NO;self->follow.enabled=NO;self->sampleWB.enabled=NO;
            self->pixelReadout.stringValue=@"Preparing inspector…";self->steps.stringValue=@"";
            self->pair.left=display(image);self->pair.right=nil;
            self->zoom.selectedSegment=0;[self zoom:nil];
            self->status.stringValue=[NSString stringWithFormat:@"%@   ·   %@   ·   %lu × %lu preview   ·   Export uses the graded result",url.lastPathComponent,image.pipeline,image.width,image.height];
            self->exportButton.enabled=!self->exporting;
            [self updatePreview];
        });
    });
}
- (void)load:(id)sender{
    NSOpenPanel *panel=[NSOpenPanel openPanel];
    panel.allowedContentTypes=@[[UTType typeWithFilenameExtension:@"look"]];
    if(panel.runModal!=NSModalResponseOK)return;
    NSData *data=[NSData dataWithContentsOfURL:panel.URL];
    if(!data.length || data.length>4096){status.stringValue=@"Unreadable or oversized profile.";return;}
    try{
        auto p=luma::parse(std::string((const char*)data.bytes,data.length));
        [self setLook:p name:panel.URL.lastPathComponent];
        status.stringValue=@"Profile loaded";
    }catch(const std::exception&){status.stringValue=@"Invalid profile. Previous settings retained.";}
}
- (void)save:(id)sender{
    NSSavePanel *panel=[NSSavePanel savePanel];
    panel.allowedContentTypes=@[[UTType typeWithFilenameExtension:@"look"]];
    panel.nameFieldStringValue=@"My grade.look";
    if(panel.runModal!=NSModalResponseOK)return;
    auto s=luma::serialize([self look]);
    NSData *data=[NSData dataWithBytes:s.data() length:s.size()];
    if([data writeToURL:panel.URL atomically:YES]){
        profile.stringValue=panel.URL.lastPathComponent;status.stringValue=@"Profile saved";
    }else status.stringValue=@"Unable to save profile.";
}
- (void)export:(id)sender{
    if(!sources.count||!exportButton.enabled||exporting)return;
    NSInteger index=formatPicker.indexOfSelectedItem;
    NSString *ext=@[@"jpg",@"heic",@"png"][index];
    auto quality=luma::Quality(modePicker.indexOfSelectedItem);
    NSArray<NSURL*> *inputs=sources;
    NSSavePanel *panel=[NSSavePanel savePanel];
    panel.allowedContentTypes=@[(@[UTTypeJPEG,UTTypeHEIC,UTTypePNG][index])];
    panel.nameFieldStringValue=[NSString stringWithFormat:@"%@-Luma.%@",inputs.firstObject.lastPathComponent.stringByDeletingPathExtension,ext];
    if(panel.runModal!=NSModalResponseOK)return;
    NSURL *dest=panel.URL;
    for(NSURL *input in inputs)if([dest.URLByResolvingSymlinksInPath isEqual:input.URLByResolvingSymlinksInPath]){
        status.stringValue=@"Choose a new filename to preserve all originals.";return;
    }
    auto p=[self look];
    status.stringValue=@"Rendering full-size photo…";exportButton.enabled=NO;exporting=YES;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{@autoreleasepool{
        Photo *image=[Photo readURLs:inputs limit:8192 quality:quality];
        NSData *data=[[image apply:p] encode:ext quality:quality];
        BOOL ok=[data writeToURL:dest atomically:YES];
        dispatch_async(dispatch_get_main_queue(),^{
            self->exporting=NO;self->exportButton.enabled=self->modePicker.enabled;
            self->status.stringValue=ok?[@"Exported   /   " stringByAppendingString:dest.lastPathComponent]:@"Export failed. Check the sources and disk space, or try JPEG.";
        });
    }});
}
@end
int main(int argc,char **argv){@autoreleasepool{
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
    Studio *studio=[[Studio alloc] initWithFrame:NSMakeRect(0,0,1000,700)];
    NSApp.delegate=studio;[NSApp run];return 0;
}}
