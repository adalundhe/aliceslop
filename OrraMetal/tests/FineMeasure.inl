// Sample both sides of the actual filtered primitives. This test also
// checks a camera cut and frame pairs straddling a blink. A distance
// change must alter the coverage, never the centre of a root.
struct FineMeasure {
	struct Site {
		V4 centre, prior, axis, value;
	};
	id<MTLBuffer> brow, lash, seed, down, out, frame;
	id<MTLComputePipelineState> measure;
	unsigned count[2], total;
	float maximum[3]{}, minTip[3]{ 1.f, 1.f, 1.f }, maxTip[3]{}, history = 0, farCoverage = 0, nearCoverage = 0;
	size_t pairs = 0, views = 0;
	std::vector<V3> previous;
	explicit FineMeasure( SurfaceProbe& probe ) {
		auto copy = [&]( const auto& a ) {
			auto result = [probe.gpu newBufferWithBytes:a.data()
												 length:a.size() * sizeof( a.front() )
												options:MTLResourceStorageModeShared];
			check( result != nil, "Missing fine hair buffer" );
			return result;
		};
		const auto brows = grooming::eyebrows( probe.hero.mesh );
		const auto lashes = dressLashes( probe.hero );
		const auto roots = grooming::CheekDown::sample( probe.hero.mesh );
		brow = copy( brows );
		lash = copy( probe.hero.lashes );
		seed = copy( lashes );
		down = copy( roots );
		count[0] = unsigned( brows.size() );
		count[1] = unsigned( lashes.size() );
		total = count[0] + count[1] + unsigned( roots.size() );
		previous.resize( 3 * total );
		NSError* issue = nil;
		auto lib = [probe.gpu newLibraryWithURL:[NSURL fileURLWithPath:@"Saved/OrraMetal/Glass.metallib"]
										  error:&issue];
		check( lib != nil, "Cannot open the live Metal library" );
		measure = [probe.gpu newComputePipelineStateWithFunction:[lib newFunctionWithName:@"measureFineHair"]
														   error:&issue];
		out = [probe.gpu newBufferWithLength:previous.size() * sizeof( Site )
									 options:MTLResourceStorageModeShared];
		frame = [probe.gpu newBufferWithLength:sizeof( View ) options:MTLResourceStorageModeShared];
		check( measure && frame && out, "Missing final hair diagnostics" );
	}
	void sample( SurfaceProbe& probe, const SurfaceProbe::Sample* rendered, unsigned t, bool cut, bool far ) {
		@autoreleasepool {
			auto view = probe.view;
			for ( auto* f : { &view.now, &view.prev } ) {
				f->clip = matrix_identity_float4x4;
				f->eyes = { 120.f, far ? 88.f : -21.f, 158.f, far ? 11.f : 60.f };
			}
			std::memcpy( frame.contents, &view, sizeof( View ) );
			auto c = [probe.queue commandBuffer];
			auto e = [c computeCommandEncoder];
			[e setComputePipelineState:measure];
			[e setBuffer:brow offset:0 atIndex:0];
			[e setBuffer:frame offset:0 atIndex:1];
			[e setBuffer:probe.surface.solved offset:0 atIndex:2];
			[e setBuffer:lash offset:0 atIndex:3];
			[e setBuffer:seed offset:0 atIndex:4];
			[e setBuffer:down offset:0 atIndex:5];
			[e setBytes:count length:sizeof( count ) atIndex:6];
			[e setBuffer:out offset:0 atIndex:7];
			[e dispatchThreads:MTLSizeMake( 3 * total, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 64, 1, 1 )];
			[e endEncoding];
			[c commit];
			[c waitUntilCompleted];
			check( c.status == MTLCommandBufferStatusCompleted, "Fine hair pass failed", t );
			auto sites = static_cast<const Site*>( out.contents );
			auto arc = [&]( const unsigned ( &ring )[4] ) -> V3 {
				V3 p{};
				for ( auto k : ring )
					p += rendered[k].pos.xyz * .25f;
				return p;
			};
			auto shaft = [&]( unsigned h ) { return arc( probe.hero.lashes.at( h ).row[0] ); };
			double coverage = 0;
			for ( unsigned j = 0; j < total; j++ ) {
				const auto* samples = sites + 3 * j;
				unsigned group = j < count[0] ? 0u : ( j < count[0] + count[1] ? 1u : 2u );
				V3 seat{};
				if ( group == 0 ) {
					seat = arc( static_cast<const BrowThread*>( brow.contents )[j].cut[0] );
				} else if ( group == 1 ) {
					const auto& s = static_cast<const LashSeed*>( seed.contents )[j - count[0]];
					const V3 a = shaft( s.guide );
					const V3 displacement =
						simd_mul( view.now.bones[2], simd_make_float4( s.root.xyz, 0.f ) ).xyz;
					seat = a + ( shaft( s.adjacent ) - a ) * s.style.y + displacement;
				} else {
					const auto& s = static_cast<const DownThread*>( down.contents )[j - count[0] - count[1]];
					const V3 a = rendered[s.a].pos.xyz, ab = rendered[s.b].pos.xyz - a,
							 ac = rendered[s.c].pos.xyz - a;
					const V3 x = simd_normalize( ab ), z = simd_normalize( simd_cross( x, ac ) );
					const V3 n = s.basis.x * x + s.basis.y * simd_cross( z, x ) + s.basis.z * z;
					seat = a + s.seat.x * ab + s.seat.y * ac - .47f * s.radius * n;
				}
				float gap = simd_distance( seat, samples[0].centre.xyz );
				check( gap < .00011f, "Strand detached", t );
				maximum[group] = std::max( maximum[group], gap );
				float span = simd_distance( samples[0].centre.xyz, samples[2].centre.xyz );
				check( span > .001f && span < 2.f, "Folded short hair", t );
				minTip[group] = std::min( minTip[group], span );
				maxTip[group] = std::max( maxTip[group], span );
				for ( unsigned k = 0; k < 3; ++k ) {
					const Site& s = samples[k];
					check( std::abs( simd_length( s.axis.xyz ) - 1.f ) < .003f && s.axis.w > .00005f &&
							   s.axis.w < .3f,
						   "Degenerate fibre section", t );
					check( s.value.w > 0.f && s.value.w <= 1.0001f && simd_reduce_min( s.value.xyz ) > 0,
						   "Invalid optical depth or pigment", t );
					coverage += s.value.w;
					auto& past = previous[j * 3 + k];
					// Both renders use the same surfaces. Only the ray direction
					// and subpixel footprint differ on the second dispatch.
					const V3 old = far ? s.centre.xyz : s.prior.xyz;
					const V3 expected = ( !far && cut ) ? s.centre.xyz : past;
					float delta = simd_distance( old, expected );
					check( delta < .00015f, "Hair history out of step", t );
					history = std::max( history, delta );
					if ( !far )
						past = s.centre.xyz;
					pairs++;
				}
			}
			if ( far )
				farCoverage += float( coverage );
			else
				nearCoverage += float( coverage );
			++views;
		}
	}
	void finish() {
		check( views > 12 && farCoverage < nearCoverage * .55f, "Missing angular coverage" );
		for ( unsigned i = 0; i < 3; i++ )
			check( maxTip[i] > minTip[i] * 1.15f, "Uniform hair length" );
		std::printf( "Facial groom %zu views %zu samples, brow/lash/down maximum root gap mm %.6f %.6f %.6f. "
					 "History %.6f mm. Coverage ratio %.6f.\n",
					 views, pairs, 10 * maximum[0], 10 * maximum[1], 10 * maximum[2], 10 * history,
					 farCoverage / nearCoverage );
	}
};
