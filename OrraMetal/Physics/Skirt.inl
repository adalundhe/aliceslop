// The pleats are already present in the dry ORR2 mesh. Solve offsets of
// that hanging shape, in the seat frame, rather than replacing it with a
// skirt of revolution. Each column runs from the waist to the train.
struct Skirt {
	static constexpr int columns = 16, count = 3 * columns;
	struct Fold {
		V3 offset{}, velocity{};
	} fold[count];
	float spin = 0;

	// Radial clearance in cm, fitted to the innermost folds in each
	// 22.5-degree sector. Front and rear are very different at the hem.
	static constexpr float lining[count] = { 16, 16, 17, 17, 24, 25, 23, 23, 24, 23, 20, 19, 19, 20, 18, 15,
											 11, 14, 14, 17, 18, 29, 30, 29, 30, 21, 21, 16, 16, 17, 16, 13,
											 16, 20, 21, 21, 26, 35, 39, 39, 38, 29, 26, 20, 22, 19, 21, 17 };

	void solve( Rig& rig, FVector v, FVector dv, float rate, bool reset, float braceCm = 0 ) {
		const auto seat = simd_inverse( rig.bones[0] );
		V3 hip[2], knee[2], ankle[2], shoe[2][4];
		for ( int i = 0; i < 2; ++i ) {
			const float y = i ? 8.8f : -8.8f;
			const auto joint = [&]( int j, V4 bind ) {
				return simd_mul( seat, simd_mul( rig.bones[9 + i * 3 + j], bind ) ).xyz;
			};
			hip[i] = joint( 0, V4{ 0, y, 86, 1 } );
			knee[i] = joint( 1, V4{ 1.2f, y, 49.3f, 1 } );
			ankle[i] = joint( 2, V4{ -.8f, y, 10, 1 } );
			shoe[i][0] = joint( 1, V4{ -.6f, y, 29, 1 } );
			shoe[i][1] = joint( 2, V4{ -3, y, 5, 1 } );
			shoe[i][2] = joint( 2, V4{ 10, y, 4.5f, 1 } );
			shoe[i][3] = joint( 2, V4{ 17, y, 3.5f, 1 } );
		}
		const auto direction = [&]( FVector a ) {
			return simd_mul( seat, V4{ float( a.X ), float( a.Y ), 0, 0 } ).xyz;
		};
		const V3 travel = direction( v ), impulse = direction( dv );
		const auto wind = rig.surface().local.windMps * 100.f;
		const auto air = direction( local( FVector( wind.x, wind.y, wind.z ), rig.yaw ) );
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
		const float travelLift = float( ease( ( rig.speed - 480.f ) / 220.f ) );
		Fold next[count];
		float contact[count];
		for ( int row = 0; row < 3; ++row ) {
			const float drop = 20.f * ( row + 1 ), hanging = drop / 60.f;
			const float z = 90.f - drop;
			const float lo = z - ( row == 2 ? 7.f : 10.f );
			const float hi = z + 11.f;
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
				const auto flow = travel + rate * radius * tangent + f.velocity - air;
				const float wet = uptake[row + 1];
				auto force = -( physics::gravityCmS2 / drop + 58.f ) * f.offset +
							 88.f * ( above + below - 2.f * f.offset ) +
							 144.f * ( left + right - 2.f * f.offset ) -
							 ( .00065f / ( 1.f + 1.28f * wet ) ) * simd_length( flow ) * flow;
				auto velocity = f.velocity + tick * force -
								hanging * ( .64f * impulse + .26f * angularImpulse * radius * tangent );
				velocity /= 1.f + tick * ( 18.f - 7.f * hanging + 7.5f * wet );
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
						const float curled = float( ease( ( knee[s].z - 61.f ) / 11.f ) );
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
				// In free flight the lower train loses its weight. Bend the
				// hanging length around a leg in extension and retain
				// vertical momentum as the supporting leg pulls away.
				if ( row && travelLift > 0.f ) {
					const float extension = std::clamp( span2 / 400.f, 0.f, .96f );
					const float shorten = 20.f * ( 1.f - std::sqrt( 1.f - extension ) );
					rise += travelLift * std::max( 0.f, shorten - ( rise - upper.z ) );
				}
				// A fold draws weight from adjacent rows instead of snapping
				// straight to the tangent when a leg crosses two sectors.
				offset.z = reset ? rise
								 : std::clamp( rise, f.offset.z * std::exp( -tick * 15.f ),
											   f.offset.z + tick * 288.f );
				if ( row && travelLift > 0.f && rig.airborne() ) {
					const float vz = f.velocity.z / ( 1.f + tick * 6.f );
					const float ballistic =
						std::clamp( f.offset.z + tick * vz, offset.z, std::max( offset.z, upper.z + 16.f ) );
					offset.z += travelLift * ( ballistic - offset.z );
					velocity.z = std::clamp( ( offset.z - f.offset.z ) / tick, -170.f, 220.f );
				} else
					velocity.z = 0;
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
		for ( int pass = 0; pass < 7; ++pass ) {
			std::fill_n( correction, count, V3{} );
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
				const V3 along = row ? p[i - columns] : V3{};
				const V3 below = row == 2 ? p[i] : p[i + columns];
				V3 shift = correction[i];
				for ( int j : { left, right } ) {
					const float span = ( j == left ? -1.f : 1.f ) * lining[i] * ( float( M_PI ) / 8 );
					const V3 bind = tangent * span;
					const V3 edge = bind + p[j] - p[i];
					const float length = simd_length( edge );
					const float excess =
						std::max( 0.f, 1.f - 1.15f * std::abs( span ) / std::max( length, .01f ) );
					shift += edge * excess * .24f;
					// The inner lining must follow a moving corner without
					// pulling its two neighbouring pleats apart.
					shift += ( p[j] - p[i] ) * .065f * std::min( 1.f, excess * 6.f );
				}
				for ( int j : { -1, 1 } ) {
					const auto edge = ( j < 0 ? along : below ) - p[i] + V3{ 0, 0, -20.f * j };
					const float excess = std::max( 0.f, 1.f - 22.f / std::max( .01f, simd_length( edge ) ) );
					shift += edge * excess * ( j < 0 && !row ? .44f : .22f );
				}
				// Free folds may retreat to the contact envelope. Holding
				// every guide at the predictor keeps the train stretched.
				const float projected = simd_dot( normal, p[i] + shift );
				const float floor = std::max( contact[i], simd_dot( normal, next[i].offset ) - inwardLimit );
				const V3 adj = p[i] + shift - next[i].offset;
				correction[i] = shift + normal * std::max( 0.f, floor - projected ) -
								tangent * .07f * simd_dot( tangent, adj );
				correction[i].z -= .07f * adj.z;
			}
			for ( int i = 0; i < count; ++i ) {
				const V3 error = p[i] + correction[i] - next[i].offset;
				const float scale = std::min( 1.f, relief / std::max( .01f, simd_length( error ) ) );
				p[i] = next[i].offset + scale * error;
			}
		}
		// The rear train starts below the final row. These minima are measured
		// from the shipped skirt in the same 16 angular sectors as Glass.drape.
		// Lowering the seat must lift both ends of each affected panel. Split
		// correction over the full hanging length rather than flattening its hem.
		if ( braceCm > 9.f && !rig.airborne() ) {
			static constexpr float lowest[columns] = { 28.92f, 29.97f, 30.65f, 29.07f, 25.46f, 24.40f,
													   24.82f, 20.41f, 24.07f, 26.29f, 28.97f, 24.90f,
													   24.05f, 23.79f, 28.61f, 28.62f };
			auto& m = rig.bones[0].columns;
			float up = std::max( .81f, float( m[2].z ) );
			float slope = std::hypot( m[0].z, m[1].z );
			float floor = rig.bodyLevelCm() - rig.position.z;
			for ( int c = 0; c < columns; ++c ) {
				float z = std::min( lowest[c], lowest[( c + columns - 1 ) % columns] );
				float radius = 56.3f + simd_length( p[2 * columns + c].xy );
				float clear = z * up + m[3].z - slope * radius - floor;
				float lift = std::max( 0.f, ( .75f - clear ) / up );
				for ( int r = 0; r < 3; ++r ) {
					auto& offset = p[r * columns + c];
					offset.z = std::max( float( offset.z ), ( r + 1 ) * ( lift / 3.f ) );
				}
			}
		}

		// Start the next tick at the projected positions. Keep the
		// damped velocity, so constraint corrections cannot add an impulse.
		for ( int i = 0; i < count; ++i ) {
			fold[i] = { p[i], next[i].velocity };
			rig.skirt[i] = simd_make_float4( p[i], 0 );
		}
	}
};
