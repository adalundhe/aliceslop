// Drive an ordinary rotated box onto a fixed plane at its supporting
// corner, then independently eliminate its spatial velocity at that point.
// No generated action, fitting or character state enters this check.
#include "Engine/Physics/FrontierNext/ExactIslandAndSymplecticSolver.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include <cstdio>
#include <stdexcept>
using namespace engine::physics::frontier;
using Solver = ExactIslandAndSymplecticSolver;
namespace {
using Body = ExactRigidBody;
using Row = ExactIslandConstraint;
constexpr double dt = engine::core::SimulationTick;
Vec3d impulse( const Row& c ) {
	return c.normalImpulse * c.normal + c.tangentImpulse1 * c.tangent1 + c.tangentImpulse2 * c.tangent2;
}
Vec3d velocity( const Body& b, const Vec3d& r ) {
	return b.linearVelocityMps + cross( b.angularVelocityWorldRadS, r );
}
Mat3d effective( const Body& b, const Vec3d& r ) {
	Mat3d m{};
	for ( unsigned j = 0; j < 3; ++j ) {
		const auto e = Mat3d::identity().col( j );
		const auto v = b.invMass * e + cross( matMulVec( b.worldInvInertia(), cross( r, e ) ), r );
		m.m[0][j] = v.x;
		m.m[1][j] = v.y;
		m.m[2][j] = v.z;
	}
	return m;
}
struct Counts {
	unsigned count{}, diverged{}, negative{}, slip{}, stick{}, released{}, direction{}, mismatch{}, separated{},
		rotation{};
	double residual{}, cone{}, vel{}, crossSlip{}, error{}, rot{}, back{};
};
void highest( double& a, double b ) {
	if ( !std::isfinite( b ) )
		throw std::logic_error( "Non-finite comparison" );
	a = std::max( a, b );
}
Vec3d observe( Solver& world, Counts& n, const Vec3d& size, double kg, Quatd q, double side, double incoming,
			   double mu, double bounce, double turn, bool reduced ) {
	const auto rot = quatExp( { 0, 0, .5 * turn } );
	const Vec3d axis{ 0, 0, 1 };
	Body b = Body::makeBox( 1, { .2, -.7, 1.4 }, size, kg );
	b.orientation = quatNormalize( quatMul( rot, q ) );
	// Lowest vertex. The feature is determined by the actual half-widths.
	const auto u = quatRotateInv( b.orientation, axis );
	const Vec3d corner{ -std::copysign( size.x, u.x ), -std::copysign( size.y, u.y ),
						-std::copysign( size.z, u.z ) };
	const Vec3d r = quatRotate( b.orientation, corner );
	Row c{};
	c.pointWorldM = b.positionM + r;
	c.normal = axis;
	c.friction = mu;
	c.restitution = bounce;
	b.angularVelocityWorldRadS = quatRotate( rot, { .31, -1.2, .47 } );
	b.linearVelocityMps =
		quatRotate( rot, { side, .41 * side, -incoming } ) - cross( b.angularVelocityWorldRadS, r );
	const auto pre = velocity( b, r );
	const auto k = effective( b, r );
	const Row initial = c;
	const auto m = world.solveIsland( { &b, 1 }, { &c, 1 }, dt );
	const auto j = impulse( c ), post = velocity( b, r );
	const auto tang = j - dot( j, axis ) * axis, slip = post - dot( post, axis ) * axis;
	++n.count;
	highest( n.residual, m.maxComplementarityResidual );
	highest( n.vel, m.maxVelocityResidual );
	highest( n.cone, m.maxFrictionConeViolation );
	highest( n.back, length( post - ( pre + matMulVec( k, j ) ) ) );
	if ( !m.converged ) {
		if ( n.diverged++ == 0 )
			std::printf( "First residual kg %.4g tangent %.4g approach %.4g mu %.3g e %.3g comp %.8g vel %.8g "
						 "cone %.8g\n",
						 kg, side, incoming, mu, bounce, m.maxComplementarityResidual, m.maxVelocityResidual,
						 m.maxFrictionConeViolation );
	}
	if ( incoming <= 0 ) {
		++n.released;
		if ( length( j ) > 1e-9 )
			++n.separated;
	}
	if ( dot( j, .5 * ( post + pre ) ) > 1e-7 || c.normalImpulse < 0. )
		++n.negative;
	if ( incoming > 0 && mu > 0. ) {
		if ( length( slip ) > 1e-6 && length( tang ) > 1e-8 ) {
			++n.slip;
			const double angle = length( cross( slip, tang ) ) / ( length( slip ) * length( tang ) );
			highest( n.crossSlip, angle );
			if ( angle > 2e-5 || dot( slip, tang ) > 0. ||
				 std::abs( length( tang ) - mu * c.normalImpulse ) > 1e-6 )
				++n.direction;
		} else
			++n.stick;
	}
	if ( reduced ) {
		Row point = initial;
		const auto p = world.solvePointContact( { k, pre }, point, dt );
		const double d = length( impulse( point ) - j );
		highest( n.error, d );
		if ( p.converged != m.converged || d > 1e-7 || point.splitPositionImpulse != 0 )
			++n.mismatch;
	}
	return quatRotateInv( rot, j );
}
} // namespace
void invalidCases( Solver& world ) {
	using Point = Solver::PointResponse;
	unsigned checked = 0;
	const Point seed{ Mat3d::identity(), { 3., -1., -2. } };
	Row plain{};
	const auto reject = [&]( const auto change ) {
		Point p = seed;
		Row c = plain;
		double h = dt;
		const auto a = world.solvePointContact( p, c, h );
		if ( !a.converged ||
			 !( c.normalImpulse > 0 && std::hypot( c.tangentImpulse1, c.tangentImpulse2 ) > 0 ) )
			throw std::logic_error( "Missing prior solution" );
		change( p, c, h );
		const auto b = world.solvePointContact( p, c, h );
		if ( b.converged || b.scalarRowCount || c.normalImpulse != 0 || c.tangentImpulse1 != 0 ||
			 c.tangentImpulse2 != 0 || c.splitPositionImpulse != 0 || length( c.tangent1 ) != 0 ||
			 length( c.tangent2 ) != 0 )
			throw std::logic_error( "Bad point reused a solution" );
		++checked;
	};
	reject( []( auto& p, Row&, double& ) { p.velocity.y = std::numeric_limits<double>::quiet_NaN(); } );
	reject( []( auto& p, Row&, double& ) { p.inverseMass.m[0][1] = .02; } );
	reject( []( auto& p, Row&, double& ) { p.inverseMass.m[2][2] = -1.; } );
	reject( []( auto& p, Row&, double& ) { p.inverseMass.m[1][1] = 0.; } );
	reject( []( auto& p, Row&, double& ) { p.inverseMass.m[0][1] = p.inverseMass.m[1][0] = 1.01; } );
	reject( []( auto& p, Row&, double& ) { p.inverseMass.m[2][1] = std::numeric_limits<double>::infinity(); } );
	reject( []( auto&, Row& c, double& ) { c.compliance = -1.; } );
	reject( []( auto&, Row& c, double& ) { c.normal = {}; } );
	reject( []( auto&, Row& c, double& ) { c.normal.x = std::numeric_limits<double>::infinity(); } );
	reject( []( auto&, Row& c, double& ) { c.penetrationM = std::numeric_limits<double>::quiet_NaN(); } );
	reject( []( auto&, Row& c, double& ) { c.friction = -1.; } );
	reject( []( auto&, Row& c, double& ) { c.restitution = 1.002; } );
	reject( []( auto&, Row& c, double& ) { c.kind = ExactConstraintBilateralAngular; } );
	reject( []( auto&, Row&, double& h ) { h = 0.; } );
	reject( []( auto&, Row&, double& h ) { h = std::numeric_limits<double>::quiet_NaN(); } );
	// A valid future crossing, a just-separated support and an overlapped
	// pair with zero approach differ. No split-position payment on a point.
	for ( auto gap : { .2, .01, -.001 } ) {
		auto p = seed;
		if ( gap < 0 )
			p.velocity = { 0, 0, 0 };
		Row c{};
		c.penetrationM = -gap;
		const auto q = world.solvePointContact( p, c, dt );
		if ( !q.converged || c.splitPositionImpulse != 0. || ( gap == .01 ) != ( c.normalImpulse > 0. ) )
			throw std::logic_error( "Speculative contact misclassified" );
	}
	std::printf( "Rejected %u stale or invalid inputs, three gap controls passed\n", checked );
}

int main() {
	engine::core::ConfigRegistry registry;
	const auto config = *engine::core::requireConfigOrThrow(
		ExactIslandAndSymplecticSolverConfig::loadDefaultConfig( registry ) );
	auto solver = std::make_unique<Solver>( config );
	invalidCases( *solver );
	Counts n{};
	for ( const auto& h : { Vec3d{ .31, .044, .087 }, Vec3d{ .1, .1, .1 }, Vec3d{ .085, .032, .28 } } )
		for ( const auto& q : { quatExp( { .09, -.22, .29 } ), quatExp( { -.32, .48, -.2 } ) } )
			for ( double mass : { 2.4, 65., 226.79619 } )
				for ( double speed : { -18., -.3, 0., .15, 4., 32. } )
					for ( double down : { -1., .35, 9. } )
						for ( double mu : { 0., .13, .61 } )
							for ( double bounce : { 0., .13 } ) {
								auto base =
									observe( *solver, n, h, mass, q, speed, down, mu, bounce, 0., true );
								auto spun =
									observe( *solver, n, h, mass, q, speed, down, mu, bounce, 1.17, true );
								auto d = length( base - spun );
								highest( n.rot, d );
								if ( d > 1e-6 )
									++n.rotation;
							}
	std::printf(
		"Box %u failed %u direction %u nonpassive %u separated %u/%u slide %u stick %u rotate %u point %u max "
		"residual %.6g speed %.6g cone %.6g angle-sin %.6g diff %.6g cov %.6g replay %.6g\n",
		n.count, n.diverged, n.direction, n.negative, n.separated, n.released, n.slip, n.stick, n.rotation,
		n.mismatch, n.residual, n.vel, n.cone, n.crossSlip, n.error, n.rot, n.back );
	return int( n.diverged || n.direction || n.negative || n.separated || n.mismatch || n.rotation ||
				n.back > 1e-8 || !n.slip || !n.stick );
}
