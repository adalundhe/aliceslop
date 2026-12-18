#pragma once
#include <cstdint>
namespace orra::biotic {
// Wire values match Conditions.json. Zero expresses missing evidence.
enum class Kind : uint8_t { unknown, registeredhost, selectside, originalstock, hostcategory, unverifiedplane, placedface, selectstate, plate, bed };
enum class Driver : uint8_t { unknown, mossLichen, growthSupport, attachedMarine };
enum class Anchor : uint8_t { unknown, pocket, ledge, crevice, exterior, seep, bank, frond };
enum class Exposure : uint8_t { unknown, damp, aboveSplash, seeping, intermittent, upperTide, tide };
enum class Family : uint8_t { unknown, masonry, lime, mineral, earth, wood, plant };
enum class Sign : uint64_t {
    damp = uint64_t{1} << 0,
    shelter = uint64_t{1} << 1,
    joint = uint64_t{1} << 2,
    adjoiningWood = uint64_t{1} << 3,
    shade = uint64_t{1} << 4,
    reveal = uint64_t{1} << 5,
    dry = uint64_t{1} << 6,
    fold = uint64_t{1} << 7,
    seam = uint64_t{1} << 8,
    bend = uint64_t{1} << 9,
    corner = uint64_t{1} << 10,
    formerlyWet = uint64_t{1} << 11,
    deadWood = uint64_t{1} << 12,
    overlapped = uint64_t{1} << 13,
    litter = uint64_t{1} << 14,
    chips = uint64_t{1} << 15,
    fallen = uint64_t{1} << 16,
    freeEdge = uint64_t{1} << 17,
    decay = uint64_t{1} << 18,
    adjoiningStone = uint64_t{1} << 19,
    wetNeighbour = uint64_t{1} << 20,
    dressed = uint64_t{1} << 21,
    stored = uint64_t{1} << 22,
    clearOfWear = uint64_t{1} << 23,
    porous = uint64_t{1} << 24,
    clearOfStream = uint64_t{1} << 25,
    sun = uint64_t{1} << 26,
    bark = uint64_t{1} << 27,
    openAir = uint64_t{1} << 28,
    earthHeld = uint64_t{1} << 29,
    untreated = uint64_t{1} << 30,
    mature = uint64_t{1} << 31,
    crevice = uint64_t{1} << 32,
    adjacentFrond = uint64_t{1} << 33,
    brackish = uint64_t{1} << 34,
    commissioned = uint64_t{1} << 35,
 };
constexpr uint64_t bit(Sign s) {return static_cast<uint64_t>(s);}
constexpr uint64_t allSigns=(uint64_t{1}<<36)-1;
constexpr bool has(uint64_t flags,Sign s){return (flags&bit(s))!=0;}
constexpr uint8_t familyFlag(Family f){const unsigned v=unsigned(f);return v && v<=unsigned(Family::plant)?uint8_t(1u<<(v-1)):0;}
} // namespace orra::biotic
