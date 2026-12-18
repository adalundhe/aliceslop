#pragma once
#include "Game/Characters/Nell/Nell.hpp"
#include <algorithm>
#include <array>
#include <stdexcept>

namespace orra {
// Dress the original Blender curves once. Each follower has its own
// fixed follicle, span, roll and taper between adjacent live guides.
// The bias is in the head frame, signed outward from the canthus.
inline std::vector<LashSeed> dressLashes(const Nell &nell) {
  using List = std::vector<unsigned>;
  std::array<List, 4> margin;
  auto centre = [&](unsigned shaft, int row) {
    V3 p{};
    for (unsigned id : nell.lashes.at(shaft).row[row]) {
      const auto &v = nell.mesh.vertices.at(id);
      if (v.p.w != 14 || v.c.w != -2)
        throw std::logic_error("Missing posed lash section");
      p += .25f * v.p.xyz;
    }
    return p;
  };
  for (unsigned i = 0; i < nell.lashes.size(); ++i) {
    const auto at = centre(i, 0), tip = centre(i, 4);
    margin[2 * (at.y < 0) + (at.z > tip.z)].push_back(i);
  }
  std::vector<LashSeed> seeds;
  seeds.reserve(404);
  for (unsigned row = 0; row < 4; ++row) {
    auto &line = margin[row];
    const bool low = row & 1;
    const float sign = row >= 2 ? -1.f : 1.f;
    const float up = low ? -1.f : 1.f;
    if (line.size() != (low ? 27u : 54u))
      throw std::logic_error("Incomplete lash margin");
    std::sort(line.begin(), line.end(), [&](unsigned a, unsigned b) {
      return sign * centre(a, 0).y < sign * centre(b, 0).y;
    });
    // Per-margin deterministic sampling. A camera cut, pose or
    // draw frequency must never reseed the distribution.
    unsigned state = 0x66ab419u + row * 0x91e0da5u;
    auto sample = [&]() {
      state ^= state << 13;
      state ^= state >> 17;
      state ^= state << 5;
      return float(state >> 8) * (1.f / 16777216.f);
    };
    // The upper and lower distribution envelopes follow different paths
    // along the margin. Thin them at the corners, with a denser upper
    // row towards the outer third and a shorter lower row. Sample by
    // actual distance along the margin. Retain the original guides.
    std::array<float, 54> gap{};
    std::array<unsigned, 54> fill{};
    for (unsigned i = 0; i + 1 < line.size(); ++i)
      gap[i] = simd_distance(centre(line[i], 0), centre(line[i + 1], 0));
    float length = 0.f;
    for (float width : gap)
      length += width;
    float cursor = 0.f;
    for (unsigned j = 0; j + 1 < line.size(); j++) {
      const float w = gap[j];
      const float u = (cursor + .5f * w) / length;
      cursor += w;
      const float centre = low ? .392f : .59f;
      const float d = (u - centre) / (low ? .245f : .325f);
      const float envelope = (low ? .22f : .31f) + expf(-.5f * d * d);
      gap[j] *= envelope * (.59f + .80f * sample());
    }
    for (unsigned f = 0; f < (low ? 49u : 72u); ++f) {
      unsigned largest = 0;
      for (unsigned i = 1; i + 1 < line.size(); ++i)
        if (gap[i] * (1 + fill[largest]) > gap[largest] * (1 + fill[i]))
          largest = i;
      ++fill[largest];
    }
    // Occasionally isolate a shaft, otherwise share its direction with
    // a few adjacent follicles. Span, density, tilt and tip profile
    // persist when a moving lid reveals the back of this row.
    unsigned end = 0, leader = 0;
    float gather = 0, lean = 0, lift = 0, phase = 0;
    for (unsigned i = 0; i < line.size(); ++i) {
      if (i == end) {
        const unsigned span =
            sample() < .29f ? 1u : 2u + unsigned(sample() * (low ? 2.6f : 5.f));
        end = std::min(unsigned(line.size()), i + span);
        leader = line[i + unsigned(sample() * (end - i))];
        gather = (end - i > 1) ? .72f + .26f * sample() : 0.f;
        lean = (sample() - .46f) * (low ? .099f : .135f);
        phase = .81f + .30f * sample();
        lift = (sample() - .48f) * (low ? .049f : .092f);
      }
      const auto source = line[i];
      const float u = (i + .5f) / line.size();
      const float fan = sinf(u * 2.65f);
      const auto at = centre(source, 0);
      const float reach = simd_distance(centre(source, 4), at);
      // Preserve every primary shaft. The thin companions converge
      // in small groups with occasional longer, separated tips.
      auto append = [&](LashSeed s, bool primary) {
        // Live guides remain intact. Their unmodified positions
        // supply collision, shadow and the follicle's direction.
        s.leader = leader;
        s.gathering =
            (source == leader ? 0.f : gather * (primary ? .94f : .99f));
        const float sweep = low ? -.045f : .074f;
        s.spread =
            sign * (lean + reach * (sweep * u * u + .055f * (sample() - .45f)));
        s.lift = up * (lift + reach * (low ? .025f : .046f) * sample());
        // Fine, shorter lateral follicles leave the corner open.
        const float outer = std::clamp((u - .73f) / .27f, 0.f, 1.f);
        const float arc = sample(), pitch = sample(), bend = sample();
        // A sparse set of immature shafts within the longer fan.
        // The tuft directions vary independently from the length.
        const float gap = arc < (low ? .31f : .185f) ? .54f + .27f * bend : 1.f;
        // Fractional membership in the parent clump is independent of
        // the strand's age, azimuth and lateral root displacement.
        s.style.x *= phase;
        s.style.x *= gap * (.82f + .27f * arc) *
                     (1.f - outer * outer * (.205f + .30f * sample()));
        s.style.z += up * reach * ((pitch - .51f) * .235f + .07f * fan);
        s.style.w += sign * reach * (bend - .52f) * (low ? .32f : .276f);
        s.gathering *= .78f + .21f * arc;
        const float thick =
            primary ? .92f + .16f * sample() : .903f + .16f * sample();
        s.width =
            std::clamp(thick * s.width * (1.f - .47f * outer), .414f, 1.f);
        s.uptake *= low ? .61f : .88f;
        s.lift += up * (low ? .047f : .024f) * reach * (1.f - outer);
        seeds.push_back(s);
      };
      append({source,
              source,
              1.f,
              .34f + .25f * sample(),
              {1, 0, 0, 0},
              {},
              0,
              0,
              0,
              0},
             true);
      for (unsigned j = 0; j < fill[i]; ++j) {
        const bool shortHair = sample() < (low ? .45f : .26f);
        const auto other = line[i + 1];
        const float adjacent =
            (j + .76f + .48f * sample()) / (float(fill[i]) + 1.f);
        const float tip =
            shortHair ? .59f + .35f * sample() : .80f + .31f * sample();
        const float radius = (shortHair ? .48f : .65f) + .21f * sample();
        const float curl =
            up * reach * (.025f + fan * (.26f * sample() - .093f));
        const float skew = sign * reach * (.14f * sample() - .042f + .053f * u);
        // Offsets in cm across the upper or lower section.
        const float seat =
            up * (shortHair ? -.021f : .017f) * (low ? .72f : 1.f);
        const V4 root = {.008f + sample() * .012f,
                         sign * (.009f * sample() - .0045f),
                         seat * (.7f + .61f * sample()), 0.f};
        append({source,
                other,
                radius,
                .24f + .33f * sample(),
                {tip, adjacent, curl, skew},
                root,
                0,
                0,
                0,
                0},
               false);
      }
    }
  }
  if (seeds.size() != 404)
    throw std::logic_error("Incomplete eyelash population");
  return seeds;
}
} // namespace orra
