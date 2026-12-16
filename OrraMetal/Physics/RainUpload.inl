// A reused district may have different moving shutters at every step.
// A weather sheet is immutable while it is shared between submissions.
// Once a private page owns a changing suffix it is never lent to a
// different slot. Engine waits for that page's GPU signal before reuse.
void prepareRain( PhysicsPage& page ) {
	const uint64_t stamp = dynamics.rainRevision();
	if ( page.canopy && page.rainRevision == stamp )
		return;
	const auto data = dynamics.rainPage();
	const auto fixed = dynamics.rainFixedWords();
	const uint64_t base = dynamics.rainStaticKey();
	need( !data.empty() && stamp && fixed <= data.size(), "Missing weather geometry" );
	const bool update = page.canopy && page.rainBase == base && page.rainWords == fixed &&
						page.canopy.length == data.size_bytes() && fixed < data.size();
	if ( update && page.independentRain ) {
		const auto moving = data.subspan( fixed );
		std::memcpy( static_cast<V4*>( page.canopy.contents ) + fixed, moving.data(), moving.size_bytes() );
		page.rainRevision = stamp;
		return;
	}
	page.canopy = nil;
	page.independentRain = update;
	page.rainBase = base;
	page.rainWords = fixed;
	page.rainRevision = stamp;
	if ( !update ) {
		for ( auto& sibling : physicsPages ) {
			if ( sibling.canopy && !sibling.independentRain && sibling.rainRevision == stamp ) {
				page.canopy = sibling.canopy;
				return;
			}
		}
	}
	page.canopy =
		[gpu newBufferWithBytes:data.data() length:data.size_bytes() options:MTLResourceStorageModeShared];
	need( page.canopy, "Weather geometry allocation" );
	page.canopy.label = update ? @"District with moving rain contacts" : @"Roofs, walls and soffits";
}
