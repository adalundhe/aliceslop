#pragma once
#include "Game/Characters/Garments/Dress.hpp"
#include "Game/Characters/Nell/Rig.hpp"
#include "Game/Characters/Garments/ArmVolumes.hpp"
#include "Game/Characters/Nell/NellFacing.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include <cstdio>
namespace orra::pressureCheck {
inline void demand( bool good, const char* message ) {
	if ( !good )
		throw std::runtime_error( message );
}
inline void rejects( auto trial, const char* message ) {
	try {
		trial();
	} catch ( const std::logic_error& ) {
		return;
	}
	throw std::runtime_error( message );
}
inline void shape() {
	using namespace physics::cloth;
	PressureShell::Hit h{};
	PressureShell::Segment s;
	s.fit( { 0, 0, 0 }, { 4, 0, 0 }, 1.f, 3.f );
	s.touch( { 2, 2, 0 }, { 0, 0, 1 }, 0, 7, h );
	// At x=2 and radial distance 2, this is tangent to the
	// uncorrected axial interpolation. The true slope still loads.
	demand( h.source == 7 && std::abs( h.amountCm - ( 2.f - std::sqrt( 3.f ) ) ) < 1.e-5f &&
				std::abs( h.direction.x + .5f ) < 1.e-5f,
			"Taper radius projected at the wrong station" );
	s.fit( { 0, 0, 0 }, { 1, 0, 0 }, 1.f, 3.f );
	h = {};
	s.touch( { 1, 0, 2.9f }, { 0, 0, 1 }, 0, 3, h );
	demand( h.source == 3 && std::abs( h.amountCm - .1f ) < 1.e-5f, "Missing containing end sphere" );
	s.fit( { 0, 0, 0 }, { 4, 0, 0 }, 1.f, 3.f );
	const V3 at{ 2, .25f, 0 }, toward{ 0, -1, 0 };
	h = {};
	s.touch( at, toward, 0.f, 7, h );
	const auto alternate = s.backing( h, at, toward, 0.f );
	demand( h.direction.y > 0.f && alternate.direction.y < 0.f &&
				std::abs( alternate.amountCm - ( .25f + 4.f / std::sqrt( 3.f ) ) ) < .0001f,
			"Crossed a tapered shaft instead of following its occupied side" );
	demand( std::abs( s.exitCm( { 4, 0, 0 }, { 1, 0, 0 }, .1f ) - 3.1f ) < .0001f &&
				std::abs( s.exitCm( { 0, 0, 0 }, { -1, 0, 0 }, .1f ) - 1.1f ) < .0001f,
			"Lost finite cap" );
	s.fit( { 0, 0, 0 }, { 0, 0, 0 }, .2f, .4f );
	demand( std::abs( s.exitCm( { .05f, 0, 0 }, { -1, 0, 0 }, .1f ) - .55f ) < .0001f, "Lost pressure ball" );
	PressureShell::Disk disk{ { 0, 0, 0 }, { 0, 0, 1 }, 2.f, 1.f };
	h = {};
	disk.touch( { 2.03f, 0, 1.04f }, { 0, 0, 1 }, .1f, 24, h );
	demand( h.source == 24 && std::abs( h.amountCm - .05f ) < 1.e-5f &&
				simd_length( h.direction - V3{ .6f, 0, .8f } ) < 2.e-5f,
			"Lost mounting corner" );
	h = {};
	disk.touch( { 2.2f, 0, 0 }, { 1, 0, 0 }, .1f, 24, h );
	demand( !h.amountCm, "Infinite pressure disc" );
	rejects( [&] { s.fit( { 0, 0, 0 }, { 2, 0, 0 }, 0.f, 1.f ); }, "Missing radius survived" );
}
// Use both fitted cuffs in their own forearm space. A penetrating
// swatch sweeps a small distance across each change of closest part.
// Confirm against a deliberately discontinuous deepest-only control.
inline void joins() {
	using Boundary = weave::ContactState::Boundary;
	for ( unsigned hand = 0; hand < 2; ++hand ) {
		Boundary b;
		unsigned found = 0;
		for ( const auto& item : resources::ArmSurface::all ) {
			const auto& v = item.data;
			if ( v.side != hand || ( v.feature != unsigned( armvolume::Feature::Cuff ) &&
									 v.feature != unsigned( armvolume::Feature::Sleeve ) ) )
				continue;
			unsigned i = v.feature == unsigned( armvolume::Feature::Cuff ) ? 0 : 1;
			b.parts[i].fit( v.aCm, v.bCm, v.raCm, v.rbCm );
			found |= 1u << i;
		}
		demand( found == 3, "Incomplete forearm controls" );
		b.size = 2;
		const auto& cuff = b.parts[0];
		const auto& sleeve = b.parts[1];
		demand( simd_distance( cuff.base + cuff.along * cuff.length, sleeve.base ) < .001f,
				"Open cuff to sleeve pressure bridge" );
		const auto radius = simd_normalize( simd_cross( sleeve.along, V3{ 0, 0, 1 } ) );
		V3 prior{}, hard{};
		float worst = 0.f, control = 0.f;
		for ( unsigned j = 0; j <= 400; ++j ) {
			const auto p = sleeve.base + ( j * .005f ) * sleeve.along + ( .94f * sleeve.radius ) * radius;
			Boundary::Hit old{};
			cuff.touch( p, radius, .10f, 0, old );
			sleeve.touch( p, radius, .10f, 1, old );
			const auto current = b.hit( p, radius, 3, .10f );
			demand( current.amountCm == old.amountCm, "Lost peak load at a seam" );
			const V3 step = current.direction * current.amountCm, sharp = old.direction * old.amountCm;
			if ( j ) {
				worst = std::max( worst, simd_distance( prior, step ) );
				control = std::max( control, simd_distance( hard, sharp ) );
			}
			prior = step;
			hard = sharp;
		}
		demand( control > .04f && worst < .1f * control, "Discontinuous hand pressure" );
		std::printf( "Cuff overlap %u control %.6f mm mixed %.6f mm\n", hand, 10.f * control, 10.f * worst );
	}
	Boundary::Pressure pinch;
	pinch.include( { V3{ 0, 1, 0 }, .3f, 3 }, 0 );
	pinch.include( { V3{ 0, -1, 0 }, .3f, 7 }, 1 );
	const auto h = pinch.result();
	demand( h.amountCm > .29f && simd_length( h.direction ) < 1.e-6f,
			"A trapped fold was pushed through a surface" );
}
inline void attachments( const DressStudy& study, const Mesh& mesh ) {
	using S = DressStudy;
	const auto& guides = study.panel.guide;
	auto reach = [&]( const DressPin& pin ) { return weave::LayerSite::from( pin ).reachCm( guides ); };
	auto lookup = [&]( unsigned site ) -> const DressPin& {
		const auto i = std::lower_bound( study.pins.begin(), study.pins.end(), site,
										 []( const auto& p, unsigned id ) { return p.site < id; } );
		demand( i != study.pins.end() && i->site == site, "Missing terminal site" );
		return *i;
	};
	auto inspect = [&]( S::Cut type, size_t start, unsigned rows, unsigned cols ) {
		unsigned oldPinned = 0;
		float carry = 1.e6f, peak = 0.f;
		for ( unsigned j = 0; j < cols; ++j ) {
			const auto base = start + 6 * ( ( rows - 1 ) * cols + j );
			const auto top = mesh.indices.at( base + 5 ), first = mesh.indices.at( base );
			const auto a = mesh.vertices.at( top ).p.xyz, b = mesh.vertices.at( first ).p.xyz;
			const auto pin = study.pin( type, a, top );
			demand( pin.st == lookup( top ).st && !reach( lookup( top ) ) && !reach( pin ),
					"Moved fitted waist edge" );
			const auto below = study.pin( type, b, first );
			const float room = reach( lookup( first ) );
			demand( room > 0.f && below.st == lookup( first ).st, "First folded course is frozen" );
			oldPinned += unsigned( b.z >= 98.f );
			carry = std::min( carry, room );
			peak = std::max( peak, room );
		}
		demand( oldPinned == cols, "The old horizontal pin fixture no longer applies" );
		for ( auto p : study.sashBed )
			demand( !reach( study.pin( type, p, 0 ) ), "Moved a seated NS01 root" );
		const auto& c = study.cut[type];
		for ( unsigned j = 0; j < c.columns; ++j ) {
			const float u = j * ( 6.283185307179586f / c.columns );
			V3 p{ 14.f * cosf( u ), 14.f * sinf( u ), 91.f };
			auto row = [&]( V3 x ) {
				auto pin = study.pin( type, x, 0 );
				return float( ( pin.tap( 0 ) - c.base ) / c.columns ) + float( pin.st >> 16 ) / 65535.f;
			};
			V3 dz{ 0, 0, .02f };
			demand( std::abs( row( p ) - 10.f ) < .0001f &&
						std::abs( row( p + dz ) + row( p - dz ) - 2.f * row( p ) ) < .0001f,
					"Waist changed the lower pitch" );
		}
		std::printf( "Waist panel %u, %u fixed, %u previously frozen first sites, travel %.5f..%.5f mm\n",
					 unsigned( type ), cols, oldPinned, 10.f * carry, 10.f * peak );
	};
	inspect( S::Skirt, study.woolIndex, nellFacing::woolRows, nellFacing::woolColumns );
	inspect( S::Pleat, study.pleatIndex, nellFacing::rows, nellFacing::sectors );

	physics::cloth::SewnEdge loop;
	std::array<V3, 4> p{ { { 6, 0, 40 }, { 0, 7, 41 }, { -5, 0, 42 }, { 0, -7, 41 } } };
	auto a = [&]( unsigned i ) { return p[i]; };
	auto b = [&]( unsigned i ) { return p[( i + 1 ) % 4]; };
	rejects( [&] { loop.onRay( p[0] ); }, "Unbound support survived" );
	rejects( [&] { loop.fit( 3, a, b ); }, "Open support survived" );
	loop.fit( 4, a, b );
	demand( !loop.drop( p[0], 34, 3 ) && loop.drop( V3{ 6.1f, 0, 40.02f }, 34, 3 ) > 0.f,
			"A reverse above the lip is anchored by height" );
	p[3] = p[2];
	rejects( [&] { loop.fit( 4, a, b ); }, "Repeated edge survived" );
}
inline void release() {
	using namespace weave;
	Guide g{};
	g.freeM = .01f;
	g.pressCm = 3.5f;
	const V3 axis{ 1, 0, 0 };
	Mark m;
	m.displacement = -.022f * axis;
	const auto deposed = Loom::seat( g, m, axis, m.displacement );
	demand( std::abs( deposed.x + .0019f ) < .000001f, "Unloaded clip changed" );
	demand( !Loom::pressed( g, m, axis, false ), "Ordinary motion created pressure" );
	m.loaded = Loom::pressed( g, m, axis, true );
	demand( m.loaded, "No applied compression" );
	const auto prior = Loom::seat( g, m, axis, m.displacement );
	demand( simd_distance( prior, m.displacement ) < 1.e-7f && simd_distance( prior, deposed ) > .019f,
			"Lost pressure before spring" );
	// An unloaded correction cannot add indentation, or carry it
	// around a rapidly changing support as fresh pressure.
	demand( simd_distance( Loom::seat( g, m, axis, -.032f * axis ), prior ) < 1.e-7f,
			"Deepened loaded backing" );
	V3 orthogonal{ 0, 1, 0 };
	demand( std::abs( Loom::seat( g, m, orthogonal, -.03f * orthogonal ).y + .0019f ) < 1.e-6f,
			"Rotated backing gained pressure" );
	for ( float mm : { 20.f, 16.f, 7.f, 2.f, 1.f } ) {
		const V3 relax = -.001f * mm * axis;
		m.displacement = Loom::seat( g, m, axis, relax );
		demand( simd_distance( m.displacement, relax ) < 1.e-6f, "Recovery motion clipped" );
		m.loaded = Loom::pressed( g, m, axis, false );
	}
	demand( !m.loaded, "Pressure retained at rest" );
	Mark reset{};
	demand( simd_distance( Loom::seat( g, reset, axis, prior ), deposed ) < 1.e-6f, "Pressure survived reset" );
	g.freeM = 0;
	m.loaded = true;
	demand( !Loom::pressed( g, m, axis, true ) && simd_length( Loom::seat( g, m, axis, prior ) ) == 0.f,
			"Loaded a fixed pin" );
}
// Independent bound on committed motion. Only the arm pressure
// flags may open the reserve. A released patch may return through
// its previous radius, never through a larger one. Camera history
// resets do not discard live contact.
struct Excursion {
	float restCm{}, activeCm{}, radiusCm{};
	float errorCm( float reached, bool pressed, bool reset ) {
		if ( reset )
			radiusCm = 0.f;
		const float cap = pressed ? activeCm : std::max( restCm, radiusCm );
		// Never let a failed observation enlarge the next reference.
		radiusCm = std::min( reached, cap );
		return std::max( 0.f, reached - cap );
	}
};
struct Travel {
	std::vector<Excursion> bounds;
	float errorCm{}, aboveRestCm{};
	unsigned pressed{}, returning{};
	explicit Travel( const DressStudy& study ) : bounds( study.panel.guide.size() ) {
		for ( size_t i = 0; i < bounds.size(); ++i ) {
			auto& b = bounds[i];
			b.restCm = b.activeCm = 100.f * study.panel.guide[i].freeM;
		}
		// Only the mobile upper courses of these two shells have a
		// pressure budget beyond the ordinary panel limit.
		for ( auto type : { DressStudy::Skirt, DressStudy::Pleat } ) {
			const auto& c = study.cut[type];
			demand( c.rows >= 5 && c.columns > 0 && c.top > c.bottom, "Missing pressure panel" );
			const float pitch = ( c.top - c.bottom ) / float( c.rows - 1 );
			for ( unsigned row = 0; row < c.rows; ++row )
				for ( unsigned j = 0; j < c.columns; ++j ) {
					auto& b = bounds.at( c.base + row * c.columns + j );
					const auto depth = c.rows - 1 - row;
					if ( !depth )
						demand( b.restCm == 0.f, "Mobile sewn edge" );
					else if ( depth <= 4 && b.restCm > 0.f )
						b.activeCm = std::max( b.restCm, pitch * ( depth == 4 ? .25f : .5f ) );
				}
		}
		for ( size_t i = 0; i < bounds.size(); ++i ) {
			const auto& g = study.panel.guide[i];
			demand( std::abs( g.excursionCm() - bounds[i].activeCm ) < .0001f,
					"Unexpected pressure allowance" );
		}
	}
	void observe( const Rig& r ) {
		const auto field = r.clothField();
		const auto flags = r.clothPressure();
		demand( field.size() == bounds.size() && flags.size() == bounds.size(), "Missing contact or guide" );
		bool reset = false;
		for ( const auto& e : r.changes().read() )
			if ( e.kind == player::Change::Cancel )
				reset = true;
		for ( size_t i = 0; i < bounds.size(); ++i ) {
			auto& b = bounds[i];
			const float dist = simd_length( field[i].xyz );
			demand( std::isfinite( dist + field[i].w ), "Nonfinite pressed state" );
			demand( flags[i] <= 1 && ( !flags[i] || b.restCm > 0.f ), "Invalid contact on fixed site" );
			errorCm = std::max( errorCm, b.errorCm( dist, flags[i] != 0, reset ) );
			aboveRestCm = std::max( aboveRestCm, dist - b.restCm );
			if ( dist > b.restCm + .0001f ) {
				if ( flags[i] )
					++pressed;
				else
					++returning;
			}
		}
	}
	void report() const {
		std::printf( "Pressure guides %u loaded, %u releasing. Above passive %.7f cm, over allowed %.7f cm\n",
					 pressed, returning, aboveRestCm, errorCm );
	}
};
inline void travelControls() {
	Excursion study{ .4f, 3.5f };
	auto absent = study;
	demand( absent.errorCm( 3.4f, false, false ) > 2.99f, "Missing contact authorised extra travel" );
	demand( study.errorCm( 3.4f, true, false ) == 0 && study.errorCm( 2.8f, false, false ) == 0,
			"Pressed surface snapped back" );
	auto stale = study;
	demand( stale.errorCm( 2.f, false, true ) > 1.59f, "Stale pressure after relocation" );
	demand( study.errorCm( 3.3f, false, false ) > .49f && study.errorCm( 2.95f, false, false ) > .14f,
			"Releasing surface grew" );
	demand( study.errorCm( .2f, false, false ) == 0 && study.errorCm( .42f, false, false ) > .019f,
			"Residual pressure at rest" );
	demand( study.errorCm( 3.6f, true, false ) > .099f && Excursion{}.errorCm( .1f, true, false ) > .099f,
			"Loaded beyond stop" );
}
inline void exercise() {
	travelControls();
	release();
	using namespace weave;
	shape();
	joins();
	DressStudy cut{};
	Mesh mesh;
	const V3 q{ 24, 0, 60 };
	for ( unsigned j = 0; j < 8; ++j ) {
		auto& g = cut.panel.guide.emplace_back();
		g.freeM = .01f;
		g.inverseKg = 1.f;
		g.part = 7;
	}
	auto put = [&]( V3 p, uint32_t first, float part ) {
		Vertex v{};
		v.p = simd_make_float4( p, 2.f );
		v.uv.w = part;
		mesh.vertices.push_back( v );
		cut.pins.push_back( { unsigned( cut.pins.size() ), first | ( ( first + 1 ) << 16 ),
							  ( first + 2 ) | ( ( first + 3 ) << 16 ), 0x80008000u } );
	};
	put( q, 0, 7 );
	put( q, 0, 7 );
	put( V3{ 24, -18, 60 }, 4, 7 );
	put( q + V3{ .1f, 0, 0 }, 0, 7 );
	put( q, 0, 5 );
	cut.ties.copies.push_back( 3 );
	cut.contact.fit( mesh, cut );
	demand( cut.contact.sites.size() == 2 && cut.contact.blocks.size() == 2,
			"A split, backing copy or stocking generated extra load" );
	const auto copy = cut.contact;
	cut.contact.sites.clear();
	rejects( [&] { cut.contact.validate( mesh, cut ); }, "Empty pressure chart survived" );
	cut.contact = copy;
	mesh.vertices[0].uv.w = 5.f;
	rejects( [&] { cut.contact.validate( mesh, cut ); }, "A skin point could take pressure" );
	mesh.vertices[0].uv.w = 7.f;
	cut.contact.validate( mesh, cut );

	ContactState state;
	state.prepare( 8 );
	V4 skirt[48]{};
	std::array<Support, 8> frame{};
	std::array<Mark, 8> marks{};
	std::array<V4, 8> field{};
	for ( unsigned j = 0; j < 8; ++j ) {
		frame[j].cm = q;
		marks[j].inverseKg = 1.f;
	}
	const V3 slide{ 3, -1, 0 };
	M4 seat = matrix_identity_float4x4;
	seat.columns[3].xyz = slide;
	const V3 centre = q + slide;
	auto volume = []( V3 p ) {
		armvolume::Hand h{};
		h.capsules[h.count++] = { p, p, 1.f, 1.f, armvolume::Feature::Palm, 0, 255 };
		h.include( p, { 1, 1, 1 } );
		return h;
	};
	armvolume::Pair hands{};
	const auto far = volume( V3{ 100, 100, 100 } );
	hands.side[0] = far;
	hands.side[1] = far;
	struct Backing {
		float x{ -200 };
		physics::FacetContact nearest( V3 p, float reach ) const {
			physics::FacetContact result( reach );
			result.consider( p, { x, -5, 55 }, { x, 5, 55 }, { x, 0, 65 } );
			return result;
		}
	} skin;
	auto run = [&]( float floor = 0.f ) {
		field.fill( V4{} );
		return state.project( cut, skirt, seat, frame, floor, field, marks, hands, skin );
	};
	demand( !run().touched, "A distant arm pulled the skirt" );
	hands.side[1] = {};
	rejects( [&] { run(); }, "Missing arm became a free hand" );
	hands.side[1] = volume( centre + V3{ .8f, 0, 0 } );
	auto r = run();
	const auto value = [&] { return V3( cut.pins[0].read( field ).xyz ); };
	demand( r.moved == 1 && r.approach.side == 1 && std::abs( value().x + .3f ) < .0001f,
			"Wrong hand, seat or millimetre response" );
	demand( simd_length( cut.pins[2].read( field ) ) == 0.f, "Unloaded panel moved" );

	// The commit is exactly the same step that writes draw history.
	LayerState layers;
	Layers empty;
	layers.prepare( empty, 8 );
	layers.begin( marks );
	state.finish( layers.changed );
	auto spin = simd_quaternion( .7f, V3{ 0, 0, 1 } );
	layers.commit( marks, frame, field, spin, false, SimulationTick );
	demand( simd_length( marks[0].displacement - simd_act( spin, V3( field[0].xyz ) ) * .01f ) < 1.e-6f &&
				simd_length( marks[0].speed ) > .33f,
			"Pressure velocity was discarded" );
	ClothFrames history;
	history.update( field, true );
	const auto first = field;
	hands.side[1] = far;
	demand( !run().touched, "Removed pressure survived release" );
	history.update( field, false );
	demand( simd_all( history.data[0].prior == first[0] ) && simd_length( history.data[0].now ) == 0.f,
			"Wrong contact history after release" );
	history.update( field, true );
	demand( simd_length( history.data[0].prior ) == 0.f, "Contact leaked across a cut" );
	hands.side[0] = far;
	const V3 rim = centre + V3{ .8f, 0, 0 };
	hands.side[0].mount = { rim, { 1, 0, 0 }, 2.f, 1.f };
	hands.side[0].include( rim, { 1, 2, 2 } );
	r = run();
	demand( r.approach.side == 0 && r.approach.source == 24 && std::abs( value().x + .3f ) < .0001f,
			"A finite left mounting rim was ignored" );
	marks[0].inverseKg = .4f;
	run();
	demand( field[0].x > field[1].x && std::abs( value().x + .3f ) < .0001f, "Wet mass lost" );
	marks[0].inverseKg = 1.f;
	for ( auto& g : cut.panel.guide )
		g.freeM = 0.f;
	r = run();
	demand( !r.moved && r.pinned && r.residual.cm > .29f && simd_length( value() ) == 0.f,
			"Pressure detached a sewn point" );
	for ( auto& g : cut.panel.guide )
		g.freeM = .01f;
	hands.side[0] = volume( centre + V3{ 0, 0, .8f } );
	r = run( 59.95f );
	demand( r.limited && std::abs( value().z + .05f ) < .0001f, "Pressure entered the floor" );

	// First hold the sleeve outside a real triangle, without a coarse
	// leg pad. A deliberately absent backing must reproduce the error.
	hands.side[0] = volume( centre + V3{ .8f, 0, 0 } );
	skin.x = centre.x - .17f;
	r = run();
	demand( r.protectedByLeg && std::abs( value().x + .11f ) < .0001f, "Surface omitted the stocking" );
	skin.x = -200;
	r = run();
	demand( value().x < -.29f, "Absent stocking control failed" );
	// A second, paired local panel seats against the first. Crossing the
	// centreline must not flip pressure while the measured fold is active.
	for ( auto& g : cut.panel.guide )
		g.pressCm = 2.f;
	struct Sheet {
		unsigned base, columns = 2, rows = 2;
		float bottom = 50, top = 70;
	};
	rejects( [&] { cut.contact.pairLayers( Sheet{ 0 }, Sheet{ 0 }, cut.panel.guide ); },
			 "Paired the same chart twice" );
	cut.contact.pairLayers( Sheet{ 0 }, Sheet{ 4 }, cut.panel.guide );
	hands.side[0] = volume( centre - V3{ .3f, 0, 0 } );
	r = run();
	demand( value().x < -1.399f && value().x > -1.401f &&
				simd_distance( value(), V3( cut.pins[2].read( field ).xyz ) ) < .0001f,
			"Lost oriented pressure or its paired backing" );
	cut.contact.back.assign( 8, ~0u );
	for ( auto& g : cut.panel.guide )
		g.pressCm = 0.f;
	// Same test on a supported patch. The original finite knee
	// displaces the carrier +0.6 cm before the palm arrives.
	const ClothSupport knee{ { 14, 0, 60 }, 10.f, { 1, 0, 0 }, 1.f };
	knee.store( skirt, 1 );
	const auto displaced = clothSurface( skirt, q );
	hands.side[0] = volume( slide + displaced.cm + V3{ .8f, 0, 0 } );
	r = run();
	demand( r.protectedByLeg && r.residual.cm > 0.f && value().x > -.299f && value().x < 0.f,
			"Cloth used room already occupied by a leg" );
	std::printf( "Pressure checks passed, supported travel %.4f mm and reserve %.4f mm\n", -10.f * value().x,
				 10.f * r.residual.cm );
}
} // namespace orra::pressureCheck
