// The pleats are already present in the dry ORR2 mesh. Solve offsets of
// that hanging shape, in the seat frame, rather than replacing it with a
// skirt of revolution. Each column runs from the waist to the train.
struct Skirt {
	static constexpr int columns = 16, count = 3 * columns;
	struct Fold {
		V3 offset{}, velocity{};
	} fold[count];
	float spin = 0;
	physics::cloth::HangingCarrier support;
	static constexpr float shape = 58.f, warp = 88.f;

	// Radial clearance in cm, fitted to the innermost folds in each
	// 22.5-degree sector. Front and rear are very different at the hem.
	static constexpr float lining[count] = { 16, 16, 17, 17, 24, 25, 23, 23, 24, 23, 20, 19, 19, 20, 18, 15,
											 11, 14, 14, 17, 18, 29, 30, 29, 30, 21, 21, 16, 16, 17, 16, 13,
											 16, 20, 21, 21, 26, 35, 39, 39, 38, 29, 26, 20, 22, 19, 21, 17 };

	void solve( Rig& rig, FVector v, FVector dv, float rate, bool reset, const DressStudy* dress = nullptr ) {
		const auto& b0 = rig.bones[0];
		const V3 c0 = b0.columns[0].xyz, c1 = b0.columns[1].xyz, c2 = b0.columns[2].xyz, t0 = b0.columns[3].xyz;
		const M4 seat =
			simd_matrix( V4{ c0.x, c1.x, c2.x, 0.f }, V4{ c0.y, c1.y, c2.y, 0.f }, V4{ c0.z, c1.z, c2.z, 0.f },
						 V4{ -simd_dot( c0, t0 ), -simd_dot( c1, t0 ), -simd_dot( c2, t0 ), 1.f } );
		V3 hip[2], thighMid[2], knee[2], ankle[2], shoe[2][4];
		for ( int i = 0; i < 2; ++i ) {
			const float y = i ? 8.8f : -8.8f;
			const auto joint = [&]( int j, V4 bind ) {
				return simd_mul( seat, simd_mul( rig.bones[9 + i * 3 + j], bind ) ).xyz;
			};
			hip[i] = joint( 0, V4{ 0, y, 86, 1 } );
			thighMid[i] = joint( 0, V4{ 0, y, 62, 1 } );
			knee[i] = joint( 1, V4{ 1.2f, y, 49.3f, 1 } );
			ankle[i] = joint( 2, V4{ -.8f, y, 10, 1 } );
			shoe[i][0] = joint( 1, V4{ -.6f, y, 29, 1 } );
			shoe[i][1] = joint( 2, V4{ -3, y, 5, 1 } );
			shoe[i][2] = joint( 2, V4{ 10, y, 4.5f, 1 } );
			shoe[i][3] = joint( 2, V4{ 17, y, 3.5f, 1 } );
			// Posed ORR2 support occupies only the loaded side. The
			// upper sole, cuff and outer folds remain independent.
			const float load = float( ease( ( knee[i].z - 60.f ) / 12.f ) );
			// Keep the extension of each segment signed. A raised knee can
			// pass above the hip, and its bent shin faces forwards and down.
			// Reusing the upper normal for the shin lifts a panel through the knee.
			const V3 path = knee[i] - hip[i], shank = knee[i] - shoe[i][0];
			const float run = simd_length( path.xy );
			const V3 front = run > .0001f ? V3{ path.x / run, path.y / run, 0.f } : V3{ 1, 0, 0 };
			const auto unit = [&]( V3 v ) {
				return simd_length_squared( v ) > .0001f ? simd_normalize( v ) : front;
			};
			const V3 thigh = unit( front * ( -float( path.z ) ) + V3{ 0.f, 0.f, run } );
			const V3 lower = unit( front * float( shank.z ) - V3{ 0.f, 0.f, simd_dot( front, shank ) } );
			const V3 bisector = unit( thigh + lower );
			const auto attach = [&]( unsigned j, V3 center, float radius, V3 axis ) {
				const ClothSupport pad =
					load > 0.f ? ClothSupport{ center, radius, axis, load } : ClothSupport{};
				pad.store( rig.skirt, 3 * i + j );
			};
			// Loaded ORR2 ring front 7.6 cm, including tissue. Leave
			// textile clearance over the extended middle of the thigh.
			attach( 0, thighMid[i], 8.55f, thigh );
			attach( 1, knee[i], 7.2f, bisector );
			attach( 2, joint( 1, V4{ 0, y, 37, 1 } ), 8.8f, lower );
		}
		const auto direction = [&]( FVector a ) {
			return simd_mul( seat, V4{ float( a.X ), float( a.Y ), 0, 0 } ).xyz;
		};
		const V3 travel = direction( v ), impulse = direction( dv );
		const auto wind = rig.surface().local.windMps * 100.f;
		// A short takeoff can have very little horizontal speed.
		// Derive the coupling rate from the upper span's existing
		// restoration and the two neighboring warp links.
		static const float frequency = std::sqrt( physics::gravityCmS2 / 20.f + shape + 2.f * warp );
		const auto belt = support.sample( rig.bones[0], rig.position.z, 90.f, frequency, tick, reset );
		const auto air = direction( local( FVector( wind.x, wind.y, 0 ), rig.yaw ) ) + belt.up * wind.z;
		const auto uptake = rig.clothWater();
		const float angularImpulse = reset ? 0 : rate - spin;
		spin = rate;
		if ( reset )
			for ( auto& f : fold )
				f = {};
		// Project the segment extrema in each vertical band once. The
		// knee row includes the raised ankle as the shin folds back.
		struct Band {
			V3 upper, lower;
			float upperRadius, lowerRadius;
		};
		// Both contact and tension use the same 16 radial directions.
		static const auto axes = [] {
			std::array<V3, columns> table;
			for ( int c = 0; c < columns; ++c ) {
				const float angle = c * float( M_PI / 8 );
				table[c] = { cosf( angle ), sinf( angle ), 0 };
			}
			return table;
		}();
		// Two diagonals per panel between free rows. Build the shared
		// rest chord once, then visit each pair only once per pass.
		struct Tie {
			int a, b;
			V3 chord;
			float slackCm;
		};
		static const auto ties = [] {
			std::array<Tie, 4 * columns> table;
			int k = 0;
			for ( int i = 0; i < count - columns; ++i ) {
				const int c = i % columns;
				for ( int side : { -1, 1 } ) {
					const int j = i - c + columns + ( c + side + columns ) % columns;
					V3 rest = ( axes[j % columns] - axes[c] ) * ( .5f * ( lining[i] + lining[j] ) );
					rest.z = -20.f;
					table[k++] = { i, j, rest, 1.06f * simd_length( rest ) };
				}
			}
			return table;
		}();
		std::array<physics::cloth::SupportTravel::Local, columns> carrier;
		for ( int c = 0; c < columns; ++c ) {
			// A body-only pose fixture has no sewn waist. Use the
			// projected pivot alone until a physical cut is attached.
			const float radius = dress ? dress->warp.radius( c ) : 0.f;
			carrier[c] = belt.at( axes[c].xy * radius );
		}
		// Transport only panels that actually bend over a raised thigh.
		// The fitted section has centimetres of cloth, not separately
		// inflated cylinders at each of the three elevations.
		std::array<V2, count> wrapped{};
		std::array<float, columns> bearing{}, coupled{};
		std::array<V3, count> chord{};
		if ( dress ) {
			constexpr float halfLane = .195090322f; // sin(pi/16)
			for ( int c = 0; c < columns; ++c ) {
				const auto n = axes[c];
				const V3 side{ -n.y, n.x, 0 };
				const float waist = dress->warp.radius( c );
				const float slip = simd_dot( side, fold[c].offset );
				const auto& cut = dress->warp;
				physics::cloth::HangingSection<14> profile;
				const auto part = [&]( V3 center, float radius ) {
					const float front = simd_dot( n, center );
					if ( front <= waist )
						return;
					// The projected out-of-sector area tends to zero at
					// the edge. A leg in the next panel applies no load.
					const float across = std::abs( simd_dot( side, center ) - slip ) - front * halfLane;
					const float pad = radius + .85f;
					if ( across >= pad )
						return;
					const float coverage = float( ease( 1.f - across / pad ) );
					if ( coverage > 0.f )
						profile.add( V2{ waist + ( front - waist ) * coverage, center.z }, pad * coverage );
				};
				for ( int i = 0; i < 2; ++i ) {
					// ORR2 leg stations. Extra cloth allowance belongs
					// to the contact, not the underlying limb shape.
					part( thighMid[i], 8.f );
					part( knee[i], 6.1f );
					part( shoe[i][0], 9.6f );
					part( ankle[i], 7.3f );
					part( shoe[i][1], 6.4f );
					part( shoe[i][2], 6.4f );
					part( shoe[i][3], 5.f );
				}
				const std::array<float, 3> lengths{ cut.span( c ).lengthCm, cut.span( c + columns ).lengthCm,
													cut.span( c + 2 * columns ).lengthCm };
				const auto sites = profile.map( V2{ waist, 90.f }, lengths );
				for ( int r = 0; r < 3; ++r ) {
					const int i = c + columns * r;
					wrapped[i] = sites[r] - cut.span( i ).station;
				}
				// A normal hanging bend already has 8 cm of available
				// lift. Transfer to constrained wrap before the usual
				// 16 cm shortening stop, so the upper fold may crest.
				bearing[c] = float( ease( ( wrapped[c].y - 8.f ) / 8.f ) );
			}
			// Span the notch between neighboring loaded sections by
			// their physical chord. Never bridge an open side.
			const auto local = wrapped;
			for ( int c = 0; c < columns; ++c ) {
				const int before = ( c + columns - 1 ) % columns, after = ( c + 1 ) % columns;
				const float bridge = std::min( bearing[before], bearing[after] );
				coupled[c] = std::max( bearing[c], bridge );
				if ( bridge <= bearing[c] )
					continue;
				const float share = ( bridge - bearing[c] ) / bridge;
				for ( int r = 0; r < 3; ++r ) {
					const int k = r * columns;
					V2 a = local[k + before] + dress->warp.span( k + before ).station;
					V2 b = local[k + after] + dress->warp.span( k + after ).station;
					V2 mid = .5f * ( a + b );
					mid.x *= simd_dot( axes[c], axes[before] );
					wrapped[k + c] += share * ( mid - dress->warp.span( k + c ).station - local[k + c] );
				}
			}
		}
		// Register the crosswise chord once for all stretch passes.
		// Unloaded folds preserve their fitted resting stiffness.
		std::array<float, count> weft{};
		std::array<float, columns> draw{};
		for ( int c = 0; c < columns; ++c ) {
			const int right = ( c + 1 ) % columns;
			const float pull = std::max( coupled[c], coupled[right] );
			draw[c] = std::max( draw[c], pull );
			draw[right] = std::max( draw[right], pull );
			if ( pull == 0.f )
				continue;
			for ( int r = 0; r < 3; ++r ) {
				const int i = r * columns + c, j = r * columns + right;
				const auto a = dress->warp.span( i ).station, b = dress->warp.span( j ).station;
				chord[i] = axes[right] * b.x - axes[c] * a.x + V3{ 0, 0, b.y - a.y };
				weft[i] = 1.15f * simd_length( chord[i] );
			}
		}
		const float travelLift = float( ease( ( rig.speed - 480.f ) / 220.f ) );
		static const float fallDecay = std::exp( -tick * 15.f );
		const float curledSide[2] = { float( ease( ( knee[0].z - 61.f ) / 11.f ) ),
									  float( ease( ( knee[1].z - 61.f ) / 11.f ) ) };
		Fold next[count];
		float contact[count];
		for ( int row = 0; row < 3; ++row ) {
			const float drop = 20.f * ( row + 1 ), hanging = drop / 60.f;
			const float z = 90.f - drop;
			const float lo = z - ( row == 2 ? 7.f : 10.f );
			const float hi = z + 11.f;
			const float wet = uptake[row + 1];
			const float gravityShape = physics::gravityCmS2 / drop + shape;
			const float dragCoeff = .00065f / ( 1.f + 1.28f * wet );
			const float invDamp = 1.f / ( 1.f + tick * ( 18.f - 7.f * hanging + 7.5f * wet ) );
			Band band[2];
			for ( int side = 0; side < 2; ++side ) {
				const auto k = knee[side];
				const float thigh = std::clamp( ( lo - k.z ) / std::max( 1.f, hip[side].z - k.z ), 0.f, 1.f );
				const float height = std::max( 1.f, k.z - ankle[side].z );
				const float upper = std::clamp( ( k.z - hi ) / height, 0.f, 1.f );
				const float lower = std::clamp( ( k.z - lo + ( row == 1 ? 7.f : 0.f ) ) / height, 0.f, 1.f );
				const auto top = k + ( hip[side] - k ) * thigh;
				const float shell = 7.9f + 3.4f * thigh;
				band[side] = { top + ( ankle[side] - k ) * upper, top + ( ankle[side] - k ) * lower, shell,
							   shell + 2.7f * lower };
			}
			for ( int c = 0; c < columns; ++c ) {
				const int i = row * columns + c;
				const V3 out = axes[c], tangent{ -out.y, out.x, 0 };
				const float radius = lining[i];
				const auto& f = fold[i];
				const auto above = row ? fold[i - columns].offset : V3{};
				const auto below = row == 2 ? f.offset : fold[i + columns].offset;
				const auto left = fold[c ? i - 1 : i + 15].offset;
				const auto right = fold[c < 15 ? i + 1 : i - 15].offset;
				// Small-angle gravity plus fold stiffness, coupled in both
				// directions. Relative air speed uses cm/s throughout.
				const auto flow = travel + carrier[c].velocity + rate * radius * tangent + f.velocity - air;
				auto force = -gravityShape * f.offset + warp * ( above + below - 2.f * f.offset ) +
							 144.f * ( left + right - 2.f * f.offset ) - dragCoeff * simd_length( flow ) * flow;
				auto velocity = f.velocity + tick * force -
								hanging * ( .64f * ( impulse + carrier[c].impulse ) +
											.26f * angularImpulse * radius * tangent );
				velocity *= invDamp;
				auto offset = f.offset + tick * velocity;
				// A moving leg pushes out the inner folds. The chain is in
				// seat space *after* the boot and thigh twist solve. Preserve
				// tangential momentum when resolving a normal constraint.
				const auto limit = [&]( V3 point, float thickness ) {
					// Relieve the adjacent folds as the leg passes to one
					// side of a column. 0.016 has units of inverse cm.
					const float across = simd_dot( tangent, point - offset );
					return simd_dot( out, point ) + thickness - .016f * across * across;
				};
				float required = -radius * .32f;
				for ( const auto& leg : band ) {
					const float outer =
						std::max( limit( leg.upper, leg.upperRadius ), limit( leg.lower, leg.lowerRadius ) );
					required = std::max( required, outer - radius );
				}
				// The toe can sweep through the lining even when the ankle
				// is clear. Include the actual boot and calf leverage.
				constexpr float pads[] = { 9.2f, 6.4f, 6.4f, 5.f };
				for ( int s = 0; s < 2; ++s ) {
					if ( row == 0 )
						required = std::max( required, limit( knee[s], 8.6f ) - radius -
														   std::max( 0.f, 61.f - knee[s].z ) );
					for ( int j = 0; j < 4; ++j ) {
						const V3 point = shoe[s][j];
						// A low toe passes below the front hem. Only the rear
						// train extends substantially below the lowest guide.
						const float margin = j == 0 ? 9.f : ( 2.f - 2.f * out.x );
						// Use the two moving rims in the same seat-local chart as the limb.
						const float clear =
							std::max( { 0.f, z + f.offset.z - margin - point.z, point.z - ( hi + above.z ) } );
						const float correction =
							limit( point, pads[j] ) - radius - physics::cloth::capLossCm( clear, pads[j] );
						required = std::max( required, correction );
					}
				}
				// A gathered shin can lie in two raised rows at once.
				// Compare against the displaced guide heights, not just
				// vertical bands measured with the dress hanging still.
				if ( row ) {
					for ( int s = 0; s < 2; ++s ) {
						const float curled = curledSide[s];
						if ( curled == 0 )
							continue;
						const float lift = std::max( fold[i - columns].offset.z, f.offset.z );
						const float top = hi + lift;
						const auto wrap = [&]( V3 p, float r ) {
							const float outside = std::max( { 0.f, p.z - top, lo - p.z } );
							const float clear = limit( p, r ) - radius - outside;
							required += curled * std::max( 0.f, clear - required );
						};
						wrap( knee[s], 10.f );
						wrap( shoe[s][0], 10.5f );
						for ( int j = 1; j < 4; ++j )
							wrap( shoe[s][j], pads[j] + 1.f );
					}
				}
				if ( coupled[c] > 0.f ) {
					const auto& span = dress->warp.span( i );
					// A shaped hem samples the same cubic as the drawn edge.
					const V3 prior = row > 1 ? next[i - 2 * columns].offset : V3{};
					const V3 parent = row ? next[i - columns].offset : V3{};
					const float correction = span.previous * simd_dot( out, prior - parent );
					const float bound =
						( wrapped[i].x - ( 1.f - span.tail ) * simd_dot( out, parent ) - correction ) /
						span.tail;
					required = std::lerp( required, bound, coupled[c] );
				}
				contact[i] = required;
				const float penetration = required - simd_dot( out, offset );
				if ( penetration > 0 ) {
					offset += out * penetration;
					velocity -= out * std::min( 0.f, simd_dot( out, velocity ) );
				}
				// Each outward bend shortens the hanging projection of that
				// segment. Lift must reach the train, even if it trails a knee.
				const V3 upper = row ? next[i - columns].offset : V3{};
				const float span2 = simd_length_squared( offset.xy - upper.xy );
				float rise = upper.z + std::min( 8.f, span2 / 40.f );
				if ( dress ) {
					const auto earlier = row > 1 ? next[i - 2 * columns].offset : V3{};
					const auto& link = dress->warp.span( i );
					rise = std::max( rise, link.lowerHeight( out, upper, offset, earlier ) );
				}
				if ( row == 0 ) {
					// Front lining must pass above the oblique tangent from
					// the pinned waist to a high knee, not through its centre.
					for ( const auto& k : knee ) {
						const float x = simd_dot( out, k ) - 13.5f;
						if ( x <= 6.f || k.z < 57.f )
							continue;
						const float z0 = k.z - 90.f;
						const float across = simd_dot( tangent, k );
						const float r = 10.5f - .009f * across * across;
						const float a =
							atan2f( z0, x ) + asinf( std::clamp( r / hypotf( x, z0 ), -.98f, .98f ) );
						const float extent = radius + simd_dot( out, offset ) - 13.5f;
						const float want = 20.f + extent * tanf( std::clamp( a, -1.45f, .1f ) );
						rise = std::max( rise, std::min( 16.f, want ) * float( ease( ( k.z - 57.f ) / 12. ) *
																			   ease( ( x - 6. ) / 9. ) ) );
					}
				}
				// Retain the existing allowance for fast horizontal
				// extension. The vertical response is independent.
				if ( row && travelLift > 0.f ) {
					const float extension = std::clamp( span2 / 400.f, 0.f, .96f );
					const float shorten = 20.f * ( 1.f - std::sqrt( 1.f - extension ) );
					rise += travelLift * std::max( 0.f, shorten - ( rise - upper.z ) );
				}
				if ( coupled[c] > 0.f ) {
					const auto& span = dress->warp.span( i );
					const float earlier = row > 1 ? next[i - 2 * columns].offset.z : 0.f;
					const float bound = ( wrapped[i].y - ( 1.f - span.tail ) * upper.z -
										  span.previous * ( earlier - upper.z ) ) /
										span.tail;
					rise += coupled[c] * std::max( 0.f, bound - rise );
				}
				// A fold draws weight from adjacent rows instead of snapping
				// straight to the tangent when a leg crosses two sectors.
				const float lowerCm =
					reset ? rise : std::clamp( rise, f.offset.z * fallDecay, f.offset.z + tick * 288.f );
				float height = reset ? lowerCm : float( offset.z );
				float speed = reset ? 0.f : float( velocity.z );
				physics::cloth::confine( lowerCm, std::max( lowerCm, float( upper.z ) + 16.f ), height, speed );
				offset.z = height;
				velocity.z = speed;
				next[i] = { offset, velocity };
			}
		}
		// Share tension along the grain and across adjoining folds.
		// Use simultaneous, symmetric pulls to avoid biasing the
		// wrap toward one support leg. Keep the contact solve local.
		// Below a run the slack from pleats is still available. Avoid sliding
		// the lining along a shin merely to relax the fabric.
		const float slack = float( ease( ( rig.speed - 220.f ) / 270.f ) );
		// A supporting shin can leave a panel faster than the free
		// fabric can follow. Limit tension travel on the ground.
		const float relief = .15f + 7.35f * slack;
		const float inwardLimit = .15f + slack * ( 1.45f + 5.9f * travelLift );
		V3 p[count], correction[count];
		for ( int i = 0; i < count; ++i )
			p[i] = next[i].offset;
		// Pay the actual length through pleats, not only through the
		// chord. Re-evaluate halfway through the same constraint solve.
		float release[count]{};
		const auto contactSite = [&]( V3 q, float height ) {
			const ClothSurface patch{ q, V3{ 1, 0, 0 }, V3{ 0, 1, 0 }, V3{ 0, 0, 1 } };
			auto result = settleCloth( rig.skirt, height, patch );
			// The angular constraint moves a physical point at fixed
			// bind height. Remove only the derivative of its edge fade.
			if ( height > 30.f && height < 40.f && simd_distance_squared( q, result.cm ) > 0.f )
				result.dz -= settleCloth( rig.skirt, height, ClothSurface{ q, {}, {}, {} } ).dz;
			return result;
		};
		for ( int pass = 0; pass < 7; ++pass ) {
			std::fill_n( correction, count, V3{} );
			if ( dress && ( pass == 0 || pass == 4 ) ) {
				dress->course.pull( p, correction, 1.10f, contactSite );
				for ( int i = 0; i < count; ++i ) {
					// Bound each Jacobi step by the same transport speed
					// as the knee fold. Only a taut local edge can spend it.
					correction[i] *= .38f;
					const float length = simd_length( correction[i] );
					const float change = std::min( length, tick * 288.f );
					if ( length > change )
						correction[i] *= change / length;
					release[i] = std::max( release[i], change );
				}
			}
			// A body-only fixture has no radial profile. The common
			// tension law then uses the vertical spacing of its bare guides.
			constexpr physics::cloth::WarpLink bare{ 0.f, 20.f, 22.f };
			for ( int i = 0; i < count; ++i ) {
				const auto& link = dress ? dress->warp.span( i ) : bare;
				const auto parent = i >= columns ? p[i - columns] : V3{};
				const auto earlier = i >= 2 * columns ? p[i - 2 * columns] : V3{};
				const auto edge = link.delta( axes[i % columns], parent, p[i], earlier );
				const auto pull = link.pull( edge ) * ( i < columns ? .44f : .22f );
				correction[i] -= pull * link.tail;
				if ( i >= columns )
					correction[i - columns] += pull * ( link.tail + link.previous );
				if ( i >= 2 * columns )
					correction[i - 2 * columns] -= pull * link.previous;
			}
			for ( const auto& link : ties ) {
				const auto delta = link.chord + ( p[link.b] - p[link.a] );
				const float length = simd_length( delta );
				if ( length > link.slackCm ) {
					const V3 pull = delta * ( .095f * ( 1.f - link.slackCm / length ) );
					correction[link.a] += pull;
					correction[link.b] -= pull;
				}
			}
			for ( int i = 0; i < count; ++i ) {
				const int row = i / columns, c = i % columns;
				const int left = row * columns + ( c + columns - 1 ) % columns;
				const int right = row * columns + ( c + 1 ) % columns;
				const V3 normal = axes[c], tangent{ -normal.y, normal.x, 0 };
				V3 shift = correction[i];
				for ( int j : { left, right } ) {
					const float span = ( j == left ? -1.f : 1.f ) * lining[i] * ( float( M_PI ) / 8 );
					const bool ahead = j == right;
					const int link = ahead ? i : j;
					const float load = std::max( coupled[c], coupled[j % columns] );
					const V3 nominal = tangent * span;
					const V3 bind = nominal + load * ( ( ahead ? chord[link] : -chord[link] ) - nominal );
					const float budget = std::lerp( 1.15f * std::abs( span ), weft[link], load );
					const V3 edge = bind + p[j] - p[i];
					const float length = simd_length( edge );
					const float excess = std::max( 0.f, 1.f - budget / std::max( length, .01f ) );
					shift += edge * excess * .24f;
					// The inner lining must follow a moving corner without
					// pulling its two neighbouring pleats apart.
					shift += ( p[j] - p[i] ) * .065f * std::min( 1.f, excess * 6.f );
				}
				// Free folds may retreat to the contact envelope. Holding
				// every guide at the predictor keeps the train stretched.
				const float projected = simd_dot( normal, p[i] + shift );
				const float floor =
					std::max( contact[i], simd_dot( normal, next[i].offset ) -
											  std::max( { inwardLimit, draw[c] * tick * 288.f, release[i] } ) );
				const V3 adj = p[i] + shift - next[i].offset;
				correction[i] = shift + normal * std::max( 0.f, floor - projected ) -
								tangent * .07f * simd_dot( tangent, adj );
				correction[i].z -= .07f * adj.z;
			}
			for ( int i = 0; i < count; ++i ) {
				const V3 error = p[i] + correction[i] - next[i].offset;
				const float motion = std::max( { relief, draw[i % columns] * tick * 288.f, release[i] } );
				const float scale = std::min( 1.f, motion / std::max( .01f, simd_length( error ) ) );
				p[i] = next[i].offset + scale * error;
			}
		}
		// The lower cloth sits below its last solver row. Use the signed
		// distance of the actual lining, turned hem and tacked threads.
		// Fold around the approaching panel; a clear opposite side is free.
		if ( dress ) {
			const float plane = rig.supportZ() - rig.position.z;
			const auto carrier = rig.bones[0];
			const V3 up{ carrier.columns[0].z, carrier.columns[1].z, carrier.columns[2].z };
			constexpr V3 response{ .12f, .48f, 1.f };
			constexpr float edgeCm = .85f;
			// The bearing forefoot lifts the edge, without applying a
			// uniform floor bend to the waist or opening the rear train.
			constexpr V3 turn{ 0.f, .35f, 1.f };
			const auto caps = dress->reach.forefeet( rig.bones );
			for ( unsigned pass = 0; pass < 4; ++pass ) {
				const auto query = dress->reach.coarse( *dress, carrier, p, plane, edgeCm, rig.skirt, caps );
				if ( !query.mask )
					break;
				float raise[columns]{}, over[columns]{};
				for ( int c = 0; c < columns; ++c ) {
					if ( !( query.mask & ( 1u << c ) ) )
						continue;
					const auto& q = query.hit[c];
					const float share = simd_dot( q.vertical, q.moving ? turn : response );
					if ( share < .03f )
						continue;
					const float lift = ( edgeCm + ( q.moving ? 0.f : .03f ) - q.clearanceCm ) / share;
					for ( int j = -2; j <= 2; ++j ) {
						const int lane = ( c + j + columns ) % columns;
						const float coupling = j == 0				? 1.f
											   : std::abs( j ) == 1 ? ( q.moving ? .69f : .74f )
																	: ( q.moving ? .16f : .18f );
						auto& height = q.moving ? over[lane] : raise[lane];
						height = std::max( height, lift * coupling );
					}
				}
				for ( int c = 0; c < columns; ++c ) {
					if ( raise[c] == 0.f && over[c] == 0.f )
						continue;
					const V3 outside = axes[c] - up * simd_dot( axes[c], up );
					static const float arcTable[3] = { .42f * std::sin( float( M_PI ) * .25f ),
													   .42f * std::sin( float( M_PI ) * .5f ),
													   .42f * std::sin( float( M_PI ) * .75f ) };
					for ( int r = 0; r < 3; ++r ) {
						// A broad bend takes up vertical slack as the leading
						// edge comes to rest. Keep the waist pinned.
						const auto arc = arcTable[r];
						p[r * columns + c] += raise[c] * ( up * response[r] + outside * arc );
						const float load = over[c] * turn[r] - raise[c] * response[r];
						if ( load > 0.f )
							p[r * columns + c] += up * load;
					}
				}
			}
		}

		// Start the next tick at the projected positions. Keep the
		// damped velocity, so constraint corrections cannot add an impulse.
		for ( int i = 0; i < count; ++i ) {
			fold[i] = { p[i], next[i].velocity };
			rig.skirt[i].xyz = p[i];
		}
	}
};
