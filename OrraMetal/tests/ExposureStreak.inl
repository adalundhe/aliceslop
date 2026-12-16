// Compare the analytic chord integral against direct temporal quadrature.
// Include a zero-length trajectory, negative motion, partially exposed
// endpoints, a ray parallel to travel, and a complete miss.
void shutterTest() {
	float error = 0.f;
	int cases = 0;
	for ( float x : { -16.f, -1.1f, -.49f, 0.f, .35f, 1.05f, 9.f, 25.f } )
		for ( float y : { 0.f, .6f, .97f, 1.01f } )
			for ( float v : { 0.f, .1f, -4.f, 12.f, -20.f, 41.f } ) {
				const V3 eye = { x, y, -15 }, ray = { 0, 0, 1 }, drift = { v, 0, 2 };
				const auto interval = dropWindow( eye, ray, drift );
				check( interval.weight >= 0.f && interval.weight < 1.0005f && interval.phase >= 0 &&
						   interval.phase <= 1,
					   "Invalid time aperture" );
				const auto chord = [&]( double t ) {
					const double a = x - t * v;
					return 2 * std::sqrt( std::max( 0., 1. - a * a - double( y ) * y ) );
				};
				constexpr int n = 8192;
				double reference = 0;
				for ( int j = 0; j < n; ++j )
					reference += chord( double( j + .5 ) / n ) / n;
				const double estimate = interval.weight * chord( interval.phase );
				error = std::max( error, float( std::abs( estimate - reference ) ) );
				++cases;
			}
	check( error < .0001f, "Exposure brightness integration" );
	Particles cloud, repeat;
	RigidIndex empty;
	empty.build( {} );
	weather::Exposure wet;
	wet.rain = 1;
	auto enter = [&]( Particles& a ) { a.weather( wet, {}, 657, 0, 0, 1, nullptr, earth, &empty ); };
	enter( cloud );
	enter( repeat );
	check( cloud.births() > 1000 && !cloud.denied() && cloud.digest() == repeat.digest(),
		   "Incomplete wet column" );
	int bottom = 0, top = 0;
	for ( auto& q : cloud.active() ) {
		check( q.precipitation && q.positionCm.z >= 0 && q.positionCm.z <= 600,
			   "Historical emission outside column" );
		bottom += q.positionCm.z < 100;
		top += q.positionCm.z >= 500;
	}
	check( bottom > 100 && top > 100, "Artificial shower front" );
	Particles dry;
	dry.weather( {}, {}, 657, 0, 0, 0, nullptr, earth, &empty );
	check( !dry.births(), "Clear start had precipitation" );
	Submission history;
	Particle drop = cloud.active().front();
	ParticleInstance input[1]{};
	auto write = [&]( bool cut = false ) {
		history.write( input, {}, cut, {}, {}, { &drop, 1 } );
		return input[0].exposure;
	};
	const auto initial = write();
	check( initial.y == 0 && initial.z == fall::multiplicity && initial.x <= fall::sample.sampleSeconds,
		   "Exposure on birth" );
	for ( int elapsed : { 1, 2, 6, 0, 4 } ) {
		drop.age += elapsed * SimulationTick;
		drop.positionCm += drop.velocityMps * ( 100.f * elapsed * SimulationTick );
		const auto refreshed = write();
		const float target =
			elapsed ? std::min( 1.f, fall::sample.sampleSeconds / ( elapsed * SimulationTick ) ) : 0.f;
		check( std::abs( refreshed.y - target ) < .0001f, "Simulated and submitted times confused" );
	}
	check( write( true ).y == 0, "Cut carried a stale exposure" );
	drop.material = Material::Spray;
	check( write().z == 1.f, "A secondary splash multiplied into an optical column" );
	drop.precipitation = false;
	drop.material = Material::Blood;
	check( write().x == 0 && write().z == 1, "Contact pigment inherited rain population" );
	check( std::abs( fall::multiplicity * fall::meanMassKg() * fall::sample.waterPerSecond -
					 FOrraPrecipitation::LiquidKgM2S( 1.f ) * fall::sample.sideM * fall::sample.sideM ) < 1.e-6,
		   "Doubled accelerated weather time or lost physical flux" );
	printf( "Shutter %d cases, error %.7f, mean mass %.5f mg, %.2f represented per trace, %llu initially "
			"resident\n",
			cases, error, fall::meanMassKg() * 1.e6, fall::multiplicity, (unsigned long long)cloud.births() );
}
