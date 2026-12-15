// Author the tangent frame once, before streaming or rebasing. Glass,
// water depth, soil and worn iron have independent fourth-channel contracts.
void stock( unsigned first, V3 a, V3 b, V3 c, V3 d, V3 n, int mat ) {
	if ( mat == Stone ) {
		// A whole retaining wall takes coursed masonry. A single cap,
		// voussoir, trim, stair or pedestal is one piece of cut stone.
		if ( std::abs( n.z ) > .14f || std::abs( a.z - c.z ) < 68.f ||
			 simd_length_squared( a.xy - c.xy ) < 180.f * 180.f )
			return;
		for ( unsigned k = first; k < first + 4; ++k )
			mesh.vertices[k].uv.w = 8;
		return;
	}
	if ( mat != Wood )
		return;
	// Lay the grain down a diagonal brace, upright post or horizontal
	// rail. Choose a real board in the scan for small members. Never
	// print a second board seam across a narrow strip of solid wood.
	const V3 edge = simd_length_squared( b - a ) >= simd_length_squared( d - a ) ? b - a : d - a;
	if ( simd_length_squared( edge ) < 1.e-5f )
		return;
	const V3 centre = .25f * ( a + b + c + d );
	V3 longAxis = simd_normalize( edge );
	if ( simd_dot( longAxis, V3{ .23f, .39f, .8f } ) < 0 )
		longAxis = -longAxis;
	const V3 widthAxis = simd_cross( n, longAxis );
	const auto stock = placement( resources::Quarry::Stock.uuid, centre );
	constexpr float boardLength = resources::Quarry::Stock.data.heightCm;
	const float phase = stock.unit( 0x5341574eu );
	const float row = ( 150.f + 157.6f * stock.pick( 0x504c414eu, 13 ) ) / 2048.f;
	float breadth = 0.f;
	for ( V3 p : { a, b, c, d } )
		breadth = std::max( breadth, std::abs( simd_dot( widthAxis, p - centre ) ) );
	const float scale = breadth <= 17.5f ? 1.f / std::max( boardLength, breadth / .029f ) : 1.f / boardLength;
	// Do not invent four precise end depths on triangles or scarf joints.
	const float length = simd_length( edge );
	const float width = 2.f * breadth;
	const bool regular = simd_length_squared( ( b - a ) + ( d - c ) ) < .0001f &&
						 std::abs( simd_dot( b - a, d - a ) ) <= .00001f * width * length;
	for ( V3 p : { a, b, c, d } ) {
		auto& v = mesh.vertices[first++];
		if ( regular )
			v.uv.z = joiner::board( V2{ simd_dot( longAxis, p - centre ), simd_dot( widthAxis, p - centre ) },
									length, width );
		v.uv.x = phase + simd_dot( longAxis, p - centre ) / boardLength;
		v.uv.y = row + simd_dot( widthAxis, p - centre ) * scale;
		v.uv.w = 10;
	}
}

void slateFace( V3 a, V3 b, V3 c, V3 d, V3 colour ) {
	const auto start = mesh.vertices.size();
	face( a, b, c, d, colour, Slate );
	if ( start == mesh.vertices.size() )
		return;
	const V3 along = b.z == a.z ? b - a : d - a;
	const V3 rise = b.z == a.z ? d - a : b - a;
	if ( !( rise.z > 0.f && along.z == 0.f && simd_length_squared( along ) > .01f ) )
		throw std::logic_error( "Pitch requires a level lower edge and a rising return" );
	const V3 u = simd_normalize( along );
	const V3 v = -simd_normalize( rise );
	constexpr auto size = resources::Quarry::Countess.data;
	// Course zero at the foot. Use length up the actual pitch. The two
	// sides of a hoist opening share an origin even if split into wings.
	const float phase = std::fmod( simd_dot( origin + a, u ), size.widthCm );
	auto k = start;
	for ( V3 p : { a, b, c, d } ) {
		auto& vertex = mesh.vertices[k++];
		vertex.uv.x = ( phase + simd_dot( p - a, u ) ) / size.widthCm;
		vertex.uv.y = simd_dot( p - a, v ) / size.heightCm;
		vertex.uv.w = 9;
	}
}

// The parent material remains District in the shared massing and
// occlusion passes. Only the stone dressings carry a measured cut finish.
void dressed( V3 a, V3 b, V3 c, V3 d, V3 colour, int mat ) {
	const auto start = mesh.vertices.size();
	face( a, b, c, d, colour, mat );
	for ( auto k = start; k < mesh.vertices.size(); ++k )
		if ( mat == District )
			mesh.vertices[k].uv.w = 12;
}
