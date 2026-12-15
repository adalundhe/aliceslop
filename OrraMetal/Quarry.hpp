#pragma once
#include "Resources/Generated/Quarry.hpp"
#include <array>
#include <cstring>
#include <stdexcept>
#include <zlib.h>
#ifdef __OBJC__
#import <Metal/Metal.h>
#endif

namespace orra::quarry {
inline constexpr auto path = "Art/Foundry/Quarry.orra";
inline constexpr size_t side = 1024, bytes = side * side * 4;
inline constexpr size_t layers = resources::Quarry::all.size();
static_assert(layers == 6 && resources::Quarry::Dressed.data.slot == 0 &&
              resources::Quarry::RiverWall.data.slot == 1 &&
              resources::Quarry::Countess.data.slot == 2 &&
              resources::Quarry::Japanned.data.slot == 3 &&
              resources::Quarry::Stock.data.slot == 4 &&
              resources::Quarry::Track.data.slot == 5);
// Two 8-bit, linear arrays. The first carries relative pigment and
// cavity. The second carries the tangent normal, roughness and finish.
// Keep colour conversion out of the material data and away from normals.
template <class Accept>
void unpack(const void *data, size_t size, Accept accept) {
  auto require = [](bool pass) {
    if (!pass)
      throw std::runtime_error(
          "Missing, changed or damaged architectural surface library");
  };
  require(data && size == 12 + layers * (16 + 2 * bytes));
  const auto *p = static_cast<const Bytef *>(data);
  uint32_t header[3];
  std::memcpy(header, p, sizeof header);
  require(header[0] == 0x31595251 && header[1] == side && header[2] == layers);
  p += 12;
  for (size_t i = 0; i < layers; ++i) {
    const auto &item = resources::Quarry::all[i];
    require(!std::memcmp(p, item.uuid.bytes.data(), 16) && item.data.slot == i);
    p += 16;
    require(crc32(0, p, 2 * bytes) == item.data.crc);
    p += 2 * bytes;
  }
  // Do not publish a partial library on a late checksum failure.
  p = static_cast<const Bytef *>(data) + 12;
  for (size_t i = 0; i < layers; ++i) {
    p += 16;
    for (size_t plane = 0; plane < 2; ++plane) {
      accept(i, plane, p);
      p += bytes;
    }
  }
}
#ifdef __OBJC__
class Surfaces {
  id<MTLTexture> colours = nil;
  id<MTLTexture> slopes = nil;

public:
  void load(id<MTLDevice> gpu, id<MTLCommandQueue> queue) {
    auto *blob =
        [NSData dataWithContentsOfFile:[NSString stringWithUTF8String:path]
                               options:NSDataReadingMappedIfSafe
                                 error:nullptr];
    MTLTextureDescriptor *d = [MTLTextureDescriptor
        texture2DDescriptorWithPixelFormat:MTLPixelFormatRGBA8Unorm
                                     width:side
                                    height:side
                                 mipmapped:YES];
    d.textureType = MTLTextureType2DArray;
    d.arrayLength = layers;
    d.storageMode = MTLStorageModeShared;
    d.usage = MTLTextureUsageShaderRead;
    id<MTLTexture> c = [gpu newTextureWithDescriptor:d];
    id<MTLTexture> n = [gpu newTextureWithDescriptor:d];
    if (!(c && n))
      throw std::runtime_error("Architectural textures unavailable");
    c.label = @"Quarry colour and cavity";
    n.label = @"Quarry relief and finish";
    unpack(blob.bytes, blob.length,
           [&](size_t layer, size_t plane, const Bytef *pixels) {
             [(plane == 0 ? c : n)
                 replaceRegion:MTLRegionMake2D(0, 0, side, side)
                   mipmapLevel:0
                         slice:layer
                     withBytes:pixels
                   bytesPerRow:4 * side
                 bytesPerImage:bytes];
           });
    id<MTLCommandBuffer> cmd = [queue commandBuffer];
    id<MTLBlitCommandEncoder> blit = [cmd blitCommandEncoder];
    if (!blit)
      throw std::runtime_error("Architectural mip encoder unavailable");
    [blit generateMipmapsForTexture:c];
    [blit generateMipmapsForTexture:n];
    [blit endEncoding];
    [cmd commit];
    [cmd waitUntilCompleted];
    if (cmd.status != MTLCommandBufferStatusCompleted ||
        c.mipmapLevelCount != 11 || n.mipmapLevelCount != 11)
      throw std::runtime_error("Architectural mip generation failed");
    colours = c;
    slopes = n;
  }
  template <class Encoder> void bind(Encoder encoder) const {
    [encoder setTexture:colours atIndex:45];
    [encoder setTexture:slopes atIndex:46];
  }
  void bindTown(id<MTLRenderCommandEncoder> encoder) const {
    [encoder setFragmentTexture:colours atIndex:45];
    [encoder setFragmentTexture:slopes atIndex:46];
  }
};
#endif
} // namespace orra::quarry
