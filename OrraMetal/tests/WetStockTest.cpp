#include "Game/Environment/WetStock.hpp"
#include <cmath>
#include <cstdio>
#include <stdexcept>
using namespace orra;
using namespace orra::fabrication;
namespace stock = orra::resources::Fabric;
void requireCase( bool ok ) {
	if ( !ok )
		throw std::runtime_error( "Wet solid contract" );
}
int main() {
	unsigned selected = 0, all = 0, omitted = 0;
	auto neutral = []( Response s ) {
		return s.valid == 0 && s.wetOverDry.x == 1.f && s.wetOverDry.y == 1.f && s.wetOverDry.z == 1.f;
	};
	requireCase( neutral( wetResponse( 1, {} ) ) );
	for ( const auto& row : stock::all ) {
		auto test = make( laid( -1, 18, Flag ), row, row.data.referenceThicknessM, 12, .52f, 114, V2{ 1, 0 } );
		requireCase( neutral( wetResponse( 0, row.uuid ) ) );
		const Response actual = wetResponse( test );
		if ( row.uuid == stock::Pennant.uuid || row.uuid == stock::SplitFlag.uuid ||
			 row.uuid == stock::YorkFlag.uuid ) {
			const auto v = actual.wetOverDry;
			requireCase( actual.valid == 1u && v.x == v.y && v.x == v.z &&
						 std::abs( v.x - 15.f / 37.f ) < 1.e-6f );
			++selected;
		} else
			requireCase( neutral( actual ) );
		++all;
		auto wrong = test;
		wrong.material = stock::all[( row.data.stockId + 1 ) % stock::all.size()].uuid;
		requireCase( neutral( wetResponse( wrong ) ) );
		wrong = test;
		wrong.thicknessM = 0.f;
		requireCase( neutral( wetResponse( wrong ) ) );
		wrong = test;
		wrong.data.connectedFraction = 0.f;
		requireCase( neutral( wetResponse( wrong ) ) );
		omitted += 4;
	}
	requireCase( selected == 3u );
	unsigned yes = 0, no = 0;
	const V2 starts[] = { { 0, 0 }, { 10435, 2911.08f }, { -4200, 8300 }, { 37000, -7500 } };
	for ( auto start : starts ) {
		unsigned per = 0;
		for ( int y = -540; y <= 540; y += 6 )
			for ( int x = -540; x <= 540; x += 6 ) {
				const auto s = paving( V2{ start.x + x, start.y + y } );
				const Response r = wetResponse( s.body );
				requireCase( neutral( wetResponse( s.deposit ) ) );
				if ( !r.valid ) {
					++no;
					continue;
				}
				requireCase( s.body.id != s.deposit.id &&
							 wetResponse( s.body.id, s.body.material ).valid == 1u );
				++yes;
				++per;
			}
		std::printf( "%.0f %.0f eligible %u\n", start.x, start.y, per );
	}
	requireCase( yes > 0 && no > 0 );
	std::printf( "Stocks %u selected %u, %u negative controls, %u eligible contacts vs %u unchanged, all "
				 "covers excluded\n",
				 all, selected, omitted, yes, no );
}
