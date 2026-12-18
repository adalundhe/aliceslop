// Included inside Engine. World is part of a copied game or audio
// planner. Submission carries only earlier rendered silhouettes.
physics::World dynamics{sessionConfig<physics::World::SolverSettings>()};
std::optional<physics::trace::Recorder> contactTrace;
Buf contactPixels = nil;
physics::Submission particleHistory;
physics::WaterHistory waterHistory;
physics::Counts particleCounts{};
Pipeline solidPass = nil, solidDepth = nil, solidPrepass = nil, volumePass = nil;
struct PhysicsPage {
	physics::air_motion::History wind{};
	Buf canopy = nil;
	uint64_t rainRevision{}, rainBase{};
	size_t rainWords{};
	bool independentRain{};
	Buf packets = nil, fieldEvidence = nil, fieldWork = nil;
	unsigned fieldGroups = 0;
	unsigned fieldCount = 0;
	Buf instances = nil, water = nil, priorWater = nil, layers = nil;
	size_t waterWords{};
	Buf bench = nil, priorBench = nil;
	size_t benchWords{};
	uint64_t benchRevision{};
	float waterBoundCm{}, priorBoundCm{};
	dispatch_semaphore_t ready = nullptr;
	V3 origin{};
	uint64_t waterRevision{}, filmRevision{};
	Buf film = nil, priorFilm = nil, media = nil;
	size_t filmWords{}, priorFilmWords{};
	bool valid = false;
};
PhysicsPage physicsPages[3]{};
// 5-slot immutable snapshot rings eliminate all 3 per-frame prior* std::memcpy
// copies (up to 50+ MiB/frame). At most 3 frames are in flight plus 1 prior
// snapshot per frame, so advancing the ring slot on mutation guarantees zero
// hazard with any in-flight GPU reader while prior* binds in O(1).
Buf waterPool[5]{};
Buf filmPool[5]{};
Buf benchPool[5]{};
bool reportedOptics = false;
#include "Game/Physics/FieldRender.inl"
unsigned physicsSlot = 0;
struct PhysicsCost {
	uint64_t count = 0;
	double sum = 0, peak = 0;
	uint64_t worst = 0;
	std::array<uint32_t, 512> distribution{};
	void add( double ms, uint64_t tick ) {
		++count;
		sum += ms;
		if ( ms > peak ) {
			peak = ms;
			worst = tick;
		}
		++distribution[std::min( size_t( ms * 100 ), distribution.size() - 1 )];
	}
	double percentile( double quantile ) const {
		uint64_t n = 0;
		for ( size_t i = 0; i < distribution.size(); ++i ) {
			n += distribution[i];
			if ( n >= count * quantile )
				return ( i + 1 ) * .01;
		}
		return peak;
	}
	void report( const char* owner ) const {
		if ( count )
			fprintf( stderr,
					 "Physics %s n=%llu mean %.4f ms p50/p95 histogram %.2f/%.2f ms (5.12 ms cap) peak %.4f ms "
					 "tick %llu\n",
					 owner, (unsigned long long)count, sum / count, percentile( .5 ), percentile( .95 ), peak,
					 (unsigned long long)worst );
	}
};
PhysicsCost stepCost, packingCost, pageWaitCost;
unsigned maxHiddenMarks = 0, maxClippedMarks = 0;
unsigned maxSurfaceRows = 0, maxSurfaceRefs = 0, maxUnboundMarks = 0;
unsigned maxParticles = 0, maxFree = 0, maxWater = 0;
void reportPhysics() const {
	fprintf( stderr, "Physics atmosphere peak %u moving blocks\n", maxFieldBlocks );
	const auto& air = dynamics.airBalance();
	fprintf( stderr,
			 "Physics outlets %zu hot, %llu carrier births, %u peak, %llu contacts, %llu refused, %llu lifted, "
			 "kg entered/declined/retained/retired %.9f %.9f %.9f %.9f and cooled %.6f J\n",
			 dynamics.glows().size(), (unsigned long long)air.births, air.peak,
			 (unsigned long long)air.collisions, (unsigned long long)air.denials,
			 (unsigned long long)air.reentrained, air.offered.kg, air.refused.kg, air.settled.kg,
			 air.retired.kg, air.cooledJ );
	const auto roof = dynamics.catchmentBalance();
	const auto& glows = dynamics.glowBalance();
	if ( glows.received )
		fprintf( stderr,
				 "Afterglow sources %llu accepted %llu declined %llu occluded %llu retired %llu sum projected "
				 "%.8g of %.8g cm2\n",
				 (unsigned long long)glows.received, (unsigned long long)glows.accepted,
				 (unsigned long long)glows.rejected, (unsigned long long)glows.occluded,
				 (unsigned long long)glows.retired, glows.launchedCm2, glows.offeredCm2 );
	const auto& runoff = dynamics.runoffAccount();
	fprintf( stderr,
			 "Catchments %.3f m2 initial %.9f m3 + %.9f direct + %.9f routed, stored %.9f shed %.9f departed "
			 "%.9f evaporated %.9f balance %.12g\n",
			 roof.exposedM2, roof.initialM3, roof.incidentM3, roof.receivedM3, roof.storedM3, roof.shedM3,
			 roof.departedM3, roof.evaporatedM3, roof.errorM3() );
	fprintf( stderr,
			 "Roof flight %u peak %llu accepted %llu deferred %llu breaks %llu sprays %llu limited, %.9f m3 "
			 "accepted %.9f airborne %.9f film %.9f channel %.9f roof %.9f other %.9f departed %.9f spray %.9f "
			 "J of %.9f balance %.12g\n",
			 runoff.peak, (unsigned long long)runoff.accepted, (unsigned long long)runoff.denied,
			 (unsigned long long)runoff.breaks, (unsigned long long)runoff.sprays,
			 (unsigned long long)runoff.limited, runoff.admittedM3, runoff.transitM3, runoff.filmM3,
			 runoff.waterM3, runoff.roofM3, runoff.solidM3, runoff.departedM3, runoff.sprayM3, runoff.sprayJ,
			 runoff.strikeJ, runoff.errorM3() );
	const auto pool = dynamics.filmBalance();
	const auto& sole = dynamics.report();
	fprintf( stderr,
			 "Moving supports patches %llu pairs %llu held %llu swept %.12g displaced %.12g extracted %.12g "
			 "admitted %.12g m3 work %.9g shear %.9g launch %.9g J reaction %.7g %.7g %.7g Ns\n",
			 (unsigned long long)sole.wetPatches, (unsigned long long)sole.rimPairs,
			 (unsigned long long)sole.heldPairs, sole.sweptM3, sole.pushedM3, pool.ejectedM3, runoff.fromFilmM3,
			 sole.footWorkJ, sole.footShearJ, sole.footLaunchJ, sole.supportNs.x, sole.supportNs.y,
			 sole.supportNs.z );
	// Film and pore water remain in storage. Only through-flow leaves
	// the bottom of the street. Volume changes include phase expansion.
	fprintf( stderr,
			 "Paving m3 initial %.9f received %.9f runoff %.9f stored %.9f mobile %.9f pores %.9f "
			 "coat %.9f change %.9f evaporated %.9f percolated %.9f drained %.9f overflow %.9f "
			 "departed %.9f ejected %.9f balance %.12f shear %llu %.9f J\n",
			 pool.initialM3, pool.incidentM3, pool.dripM3, pool.storedM3, pool.mobileM3, pool.poreM3,
			 pool.surfaceCoatM3(), pool.changeM3, pool.evaporatedM3, pool.infiltratedM3, pool.drainedM3,
			 pool.overflowM3, pool.departedM3, pool.ejectedM3, pool.errorM3(),
			 (unsigned long long)dynamics.report().shearContacts, dynamics.report().shearLossJ );
	stepCost.report( "tick CPU" );
	packingCost.report( "pack CPU excl buffer wait" );
	pageWaitCost.report( "render page wait" );
	const auto& s = dynamics.report();
	fprintf( stderr,
			 "Physics scene %u static, %u driven, %u linked, %u peak free, %u released, %llu births, %u peak "
			 "active particles, %u solid and %u water contacts, %u refused releases, %u denied emissions, %u "
			 "peak fluid words\n",
			 s.scenery, s.moving, s.fixed, maxFree, s.broken, (unsigned long long)s.births, maxParticles,
			 s.contacts, s.wetContacts, s.rejected, dynamics.particles().denied(), maxWater );
	std::printf( "Physics layers %u occupied, %llu storage refusals, %u peak off page, %.7f J, %.9f kg "
				 "retained, %.9f kg scoured\n",
				 s.marks, (unsigned long long)s.blockedMarks, maxHiddenMarks, s.surfaceWorkJ, s.heldPowderKg,
				 s.scouredKg );
	std::printf( "Physics surface selection %u peak outside guarded lens, %u peak in-view overflow\n",
				 maxClippedMarks, maxHiddenMarks );
	std::printf( "Physics visible charts %u peak, %u index entries, %u peak unbound\n", maxSurfaceRows,
				 maxSurfaceRefs, maxUnboundMarks );
	{
		const auto& service = dynamics.surfaceService();
		const auto describe = []( const char* origin, const char* label, const auto& c ) {
			if ( c.hits )
				std::printf( "Surface %s %s %llu incidents %llu captures, accepted %.12g of %.12g kg and %.12g "
							 "of %.12g J\n",
							 origin, label, (unsigned long long)c.hits, (unsigned long long)c.captured,
							 c.takenKg, c.offeredKg, c.takenJ, c.offeredJ );
		};
		std::printf( "Surface grants %llu town %llu linked %llu released, %llu merged %llu partial. "
					 "Returned %llu no adhesion %llu local full %llu no family %llu no target %llu invalid. "
					 "Storage refused %llu material %.12g kg %.12g J and %llu work records\n",
					 (unsigned long long)service.town, (unsigned long long)service.linked,
					 (unsigned long long)service.released, (unsigned long long)service.merged,
					 (unsigned long long)service.partial, (unsigned long long)service.nonsticking,
					 (unsigned long long)service.saturated, (unsigned long long)service.noFamily,
					 (unsigned long long)service.noTarget, (unsigned long long)service.invalid,
					 (unsigned long long)service.storage, service.blockedKg, service.blockedJ,
					 (unsigned long long)service.workStorage );
		constexpr const char* phases[] = { "None",	"Rain", "Condensate", "Ash",  "Soot",
										   "Ember", "Snow", "Sleet",	  "Dust", "Spark" };
		constexpr const char* finishes[] = {
			"None",	 "Blood",	  "Thread", "Pinion", "Splinter", "Dust",  "Chip",	  "Spark", "Oil",  "Smoke",
			"Spray", "Limestone", "Glass",	"Iron",	  "Wood",	  "Water", "Residue", "Snow",  "Sleet" };
		static_assert( std::size( phases ) == unsigned( physics::FieldKind::Count ) );
		static_assert( std::size( finishes ) == unsigned( physics::Material::Count ) );
		describe( "all", "packets", service.all );
		for ( unsigned i = 0; i < std::size( phases ); ++i )
			describe( "carrier", phases[i], service.phases[i] );
		for ( unsigned i = 0; i < std::size( finishes ); ++i )
			describe( "receiver", finishes[i], service.finishes[i] );
	}
}
void stepPhysics( const Receiver& recipient ) {
	if ( !planningAudio )
		exposedFlights.set( procession.carriers(), procession.departures() );
	const auto begin = Clock::now();
	dynamics.step( city, rig, recipient, cast, procession, entities );
	const auto settled = procession.enemyEvents().size();
	procession.resolveEnvironment( entities, dynamics, recipient, rig.position, rig.injuries(),
								   rig.wallStops() );
	const auto& events = procession.enemyEvents();
	if ( events.size() > settled ) {
		dynamics.lateEffects( entities, events );
		const auto listener = recipient.gloves.body.start[applause::Receipt::Head];
		impacts.late( entities, cameraEntity, std::span( events.begin() + settled, events.size() - settled ),
					  rig.position + recipient.centre( listener ), yaw );
	}
	if ( planningAudio )
		return;
	stepCost.add( 1000. * seconds( begin ), ticks );
	if ( contactTrace ) {
		for ( const auto& event : rig.injuryEvents() )
			contactTrace->take( event, ticks, true, rig.position );
		for ( const auto& event : procession.enemyEvents() )
			contactTrace->take( event, ticks, false, rig.position );
	}
	const auto& s = dynamics.report();
	maxParticles = std::max( maxParticles, s.particles );
	maxFree = std::max( maxFree, s.free );
	if ( !review )
		return;
	auto record = [&]( const auto& event, bool delayed ) {
		const auto& h = event.hit;
		const auto& c = h.contact;
		const auto& r = event.response;
		fprintf( stderr,
				 "Physics commit %llu contact %.4f id %llu %u>%u part %u cm %.3f %.3f %.3f normal %.4f %.4f "
				 "%.4f relative m/s %.3f %.3f %.3f J %.4f Ns %.4f debris %u particles %u feet cm %.3f %.3f "
				 "support %u %u\n",
				 (unsigned long long)ticks, double( ticks ) - ( delayed ? 1. : 0. ) + c.fraction,
				 (unsigned long long)h.serial, h.source, h.recipient, unsigned( h.site.part ), c.pointCm.x,
				 c.pointCm.y, c.pointCm.z, c.normal.x, c.normal.y, c.normal.z, c.velocityMps.x, c.velocityMps.y,
				 c.velocityMps.z, r.transfer.energyJ, r.transfer.normalNs, unsigned( r.debris ), s.particles,
				 s.feet[0].gapCm, s.feet[1].gapCm, unsigned( s.feet[0].onGround ),
				 unsigned( s.feet[1].onGround ) );
	};
	for ( const auto& event : rig.injuryEvents() )
		record( event, true );
	for ( const auto& event : procession.enemyEvents() )
		record( event, false );
}
Buf markerCorners = nil;
void makePhysics() {
	const auto& corners = physics::marker::table().corners;
	static_assert( physics::marker::stride == 132 );
	markerCorners =
		[gpu newBufferWithBytes:corners.data() length:sizeof( corners ) options:MTLResourceStorageModeShared];
	if ( !markerCorners )
		throw std::runtime_error( "Cannot allocate fracture geometry" );
	makeField();
	solidPass = make( @"particleSolid", @"particleFinishSolid", { rgba, MTLPixelFormatRG16Float, rgba }, true,
					  FibrePass::None, samples );
	solidPrepass = make( @"particleSolid", nil, { rgba, MTLPixelFormatRG16Float, rgba }, true,
						 FibrePass::None, samples );
	solidDepth = make( @"particleDepth", nil, {}, true );
	volumePass = make( @"particleVolume", @"particleScatter", { rgba, rgba, rgba, rgba, rgba, rgba }, true,
					   FibrePass::None );
	for ( int i = 0; i < 5; ++i ) {
		waterPool[i] = [gpu newBufferWithLength:sizeof( V4 ) * physics::FluidWorld::maxWords
										options:MTLResourceStorageModeShared];
		need( waterPool[i] != nil, "Water ring buffer allocation" );
		waterPool[i].label = @"Displacement, current and short waves";
		benchPool[i] = [gpu newBufferWithLength:sizeof( V4 ) * physics::bench_skin::capacity
										options:MTLResourceStorageModeShared];
		need( benchPool[i] != nil, "Interceptor ring buffer allocation" );
		benchPool[i].label = @"Interceptor free surface";
	}
	for ( int idx = 0; idx < 3; ++idx ) {
		auto& page = physicsPages[idx];
		page.instances = [gpu newBufferWithLength:sizeof( ParticleInstance ) * physics::Submission::capacity
										  options:MTLResourceStorageModeShared];
		page.water = waterPool[idx];
		page.priorWater = waterPool[idx];
		page.bench = benchPool[idx];
		page.priorBench = benchPool[idx];
		page.layers = [gpu newBufferWithLength:sizeof( SurfaceDraw ) options:MTLResourceStorageModeShared];
		page.layers.label = @"Receiver charts, abrasion, compression and dust";
		page.media =
			[gpu newBufferWithLength:sizeof( lighting::MediumBank ) options:MTLResourceStorageModeShared];
		need( page.media != nil, "Liquid medium survey allocation" );
		page.media.label = @"Physical surface optical media";
		page.ready = dispatch_semaphore_create( 1 );
		need( page.instances && page.water && page.layers && page.ready, "Physics upload allocation" );
		page.instances.label = @"Free and linked bodies, droplets and suspended matter";
	}
}
void preparePhysics() {
	const auto begin = Clock::now();
	const auto& prior = physicsPages[physicsSlot];
	physicsSlot = ( physicsSlot + 1 ) % 3;
	auto& page = physicsPages[physicsSlot];
	if ( dispatch_semaphore_wait( page.ready, dispatch_time( DISPATCH_TIME_NOW, 10 * NSEC_PER_SEC ) ) )
		throw std::runtime_error( "Timed out waiting for physics upload" );
	const auto readyTime = Clock::now();
	pageWaitCost.add( 1000. * std::chrono::duration<double>( readyTime - begin ).count(), ticks );
	auto* objects = static_cast<ParticleInstance*>( page.instances.contents );
	auto* layers = static_cast<SurfaceDraw*>( page.layers.contents );
	const auto* optics = static_cast<const lighting::Coefficients*>( opticalMaterials.contents );
	const physics::surface::Lens surfaceLens{ staticClip,
											  view.now.eyes,
											  view.viewport,
											  view.focus,
											  { optics, opticalMaterials.length / sizeof( *optics ) } };
	particleCounts = dynamics.submit( particleHistory, { objects, physics::Submission::capacity }, origin, cut,
									  layers, true, &surfaceLens );
	prepareField( page );
	maxHiddenMarks = std::max( maxHiddenMarks, layers->page.dropped );
	maxClippedMarks = std::max( maxClippedMarks, layers->page.spare[1] );
	maxSurfaceRows = std::max( maxSurfaceRows, std::max( layers->page.count, layers->atlas.count ) );
	maxSurfaceRefs = std::max( maxSurfaceRefs, layers->atlas.used );
	maxUnboundMarks = std::max( maxUnboundMarks, layers->atlas.unbound );
	// A replay copy may reuse these GPU allocations. A cut invalidates
	// all slots, even the two that are not being written now.
	if ( cut )
		for ( auto& other : physicsPages )
			other.valid = false;
	// Reallocate only after this command page has been returned to us.
	// Word counts include the header, survey directory and resident subcells.
	constexpr size_t streetLimit = physics::StreetFilm::maxSurveyWords;
	auto filmBuffer = [&]( Buf current, size_t count, NSString* label ) -> Buf {
		need( count > 0 && count <= streetLimit, "Paving survey size" );
		if ( current && current.length / sizeof( V4 ) >= count )
			return current;
		constexpr size_t unit = 16384; // quarter MiB allocation increments
		const size_t capacity = std::min( streetLimit, ( ( count + unit - 1 ) / unit ) * unit );
		Buf result = [gpu newBufferWithLength:sizeof( V4 ) * capacity options:MTLResourceStorageModeShared];
		need( result != nil, "Paving survey allocation" );
		result.label = label;
		return result;
	};
	// Pigeonhole-safe 5-slot ring allocator: across the 2 other in-flight
	// physicsPages, at most 4 distinct buffers ({cur, prior} x 2) are pinned
	// by the GPU, so at least 1 of the 5 slots is guaranteed unreferenced on
	// every possible changed/unchanged/cut frame sequence.
	const auto& other1 = physicsPages[( physicsSlot + 1 ) % 3];
	const auto& other2 = physicsPages[( physicsSlot + 2 ) % 3];
	auto acquireRingSlot = [&]( const auto& pool, Buf o1Cur, Buf o1Prior, Buf o2Cur, Buf o2Prior ) -> unsigned {
		for ( unsigned k = 0; k < 5; ++k ) {
			Buf b = pool[k];
			if ( !b || ( b != o1Cur && b != o1Prior && b != o2Cur && b != o2Prior ) )
				return k;
		}
		throw std::logic_error( "Exhausted 5-slot immutable physics ring" );
	};

	const size_t filmWords = dynamics.streetWords();
	const bool reusePrior = !cut && prior.valid && !simd_any( prior.origin != origin );
	if ( reusePrior && prior.film && prior.filmWords == filmWords &&
		 prior.filmRevision == dynamics.filmRevision() ) {
		page.film = prior.film;
		page.filmWords = prior.filmWords;
		page.filmRevision = prior.filmRevision;
	} else {
		const unsigned slot =
			acquireRingSlot( filmPool, other1.film, other1.priorFilm, other2.film, other2.priorFilm );
		filmPool[slot] = filmBuffer( filmPool[slot], filmWords, @"Paving depth, retention and flow" );
		page.film = filmPool[slot];
		const auto n = dynamics.packFilm( { static_cast<V4*>( page.film.contents ), filmWords }, origin );
		need( n == filmWords, "Incomplete paving film" );
		page.filmWords = n;
		page.filmRevision = dynamics.filmRevision();
	}
	if ( reusePrior && prior.bench && prior.benchRevision == dynamics.benchRevision() ) {
		page.bench = prior.bench;
		page.benchWords = prior.benchWords;
		page.benchRevision = prior.benchRevision;
	} else {
		const unsigned slot =
			acquireRingSlot( benchPool, other1.bench, other1.priorBench, other2.bench, other2.priorBench );
		page.bench = benchPool[slot];
		const size_t count = dynamics.packBench(
			{ static_cast<V4*>( page.bench.contents ), physics::bench_skin::capacity }, origin );
		need( count > 0 && count <= physics::bench_skin::capacity, "Incomplete interceptor packet" );
		page.benchWords = count;
		page.benchRevision = dynamics.benchRevision();
	}
	if ( reusePrior && prior.water && !waterHistory.active() &&
		 prior.waterRevision == dynamics.waterRevision() ) {
		page.water = prior.water;
		page.waterWords = prior.waterWords;
		page.waterBoundCm = prior.waterBoundCm;
		page.waterRevision = prior.waterRevision;
	} else {
		const unsigned slot =
			acquireRingSlot( waterPool, other1.water, other1.priorWater, other2.water, other2.priorWater );
		page.water = waterPool[slot];
		auto* water = static_cast<V4*>( page.water.contents );
		size_t packed =
			dynamics.packWater( { water, physics::FluidWorld::maxWords }, origin, &waterHistory, cut );
		need( packed > 0 && packed <= physics::FluidWorld::maxWords, "Incomplete fluid packing" );
		maxWater = std::max( maxWater, unsigned( packed ) );
		page.waterWords = packed;
		page.waterBoundCm = dynamics.waterBoundCm();
		page.waterRevision = dynamics.waterRevision();
	}
	page.origin = origin;
	page.valid = true;
	// Material follows solution state independently of whether a wave
	// changed. This table lives on the same leased page as the drawn skin.
	{
		std::array<physics::liquids::LiquidSurface, physics::FluidWorld::maxBoxes> bodies;
		const auto n = dynamics.liquidSurfaces( bodies, origin );
		auto& bank = *static_cast<lighting::MediumBank*>( page.media.contents );
		opticalPublisher.publish( bank, opticalMedium, std::span( bodies ).first( n ) );
		liquidRoutes.bind( bank, std::span( bodies ).first( n ) );
		if ( !reportedOptics && n > 0 ) {
			// Record profiled receiver state once, at actual submission.
			const auto key = unsigned( bank.bodies[0].surface.y );
			const auto& first = bodies[0];
			fprintf( stderr,
					 "Optics %zu reaches, %u media, %llu windows. First %llu T %.4f K p %.1f Pa rho %.5f kg/m3 "
					 "n %.8f origin %.0f %.0f reach %.1f %.1f %.3f cm\n",
					 n, unsigned( bank.count.y ), (unsigned long long)opticalPublisher.quadratures(),
					 (unsigned long long)first.id, first.properties.kelvin, first.properties.pressurePa,
					 first.properties.densityKgM3, bank.records[key].scatterIor.w, origin.x, origin.y,
					 first.lowerCm.x, first.lowerCm.y, first.upperCm.z );
			fprintf( stderr, "Liquid surfaces %.0f resident, %.0f active, %.0f at authored fill\n",
					 bank.count.z, bank.count.w, bank.count.z - bank.count.w );
			reportedOptics = true;
		}
	}
	// Zero-copy snapshot handoff: bind the immutable ring buffers directly
	// instead of memcpy'ing tens of MiB per frame.
	const auto& drawn = cut || !prior.valid ? page : prior;
	need( drawn.water && drawn.waterWords > 0 && drawn.waterWords <= physics::FluidWorld::maxWords,
		  "Missing previous water state" );
	page.priorWater = drawn.water;
	page.priorBoundCm = drawn.waterBoundCm;
	need( drawn.film && drawn.filmWords <= drawn.film.length / sizeof( V4 ), "Invalid previous street survey" );
	page.priorFilm = drawn.film;
	page.priorFilmWords = drawn.filmWords;
	need( drawn.bench && drawn.benchWords > 0 && drawn.benchWords <= physics::bench_skin::capacity,
		  "Missing previous interceptor state" );
	page.priorBench = drawn.bench;
	packingCost.add( 1000. * seconds( readyTime ), ticks );
}
void bindParticleLight( Encoder e ) {
	[e setFragmentTexture:depthLight atIndex:0];
	[e setFragmentTexture:windowDepth atIndex:1];
	[e setFragmentTexture:moonDepth atIndex:2];
	[e setFragmentTexture:otherLight atIndex:3];
	[e setFragmentTexture:nearMoon atIndex:4];
	[e setFragmentTexture:nearWindow atIndex:5];
	[e setFragmentTexture:district.bounce atIndex:6];
	[e setFragmentBuffer:district.transfer offset:0 atIndex:14];
	[e setFragmentTexture:district.heavens atIndex:42];
	[e setFragmentTexture:district.gas atIndex:9];
	[e setFragmentTexture:dischargeMap() atIndex:10];
	[e setFragmentTexture:district.cover atIndex:11];
	[e setFragmentBuffer:opticalMaterials offset:0 atIndex:5];
	[e setFragmentBuffer:physicsPages[physicsSlot].layers offset:0 atIndex:9];
	[e setFragmentBytes:&localShadows length:sizeof localShadows atIndex:3];
}
void drawSolids( Encoder e, bool colour, bool prepassOnly = false ) {
	if ( !particleCounts.opaque )
		return;
	[e setRenderPipelineState:prepassOnly ? solidPrepass : ( colour ? solidPass : solidDepth )];
	[e setVertexBuffer:markerCorners offset:0 atIndex:4];
	[e setVertexBuffer:physicsPages[physicsSlot].instances offset:0 atIndex:0];
	if ( colour && !prepassOnly )
		bindParticleLight( e );
	[e drawPrimitives:MTLPrimitiveTypeTriangle
		  vertexStart:0
		  vertexCount:physics::marker::stride
		instanceCount:particleCounts.opaque];
}
void drawVolumes( Command cmd, Encoder e ) {
	auto open = physicsPages[physicsSlot].ready;
	// This is the last consumer, including when a profiling capture
	// splits the command at every light, opaque and fibre pass.
	[cmd addCompletedHandler:^( id<MTLCommandBuffer> ) {
	  dispatch_semaphore_signal( open );
	}];
	drawField( e );
	if ( !particleCounts.transparent )
		return;
	const auto buffer = physicsPages[physicsSlot].instances;
	const auto first = sizeof( ParticleInstance ) * particleCounts.opaque;
	[e setRenderPipelineState:volumePass];
	[e setVertexBuffer:buffer offset:first atIndex:0];
	const M4 unproject = simd_inverse( view.now.clip );
	[e setVertexBytes:&unproject length:sizeof unproject atIndex:2];
	[e setFragmentBuffer:buffer offset:first atIndex:4];
	bindParticleLight( e );
	// Hair depth is read-only. The depth test is disabled after
	// illuminate. The volume clips both endpoints to resolved Z.
	[e setFragmentTexture:depth atIndex:7];
	[e setFragmentTexture:color atIndex:8];
	[e drawPrimitives:MTLPrimitiveTypeTriangleStrip
		  vertexStart:0
		  vertexCount:4
		instanceCount:particleCounts.transparent];
}
