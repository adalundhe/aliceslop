#include "Game/City/City.hpp"
#include "Game/Physics/StreetFilm.hpp"
#include <cstdio>
#include <limits>
#include <stdexcept>
namespace {
using namespace orra;
using namespace orra::physics;
namespace dr = drainage;
namespace l = liquids;
constexpr uint32_t port = 123;
constexpr double pa = 101325.;
void check( bool ok, const char* s ) {
	if ( !ok )
		throw std::runtime_error( s );
}
void near( double x, double expected, double e, const char* s ) {
	if ( !( std::abs( x - expected ) <= e ) ) {
		std::fprintf( stderr, "%s got %.17g expected %.17g tolerance %.17g\n", s, x, expected, e );
		throw std::logic_error( s );
	}
}
void equal( l::Charge a, l::Charge b, const char* s ) {
	near( a.massKg, b.massKg, 4.e-11, s );
	near( a.saltKg, b.saltKg, 3.e-12, s );
	near( a.enthalpyJ, b.enthalpyJ, 3.e-5, s );
}
l::Charge supply( double m3, double kelvin = 293.15, const l::Profile& material = l::fresh ) {
	return l::charge( material, kelvin, pa, m3 * l::evaluate( material, kelvin, pa ).densityKgM3 );
}
struct Court {
	using Matter = City::Matter;
	using Source = City::Source;
	City::Parcel parcel{};
	City::Boundary slab{};
	City::Outlet grate{};
	bool hasDrain = true;
	V3 centre{};
	explicit Court( V3 c = V3{}, V2 axis = V2{ 1, 0 } ) : centre( c ) {
		slab.centre = c - V3{ 0, 0, 10 };
		slab.half = V3{ 300, 300, 10 };
		slab.streetReceiver = true;
		slab.matter = Matter::Stone;
		grate.centre = c + V3{ 0, 11, .72f };
		grate.source = Source::Drain;
		grate.id = port;
		grate.radiusCm = 2;
		grate.inlet = { &resources::StreetGrate::TwinBank, { 0, -11 }, axis };
	}
	std::span<const City::Parcel> parcels() const { return { &parcel, 1 }; }
	std::span<const City::Outlet> outlets( const City::Parcel& ) const {
		return { &grate, hasDrain ? 1u : 0u };
	}
	template <class Fn> void forEachBoundary( StaticTile t, const Fn& f ) const {
		if ( simd_all( simd_abs( t.lowCm() + 50.f - centre.xy ) < 370.f ) )
			f( parcel, 0u, slab );
	}
	bool covered{};
	bool blocked( V3 ) const { return covered; }
};
struct Order {
	template <class Fn> void operator()( size_t n, const Fn& run ) const {
		while ( n )
			run( --n );
	}
};
struct Sump {
	dr::Stage s{ -1., 1., 0., {} };
	double downM3{}, upM3{};
	l::Charge arrived{}, offered{};
	uint32_t n{}, reversals{}, scour{};
	bool permit{};
	dr::Stage stage( uint32_t id ) const {
		check( id == port, "Changed drain key" );
		return s;
	}
	void receive( uint32_t id, double v, const l::Charge& q ) {
		check( id == port && v != 0. && q.massKg > 0., "Missing or double signed transfer" );
		if ( v > 0. ) {
			check( v <= s.acceptM3, "Exceeded chamber capacity" );
			arrived += q;
			downM3 += v;
			++n;
		} else {
			check( !n && -v <= s.offerM3, "Reverse reused an incoming grant" );
			equal( q, s.offer.portion( -v / s.offerM3 ), "Reverse chemistry" );
			offered += q;
			upM3 -= v;
			++reversals;
		}
	}
	bool trySediment( uint32_t id, const dr::Solid& q ) {
		check( id == port && q.id, "Sediment identity" );
		++scour;
		return permit;
	}
};
void inspect( const StreetFilm& w ) {
	near( w.balance().errorM3(), 0., 1.e-12, "Storage volume" );
	equal( w.inventory().residual(), {}, "Storage composition" );
}
void step( StreetFilm& w, Sump& s ) {
	for ( int i = 0; i < StreetFilm::intervals; ++i )
		w.step( Order{}, s );
	inspect( w );
}

struct Forward {
	template <class F> void operator()( size_t n, F f ) const {
		for ( size_t i = 0; i < n; ++i )
			f( i );
	}
};
StreetFilm placed( Court& court, int n = 8 ) {
	StreetFilm w( &resources::StreetFlow::Setts, l::Placement{ resources::LiquidFill::Temperate } );
	w.setPavedDomain( court, court, V3{}, 0, Forward{}, n );
	weather::Exposure sky{};
	sky.airC = 20;
	sky.relativeHumidity = 1;
	w.setWeather( sky, { 0, 0, -9.80665f } );
	return w;
}

void poreReadback() {
	using namespace pavement;
	Bed bed;
	bed.first = { 0, 2 };
	bed.contacts.resize( 2 );
	bed.phases.resize( 2 );
	auto rock = resources::Fabric::YorkFlag.uuid, loose = resources::Fabric::Pennant.uuid;
	const Receiver first{ 501, 502, rock, loose }, second{ 501, 503, rock, loose };
	for ( unsigned j = 0; j < 2; ++j ) {
		auto& seg = bed.contacts[j];
		seg.receiver = j ? second : first;
		seg.areaFraction = .5;
		seg.bond.support.connectedM = .004f;
		seg.bond.support.kgM2 = 20.f;
		seg.bond.support.compliancePaInv = 1.e-5f;
		seg.bond.loose.kgM2 = .5f;
		auto& state = bed.phases[j];
		state.liquid.baseKgM2 = j ? .6f : .3f;
		state.base.lossKgM2 = 5.f;
		state.acceptedPa = 100000.f;
		state.coatKgM2 = .13f;
	}
	auto observed = [&]( const Receiver& face, double rho ) {
		return bed.inspect( 0, V3{}, face, 501, rock, rho );
	};
	auto x = observed( first, 1000. ), y = observed( second, 1000. ), z = observed( first, 900. );
	check( x && x->pore && y && y->pore && z && z->pore, "Porous layer not measured" );
	check( x->stock && x->stock->initialKgM2 == 20. && x->stock->remainingKgM2 == 15. &&
			   x->stock->areaFraction == .5,
		   "Wrong registered stock" );
	near( x->pore->capacityKgM2, 1.5, 2.e-7, "Ignored pressure or eroded mass" );
	near( x->pore->waterKgM2, .3, 2.e-8, "Coat leaked into pore amount" );
	near( x->saturation, .2, 3.e-8, "Pore fraction" );
	near( y->saturation, .4, 6.e-8, "Mixed up cover identities" );
	near( z->pore->capacityKgM2, 1.35, 2.e-7, "Frozen pore density" );
	near( z->saturation, .3 / 1.35, 5.e-8, "Density lost in saturation" );
	near( x->pore->densityKgM3, 1000., 0., "Missing contact density" );
	near( z->pore->densityKgM3, 900., 0., "Stale pore density" );
	near( x->pore->capacityKgM2 / x->pore->densityKgM3, z->pore->capacityKgM2 / z->pore->densityKgM3, 1.e-15,
		  "Changing liquid changed pore geometry" );
	const double cold = l::evaluate( l::fresh, 277.15, pa ).densityKgM3;
	bed.contacts[1].bond.loose.connectedM = .00005f;
	bed.phases[1].liquid.coverKgM2 = .013f;
	auto cover = bed.inspect( 0, V3{}, second, 503, loose, cold );
	check( cover && cover->pore && cover->pore->densityKgM3 == cold, "Missing cold cover density" );
	near( cover->pore->waterKgM2, .013, 1.e-8, "Backing or coat water leaked into deposit" );
	near( cover->pore->capacityKgM2, .00005 * cold, 2.e-8, "Deposit capacity used a different density" );
	auto sealed = bed.inspect( 0, V3{}, first, 502, loose, 1000. );
	check( sealed && sealed->stock && sealed->stock->remainingKgM2 == .5 && !sealed->pore,
		   "Impermeable receiver gained pores" );
	check( !observed( Receiver{ 501, 504, rock, loose }, 1000. ) && !observed( first, 0. ) &&
			   !observed( first, NAN ) && !observed( first, INFINITY ) && !observed( first, -1. ) &&
			   !bed.inspect( std::numeric_limits<int>::max(), V3{}, first, 501, rock, cold ) &&
			   !bed.inspect( 0, V3{}, first, 501, loose, 1000. ),
		   "Unresolved contact produced storage" );
	bed.phases[0].acceptedPa = 0;
	auto dry = observed( first, 1000. );
	near( dry->pore->capacityKgM2, 3., 2.e-7, "Unloaded capacity" );
	near( dry->pore->waterKgM2, x->pore->waterKgM2, 0., "Release created liquid" );
	bed.phases[0].base.lossKgM2 = 20.f;
	check( !observed( first, 1000. )->pore && observed( first, 1000. )->stock &&
			   !observed( first, 1000. )->stock->remainingKgM2,
		   "Exhausted backing still has pores" );
}
void packedPores( const StreetFilm& s, V3 point ) {
	namespace sf = street_film;
	const auto hash = s.digest(), revision = s.revision();
	std::vector<V4> data( s.words() );
	check( s.pack( data ) == data.size(), "Missing pore readings" );
	auto* film = data.data();
	int support = 0, cover = 0, unresolved = 0, wet = 0;
	for ( int x = -24; x <= 24; ++x )
		for ( int y = -24; y <= 24; ++y ) {
			const V3 p = point + V3{ float( x ) * 1.25f, float( y ) * 1.25f, 0.f };
			auto parts = fabrication::paving( p.xy );
			const auto key = street::course::at( p.xy ).address;
			const unsigned stock = parts.body.data.stockId, fines = parts.deposit.data.stockId;
			auto m = sf::poresAt( film, p, key.first, key.second, stock, fines );
			auto b = s.surfaceHistory( p, parts.body.id, parts.body.material );
			auto c = s.surfaceHistory( p, parts.deposit.id, parts.deposit.material );
			check( m.supportValid == bool( b && b->pore ) && m.coverValid == bool( c && c->pore ),
				   "Wrong connected recipient" );
			if ( m.supportValid ) {
				++support;
				check( b->pore->densityKgM3 > 0. && std::isfinite( b->pore->densityKgM3 ),
					   "Unresolved support liquid density" );
				near( m.support, b->pore->fraction(), .000123, "Packed backing charge" );
				wet += m.support > 0;
			}
			if ( m.coverValid ) {
				++cover;
				check( c->pore->densityKgM3 > 0. && std::isfinite( c->pore->densityKgM3 ),
					   "Unresolved deposit liquid density" );
				if ( m.supportValid )
					near( c->pore->densityKgM3, b->pore->densityKgM3, 0., "Mismatched site liquid density" );
				near( m.cover, c->pore->fraction(), .000123, "Packed deposit charge" );
				wet += m.cover > 0;
			}
			unresolved += !b;
			for ( auto mismatch :
				  { sf::poresAt( film, p, key.first ^ 0x40000000u, key.second, stock, fines ),
					sf::poresAt( film, p, key.first, key.second, stock + 1024u, fines ),
					sf::poresAt( film, p, key.first, key.second, stock, fines + 1024u ),
					sf::poresAt( film, p + V3{ 0, 0, 7 }, key.first, key.second, stock, fines ) } ) {
				check( !mismatch.supportValid && !mismatch.coverValid, "Pore borrowed from other material" );
			}
		}
	printf( "Pores at %.3f,%.3f support %d cover %d unknown %d wet %d\n", point.x, point.y, support, cover,
			unresolved, wet );
	check( support && cover, "Did not exercise both porous layers" );
	check( s.digest() == hash && s.revision() == revision, "Reading pores changed the solve" );
}
void historyProbe( int sign ) {
	const V3 origin{ sign * 1200.f, sign * 411.f, 0 };
	Court court( origin );
	court.hasDrain = false;
	auto s = placed( court );
	V3 point{ origin.x + 12.5f, sign * 415.625f, 0 };
	auto medium = fabrication::paving( point.xy );
	const auto emptyGrains = s.surfaceGrains( point, medium.deposit.material );
	check( emptyGrains && emptyGrains->material == medium.deposit.material &&
			   emptyGrains->planM2 == .00390625 && !emptyGrains->load.totalKgM2() &&
			   simd_length( emptyGrains->centreCm.xy - point.xy ) <= 4.42f &&
			   !s.surfaceGrains( point, Uuid{} ) &&
			   !s.surfaceGrains( point + V3{ 0, 0, 4 }, medium.body.material ) &&
			   !s.surfaceGrains( point + V3{ 10000, 0, 0 }, medium.body.material ),
		   "Wrong transported solid station" );
	const auto& layer = medium.deposit.thicknessM > 0 ? medium.deposit : medium.body;
	const auto sample = [&]( const StreetFilm& w, V3 p ) {
		return w.surfaceHistory( p, layer.id, layer.material );
	};
	packedPores( s, point );
	auto state = sample( s, point );
	check( state && state->layer == layer.id && state->material == layer.material &&
			   state->pointCm.z == street::paviors::bed( point.xy ),
		   "Misregistered receiver" );
	check( !state->momentNm && !state->witness && !state->tangent && !state->saturation && !state->shearJm2 &&
			   !state->damage,
		   "Cold pavement manufactured loading" );
	const auto digest = s.digest(), revision = s.revision();
	check( !s.surfaceHistory( point, layer.id, Uuid{} ) && !s.surfaceHistory( point, 0, layer.material ) &&
			   !sample( s, V3{ point.x, point.y, 100 } ) && !sample( s, V3{ point.x + 5000, point.y, 0 } ),
		   "Missing layer, material or receiver matched" );
	check( digest == s.digest() && revision == s.revision(), "History read mutated fluid" );
	const double volume = .004 * .0625 * .0625;
	check( s.deposit( point, volume, { 0, .0002f, 0 }, supply( volume ) ), "History drop refused" );
	Sump sump;
	step( s, sump );
	packedPores( s, point );
	const auto fresh = sample( s, point );
	const auto body = s.surfaceHistory( point, medium.body.id, medium.body.material );
	const auto water = s.sample( point );
	printf(
		"Observed %d cover %.9g exposed layer %d, pressure %.8g wet %.8g damage %.8g, body %.8g depth %.8g\n",
		sign, medium.deposit.thicknessM, bool( fresh ), fresh ? fresh->peakPa : -1.,
		fresh ? fresh->saturation : -1., fresh ? fresh->damage : -1., body ? body->peakPa : -1.,
		water.depthCm );
	fflush( stdout );
	check( fresh && fresh->peakPa > 0 && !fresh->momentNm && !fresh->witness && fresh->saturation >= 0 &&
			   fresh->saturation <= 1 && fresh->damage >= 0 && fresh->damage <= 1,
		   "Missing wet history" );
	if ( layer.data.connectedFraction > 0.f && fresh->damage < 1. ) {
		check( state->pore && state->pore->capacityKgM2 > 0. && !state->pore->waterKgM2 && fresh->pore,
			   "Missing loaded pores" );
		const auto& samplePore = *fresh->pore;
		near( samplePore.waterKgM2, samplePore.capacityKgM2 * fresh->saturation, 1.e-6,
			  "Pore read disagrees with charge" );
	}
	const auto key = s.digest();
	auto duplicate = sample( s, point );
	check( key == s.digest() && duplicate && fresh->peakPa == duplicate->peakPa &&
			   fresh->shearJm2 == duplicate->shearJm2,
		   "Read advanced the load history" );
	check( body && body->peakPa > 0 && body->peakPa == fresh->peakPa,
		   "Normal pressure did not reach the backing" );
	if ( medium.deposit.thicknessM > 0 && fresh->damage == 0 ) {
		check( !body->shearJm2 && !body->tangent && !body->damage, "Doubled transfer beneath a loose layer" );
	}
	if ( fresh->tangent )
		near( simd_length( *fresh->tangent ), 1., 1.e-5, "Unscaled direction" );
	printf( "Layer %llu peak Pa %.7g shear J/m2 %.7g saturation %.7g damage %.7g\n",
			(unsigned long long)layer.id, fresh->peakPa, fresh->shearJm2, fresh->saturation, fresh->damage );
}
void verify( int sign ) {
	historyProbe( sign );
	const V3 centre{ sign * 1200.f, sign * 411.f, 0 };
	Court court( centre, V2{ float( sign ), 0 } );
	auto dry = placed( court );
	const auto x = sign > 0 ? 3.125f : -3.125f;
	const V3 on{ centre.x + 5 * x, sign * 415.625f, 0 }, off{ centre.x + 15 * x, sign * 446.875f, 0 };
	const double metres = .5 / 8., piece = metres * metres;
	auto add = [&]( StreetFilm& w, V3 p, double mm ) {
		auto amount = mm * .001 * piece;
		check( w.deposit( p, amount, {}, supply( amount ) ), "Deposit refused" );
	};
	auto wet = dry, far = dry, shallow = dry, blocked = dry, back = dry;
	add( wet, on, 11 );
	add( far, off, 11 );
	add( shallow, on, .6 );
	add( blocked, on, 11 );
	check( wet.sample( on ).valid && wet.sample( on ).depthCm > .8f && wet.sample( off ).depthCm == 0,
		   "Drop spread across an entire paving address" );
	check( !far.sample( on ).depthCm && far.sample( off ).depthCm > 0, "Unconnected gutter filled" );
	auto held = shallow, deep = wet;
	const auto opening = dry.intakes().front();
	const auto lowHead = .01 * shallow.sample( on ).levelCm;
	const auto fullHead = .01 * wet.sample( on ).levelCm;
	const auto imposed = .5 * ( lowHead + fullHead );
	check( fullHead > imposed && imposed > lowHead && lowHead > opening.sillM,
		   "Expected two measured positive heads" );
	Sump a, b, c, d, e, f, g;
	d.s.acceptM3 = 0;
	f.s.levelM = g.s.levelM = imposed;
	e.s = { -.016, 0, 6.e-6, supply( 6.e-6 ) };
	auto service = [&]( StreetFilm& film, Sump& sump ) {
		film.step( Order{}, sump );
		film.flush( sump );
		inspect( film );
	};
	service( wet, a );
	service( far, b );
	service( shallow, c );
	service( blocked, d );
	service( back, e );
	service( held, f );
	service( deep, g );
	printf( "Sign %d full %.9f mL, far %.9f, shallow %.9f, shut %.9f, reverse %.9f\n", sign, a.downM3 * 1.e6,
			b.downM3 * 1.e6, c.downM3 * 1.e6, d.downM3 * 1.e6, e.upM3 * 1.e6 );
	fflush( stdout );
	check( a.downM3 > 0 && a.downM3 <= 11 * .001 * piece, "Missing or excessive local intake" );
	printf( "Sill %.7g, shallow %.7g, tailwater %.7g, high %.7g m, %.9g and %.9g mL under tailwater\n",
			opening.sillM, lowHead, imposed, fullHead, f.downM3 * 1.e6, g.downM3 * 1.e6 );
	fflush( stdout );
	check( c.downM3 > 0 && c.downM3 < a.downM3, "Shallow water over the sill ignored" );
	check( f.downM3 == 0 && g.downM3 > 0 && g.downM3 < a.downM3, "Unresisted tailwater" );
	check( b.downM3 == 0 && d.downM3 == 0, "Grate pulled from outside connected volume" );
	check( e.upM3 > 0 && e.upM3 <= 6.e-6 && !back.sample( off ).depthCm, "Backwater relocated or duplicated" );
	auto rain = dry;
	court.covered = true;
	auto shadow = placed( court );
	weather::Exposure storm{};
	storm.airC = 20;
	storm.relativeHumidity = 1;
	storm.rain = 1;
	const surface_flux::Rain gauge{ 54. };
	for ( auto* sheet : { &rain, &shadow } )
		sheet->setWeather( storm, { 0, 0, -9.80665f }, 293.15, gauge );
	Sump open, under;
	step( rain, open );
	step( shadow, under );
	check( open.downM3 > 0 && under.downM3 == 0 && !shadow.balance().storedM3, "Direct rain bypass missing" );
	const auto r = rain.intakes().front();
	auto low = placed( court, 4 );
	auto single = placed( court, 2 );
	for ( const auto* v : { &low, &single } ) {
		auto other = v->intakes().front();
		near( r.clearM2, other.clearM2, 1.e-10, "Duplicated slot area" );
		near( r.clearEdgeM, other.clearEdgeM, 1.e-8, "Introduced a false weir on cut" );
	}
}
} // namespace
int main() {
	poreReadback();
	verify( 1 );
	verify( -1 );
}
