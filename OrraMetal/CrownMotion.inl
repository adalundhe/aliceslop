// A contact patch in the supported hair. The fitted courses follow the
// combed mass above the ear. The cross connections represent shorter,
// steeper fibres which emerge between those courses. Head-space cm.
// No camera state, gesture selection or simulation time is needed here.
template <class Profile> class CrownMotion {
	static constexpr float dt = SimulationTick;
	struct Node {
		V3 offset{}, velocity{}, shear{};
		float pressure{};
	} state[CrownRows][CrownLanes]{};
	bool awake = false;

	static V3 limited( V3 p, float r ) {
		auto d = simd_length_squared( p );
		return d > r * r ? p * ( r / std::sqrt( d ) ) : p;
	}

public:
	static V3 rest( int j, int i, float direction ) {
		const float y = direction > 0.f ? -Profile::left[j][i] : Profile::right[j][i];
		const auto shape = Profile::surface();
		return V3{ shape.bounds.y - shape.pitch * i, y, shape.lower + shape.pitch * j };
	}

	void step( const TemplePose& pose, const TemplePose& prev, bool reset, float wet, CrownLoad& field,
			   float direction ) {
		if ( reset )
			*this = {};
		field = {};
		const auto shape = Profile::surface();
		bool close = false;
		nail::Plate plates[5]{}, old[5]{};
		for ( int d = 0; d < 5; d++ ) {
			const V4 pad = pose.finger[d], knuckle = pose.knuckle[d];
			const auto axis = pose.axis[d];
			auto& p = plates[d];
			p = nail::plate( d, pose.nail[d], pad, axis );
			if ( p.bed.start.w > 0.f && !reset )
				old[d] = nail::plate( d, prev.nail[d], prev.finger[d], prev.axis[d] );
			close |= ( pad.w > 0.f && fingerReach( pad, axis, direction ) > shape.threshold ) ||
					 ( knuckle.w > 0.f &&
					   fingerReach( knuckle, jointSpan( pad, axis, knuckle ), direction ) > shape.threshold ) ||
					 ( p.bed.start.w > 0.f &&
					   ( fingerReach( p.bed.start, p.bed.span, direction ) > shape.threshold ||
						 fingerReach( p.rim.start, p.rim.span, direction ) > shape.threshold ) );
		}
		if ( !close && !awake )
			return;
		V3 disp[CrownRows][CrownLanes]{};
		float normal[CrownRows][CrownLanes]{};
		for ( int j = 0; j < CrownRows; ++j )
			for ( int i = 0; i < CrownLanes; ++i ) {
				auto& n = state[j][i];
				const V3 base = rest( j, i, direction ), point = base + n.offset;
				V3 motion{};
				float mass = 0, depthCm = 0;
				const auto react = [&]( V4 pad, V4 span, V4 prior, V4 then ) {
					if ( pad.w <= 0.f || fingerReach( pad, span, direction ) <= shape.threshold )
						return;
					const V3 q = point - pad.xyz;
					const float inv =
						span.w > 0.f ? span.w : 1.f / std::max( 1.e-5f, span.x * span.x + span.z * span.z );
					const float u = hairClamp( ( q.x * span.x + q.z * span.z ) * inv );
					const V3 p = pad.xyz + u * span.xyz;
					const V3 gap = base - p;
					const float r2 = gap.x * gap.x + gap.z * gap.z;
					if ( r2 >= 3.24f || direction * gap.y < -1.45f )
						return;
					// Average pressure over a course, including the portions
					// between samples. The narrow pad envelope is applied once
					// more at actual filament sites after this solve.
					const float radius = span.w < 0.f ? std::lerp( pad.w, -span.w, u ) : pad.w;
					const float overlap = radius + .29f - direction * gap.y - .39f * r2;
					const float load = hairClamp( overlap / .65f ) * hairClamp( 1.f - r2 / 3.24f );
					if ( load <= 0.f )
						return;
					depthCm = std::max( depthCm, load * std::min( 1.05f, overlap ) );
					if ( prior.w > 0.f && !reset ) {
						const V3 drift = p - ( prior.xyz + u * then.xyz );
						motion += load * limited( V3{ drift.x, 0, drift.z }, .31f );
					}
					mass += load;
				};
				for ( int d = 0; d < 5; ++d ) {
					react( pose.finger[d], pose.axis[d], prev.finger[d], prev.axis[d] );
					if ( plates[d].bed.start.w > 0.f ) {
						const auto& p = plates[d];
						react( p.bed.start, p.bed.span, old[d].bed.start, old[d].bed.span );
						react( p.rim.start, p.rim.span, old[d].rim.start, old[d].rim.span );
					}
					if ( pose.knuckle[d].w > 0.f )
						react( pose.knuckle[d], jointSpan( pose.finger[d], pose.axis[d], pose.knuckle[d] ),
							   prev.knuckle[d], jointSpan( prev.finger[d], prev.axis[d], prev.knuckle[d] ) );
				}
				// A stuck bundle follows the pad until its shear limit. A
				// released section keeps its own residual bend and velocity.
				const float load = std::min( 1.f, mass );
				n.pressure += ( load - n.pressure ) * ( load > n.pressure ? .53f : .092f );
				const float retained = std::lerp( .921f, .992f, n.pressure );
				n.shear = limited( retained * n.shear + motion / std::max( 1.f, mass ),
								   Profile::shear + Profile::wetShear * wet );
				const float spring = Profile::crownSpring + Profile::loadedSpring * n.pressure;
				const V3 target = n.shear + V3{ 0, direction * depthCm, 0 };
				const V3 v = ( n.velocity + dt * spring * ( target - n.offset ) ) /
							 ( 1.f + dt * ( Profile::crownDamping + wet * Profile::wetDamping ) );
				disp[j][i] = n.offset + dt * limited( v, 42.f );
				normal[j][i] = depthCm;
			}
		// Preserve the measured segment lengths before the softer cross
		// connections. Alternate parity and direction to avoid a marching
		// bias as the hand reverses. Do not penalise the resting curvature.
		for ( int pass = 0; pass < 5; ++pass )
			for ( int v = 0; v < CrownRows; ++v )
				for ( int u = 0; u < CrownLanes; ++u ) {
					const int i = pass & 1 ? CrownLanes - 1 - u : u;
					const int j = pass & 1 ? CrownRows - 1 - v : v;
					auto& q = disp[j][i];
					const auto length = [&]( int row, int lane, float stiffness ) {
						auto& b = disp[row][lane];
						const auto span = rest( row, lane, direction ) - rest( j, i, direction );
						const auto line = span + b - q;
						const auto shift =
							.5f * stiffness * line *
							( 1.f - std::sqrt( simd_length_squared( span ) /
											   std::max( .0001f, simd_length_squared( line ) ) ) );
						q += shift;
						b -= shift;
					};
					if ( i )
						length( j, i - 1, Profile::along );
					if ( j )
						length( j - 1, i, Profile::across );
					if ( i && j + 1 < CrownRows )
						length( j + 1, i - 1, Profile::bias );
					if ( i && i + 1 < CrownLanes )
						q += .023f * ( disp[j][i - 1] + disp[j][i + 1] - 2.f * q );
					if ( j && j + 1 < CrownRows )
						q += .014f * ( disp[j - 1][i] + disp[j + 1][i] - 2.f * q );
					const auto& site = state[j][i];
					const float drag = .034f * site.pressure;
					q.x += drag * ( site.shear.x - q.x );
					q.z += drag * ( site.shear.z - q.z );
					q.y += direction * .12f * std::max( 0.f, normal[j][i] - direction * q.y );
				}
		awake = false;
		for ( int j = 0; j < CrownRows; ++j )
			for ( int i = 0; i < CrownLanes; ++i ) {
				auto& n = state[j][i];
				const auto movement = limited( disp[j][i] - n.offset, .153f );
				n.velocity = movement / dt;
				n.offset += movement;
				field.shift[j][i] = simd_make_float4( n.offset, n.pressure );
				awake |= simd_length_squared( n.offset ) + simd_length_squared( n.shear ) > 1.e-8f ||
						 n.pressure > 1.e-4f || simd_length_squared( movement ) > 1.e-8f;
			}
		if ( awake || close )
			field.bounds = shape.bounds;
		else {
			field = {};
			*this = {};
		}
	}
	void visit( const auto& add ) const {
		add( awake );
		auto triple = [&]( V3 v ) {
			add( v.x );
			add( v.y );
			add( v.z );
		};
		for ( const auto& row : state )
			for ( const auto& n : row ) {
				triple( n.offset );
				triple( n.velocity );
				triple( n.shear );
				add( n.pressure );
			}
	}
};
