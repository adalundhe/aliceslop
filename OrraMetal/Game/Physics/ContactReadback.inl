// Invoked only after the offline frame has completed. Do not use a
// traced export for timing. Receive the very same opaque resolves as
// the final frame, including view cuts and render-origin changes.
static void observeContacts( Engine& game, int picture, FrameStats::Commands& work ) {
	using namespace orra::physics::trace;
	game.reportField( picture );
	auto& recorder = game.contactTrace.value();
	const auto& v = game.view;
	const auto& optics = game.cameraRig.lens();
	const Lens lens{ v.now.clip, v.now.eyes.xyz, v.viewport.xy, v.now.eyes.w,
					 { optics.nearPlaneCm, optics.farPlaneCm } };
	const int width = game.width, height = game.height;
	const bool labels = game.diagnostic == 23;
	struct Crop {
		int left, top, right = 0, bottom = 0;
		void include( const Projected& p, int w, int h ) {
			if ( !std::isfinite( p.pixel.x + p.pixel.y + p.radiusPx ) )
				return;
			const float reach = std::min( float( w + h ), p.radiusPx + 2.f );
			const auto x = p.pixel.x, y = p.pixel.y;
			if ( x + reach < 0.f || x - reach >= w || y + reach < 0.f || y - reach >= h )
				return;
			left = std::min( left, int( std::max( 0.f, x - reach ) ) );
			top = std::min( top, int( std::max( 0.f, y - reach ) ) );
			right = std::max( right, int( std::min( float( w ), x + reach + 1.f ) ) );
			bottom = std::max( bottom, int( std::min( float( h ), y + reach + 1.f ) ) );
		}
	} box{ width, height };
	for ( const auto& a : game.exposedFlights.lights() ) {
		const auto crop = projection( lens, a.worldCm - game.origin, a.radiusCm );
		if ( crop.empty() )
			continue;
		box.left = std::min( box.left, crop.x0 );
		box.top = std::min( box.top, crop.y0 );
		box.right = std::max( box.right, crop.x1 );
		box.bottom = std::max( box.bottom, crop.y1 );
	}
	for ( const auto& c : recorder.contacts )
		box.include( lens.project( c.pointCm - game.origin ), width, height );

	// Addresses are generation-bound and frame-independent. Streamed
	// scenery, retired hands and afterimages never appear in this list.
	const auto probes = game.dynamics.drivenSites();
	std::vector<Station> sites;
	game.entities.each<physics::Driven>( [&]( Entity, const physics::Driven& driver ) {
		const auto& profile = driver.shape;
		const auto kind = physics::sampler( *profile.base );
		const bool palm = kind == physics::Sampler::PairedPalm;
		if ( !palm && kind != physics::Sampler::Receiver )
			return;
		for ( const auto& p : probes ) {
			if ( ( p.id & ~0xffffull ) != profile.state.root )
				continue;
			const V3 at = game.dynamics.originCm() + p.localCm;
			auto sample = lens.project( at - game.origin, p.radiusCm );
			if ( palm )
				box.include( sample, width, height );
			sites.push_back( { p.id, profile.state.instance, at, p.radiusCm, palm,
							   unsigned( ( p.id >> 8 ) & 255u ), sample.pixel, sample.visible } );
		}
	} );
	std::sort( sites.begin(), sites.end(), []( const auto& a, const auto& b ) { return a.key < b.key; } );
	const bool continuous = v.viewport.z > 0 && game.ticks > recorder.renderedTime;
	const float hz = continuous ? float( SimulationHz ) / float( game.ticks - recorder.renderedTime ) : 0.f;

	// Submission places opaque instances from the start, translucent
	// ones from the end. Verify the packed class and actual centre.
	struct Sample {
		uint64_t key;
		const ParticleInstance* object;
		Projected centre;
	};
	std::vector<Sample> particles;
	const auto* packed =
		static_cast<const ParticleInstance*>( game.physicsPages[game.physicsSlot].instances.contents );
	unsigned low = 0, high = game.particleCounts.opaque + game.particleCounts.transparent;
	auto slot = [&]( physics::Material m ) -> const ParticleInstance& {
		need( low < high, "Missing submitted contact instance" );
		const auto& q = packed[physics::translucent( m ) ? --high : low++];
		need( q.centre.w == float( m ), "Wrong submitted contact material" );
		return q;
	};
	for ( const auto& a : game.dynamics.fixtures() )
		(void)slot( a.material );
	for ( const auto& b : game.dynamics.bodies() )
		(void)slot( b.material );
	for ( const auto& p : game.dynamics.particles().active() ) {
		if ( physics::Submission::fieldSample( p ) )
			continue;
		const auto& q = slot( p.material );
		if ( p.precipitation )
			continue;
		const auto projection = lens.project( q.centre.xyz, simd_reduce_max( q.extent.xyz ) );
		box.include( projection, width, height );
		particles.push_back( { p.id, &q, projection } );
	}
	need( low == high, "Unattributed submitted contact instances" );

	const size_t w = std::max( 0, box.right - box.left ), h = std::max( 0, box.bottom - box.top );
	const size_t stride = ( w + 63u ) & ~size_t( 63 ), plane = stride * h * 4;
	Buf data = nil;
	if ( plane ) {
		const size_t bytes = plane * ( labels ? 3 : 1 );
		if ( !game.contactPixels || game.contactPixels.length < bytes ) {
			const size_t allocation = ( bytes + 1048575u ) & ~size_t( 1048575 );
			game.contactPixels = [game.gpu newBufferWithLength:allocation options:MTLResourceStorageModeShared];
			need( game.contactPixels, "Contact trace readback allocation" );
		}
		data = game.contactPixels;
		Command cmd = [game.queue commandBuffer];
		auto blit = [cmd blitCommandEncoder];
		auto copy = [&]( Tex source, size_t offset, size_t pixel ) {
			[blit copyFromTexture:source
							 sourceSlice:0
							 sourceLevel:0
							sourceOrigin:MTLOriginMake( box.left, box.top, 0 )
							  sourceSize:MTLSizeMake( w, h, 1 )
								toBuffer:data
					   destinationOffset:offset
				  destinationBytesPerRow:pixel * stride
				destinationBytesPerImage:pixel * stride * h];
		};
		copy( game.depth, 0, 4 );
		if ( labels )
			copy( game.color, plane, 8 );
		[blit endEncoding];
		[cmd commit];
		validate( cmd );
		game.submissions.measure( work, FrameStats::Commands::Readback, cmd );
	}
	const auto* depth = static_cast<const float*>( data.contents );
	struct Pixel {
		float z, mask, group;
	};
	auto read = [&]( V2 pixel ) {
		if ( !lens.onScreen( pixel ) )
			return Pixel{ absent, absent, absent };
		const int x = int( pixel.x ), y = int( pixel.y );
		need( plane && x >= box.left && x < box.right && y >= box.top && y < box.bottom,
			  "Incomplete contact trace" );
		const size_t index = size_t( y - box.top ) * stride + ( x - box.left );
		Pixel out{ lens.range.depthCm( depth[index] ), absent, absent };
		if ( labels ) {
			const auto* tag = reinterpret_cast<const _Float16*>( depth + stride * h ) + 4 * index;
			// Fractional coverage or a mixed group remains ambiguous.
			out.mask = float( tag[0] ) + float( tag[1] );
			out.group = -float( tag[2] );
		}
		return out;
	};
	const unsigned long long step = game.ticks;
	fprintf( stderr, "Witness frame %d boundary %llu root %.4f %.4f %.4f labels %d events %zu\n", picture, step,
			 game.rig.position.x, game.rig.position.y, game.rig.position.z, int( labels ),
			 recorder.contacts.size() );
	for ( const auto& a : recorder.contacts ) {
		const V3 pos = a.pointCm - game.origin;
		const auto p = lens.project( pos );
		const V2 u = lens.relativePxS( pos, a.relativeMps );
		const auto px = read( p.pixel );
		fprintf( stderr,
				 "Witness receipt %d time %.6f serial %llu from %u to %u part %u worldCm %.4f %.4f %.4f px "
				 "%.3f %.3f zCm %.4f zGapCm %.4f mask %.3f group %.3f approachMps %.5f relPxS %.2f %.2f "
				 "impulseNs %.5f %.5f %.5f J %.5f rootCm %.4f %.4f %.4f\n",
				 picture, a.instant, (unsigned long long)a.serial, a.source, a.receiver, a.part, a.pointCm.x,
				 a.pointCm.y, a.pointCm.z, p.pixel.x, p.pixel.y, p.axialCm, p.axialCm - px.z, px.mask, px.group,
				 simd_dot( a.relativeMps, a.normal ), u.x, u.y, a.impulseNs.x, a.impulseNs.y, a.impulseNs.z,
				 a.joules, a.feetCm.x, a.feetCm.y, a.feetCm.z );
	}
	recorder.contacts.clear();

	for ( const auto& a : sites ) {
		if ( !a.palm )
			continue;
		const auto pos = lens.project( a.worldCm - game.origin, a.radiusCm );
		const auto px = read( pos.pixel );
		const auto* old = continuous ? recorder.previous( a.key ) : nullptr;
		const Station* near = nullptr;
		float gap = std::numeric_limits<float>::infinity();
		for ( const auto& b : sites ) {
			if ( b.palm )
				continue;
			const float signedGap = simd_length( a.worldCm - b.worldCm ) - a.radiusCm - b.radiusCm;
			if ( signedGap < gap ) {
				gap = signedGap;
				near = &b;
			}
		}
		V2 relative = V2{} + absent;
		float gapRate = absent;
		if ( old && near ) {
			if ( const auto* other = recorder.previous( near->key ) ) {
				gapRate = ( gap - ( simd_length( old->worldCm - other->worldCm ) - old->radiusCm -
									other->radiusCm ) ) *
						  hz;
				relative = ( ( a.pixel - near->pixel ) - ( old->pixel - other->pixel ) ) * hz;
			}
		}
		const V2 speed = old ? ( a.pixel - old->pixel ) * hz : V2{} + absent;
		fprintf( stderr,
				 "Witness palm %d owner %u hand %u site %u worldCm %.4f %.4f %.4f rCm %.3f px %.3f %.3f rPx "
				 "%.2f screen %d zCm %.4f centreGapCm %.4f frontGapCm %.4f mask %.3f group %.3f pxS %.2f %.2f "
				 "near %llu proxyGapCm %.5f proxyRateCmps %.3f relPxS %.2f %.2f\n",
				 picture, a.owner, a.group, unsigned( a.key & 255u ), a.worldCm.x, a.worldCm.y, a.worldCm.z,
				 a.radiusCm, pos.pixel.x, pos.pixel.y, pos.radiusPx, int( pos.visible ), pos.axialCm,
				 pos.axialCm - px.z, pos.frontCm - px.z, px.mask, px.group, speed.x, speed.y,
				 (unsigned long long)( near ? near->key : 0 ), gap, gapRate, relative.x, relative.y );
	}
	recorder.last = std::move( sites );
	recorder.renderedTime = game.ticks;

	const M4 inv = simd_inverse( lens.clip );
	const auto& fieldPage = game.physicsPages[game.physicsSlot];
	const auto* batches = static_cast<const FieldBatch*>( fieldPage.packets.contents );
	const auto* routes = static_cast<const unsigned*>( fieldPage.fieldWork.contents );
	const auto* flags = static_cast<const uint32_t*>( fieldPage.fieldEvidence.contents );
	for ( const auto& a : game.exposedFlights.lights() ) {
		const auto local = a.worldCm - game.origin;
		const auto index = unsigned( &a - game.exposedFlights.lights().data() );
		if ( const auto* ended = game.exposedFlights.departure( index ) ) {
			fprintf( stderr, "Witness departure %d id %llu owner %u reason %u at %.8f\n", picture,
					 (unsigned long long)a.id, a.owner, unsigned( ended->end ), ended->fraction );
		}
		const auto p = lens.project( local, a.radiusCm );
		const auto crop = projection( lens, local, a.radiusCm );
		const auto c = read( p.pixel );
		const auto relative = lens.relativePxS( local, a.velocityMps );
		DepthSplit split{ lens.range };
		for ( int y = crop.y0; y < crop.y1; ++y )
			for ( int x = crop.x0; x < crop.x1; ++x ) {
				const V2 pixel = V2{ float( x ), float( y ) } + .5f;
				const V2 ndc = ( 2.f * pixel / lens.extent - 1.f ) * V2{ 1, -1 };
				const V4 nearPoint = simd_mul( inv, V4{ ndc.x, ndc.y, 1.f, 1.f } );
				const V3 ray = ( nearPoint.xyz / nearPoint.w - lens.eye ) * .5f;
				split.add( local - lens.eye, a.radiusCm, ray, read( pixel ).z );
			}
		unsigned bits[4]{}, lanes = 0;
		const auto emitted = game.carrierHistory.row( a.owner, a.id );
		if ( emitted < game.carrierHistory.count() ) {
			need( flags && batches && routes && fieldPage.fieldCount >= game.carrierHistory.count(),
				  "Missing emission diagnostics" );
			const auto row = fieldPage.fieldCount - game.carrierHistory.count() + emitted;
			need( ( batches[row].volume == 4u || batches[row].volume == 5u ) &&
					  simd_distance( batches[row].centre.xyz, local ) < .0005f,
				  "Carrier is not last in field schedule" );
			lanes = batches[row].lanes;
			for ( unsigned i = 0; i < fieldPage.fieldGroups; ++i )
				if ( field_work::source( routes[i] ) == row )
					for ( int j = 0; j < 4; ++j )
						bits[j] += std::popcount( flags[4 * i + j] );
		}
		fprintf( stderr,
				 "Witness carrier %d id %llu owner %u age %.7f travel %.7f worldCm %.4f %.4f %.4f velocity "
				 "%.4f %.4f %.4f radiusCm %.4f px %.3f %.3f rPx %.4f zCm %.5f centreGapCm %.5f frontGapCm %.5f "
				 "bestGapCm %.5f mask %.3f group %.3f pxS %.2f %.2f blocked %u cut %u clear %u chord %.6g "
				 "lanes %u raster %u contribute %u opacity1code %u opacity10pc %u\n",
				 picture, (unsigned long long)a.id, a.owner, a.ageSeconds, a.trajectoryAgeSeconds, a.worldCm.x,
				 a.worldCm.y, a.worldCm.z, a.velocityMps.x, a.velocityMps.y, a.velocityMps.z, a.radiusCm,
				 p.pixel.x, p.pixel.y, p.radiusPx, p.axialCm, p.axialCm - c.z, p.frontCm - c.z,
				 split.total() ? split.minimumGapCm : absent, c.mask, c.group, relative.x, relative.y,
				 split.blocked, split.cut, split.clear,
				 split.fullChord > 0 ? split.visibleChord / split.fullChord : 0., lanes, bits[0], bits[1],
				 bits[2], bits[3] );
	}
	unsigned onScreen = 0, potential = 0;
	constexpr float tau = 6.283185307179586f;
	for ( const auto& sample : particles ) {
		const ParticleInstance& q = *sample.object;
		const auto& p = sample.centre;
		if ( !std::isfinite( p.pixel.x ) )
			continue;
		unsigned touched = 0, admitted = 0;
		float best = std::numeric_limits<float>::infinity();
		for ( int k = 0; k <= 6; ++k ) {
			const float angle = tau * float( k ) / 6.f;
			const V2 offset = V2{ std::cos( angle ), std::sin( angle ) } * ( k ? .5f * p.radiusPx : 0.f );
			const V2 displaced = p.pixel + offset;
			const V2 pixel = V2{ std::floor( displaced.x ), std::floor( displaced.y ) } + .5f;
			if ( !lens.onScreen( pixel ) )
				continue;
			const V2 ndc = ( 2.f * pixel / lens.extent - 1.f ) * V2{ 1, -1 };
			const V4 nearPoint = simd_mul( inv, V4{ ndc.x, ndc.y, 1.f, 1.f } );
			const V3 ray = ( nearPoint.xyz / nearPoint.w - lens.eye ) * .5f;
			const float front = nearSurface( q, lens.eye, ray, lens.range );
			if ( !std::isfinite( front ) )
				continue;
			++touched;
			const float diff = front - read( pixel ).z;
			best = std::min( best, diff );
			// The quantization tolerance also admits a solid seeing
			// itself in the opaque resolve. This is not measured colour.
			if ( diff <= .02f )
				++admitted;
		}
		onScreen += p.visible;
		potential += admitted > 0;
		fprintf( stderr,
				 "Witness fragment %d key %llu mat %u px %.3f %.3f rPx %.4f zCm %.4f bestGapCm %.4f possible "
				 "%u/%u history %u\n",
				 picture, (unsigned long long)sample.key, unsigned( q.centre.w ), p.pixel.x, p.pixel.y,
				 p.radiusPx, p.axialCm, touched ? best : absent, admitted, touched,
				 unsigned( q.prior.w > 0.f ) );
	}
	fprintf( stderr, "Witness field %d particles %zu centres %u potential %u labels %d\n", picture,
			 particles.size(), onScreen, potential, int( labels ) );
}
