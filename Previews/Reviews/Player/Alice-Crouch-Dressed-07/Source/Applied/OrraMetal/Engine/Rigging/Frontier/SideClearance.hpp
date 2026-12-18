#pragma once
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace engine::rigging::frontier {

// Clearance needed for a rigid span to pass a moving sphere on a prescribed
// side. Positions are relative to the obstacle, in the frame of the limb.
// The axial direction is the outward normal of the passing lane. The two
// transverse coordinates span the perpendicular plane. All inputs use the
// same length unit.
struct SideClearance {
    struct Site {
        double along, x, y;
    };
    double peak = -std::numeric_limits<double>::infinity();
    void include( Site a, Site b, double radius ) {
        if ( !( radius > 0. ) || !std::isfinite(radius) )
            throw std::invalid_argument( "Invalid clearance radius" );
        const double x = b.x - a.x, y = b.y - a.y, z = b.along - a.along;
        // At squared transverse distance d the spherical section reaches
        // sqrt(r*r - d). Its tangent r - d/(2*r) at d=0 bounds it above.
        // This concave paraboloid has a continuous maximum along the whole
        // segment even as the closest material site changes.
        const double slope = a.x * x + a.y * y + radius * z;
        const double q = x * x + y * y;
        const double t = slope >= 0. ? 0. : -slope >= q ? 1. : -slope / q;
        const double px = a.x + t * x, py = a.y + t * y;
        const double room = radius - (a.along + t * z) - .5 * (px * px + py * py) / radius;
        peak = std::max( peak, room );
    }
    double outward( double anticipation ) const {
        if ( !std::isfinite(anticipation) || anticipation < 0. )
            throw std::invalid_argument( "Invalid approach distance" );
        if ( anticipation == 0. || peak >= anticipation ) return std::max( 0., peak );
        if ( peak <= -anticipation ) return 0.;
        const double rise = peak + anticipation;
        return rise * rise / (4. * anticipation);
    }
    // Open a rigid chain around a fixed socket. The caller supplies
    // the current supports at each trial angle in radians. A rising
    // guard can meet another part of the same obstacle, so evaluate
    // the full interval of each span again after every rotation.
    // The supplied range must stay on the outward branch of the arc.
    static double opening( double lead, double limit, const auto& projected ) {
        if ( !std::isfinite( limit ) || limit < 0. )
            throw std::invalid_argument( "Invalid opening range" );
        const auto initial = projected( 0. );
        const auto shift = initial.outward( lead );
        if ( !( shift > 0. ) || limit == 0. )
            return 0.;
        const double target = initial.peak - shift;
        if ( projected( limit ).peak >= target )
            return limit;
        double low = 0., high = limit;
        // The final palette is float. Avoid a discontinuous handover
        // between constraint sites by resolving to its angular precision.
        while ( high - low > double( std::numeric_limits<float>::epsilon() ) ) {
            const double mid = low + ( high - low ) * .5;
            if ( projected( mid ).peak > target )
                low = mid;
            else
                high = mid;
        }
        return high;
    }

    // The socket stays fixed. Clear by abduction while keeping the direction
    // of the transverse projection and the length of the upper link. The
    // carriage beyond this joint is translated with no axial roll.
    Site swing( Site v, double anticipation, double weight ) const {
        const double dy = outward(anticipation) * std::clamp(weight,0.,1.);
        if ( dy <= 0. ) return v;
        const double plane = v.x*v.x + v.y*v.y;
        if ( !(plane > 0.) ) return v;
        const double length2 = plane + v.along*v.along;
        const double rise = std::min(v.along + dy, std::sqrt(length2));
        const double s = std::sqrt(std::max(0., (length2 - rise*rise) / plane));
        return { rise, s*v.x, s*v.y };
    }
};
} // namespace engine::rigging::frontier
