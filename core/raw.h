#pragma once
#include <cstdint>
#include <array>
#include <vector>
#include <string>
namespace luma {
enum class Quality { Instant, Balanced, High, Max };
struct Raw {
    int w=0,h=0,orientation=1;
    std::array<int,4> cfa{};
    std::array<double,3> neutral{};
    std::array<double,9> matrix{};
    double exposure=0,iso=0,aperture=0;
    std::string model;
    std::vector<float> mosaic;
};
struct Render {
    int width,height;
    std::vector<uint8_t> pixels;
};
Raw decodeDNG(const uint8_t* data,size_t length);
Render develop(const Raw& raw,Quality quality);
struct Registration {int dx,dy;double ratio;};
Registration mergeRaw(Raw& reference,const Raw& next,std::vector<float>& weights);
}
