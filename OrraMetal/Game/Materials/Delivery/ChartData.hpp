#pragma once
#include "Game/Materials/Delivery/Paired.hpp"
#include "Engine/Persistence/Frontier/Sha256.hpp"
#include "Game/Environment/StockBook.hpp"

namespace game::orra::foundry::plates {
namespace ck = engine::cooker;
using Id = engine::core::Uuid;
using Plane = ::orra::print::Bytes;
using Record = ::orra::stockroom::Record;
using Master = ::orra::stockroom::Master;
using Pixel = std::array<uint8_t,4>;
using Buffers = std::array<Plane,2>;
namespace shared = ::orra::stockroom::paired;
using Pyramid = shared::Layers;
using View = shared::PairedChart;

inline void need(bool ok, const std::string& why) {
    if (!ok) throw std::runtime_error(why);
}

// Native Master stores colour as sRGBA8 and section/roughness as two
// little-endian unorm16 values. ORCK stores four bytes for each plane.
// The second plane is reinterpreted as RG16Unorm at texture upload.
inline constexpr std::array<std::string_view,2> roles{
    "stock/pigment-coverage-srgba8", "stock/section-roughness-rg16le"
};
// Stable independent names for the stream and both printed planes.
// The labels bind the layout of the second plane (RG16 rather than
// the course chart's relief, roughness and material matrix).
inline Id label(Id id, std::string_view role) {
    ::engine::persistence::frontier::Sha256 h;
    const uint64_t count=role.size();
    h.update(&count,sizeof(count));
    h.update(role.data(), count);
    h.update(id.bytes.data(),id.bytes.size());
    const auto d=h.finalize();
    Id result{};
    auto& b=result.bytes;
    std::copy_n(d.begin(), b.size(), b.begin());
    b[6]=(b[6]&15u)|128u;
    b[8]=(b[8]&63u)|128u;
    return result;
}
inline shared::Keys labels(Id id) {
    shared::Keys result{id,label(id,"stock/paired-material"),{label(id,roles[0]),label(id,roles[1])},{}};
    shared::validateKeys(result);
    return result;
}
} // namespace game::orra::foundry::plates
