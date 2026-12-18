#include "Game/Characters/Nell/Ornament.hpp"
#include "Game/Characters/Nell/Nell.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>

using namespace orra;
using tailoring::Ornament;

template <class F> static void refused( F attempt ) {
	bool caught = false;
	try {
		attempt();
	} catch ( const std::runtime_error& ) {
		caught = true;
	}
	assert( caught );
}
static V3 recover( const Mesh& m, const ReliefMount& q, V3& normal, simd_float3x3 rotation, V3 offset ) {
	auto at = [&]( unsigned id ) -> V3 { return simd_mul( rotation, m.vertices.at( id ).p.xyz ) + offset; };
	V3 a = at( q.a ), x = at( q.b ) - a, y = at( q.c ) - a;
	V3 n = simd_normalize( simd_cross( x, y ) ), t = simd_normalize( x );
	normal = t * q.grain.x + simd_cross( n, t ) * q.grain.y + n * q.grain.z;
	return a + x * q.place.x + y * q.place.y + n * q.place.z;
}

static void underDrop() {
	// Check the Jacobian independently through onset, full support,
	// deep compression and loss of contact on the far side.
	// Cross each join directly, including contact onset and the
	// corner of the fully supported footprint. Check clearance as well
	// as the tangent so a sign error between samples cannot survive.
	for ( float r2 : { 0.f, .4f, .88f, 1.f, 1.3f, 4.0f } )
		for ( float join : { -1.25f, 0.f, ( .30625f - .04f ) / .51f } ) {
			const float h = join - 1.03f + .39f * r2;
			const float eps = .00004f;
			const auto left = trimIndent( h - eps, r2 ), centre = trimIndent( h, r2 ),
					   right = trimIndent( h + eps, r2 );
			assert( std::abs( right.x - left.x - 2.f * eps * centre.y ) < .000001f );
			assert( std::abs( right.y - left.y ) < .0007f );
			assert( std::abs( right.z - left.z ) < .0007f );
			if ( r2 <= 1.f && join > 0.f )
				assert( std::abs( centre.x - join - .04f ) < .000001f );
		}
	float worst = 0;
	unsigned occupied = 0, clear = 0;
	for ( int i = -110; i <= 75; ++i )
		for ( int j = 0; j <= 120; ++j ) {
			float h = .03f * i, x = .05f * j;
			V4 pressure = trimIndent( h, x );
			assert( pressure.x >= 0 && pressure.y >= 0 && pressure.y < 1.f );
			if ( pressure.x == 0 ) {
				++clear;
				assert( pressure.y == 0 && pressure.z == 0 );
			} else {
				++occupied;
			}
			if ( x < 1.f )
				assert( h - pressure.x <= -1.03f + .39f * x + .00001f );
			if ( x > 5.29f || h < -2.28f )
				assert( pressure.x == 0.f );
			constexpr float d = .00075f;
			float dh = ( trimIndent( h + d, x ).x - trimIndent( h - d, x ).x ) / ( .00075f * 2.f );
			float dx = ( trimIndent( h, x + d ).x - trimIndent( h, x - d ).x ) / .00075f;
			worst = std::max( { worst, std::abs( pressure.y - dh ), std::abs( pressure.z - dx ) } );
		}
	printf( "Contact Jacobian %u occupied, %u untouched, worst derivative %.6f\n", occupied, clear, worst );
	assert( occupied > 4000 && clear > 4000 && worst < .0045f );
}

int main() {
	underDrop();
	Nell nell;
	nell.load();
	auto& m = nell.mesh;
	const size_t original = m.vertices.size(), triangles = m.indices.size() / 3;
	Ornament cut( m );
	size_t added = 0;
	constexpr size_t expected[] = { 5712, 5292, 14952, 2020 }, order[] = { 2, 2, 3, 4 };
	for ( unsigned k = 0; k < 4; k++ ) {
		const auto& s = cut.tally.at( k );
		const size_t needlework = k == Ornament::Cord ? 21 * 14 * ( 2 * ( 144 + 108 ) + 5 * 20 + 4 * 12 ) : 0;
		printf( "cut %u %zu to %zu loops %zu relief %zu peak %.5fmm min %.5f\n", k, s.original, s.refined,
				s.loops, s.relief, 10 * s.peakCm, s.minimumAreaRatio );
		const size_t fixedSource = k == Ornament::Pendant ? 2 * ( 226 + 206 ) : 0;
		const size_t fixedResult = k == Ornament::Pendant ? 2 * 2 * ( 22 + 20 ) * 6 * 24 : 0;
		assert( s.original == expected[k] &&
				s.refined == ( expected[k] - fixedSource ) * order[k] * order[k] + needlework + fixedResult );
		assert( s.relief > 100 && s.peakCm > .0003f && s.minimumAreaRatio >= .3f );
		added += s.refined - s.original;
	}
	assert( cut.tally[Ornament::Cord].loops == 273 && cut.mounts.principal.size() == cut.points.size() );
	assert( cut.faces.size() == 3 * ( triangles + added ) );
	float drift = 0, tilt = 0;
	size_t fixed = 0, swing = 0, rises = 0;
	std::array<std::array<size_t, 3>, 2> layers{};
	for ( size_t k = 0; k < m.indices.size(); k += 3 ) {
		const auto& node = m.vertices[m.indices[k]];
		if ( node.uv.w != 4 || node.p.w != 8 || node.uv.z != -2 )
			continue;
		assert( node.c.w == -1 || node.c.w == -2 || node.c.w >= 0 );
		layers[node.p.y > 0][node.c.w < 0 ? int( -node.c.w ) - 1 : 2]++;
	}
	for ( auto count : layers ) {
		assert( count[0] == 144 && count[1] == 206 && count[2] == 414 );
	}
	assert( fixed == 0 );
	assert( cut.tally[Ornament::Pendant].loops == 4 );
	// Closed wire surface. All edges occur twice with opposite winding.
	std::map<std::pair<unsigned, unsigned>, std::pair<unsigned, int>> seam;
	size_t hoopFaces = 0, stoneFaces = 0;
	for ( size_t k = 0; k < cut.faces.size(); k += 3 ) {
		auto a = cut.faces[k], b = cut.faces[k + 1], c = cut.faces[k + 2];
		if ( a < original )
			continue;
		const Vertex& p = cut.points.at( a - original );
		if ( p.uv.w != 4.f )
			continue;
		const bool ear = p.p.w == 7.f && p.uv.z == -1.f;
		const bool stone = p.p.w == 8.f && p.uv.z == -2.f && p.c.w == -2.f;
		if ( !ear && !stone )
			continue;
		stoneFaces += stone;
		const Vertex& q = cut.points.at( b - original );
		const Vertex& r = cut.points.at( c - original );
		V3 n = simd_normalize( simd_cross( q.p.xyz - p.p.xyz, r.p.xyz - p.p.xyz ) );
		for ( auto pair : { std::pair{ a, b }, std::pair{ b, c }, std::pair{ c, a } } ) {
			auto& v = seam[std::minmax( pair.first, pair.second )];
			++v.first;
			v.second += pair.first < pair.second ? 1 : -1;
			assert( simd_dot( n, cut.points.at( pair.first - original ).n.xyz ) > .96f );
		}
		++hoopFaces;
	}
	assert( hoopFaces - stoneFaces == 2 * 2 * 22 * 6 * 24 && stoneFaces == 2 * 2 * 20 * 6 * 24 &&
			seam.size() * 2 == 3 * hoopFaces );
	for ( const auto& e : seam )
		assert( e.second.first == 2 && e.second.second == 0 );
	auto rim = std::find_if( m.vertices.begin(), m.vertices.end(), []( const Vertex& p ) {
		return p.uv.w == 4.f && p.uv.z == -1.f && p.p.w == 7.f;
	} );
	assert( rim != m.vertices.end() );
	auto untouched = rim->p;
	rim->p.x += .18f;
	refused( [&] { Ornament bent( m ); } );
	rim->p = untouched;
	auto bezel = std::find_if( m.vertices.begin(), m.vertices.end(), []( const Vertex& p ) {
		return p.uv.w == 4.f && p.uv.z == -2.f && p.p.w == 8.f && p.c.w == -2.f;
	} );
	assert( bezel != m.vertices.end() );
	auto golden = bezel->p;
	bezel->p.y -= .032f;
	refused( [&] { Ornament open( m ); } );
	bezel->p = golden;
	bezel->c.w = -1.f;
	refused( [&] { Ornament unmounted( m ); } );
	bezel->c.w = -2.f;
	cut.mounts.validate( original );
	// The backing changes under pressure. Removing a linked sample,
	// crossing to another row, or asking the GPU to follow a chain
	// rather than a single neighbour must fail before dispatch.
	auto& extra = cut.mounts.adjoining;
	assert( extra.size() > 25000 );
	auto transitionPin = std::find_if( cut.mounts.principal.begin(), cut.mounts.principal.end(),
									   []( const auto& q ) { return q.place.w > 0.f; } );
	assert( transitionPin != cut.mounts.principal.end() );
	auto saved = *transitionPin;
	transitionPin->place.w += 1.f;
	refused( [&] { cut.mounts.validate( original ); } );
	*transitionPin = saved;
	transitionPin->grain.w = 1.01f;
	refused( [&] { cut.mounts.validate( original ); } );
	*transitionPin = saved;
	auto record = extra.front();
	extra.front().a = record.b;
	refused( [&] { cut.mounts.validate( original ); } );
	extra.front() = record;
	extra.front().place.w = 2.f;
	refused( [&] { cut.mounts.validate( original ); } );
	extra.front() = record;
	auto end = extra.back();
	extra.pop_back();
	refused( [&] { cut.mounts.validate( original ); } );
	extra.push_back( end );
	cut.mounts.validate( original );
	V3 offset = { 13.f, -11.f, 1.f };
	auto rotation = simd_matrix3x3( simd_quaternion( .608f, simd_normalize( V3{ 1, -2, 2 } ) ) );
	for ( size_t i = 0; i < cut.mounts.principal.size(); ++i ) {
		const auto& q = cut.mounts.principal[i];
		const auto& point = cut.points[i];
		assert( q.a < original && q.b < original && q.c < original && q.base == original );
		const auto& a = m.vertices.at( q.a );
		assert( point.p.w == a.p.w && point.uv.w == a.uv.w );
		if ( point.uv.w == 4.f ) {
			assert( point.uv.z == a.uv.z && point.c.w == a.c.w );
			fixed += point.uv.z == -1;
			swing += point.uv.z == -2;
		}
		rises += std::abs( q.place.z ) > .001f;
		V3 normal;
		V3 moved = recover( m, q, normal, rotation, offset );
		if ( q.place.w > 0.f ) {
			const auto& r = extra.at( size_t( q.place.w ) - cut.mounts.principal.size() );
			V3 otherNormal;
			V3 other = recover( m, r, otherNormal, rotation, offset );
			assert( simd_distance( other, moved ) < .00015f );
			assert( simd_distance( otherNormal, normal ) < .004f );
			moved += ( other - moved ) * q.grain.w;
			normal = simd_normalize( normal + ( otherNormal - normal ) * q.grain.w );
		}
		float dp = simd_distance( moved, simd_mul( rotation, point.p.xyz ) + offset );
		float dn = simd_distance( normal, simd_mul( rotation, point.n.xyz ) );
		assert( std::isfinite( dp ) && std::isfinite( dn ) );
		drift = std::max( dp, drift );
		tilt = std::max( dn, tilt );
	}
	printf( "%zu signed anchors %zu moving %zu fixed %zu raised. Reduced %zu. "
			"%.7fcm, %.7f normal\n",
			cut.mounts.principal.size(), swing, fixed, rises, cut.reduced, drift, tilt );
	assert( fixed > 1000 && swing > 5000 && rises > 10000 && drift < .001f && tilt < .048f );
	for ( auto id : cut.faces )
		assert( id < original + cut.points.size() );
	auto missing = std::find_if( m.indices.begin(), m.indices.end(), [&]( unsigned id ) {
		const auto& v = m.vertices[id];
		return v.uv.w == 4.f && v.uv.z == -2.f && v.p.w == 7.f;
	} );
	assert( missing != m.indices.end() );
	auto& pin = m.vertices[*missing];
	float key = pin.uv.z;
	pin.uv.z = 0.f;
	refused( [&] { Ornament amputated( m ); } );
	pin.uv.z = key;
	auto lace = std::find_if( m.indices.begin(), m.indices.end(), [&]( unsigned id ) {
		const auto& v = m.vertices[id];
		return v.uv.w == 3.f && v.p.w == 4.f && v.p.z > 142.f;
	} );
	assert( lace != m.indices.end() );
	auto& strand = m.vertices[*lace];
	strand.p.w = 0.f;
	refused( [&] { Ornament broken( m ); } );
	strand.p.w = 4.f;
	std::vector<Vertex> source( m.vertices );
	cut.install( m );
	assert( m.vertices.size() == original + cut.points.size() &&
			m.indices.size() == ( triangles + added ) * 3 );
	assert( std::memcmp( m.vertices.data(), source.data(), original * sizeof( Vertex ) ) == 0 );
	// Each unselected face keeps all of its actual source indices and order.
	size_t i = 0, unchanged = 0;
	for ( size_t j = 0; j < cut.faces.size(); j += 3 ) {
		if ( i == m.indices.size() )
			break;
		if ( !std::equal( cut.faces.begin() + j, cut.faces.begin() + j + 3, m.indices.begin() + i ) ) {
			const auto& a = m.vertices[cut.faces[j]];
			const bool ear = a.uv.w == 4 && ( a.uv.z == -1 || a.uv.z == -2 ) && ( a.p.w == 7 || a.p.w == 8 );
			const bool cotton = a.uv.w == 3 && a.p.w == 4 && a.p.z > 142;
			const bool stand = a.uv.w == 3 && a.p.w == 3 && a.p.z >= 140;
			assert( ear || cotton || stand );
			while ( i + 3 < m.indices.size() && ( m.indices[i] >= original || m.indices[i + 1] >= original ||
												  m.indices[i + 2] >= original ) )
				i += 3;
			continue;
		}
		unchanged++;
		i += 3;
	}
	printf( "%zu untouched source faces, %zu total\n", unchanged, m.indices.size() / 3 );
	assert( unchanged == triangles - 5712 - 5292 - 14952 - 2020 );
	refused( [&] { cut.install( m ); } );
}
