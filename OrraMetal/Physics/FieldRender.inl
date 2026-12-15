// The weather volume is sampled in world space. A page belongs to one
// submitted view until the last encoder finishes reading the upload.
static constexpr unsigned fieldCapacity = physics::field::weatherLimit + physics::field::AirCargo::capacity +
										  physics::roof::Flights::capacity +
										  2u * physics::field::CarrierHistory::capacity;
static_assert( fieldCapacity <= field_work::sourceCapacity );
static_assert( physics::field::emissionKind == 10 );
static constexpr unsigned fieldWorkLimit =
	physics::field::maxWeatherGroups + physics::field::AirCargo::capacity + physics::roof::Flights::capacity +
	2u * physics::field::CarrierHistory::maxGroups;
physics::field::WeatherHistory weatherHistory;
physics::field::Exposures exposedFlights;
physics::field::AirHistory airHistory;
physics::field::RunoffHistory runoffHistory;
physics::field::CarrierHistory carrierHistory, scatterHistory;
Pipeline fieldPass = nil;
unsigned maxFieldBlocks = 0;
void makeField() {
	auto* descriptor = [MTLMeshRenderPipelineDescriptor new];
	descriptor.label = @"Airborne matter";
	descriptor.maxTotalThreadsPerMeshThreadgroup = 32;
	descriptor.meshThreadgroupSizeIsMultipleOfThreadExecutionWidth = YES;
	descriptor.rasterSampleCount = 1;
	descriptor.depthAttachmentPixelFormat = z32;
	for ( unsigned i = 0; i < 6; ++i )
		descriptor.colorAttachments[i].pixelFormat = rgba;
	bool measure = contactTrace.has_value();
	auto* constants = [MTLFunctionConstantValues new];
	[constants setConstantValue:&measure type:MTLDataTypeBool atIndex:22];
	NSError* failure = nil;
	descriptor.meshFunction =
		[library newFunctionWithName:@"fieldMesh" constantValues:constants error:&failure];
	need( descriptor.meshFunction, "Field mesh shader", failure );
	descriptor.fragmentFunction =
		[library newFunctionWithName:@"fieldScatter" constantValues:constants error:&failure];
	need( descriptor.fragmentFunction, "Field scattering shader", failure );
	fieldPass = [gpu newRenderPipelineStateWithMeshDescriptor:descriptor
													  options:MTLPipelineOptionNone
												   reflection:nullptr
														error:&failure];
	need( fieldPass, "Field optical pipeline", failure );
	need( fieldPass.meshThreadExecutionWidth == 32, "Field mesh requires 32-wide threadgroups" );
	for ( auto& page : physicsPages ) {
		page.packets =
			[gpu newBufferWithLength:fieldCapacity * sizeof( FieldBatch ) options:MTLResourceStorageModeShared];
		page.fieldWork =
			[gpu newBufferWithLength:fieldWorkLimit * sizeof( unsigned ) options:MTLResourceStorageModeShared];
		if ( measure )
			page.fieldEvidence =
				[gpu newBufferWithLength:fieldWorkLimit * 16 options:MTLResourceStorageModeShared];
		need( page.fieldWork && page.packets && ( !measure || page.fieldEvidence ), "Field packet allocation" );
		page.packets.label = @"Moving precipitation and entrained air";
		page.fieldEvidence.label = @"Particle footprint witnesses";
	}
}
void prepareField( PhysicsPage& page ) {
	const physics::field::Observer observer{ origin, view.now.eyes.xyz, view.now.clip, cut };
	std::span<FieldBatch> rows{ static_cast<FieldBatch*>( page.packets.contents ), fieldCapacity };
	// Sample history before write() advances the last rendered state.
	page.wind = { dynamics.atmosphere().eddy.relative( origin ),
				  weatherHistory.last.eddy.relative( weatherHistory.originCm ) };
	page.fieldCount = weatherHistory.write( dynamics.atmosphere(), observer, rows );
	const unsigned weatherCount = page.fieldCount;
	page.fieldCount +=
		airHistory.write( dynamics.airborne(), dynamics.originCm(), dynamics.atmosphere().air.airC, observer,
						  rows.subspan( weatherCount ), dynamics.atmosphere().air.humidity );
	page.fieldCount += runoffHistory.write( dynamics.runoff(), dynamics.originCm(), observer,
											rows.subspan( page.fieldCount ) );
	page.fieldCount += scatterHistory.write( dynamics.afterglow(), observer, rows.subspan( page.fieldCount ) );
	page.fieldCount += exposedFlights.write( carrierHistory, observer, rows.subspan( page.fieldCount ) );
	page.fieldGroups = physics::field::schedule(
		rows.first( page.fieldCount ), { static_cast<unsigned*>( page.fieldWork.contents ), fieldWorkLimit } );
	maxFieldBlocks = std::max( maxFieldBlocks, page.fieldCount );
	// One immutable copy per published district. All in-flight pages
	// keep the old MTLBuffer alive until their own GPU completion.
	if ( page.fieldCount && ( !page.canopy || page.rainRevision != dynamics.rainRevision() ) ) {
		page.canopy = nil;
		page.rainRevision = dynamics.rainRevision();
		for ( auto& sibling : physicsPages )
			if ( sibling.canopy && sibling.rainRevision == page.rainRevision ) {
				page.canopy = sibling.canopy;
				break;
			}
		if ( !page.canopy ) {
			const auto data = dynamics.rainPage();
			need( !data.empty() && page.rainRevision, "Missing weather geometry" );
			page.canopy = [gpu newBufferWithBytes:data.data()
										   length:data.size_bytes()
										  options:MTLResourceStorageModeShared];
			need( page.canopy, "Weather geometry allocation" );
			page.canopy.label = @"Roofs, walls and soffits";
		}
	}
	if ( page.fieldEvidence && page.fieldCount )
		std::memset( page.fieldEvidence.contents, 0, page.fieldGroups * 16 );
}
// Only after completion, only for an explicit trace. Multiple fragments
// of the same particle set one bit. Optical depth does not imply a colour
// change when the drop returns the same radiance as its background.
void reportField( int picture ) const {
	const auto& page = physicsPages[physicsSlot];
	if ( !page.fieldEvidence || !page.fieldCount )
		return;
	auto* flags = static_cast<const uint32_t*>( page.fieldEvidence.contents );
	auto* packets = static_cast<const FieldBatch*>( page.packets.contents );
	constexpr unsigned kinds = physics::field::emissionKind + 1;
	unsigned tally[kinds][5]{};
	for ( unsigned i = 0; i < page.fieldCount; ++i ) {
		const auto& b = packets[i];
		need( b.kind > 0 && b.kind < kinds && b.lanes <= 65535, "Invalid field identity" );
		auto& t = tally[b.kind];
		t[0] += b.lanes;
	}
	auto* groups = static_cast<const uint32_t*>( page.fieldWork.contents );
	for ( unsigned i = 0; i < page.fieldGroups; ++i ) {
		auto& t = tally[packets[field_work::source( groups[i] )].kind];
		for ( unsigned j = 0; j < 4; ++j )
			t[1 + j] += std::popcount( flags[4 * i + j] );
	}
	for ( unsigned i = 1; i < kinds; ++i ) {
		const auto& t = tally[i];
		if ( !t[0] )
			continue;
		need( t[0] >= t[1] && t[1] >= t[2] && t[2] >= t[3] && t[3] >= t[4], "Inconsistent particle readback" );
		fprintf( stderr,
				 "Field frame %d kind %u lanes %u raster %u contribute %u opacity1code %u opacity10pc %u\n",
				 picture, i, t[0], t[1], t[2], t[3], t[4] );
	}
}
void drawField( Encoder e ) {
	const auto& page = physicsPages[physicsSlot];
	if ( !page.fieldCount )
		return;
	[e setRenderPipelineState:fieldPass];
	[e setCullMode:MTLCullModeNone];
	[e setMeshBuffer:page.packets offset:0 atIndex:0];
	[e setMeshBuffer:page.canopy offset:0 atIndex:9];
	const auto localOrigin =
		simd_make_float4( origin - dynamics.originCm(), 100.f * physics::fall::sample.sideM );
	[e setMeshBytes:&localOrigin length:sizeof( localOrigin ) atIndex:10];
	[e setMeshBytes:&view length:sizeof view atIndex:1];
	[e setMeshBytes:&localShadows length:sizeof localShadows atIndex:3];
	[e setMeshBytes:&page.wind length:sizeof page.wind atIndex:4];
	[e setMeshBuffer:opticalMaterials offset:0 atIndex:5];
	[e setMeshTexture:depthLight atIndex:0];
	[e setMeshTexture:windowDepth atIndex:1];
	[e setMeshTexture:moonDepth atIndex:2];
	[e setMeshTexture:otherLight atIndex:3];
	[e setMeshTexture:district.bounce atIndex:6];
	[e setMeshBuffer:district.transfer offset:0 atIndex:14];
	[e setMeshTexture:district.heavens atIndex:42];
	[e setMeshTexture:district.gas atIndex:9];
	[e setMeshTexture:dischargeMap() atIndex:10];
	[e setMeshTexture:district.cover atIndex:11];
	if ( page.fieldEvidence ) {
		[e setMeshBuffer:page.fieldEvidence offset:0 atIndex:6];
		[e setFragmentBuffer:page.fieldEvidence offset:0 atIndex:6];
	}
	[e setFragmentTexture:depth atIndex:7];
	[e setFragmentTexture:color atIndex:8];
	// The fibre illumination pass has already bound view and inverse clip
	// in fragment slots 1 and 2 on this encoder.
	[e setMeshBuffer:page.fieldWork offset:0 atIndex:7];
	constexpr unsigned chunk = 32768;
	for ( unsigned start = 0; start < page.fieldGroups; start += chunk ) {
		[e setMeshBytes:&start length:sizeof start atIndex:8];
		[e drawMeshThreadgroups:MTLSizeMake( std::min( chunk, page.fieldGroups - start ), 1, 1 )
			threadsPerObjectThreadgroup:MTLSizeMake( 1, 1, 1 )
			  threadsPerMeshThreadgroup:MTLSizeMake( 32, 1, 1 )];
	}
}
