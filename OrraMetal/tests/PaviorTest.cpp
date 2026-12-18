#include "Game/Environment/BuildingSkin.hpp"
#include "Resources/Generated/Matter.hpp"
#include <cstdio>
#include <cmath>
#include <vector>
#include <algorithm>
#include <bit>
#include <array>
#include <stdexcept>
using namespace orra;
using namespace orra::fabrication;
int main() {
	using namespace resources;
	for ( auto& r : Fabric::all ) {
		const auto& p = r.data;
		if ( !r.uuid || !Matter::find( p.substance ) || &Fabric::all[p.stockId] != &r ||
			 p.capillaryFraction > p.connectedFraction || p.advancingDeg < p.recedingDeg ||
			 p.connectedFraction < 0 || p.connectedFraction >= 1 ||
			 !( p.retainedMm > 0 && p.compliancePerPa > 0 && p.manningN > 0 && p.conductivityMps >= 0 &&
				p.durabilityJm2 > 0 ) )
			throw std::runtime_error( "inconsistent base" );
	}
	// Removing a material, exchanging two slots or dropping a UUID
	// invalidates the chart even if both surfaces use the same base matter.
	using D = Resource<Fabric::Data>;
	const D* entries[] = {
		&Fabric::BlueWhin,	  &Fabric::Cornish,	   &Fabric::GreySett,	 &Fabric::Pennant,	 &Fabric::YorkFlag,
		&Fabric::SplitFlag,	  &Fabric::RedKiln,	   &Fabric::StockBrick,	 &Fabric::PitchPine, &Fabric::Oak,
		&Fabric::RiverSlate,  &Fabric::KentRag,	   &Fabric::CoalDust,	 &Fabric::LimeWash,	 &Fabric::WheelClay,
		&Fabric::Wort,		  &Fabric::LimePoint,  &Fabric::JointSand,	 &Fabric::Grit,		 &Fabric::DockSilt,
		&Fabric::Mastic,	  &Fabric::WoodPavior, &Fabric::TarBlock,	 &Fabric::Macadam,	 &Fabric::CastIron,
		&Fabric::RustScale,	  &Fabric::Flint,	   &Fabric::Engineering, &Fabric::BrickDust, &Fabric::Ash,
		&Fabric::WheelGrease, &Fabric::StableSweep };
	size_t slot = 0;
	for ( auto* r : entries )
		if ( r != &Fabric::all[slot++] || Fabric::find( r->uuid ) != r )
			throw std::runtime_error( "unbound material" );
	if ( Fabric::find( Uuid{} ) )
		throw std::runtime_error( "missing material resolved" );
	std::vector<uint64_t> ids;
	std::vector<std::array<unsigned, 5>> physical;
	std::array<size_t, Fabric::all.size()> count{};
	for ( int j = -512; j < 512; j++ )
		for ( int i = -1024; i < 1024; i++ ) {
			// A lattice separated by more than the biggest possible unit,
			// staggered to avoid a statistical tie to the laying module.
			const V2 p{ 241.f * i + j * .0625f + 3.67f, 165.f * j - i * .0625f + 1.32f };
			auto v = paving( p );
			const auto& body = v.body;
			const auto s = street::course::at( p );
			const auto key = batch( s.address );
			const auto& a = body.data;
			if ( body.id == v.deposit.id || !body.id || !v.deposit.id || !v.deposit.material ||
				 !body.material || Fabric::all[a.stockId].uuid != body.material || body.thicknessM <= 0.f ||
				 a.capillaryFraction > a.connectedFraction || key.first != s.id || key.second != s.grain )
				throw std::runtime_error( "owner" );
			ids.push_back( body.id );
			count[a.stockId]++;
			physical.push_back( { a.stockId, unsigned( s.spanCm.x * 16.f ),
								  unsigned( 10000.f * ( s.tiltX + 1.f ) ), unsigned( 10000.f * a.roughness ),
								  unsigned( 1000000.f * v.deposit.thicknessM ) } );
		}
	std::sort( ids.begin(), ids.end() );
	std::sort( physical.begin(), physical.end() );
	const auto identity = size_t( std::unique( ids.begin(), ids.end() ) - ids.begin() );
	const auto profiles = size_t( std::unique( physical.begin(), physical.end() ) - physical.begin() );
	printf( "World %zu samples, %zu addressed, %zu quantized tuples (no IDs)\n", ids.size(), identity,
			profiles );
	for ( size_t i = 0; i < count.size(); i++ )
		if ( count[i] )
			printf( "%zu=%zu ", i, count[i] );
	puts( "" );
	return identity != ids.size() || profiles < ids.size() * 99 / 100;
}
