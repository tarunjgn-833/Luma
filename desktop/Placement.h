#pragma once
#import <Foundation/Foundation.h>
#include <algorithm>
#include <cmath>

struct Placement {
    NSRect pane,image;
    NSPoint pan;
    Placement(NSSize area,NSSize pixels,int side,double zoom,NSPoint offset){
        double w=(area.width-6)/2,h=area.height;
        pane=NSMakeRect(side*(w+6),0,w,h);
        double scale=std::min(w/pixels.width,h/pixels.height)*zoom;
        double x=pixels.width*scale,y=pixels.height*scale;
        double dx=std::max(0.,(x-w)/2),dy=std::max(0.,(y-h)/2);
        pan=NSMakePoint(std::clamp(offset.x,-dx,dx),std::clamp(offset.y,-dy,dy));
        image=NSMakeRect(NSMidX(pane)-x/2+pan.x,(h-y)/2+pan.y,x,y);
    }
    bool hit(NSPoint p,NSSize pixels,NSPoint &pixel) const {
        if(!NSPointInRect(p,pane)||!NSPointInRect(p,image))return false;
        pixel=NSMakePoint(floor((p.x-image.origin.x)*pixels.width/image.size.width),
                          floor((p.y-image.origin.y)*pixels.height/image.size.height));
        return pixel.x>=0 && pixel.x<pixels.width && pixel.y>=0 && pixel.y<pixels.height;
    }
    NSPoint center(NSPoint pixel,NSSize pixels) const {
        return NSMakePoint(image.origin.x+(pixel.x+.5)*image.size.width/pixels.width,
                           image.origin.y+(pixel.y+.5)*image.size.height/pixels.height);
    }
};
