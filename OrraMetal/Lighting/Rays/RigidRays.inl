// Each stationary mesh is indexed once in its authoring frame. Move the
// ray to the workpiece for intersection, so a hinge swinging never touches
// a triangle or the district acceleration structures. The area is bounded
// by the number of near sections. Both ray backends use the same geometry.
struct Rigid {
	uint64_t owner{};
	Source source;
	M4 model{};
	uint32_t firstLamp = 0;
	bool matches( const Rigid& b ) const {
		if ( owner != b.owner || firstLamp != b.firstLamp || !source.same( b.source ) )
			return false;
		for ( int k = 0; k < 4; k++ )
			if ( !simd_equal( model.columns[k], b.model.columns[k] ) )
				return false;
		return true;
	}
	void validate() const {
		if ( !owner || firstLamp >= 1u << 24 )
			throw std::invalid_argument( "Invalid moving source" );
		auto axis = [&]( unsigned k ) -> V3 { return model.columns[k].xyz; };
		const auto a = axis( 0 ), b = axis( 1 ), c = axis( 2 );
		// Distances carry through unchanged only for a proper rotation.
		const auto finite = []( V3 v ) { return std::isfinite( simd_length_squared( v ) ); };
		if ( !finite( a ) || !finite( b ) || !finite( c ) || !finite( axis( 3 ) ) || model.columns[0].w != 0 ||
			 model.columns[1].w != 0 || model.columns[2].w != 0 || model.columns[3].w != 1 ||
			 std::abs( simd_length_squared( a ) - 1 ) > 2.e-5f ||
			 std::abs( simd_length_squared( b ) - 1 ) > 2.e-5f || std::abs( simd_dot( a, b ) ) > 2.e-5f ||
			 simd_distance( c, simd_cross( a, b ) ) > 2.e-5f )
			throw std::invalid_argument( "Invalid moving ray frame" );
	}
};
struct Rigids {
	struct Item {
		Rigid frame;
		Page page;
	};
	Buffer base = nil, bindings = nil;
	std::vector<Item> pieces;
	size_t bytes() const {
		size_t sum = bindings.allocatedSize;
		for ( const auto& item : pieces )
			sum += item.page.bytes();
		return sum;
	}
	Buffer table( const Frame& f ) const {
		if ( !bindings )
			return f.bindings;
		if ( base != f.bindings )
			throw std::logic_error( "Moving rays were not posed in this frame" );
		return bindings;
	}
	template <class Hold> void retain( Hold hold ) const {
		if ( pieces.empty() )
			return;
		__unsafe_unretained id<MTLResource> used[3 * maxParcels]{};
		size_t n = 0;
		for ( const auto& item : pieces ) {
			used[n++] = item.page.source.vertices;
			used[n++] = item.page.source.indices;
			used[n++] = item.page.tree;
		}
		hold( used, n );
	}
	void pose( const Frame& f, std::span<const Rigid> frames, uint64_t& uploads, uint64_t& rebuilds ) {
		if ( frames.empty() ) {
			if ( bindings )
				*this = {};
			return;
		}
		if ( frames.size() > maxParcels )
			throw std::length_error( "Too many moving ray fixtures" );
		if ( base == f.bindings && frames.size() == pieces.size() &&
			 std::equal( frames.begin(), frames.end(), pieces.begin(),
						 []( const Rigid& a, const Item& b ) { return a.matches( b.frame ); } ) )
			return;
		auto gpu = f.bindings.device;
		Rigids next;
		next.base = f.bindings;
		next.pieces.reserve( frames.size() );
		District state = *static_cast<const District*>( f.bindings.contents );
		StreetTree builder;
		uint32_t triangles = f.triangles;
		size_t newBytes = 0, newTrees = 0;
		for ( auto& value : frames ) {
			value.validate();
			if ( value.source.count / 3 > maxTriangles - triangles )
				throw std::length_error( "Moving fixtures exceed ray budget" );
			triangles += value.source.count / 3;
			for ( const auto& prior : next.pieces )
				if ( value.owner == prior.frame.owner )
					throw std::logic_error( "Duplicate moving ray owner" );
			const auto it = std::find_if( pieces.begin(), pieces.end(),
										  [&]( auto& item ) { return value.source.same( item.page.source ); } );
			auto& item = next.pieces.emplace_back();
			item.frame = value;
			auto& page = item.page;
			if ( it != pieces.end() )
				page = it->page;
			else {
				page.source = value.source;
				page.software( gpu, builder );
				++newTrees;
				newBytes += page.tree.length;
			}
			const auto& axes = value.model.columns;
			page.offset = axes[3].xyz;
			page.firstLamp = value.firstLamp;
			state.rigid[state.rigidCount++] = { page.packet(), { axes[0].xyz, axes[1].xyz, axes[2].xyz } };
		}
		// A fresh immutable argument table keeps earlier command buffers
		// consistent across a turn, a shift of origin and parcel eviction.
		next.bindings =
			[gpu newBufferWithBytes:&state length:sizeof( state ) options:MTLResourceStorageModeShared];
		if ( !next.bindings )
			throw std::runtime_error( "Failed to allocate moving ray table" );
		next.bindings.label = @"Street and moving fixture addresses";
		*this = std::move( next );
		uploads += newBytes + sizeof( state );
		rebuilds += newTrees;
	}
};
