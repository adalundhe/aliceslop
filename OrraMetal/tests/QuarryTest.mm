#include "Quarry.hpp"
#import <Foundation/Foundation.h>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <vector>

// Filter each array all the way to its last mip, check every channel
// against the independent source mean and two corners against raw data.
int main() {
  @autoreleasepool {
    using namespace orra::quarry;
    std::ifstream in(path, std::ios::binary);
    std::vector<Bytef> raw(12 + layers * (bytes * 2 + 16));
    assert(in.read(reinterpret_cast<char *>(raw.data()), raw.size()) &&
           in.peek() == EOF);
    double mean[layers * 2][4] = {};
    unsigned index = 0;
    unpack(raw.data(), raw.size(), [&](size_t i, size_t plane, const Bytef *p) {
      assert(2 * i + plane == index);
      uint64_t sums[4] = {};
      for (size_t s = 0; s < bytes; s += 4)
        for (size_t c = 0; c < 4; ++c)
          sums[c] += p[s + c];
      for (size_t c = 0; c < 4; ++c)
        mean[index][c] = double(sums[c]) / (bytes / 4);
      ++index;
    });
    assert(index == 2 * layers);
    auto reject = [&](size_t bad, size_t length) {
      bool caught = false;
      raw.at(bad) ^= 1;
      try {
        unpack(raw.data(), length,
               [](size_t, size_t, const Bytef *) { assert(false); });
      } catch (const std::runtime_error &) {
        caught = true;
      }
      raw.at(bad) ^= 1;
      assert(caught);
    };
    reject(0, raw.size());
    reject(23, raw.size());
    reject(bytes, raw.size());
    reject(raw.size() - 1, raw.size());
    reject(1, raw.size() - 1);
    id<MTLDevice> gpu = MTLCreateSystemDefaultDevice();
    assert(gpu);
    id<MTLCommandQueue> queue = [gpu newCommandQueue];
    Surfaces atlas;
    atlas.load(gpu, queue);
    NSError *err = nil;
    auto lib = [gpu newLibraryWithSource:[NSString stringWithUTF8String:R"(
#include <metal_stdlib>
using namespace metal;
kernel void taps(texture2d_array<float,access::read> c [[texture(45)]],
                 texture2d_array<float,access::read> n [[texture(46)]],
                 device float4* data [[buffer(0)]],uint i [[thread_position_in_grid]]){
    data[6*i]=c.read(uint2(0),i,0);
    data[6*i+1]=n.read(uint2(0),i,0);
    data[6*i+2]=c.read(uint2(1023),i,0);
    data[6*i+3]=n.read(uint2(1023),i,0);
    data[6*i+4]=c.read(uint2(0),i,10);
    data[6*i+5]=n.read(uint2(0),i,10);
}
)"]
                                 options:nil
                                   error:&err];
    if (!lib) {
      NSLog(@"%@", err);
      return 1;
    }
    auto program = [gpu
        newComputePipelineStateWithFunction:[lib newFunctionWithName:@"taps"]
                                      error:&err];
    assert(program);
    auto samples = [gpu newBufferWithLength:sizeof(float) * 4 * layers * 6
                                    options:MTLResourceStorageModeShared];
    auto cmd = [queue commandBuffer];
    auto encoder = [cmd computeCommandEncoder];
    [encoder setComputePipelineState:program];
    [encoder setBuffer:samples offset:0 atIndex:0];
    atlas.bind(encoder);
    [encoder dispatchThreads:MTLSizeMake(layers, 1, 1)
        threadsPerThreadgroup:MTLSizeMake(layers, 1, 1)];
    [encoder endEncoding];
    [cmd commit];
    [cmd waitUntilCompleted];
    assert(cmd.status == MTLCommandBufferStatusCompleted);
    auto *out = static_cast<const float *>(samples.contents);
    double worst = 0;
    unpack(raw.data(), raw.size(), [&](size_t i, size_t plane, const Bytef *p) {
      for (size_t c = 0; c < 4; ++c) {
        auto sample = [&](int j) {
          return 255. * out[4 * (i * 6 + j * 2 + plane) + c];
        };
        assert(std::abs(sample(0) - p[c]) < .001);
        assert(std::abs(sample(1) - p[bytes - 4 + c]) < .001);
        double delta = std::abs(sample(2) - mean[i * 2 + plane][c]);
        assert(std::isfinite(delta) && delta < 4);
        worst = std::max(worst, delta);
      }
    });
    std::printf(
        "%zu layers. First and last texel match. Mip 10 maximum mean error "
        "%.4f/255. Bad header, UUID, both planes and extent rejected.\n",
        layers, worst);
  }
}
