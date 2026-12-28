#pragma once
#include <array>
#include <memory>
#include <cstdint>
#include <cstddef>
#include <string>
namespace luma {
struct Look {
    double ev=0, lift=0, contrast=0, saturation=1;
    double automatic=0, highlights=0, local=0, radius=5;
    double whiteBalance=0, temperature=0, tint=0, vibrance=0;
    double noise=0, sharpen=0, texture=0, clarity=0;
};
struct Frame { uint8_t* rgba; size_t width,height,stride,bytes; };
struct Balance {
    double temperature=0,tint=0;
    size_t samples=0;
};
Balance neutralPatch(Frame f,size_t x,size_t y);
struct Stats {
    std::array<uint64_t,256> histogram{};
    double median=0, p99=0, clipped=0, suggestedEV=0;
};
Stats analyze(Frame frame);
std::string serialize(Look look);
Look parse(const std::string& text);
enum class View { Result, Guided, LocalEV };
struct Trace {
    double noise=0,sharp=0,texture=0,clarity=0;
    double input=0, base=0, automatic=0, local=0;
    double shoulder=0, highlights=0, lift=0, contrast=0, output=0;
    std::array<double,3> gains{1,1,1};
    double chroma=0,vibranceFactor=1;
    std::array<uint8_t,3> before{},after{};
};
class GuidedBase;
class DetailField;
class Diagnostics {
    std::shared_ptr<const GuidedBase> guide;
    std::shared_ptr<const DetailField> detailField;
    Look look;
    std::array<double,3> gains{1,1,1};
    size_t width=0,height=0;
    double bias=0;
    friend void process(Frame,Look,Diagnostics*);
public:
    void drawMap(Frame sourceCopy,View view) const;
    Trace inspect(size_t x,size_t y,const uint8_t* original) const;
};
void process(Frame frame, Look look, Diagnostics* snapshot=nullptr);
}
