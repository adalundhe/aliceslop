#pragma once
// The draw address of a wet floor is the signed cadastral parcel, never
// the temporary position of a mesh, a streamed page or a compacted solver row.
// Metal loads BenchSkin.h ahead of this header.
#ifdef __METAL_VERSION__
namespace bench_skin {
#else
#include "Game/Physics/BenchSkin.h"
namespace orra::physics::bench_skin {
#endif
inline constexpr int maxParcels() {
	return 64;
}
inline constexpr int headerWords() {
	return 1;
}
inline constexpr int packedWords( int count ) {
	return headerWords() + count * ( 1 + wordsPerPage() );
}
inline constexpr int payload( int count, int i ) {
	return headerWords() + count + i * wordsPerPage();
}
inline int index( Page directory, Point signedParcelXY ) {
	const float n = directory[0].x;
	if ( !( n > 0.f && n <= float( maxParcels() ) ) || n != float( int( n ) ) )
		return -1;
	for ( int i = 0; i < int( n ); ++i ) {
		const auto b = directory[headerWords() + i];
		if ( b.x == signedParcelXY.x && b.y == signedParcelXY.y )
			return i;
	}
	return -1;
}
inline Page lookup( Page directory, Point signedParcelXY ) {
	const int i = index( directory, signedParcelXY );
	if ( i < 0 )
		return nullptr;
	return directory + payload( int( directory[0].x ), i );
}
inline Point parcelLowCm( Page directory, int i ) {
	return directory[headerWords() + i].zw;
}
inline Record originAndCount( Page directory ) {
	return directory[0];
}
} // namespace bench_skin
