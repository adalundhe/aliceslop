// Use the saved static triangle reader as a control. It gets newly
// transformed geometry every time, whereas the rigid path sees identical
// immutable vertex and index buffers at every angle.
std::vector<Result> movingFixtures( id<MTLCommandQueue> queue, Probe mobile, Probe literal ) {
	using S = environment::StormRelief;
	auto gpu = queue.device;
	City world;
	const V3 low{ 10000, 0, 0 };
	world.stream( low + V3{ 2500, 2500, 0 } );
	const auto pages = world.parcels();
	const auto p = std::find_if( pages.begin(), pages.end(),
								 []( const auto& cell ) { return cell.x == 2 && cell.y == 0; } );
	check( p != pages.end() && world.stormPort( *p ), "Missing active station" );
	const auto& iron = world.stormLeaf( *p );
	auto gpuIron = upload( gpu, iron );
	auto second = panel( 43 );
	auto gpuPanel = upload( gpu, second );
	auto front = panel( 47 );
	auto mirror = panel( 48 );
	Streets collection{};
	collection[0] = upload( gpu, front );
	collection[1] = upload( gpu, mirror );
	std::array<City::Parcel, 4> cells{};
	for ( size_t k = 0; k < cells.size(); ++k ) {
		cells[k].slot = k;
		cells[k].lod = 0;
	}
	cells[0].origin = { -23, -101, -20 };
	cells[1].origin = { -23, -101, 6 };
	std::vector<Result> observed;
	uint32_t step = 0, hits = 0, misses = 0;
	for ( float angle : { 0.f, -.165f, -.362f, -.545f, -.737f, -.842f, S::openRad, -.93f, -.42f, 0.f } ) {
		@autoreleasepool {
			++step;
			const V3 origin = step < 5 ? V3{} : V3{ -228, 413, -7 };
			auto& scene = mobile.rays;
			scene.stream( queue, { cells.data(), 2 }, origin, collection );
			V3 shifted = V3{ -23, -101, 2 };
			M4 main = environment::hungPose( -origin, S::axis, angle );
			M4 other = environment::hungPose( shifted - origin, V3{ 0, 1, 0 }, .14f );
			std::array<rays::Rigid, 2> layer{
				{ { world.stormPort( *p )->portId, { gpuIron.vertices, gpuIron.indices, gpuIron.count }, main },
				  { uint64_t( 1 ) << 43, { gpuPanel.vertices, gpuPanel.indices, gpuPanel.count }, other } } };
			scene.pose( layer );
			auto n = scene.uploadBytes();
			scene.pose( layer );
			check( scene.uploadBytes() == n && scene.rigidBuilds() == 2 && scene.rigidCount() == 2,
				   "Rebuilt moving tree" );
			auto invalid = layer;
			invalid[1].owner = invalid[0].owner;
			reject( [&] { scene.pose( invalid ); } );
			invalid = layer;
			invalid[1].model.columns[2] *= -1;
			reject( [&] { scene.pose( invalid ); } );
			invalid = layer;
			invalid[0].model.columns[0].x = INFINITY;
			reject( [&] { scene.pose( invalid ); } );
			auto bake = []( Mesh m, V3 axis, float a ) {
				for ( auto& v : m.vertices ) {
					const auto q = simd_quaternion( a, axis );
					v.p.xyz = simd_act( q, V3( v.p.xyz ) );
					v.n.xyz = simd_act( q, V3( v.n.xyz ) );
				}
				return m;
			};
			cells[2].origin = { 0, 0, 0 };
			cells[3].origin = shifted;
			collection[2] = upload( gpu, bake( iron, S::axis, angle ) );
			collection[3] = upload( gpu, bake( second, V3{ 0, 1, 0 }, .14f ) );
			literal.rays.stream( queue, cells, origin, collection );
			std::vector<Request> queries;
			for ( int x = -7; x <= 7; ++x )
				for ( int z = 0; z <= 12; ++z )
					for ( int d : { -1, 1 } ) {
						V3 q = V3{ 6.176f * x + .117f, -94.f * d, -5.873f * z - .229f } - origin;
						queries.push_back( { simd_make_float4( q, 0 ), { .0036f, float( d ), .0039f, 160 } } );
					}
			queries.push_back( { simd_make_float4( V3{ -20, -96, 30 } - origin, 0 ), { 0, 0, -1, 70 } } );
			queries.push_back( { simd_make_float4( V3{ -20, -96, 30 } - origin, 0 ),
								 { 0, 0, -1, 70 },
								 { 6 - origin.z, 0, 0, 0 } } );
			queries.push_back( { simd_make_float4( V3{ -20, -96, 30 } - origin, 0 ),
								 { 0, 0, -1, 26 },
								 { 6 - origin.z, 0, 0, 0 } } );
			queries.push_back( { simd_make_float4( V3{ -20, -96, 30 } - origin, 29 ), { 0, 0, -1, 70 } } );
			auto a = run( queue, mobile, queries );
			auto b = run( queue, literal, queries );
			compare( a, b );
			size_t end = a.size();
			check( a[end - 4].base.w == 48 && a[end - 3].base.w == 43 && !a[end - 2].valid() &&
					   a[end - 1].base.w == 47,
				   "Nearest stationary, rigid or interface" );
			for ( size_t i = 0; i < end - 4; ++i ) {
				if ( a[i].valid() ) {
					check( a[i].base.w == 44, "Wrong moving material" );
					++hits;
				} else
					++misses;
			}
			observed.insert( observed.end(), a.begin(), a.end() );
		}
	}
	check( hits > 0 && misses > 0, "Missing positive and negative controls" );
	auto& scene = mobile.rays;
	scene.pose( {} );
	check( !scene.rigidCount(), "Retired leaf still active" );
	const Request exit[] = { { { 228.f, -513.f, -38.f, 0.f }, { 0, 1, 0, 200 } } };
	check( !run( queue, mobile, exit )[0].valid(), "Closed pose ghost" );
	std::printf( "Moving fitting %zu rays, %u gate hits %u clear in %u poses, %llu moving builds\n",
				 observed.size(), hits, misses, step, (unsigned long long)scene.rigidBuilds() );
	return observed;
}
