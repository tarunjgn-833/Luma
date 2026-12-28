#pragma once
#include <cstddef>
#ifdef __APPLE__
#include <dispatch/dispatch.h>
#endif
namespace luma {
template<class F> void rows(size_t height, F work) {
#ifdef __APPLE__
    if(height>=128){
        dispatch_apply_f(height,DISPATCH_APPLY_AUTO,&work,[](void *context,size_t i){
            (*static_cast<F*>(context))(i);
        });
        return;
    }
#endif
    for(size_t i=0;i<height;i++)work(i);
}
}
