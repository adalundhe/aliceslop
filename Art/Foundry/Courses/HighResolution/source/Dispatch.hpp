#pragma once
#include "Stone.hpp"
#include "Organic.hpp"
#include <variant>

namespace orra::section {
namespace street {
inline bool organic( unsigned slot ) {
    return slot==15u || slot==31u;
}
} // namespace street

// The Maya command chooses the template once per chart. Centre checks
// use the same physical stock and dispatch, independent of the host.
class Registered {
    using Source=std::variant<Stone,Organic>;
    const Source plate;
public:
    Registered( const Spec& spec,unsigned slot )
        : plate( street::organic(slot) ? Source(std::in_place_type<Organic>,spec,slot)
                                      : Source(std::in_place_type<Stone>,spec,slot) ) {}
    Signal sample( float xMm,float yMm ) const {
        return std::visit([&](const auto& q) { return q.sample(xMm,yMm); },plate);
    }
};
} // namespace orra::section
