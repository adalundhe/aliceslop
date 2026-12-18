#include "Game/Lighting/Response.hpp"
#include "Game/Lighting/ParticleTable.hpp"
#include "Game/Graphs/Generated/ParticleOptics.hpp"
#include "Game/Graphs/Generated/GroundFilm.hpp"
#include <cassert>
#include <fstream>
#include <cstdio>

using namespace orra;
using namespace orra::lighting;
namespace {
std::vector<uint8_t> payload( const char* path, Uuid schema, unsigned count, unsigned stride ) {
	std::ifstream source( path, std::ios::binary );
	std::vector<uint8_t> bytes( std::istreambuf_iterator<char>{ source }, {} );
	assert( resources::valid( bytes, schema, count, stride ) );
	auto corrupted = bytes;
	corrupted.at( resources::header + 17 ) ^= 1;
	assert( !resources::valid( corrupted, schema, count, stride ) );
	bytes.resize( bytes.size() - 4 );
	assert( !resources::valid( bytes, schema, count, stride ) );
	return bytes;
}
V3 readVector( resources::Reader& row ) {
	return V3{ row.scalar(), row.scalar(), row.scalar() };
}
void catalog() {
	using namespace resources;
	auto file = payload( "OrraMetal/Resources/Generated/ParticleOptics.orr", ParticleOptics::schema,
						 ParticleOptics::all.size(), 84 );
	Reader r( std::span<const uint8_t>( file ).subspan( header ) );
	const auto table = opticalTable();
	for ( const auto& item : ParticleOptics::all ) {
		const auto* surface = ParticleOptics::find( r.uuid() );
		assert( surface == &item );
		const auto* matter = Matter::find( r.uuid() );
		assert( matter && matter->uuid == item.data.matter );
		const auto& gpu = table.at( matter->data.materialSlot );
		assert( simd_equal( readVector( r ), gpu.baseRough.xyz ) );
		assert( r.scalar() == gpu.baseRough.w );
		assert( r.scalar() == gpu.emissionMetal.w );
		assert( r.scalar() == gpu.attenuationIor.w );
		assert( simd_equal( readVector( r ), gpu.attenuationIor.xyz ) );
		assert( r.scalar() == gpu.asymmetry );
		assert( simd_equal( readVector( r ), gpu.emissionMetal.xyz ) );
		graph::ParticleOptics::Trace trace{};
		const auto& a = item.data;
		const auto out = graph::ParticleOptics::inspect(
			{ a.albedo, a.roughness, a.metalness, 1.f, a.ior, a.asymmetry }, trace );
		if ( a.ior || a.asymmetry ) {
			assert( !trace.coatable && simd_equal( out.albedo, a.albedo ) && out.roughness == a.roughness );
		} else {
			assert( trace.coatable && std::abs( out.roughness - .18f ) < 1e-6f );
			assert( simd_all( out.albedo <= a.albedo ) );
		}
	}
	assert( r.done() );
	assert( simd_equal( table.at( 10 ).attenuationIor, table.at( 15 ).attenuationIor ) );
	assert( table.at( 7 ).emissionMetal.x > 1.f );
	try {
		(void)opticalTable( std::span( ParticleOptics::all ).subspan( 1 ) );
		assert( false );
	} catch ( const std::invalid_argument& ) {
	}
	auto stale = ParticleOptics::all.front().data;
	for ( Uuid key : { Uuid{}, Matter::Thread.uuid } ) {
		stale.matter = key;
		std::vector<Resource<ParticleOptics::Data>> broken;
		broken.push_back( { ParticleOptics::all.front().uuid, stale } );
		for ( size_t i = 1; i < ParticleOptics::all.size(); ++i )
			broken.push_back( ParticleOptics::all[i] );
		try {
			(void)opticalTable( broken );
			assert( false );
		} catch ( const std::invalid_argument& ) {
		}
	}
	auto sky = payload( "OrraMetal/Resources/Generated/SkyResponse.orr", SkyResponse::schema, 1, 76 );
	Reader s( std::span<const uint8_t>( sky ).subspan( header ) );
	assert( SkyResponse::find( s.uuid() ) == &SkyResponse::Exterior );
	const auto& a = SkyResponse::Exterior.data;
	for ( V3 ref : { a.moon, a.lowSun, a.highSun } )
		assert( simd_equal( readVector( s ), ref ) );
	for ( float ref :
		  { a.cloudLoss, a.wetCover, a.hazeCover, a.dayCompensation, a.zenithCompensation, a.sampleHeightCm } )
		assert( s.scalar() == ref );
	assert( s.done() );
}
void events() {
	Registry world;
	const Entity cam = world.create(), subject = world.create(), otherCam = world.create(),
				 other = world.create();
	const auto desc = survey( cam, subject, { .48f }, { { 10, 20, 0 } } );
	auto exterior = weather::Sky::at( 0 ).outside( {} );
	Conditions env{ exterior, {} };
	auto missing = desc.run( { world, env } );
	assert( !missing && std::get<Delivery>( missing.error() ) == Delivery::Unhandled );
	attachLight( world, cam, subject );
	attachLight( world, otherCam, other );
	assert( world.get<CameraMeter>( cam )->meter.base == world.get<CameraMeter>( otherCam )->meter.base );
	assert( desc.run( { world, env } ) );
	assert( !world.get<CameraMeter>( cam )->meter.state.changes );
	for ( unsigned i = 0; i < 2000; ++i ) {
		const auto r = resolveLight( world, cam, subject, { .48f }, { { 10, 20, 0 } }, env );
		assert( r && r.value().sensor.changes == 1 && r.value().receiver.changes == 1 );
		assert( simd_equal( r.value().receiver.localCm, V3{ 10, 20, 150 } ) );
	}
	assert( !world.get<CameraMeter>( otherCam )->meter.state.changes );
	assert( !world.get<LightProbe>( other )->probe.state.changes );
	Registry copy = world;
	auto moved = resolveLight( world, cam, subject, { .48f }, { { 10, 20, 0 } }, { exterior, { 2500, 0, 0 } } );
	assert( moved && moved.value().sensor.changes == 1 && moved.value().receiver.changes == 2 );
	assert( moved.value().receiver.localCm.x == -2490.f );
	auto day = weather::Sky::at( 2180 * SimulationHz ).outside( {} );
	auto lit = resolveLight( world, cam, subject, { .48f }, { { 10, 20, 0 } }, { day, { 2500, 0, 0 } } );
	assert( lit && lit.value().sensor.changes == 2 && lit.value().receiver.changes == 2 );
	assert( lit.value().sensor.light.direct.x > 1.f && lit.value().sensor.light.exposure < 1.f );
	assert( copy.get<CameraMeter>( cam )->meter.state.changes == 1 &&
			copy.get<LightProbe>( subject )->probe.state.changes == 1 );
	// A bad second contribution cannot commit the otherwise valid first.
	auto bad = resolveLight( world, cam, subject, { .3f }, { { NAN, 0, 0 } }, env );
	assert( !bad && std::get<LightError>( bad.error() ) == LightError::InvalidPosition );
	assert( world.get<CameraMeter>( cam )->meter.state.changes == 2 );
	auto dark = resolveLight( world, cam, subject, { -1.f }, { { 10, 20, 0 } }, env );
	assert( !dark && std::get<LightError>( dark.error() ) == LightError::InvalidExposure );
	exterior.sheltered = true;
	auto covered = resolveLight( copy, cam, subject, { .48f }, { { 10, 20, 0 } }, env );
	assert( !covered && std::get<LightError>( covered.error() ) == LightError::InvalidSky );
	exterior.sheltered = false;
	assert( world.remove<LightProbe>( subject ) );
	assert( !resolveLight( world, cam, subject, { .3f }, { { 10, 20, 0 } }, env ) );
	assert( world.destroy( cam ) );
	assert( world.create() != cam );
	auto stale = desc.run( { world, env } );
	assert( !stale && std::get<Delivery>( stale.error() ) == Delivery::Stale );
}
} // namespace
int main() {
	catalog();
	events();
	puts( "Compiled binary, UUID joins through GPU slots, independent instances, effect delivery, reuse, stale "
		  "and invalid input checks passed" );
}
