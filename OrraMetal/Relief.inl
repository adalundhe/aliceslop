// A fixed station issues a single paired gas and liquid opening. Find the
// actual receiving volumes in the final boundary list without assuming
// that any static piece has a fixed ordinal. Coordinates here are from
// the cadastral corner even on negative axes.
bool reliefServed( const City::Reach& reach ) const {
	return environment::StormRelief::present( int( origin.x / span ), int( origin.y / span ), reach );
}
void stormService() {
	using S = environment::StormRelief;
	auto boundAt = [&]( V3 base ) {
		uint32_t found = UINT32_MAX;
		for ( uint32_t i = 0; i < record.bounds.size(); ++i ) {
			const auto& b = record.bounds[i];
			if ( b.matter != City::Matter::Water ||
				 !simd_all( simd_abs( b.centre.xy - base.xy ) < b.half.xy ) ||
				 std::abs( b.centre.z - b.half.z - base.z ) > .003f )
				continue;
			if ( found != UINT32_MAX )
				throw std::logic_error( "Overlapping liquid receivers at one outlet" );
			found = i;
		}
		if ( found == UINT32_MAX )
			throw std::logic_error( "No receiving liquid at a storm station" );
		return found;
	};
	const auto& hardware = resources::StreetGrate::TwinBank;
	const auto& grate = hardware.data;
	const float vent = .25f * ( grate.depthCm + grate.spineCm );
	if ( grate.spanCm != S::grateSize.x || grate.depthCm != S::grateSize.y || record.relief.portId )
		throw std::logic_error( "Misregistered street grating" );
	collectorLining();
	outletHardware();
	outlet( S::grate + V3{ 0, vent, .72f }, 2, City::Source::Drain, { &hardware, { 0, -vent }, { 1, 0 } } );
	const V3 basin{ S::seat.x, S::seat.y - 1, City::Reach::datumCm - basinDepth };
	record.relief = { record.outlets.back().id, boundAt( S::run ), boundAt( basin ) };
}
