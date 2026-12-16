#pragma once
// World-scale masonry and joinery. A piece's two address words identify
// its construction, independently of the pigment, packer and artist seeds.
// All shifts and products below use exact unsigned arithmetic.
namespace orra {
namespace fabrication {
struct Address {
	unsigned first, second;
};
enum Stock : unsigned { Road = 0, WaterCourse = 1, Curb = 2, Flag = 3, Masonry = 4, Joinery = 5, Slate = 6 };
inline Address laid( int column, int course, unsigned lay ) {
	// Signed 28-bit stations on each course, plus four bits of section.
	return { ( unsigned( column ) & 0x0fffffffu ) | ( ( lay & 15u ) << 28 ),
			 ( unsigned( course ) & 0x0fffffffu ) | ( 16u << 24 ) };
}
inline Address member( unsigned owner, unsigned index, unsigned group ) {
	// Other high bytes are reserved for built objects. Each may own up to
	// 2^24 individual elements. Its registration
	// survives camera rebasing, residency changes, and material substitution.
	return { owner, ( index & 0x00ffffffu ) | ( group << 24 ) };
}
inline unsigned permute( unsigned x ) {
	x = ( x ^ ( x >> 16 ) ) * 0x7feb352du;
	x = ( x ^ ( x >> 15 ) ) * 0x846ca68bu;
	return x ^ ( x >> 16 );
}
inline Address batch( Address a ) {
	// A Feistel permutation avoids the birthday collisions of a 32 bit
	// random seed. Keep the address as well for damage and replacements.
	unsigned x = a.first, y = a.second;
	x ^= permute( y + 0x82e6a263u );
	y ^= permute( x + 0x94b41321u );
	x ^= permute( y + 0x8ecdb48bu );
	y ^= permute( x + 0x5ef39129u );
	return { x, y };
}
inline float grain( unsigned key, unsigned field ) {
	return float( permute( key ^ ( field * 0x9e3779b9u ) ) >> 8 ) * ( 1.f / 16777216.f );
}
} // namespace fabrication
} // namespace orra
