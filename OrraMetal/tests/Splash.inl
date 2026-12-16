void splashTest() {
	// A moving receiver and the same experiment in its local frame
	// produce the same expense, count and relative exit velocity.
	Collision hit;
	hit.b = 41;
	hit.normal = V3{ 0, 0, 1 };
	hit.frictionB = .64f;
	hit.restitutionB = .125f;
	unsigned ejected = 0;
	float maximum = 0;
	for ( float r : { .062f, .10f, .184f } )
		for ( float speed : { -3.f, 0.f, .2f, 1.2f, 3.f, 6.3f, 9.1f } )
			for ( float side : { -9.f, 0.f, 10.f } ) {
				hit.relativeMps = V3{ side, 0, -speed };
				const V3 shift{ 2.1f, -3.f, 7.2f };
				auto a = rain::eject( 7000, hit.relativeMps, r, hit );
				auto b = rain::eject( 7000, hit.relativeMps + shift, r, hit );
				check( bool( a ) == bool( b ), "Frame-dependent splash admission" );
				if ( speed <= .2f )
					check( !a, "Outgoing or slow water emitted a spray" );
				if ( !a )
					continue;
				++ejected;
				const float kg = sphereKg( r, substance( Material::Water ).densityKgM3 );
				const float child = sphereKg( a.radiusCm, substance( Material::Spray ).densityKgM3 );
				const float ratio = ( a.kineticJ + a.surfaceJ ) / ( .5f * kg * speed * speed );
				maximum = std::max( maximum, ratio );
				check( a.radiusCm == b.radiusCm && a.kineticJ == b.kineticJ &&
						   simd_length( a.velocityMps + shift - b.velocityMps ) < 1.e-5f,
					   "Active surface counted wind or translation twice" );
				check( simd_dot( a.velocityMps, hit.normal ) > 0 &&
						   ratio <= rain::law.maxEnergyShare + .000001f &&
						   child <= kg * rain::law.maxMassShare * 1.00001f && a.surfaceJ > 0,
					   "Unpaid breakup" );
			}
	check( ejected >= 18, "Impact loss suppressed the high-speed family" );
	auto noWater = std::make_unique<FluidWorld>();
	// A driven receiver crossing a release immediately used to be
	// excluded for 25 ms, even with a different identity.
	RigidIndex scene;
	Collider moving;
	moving.id = ( 3ull << 60 ) | 0x3344;
	moving.positionCm = V3{ 0, 0, -.5f };
	moving.shape.halfCm = V3{ 50, 50, .5f };
	moving.velocityMps = V3{ 0, 0, 12 };
	moving.group = drivenGroup;
	moving.friction = .37f;
	moving.restitution = .21f;
	moving.material = Material::Iron;
	scene.build( { &moving, 1 } );
	const auto measured = scene.sweepSphere( V3{ 0, 0, 5 }, V3{ 0, 0, 5 }, .1f );
	check( measured.b == moving.id && measured.materialB == moving.material &&
			   measured.restitutionB == moving.restitution && measured.frictionB == moving.friction,
		   "Sweep lost the receiving surface" );
	const auto separating = scene.sweepSphere( V3{ 0, 0, .05f }, V3{ 0, 0, 14 }, .1f );
	check( !separating.b, "Outgoing pair recaught" );
	const Emission oil{ 1121, Material::Oil, V3{ 0, 0, 2.1f }, V3{ 0, 0, -1 }, V3{ 0, 0, -1 }, .13f, 1.f, 0.f };
	auto wet = std::make_unique<Particles>();
	wet->emit( oil );
	const auto born = wet->births();
	check( born > 0, "Empty collision exercise" );
	wet->step( scene, *noWater, {}, earth );
	check( wet->impacts() == born && wet->active().empty(), "Newborn passed through a driven receiver" );
	moving.velocityMps = V3{ 0, 0, -12 };
	scene.build( { &moving, 1 } );
	wet->emit( oil );
	wet->step( scene, *noWater, {}, earth );
	check( wet->impacts() == born && wet->active().size() == born, "Departing receiver suppressed new matter" );

	// Preserve one-time deposit and deterministic replacement IDs through
	// a second fall, subsequent retirement, and reversed job scheduling.
	moving.group = sceneryGroup;
	moving.id = 1ull << 60;
	moving.shape.halfCm = V3{ 900, 900, .5f };
	moving.velocityMps = {};
	scene.build( { &moving, 1 } );
	auto field = std::make_unique<Particles>();
	weather::Exposure rain;
	rain.rain = 1;
	for ( int i = 0; i < 25; ++i )
		field->weather( rain, V3{ 0, 0, -530 }, 2 );
	auto reversed = std::make_unique<Particles>( *field );
	const auto parents = field->births();
	uint64_t newId = 0;
	for ( int i = 0; i < 250; ++i ) {
		field->step( scene, *noWater, rain, earth );
		reversed->stepBatch( scene, *noWater, rain, earth, nullptr, nullptr, []( size_t n, auto run ) {
			while ( n )
				run( --n );
		} );
		check( field->digest() == reversed->digest(), "Rain depends on scheduling" );
		const auto& b = field->rainBalance();
		double flight = 0;
		for ( const auto& p : field->active() ) {
			flight += p.liquidM3();
			if ( p.material == Material::Spray ) {
				check( p.id > ( ( 6ull << 60 ) | parents ) && p.precipitation, "Reused parent identity" );
				newId = p.id;
			}
		}
		check( std::abs( b.admittedM3 - ( flight + b.retainedM3 + b.lostM3 + b.deliveredM3 ) ) < 1.e-12,
			   "Water created or lost at solid contact" );
	}
	const auto& b = field->rainBalance();
	check( newId && b.splashed >= parents / 2 && b.splashed <= parents && b.deliveredM3 == 0. &&
			   field->active().empty() && !field->denied(),
		   "Spray cascade or missing response" );
	printf( "Rain parent %llu daughter %llu, %g L retained, %g L out, peak child cost %.5f of incident\n",
			(unsigned long long)parents, (unsigned long long)b.splashed, 1000 * b.retainedM3, 1000 * b.lostM3,
			maximum );
}
