#pragma once

// A chain of jointed bodies, solved so that the joints cannot come apart.

#include "Bench.hpp"
#include "Engine/Physics/Rigid/Frontier/FeatherstoneArticulation.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <memory>

namespace orra::bench {

class JointsLab final : public Lab {
public:
	[[nodiscard]] Card card() const override {
		return {
			"joints", "Jointed bodies",
			"the articulated body solver: a hanging chain let go, whose energy shows how true the solving is.",
			"OrraMetal/Engine/Physics/Rigid/Frontier/FeatherstoneArticulation.hpp" };
	}

	bool advance( double seconds ) override {
		if ( !running_ || !world_ )
			return false;
		owed_ = std::min( owed_ + seconds, 3. * frame );
		while ( owed_ >= frame ) {
			owed_ -= frame;
			step();
		}
		return true;
	}

protected:
	void describe( Knobs& knobs ) override {
		knobs.whole( "links", links_, 1, 32, "How many bodies hang one from another." );
		knobs.choice( "joints", kind_, { "hinges", "balls" },
					  "Whether each joint turns one way or every way." );
		knobs.number( "linkLengthM", length_, .05, 1., "The length of each body." );
		knobs.number( "linkMassKg", mass_, .05, 20., "The mass of each body." );
		knobs.number( "startDeg", start_, 0., 170., "How far from hanging it is let go." );
		knobs.flag( "running", running_, "Whether time passes." );
		knobs.choice( "method", method_, { "euler", "midpoint", "rk4" },
					  "How each step is worked out, from the cheapest to the truest." );
		knobs.whole( "substeps", substeps_, 1, 16, "Solver steps in each sixtieth of a second." );
		knobs.number( "gravityMps2", gravity_, 0., 30., "The pull downwards." );
		knobs.number( "damping", damping_, 0., 2.,
					  "Friction in the joints. With none, energy should hold still." );
	}

	void changed() override {
		const Made wanted{ links_, kind_, length_, mass_, start_, gravity_ };
		if ( world_ && wanted == made_ ) {
			world_->setConfig( settings() );
			return;
		}
		made_ = wanted;
		reset();
	}

	void results( Json& out ) const override {
		// What it hangs from, so that it can be seen to hang.
		Json shapes = Json::array().push( Json::object()
											  .set( "id", "anchor" )
											  .set( "kind", "static" )
											  .set( "shape", "box" )
											  .set( "positionCm", remote::centimetres( { 0.f, 0.f, 100.f * hook() } ) )
											  .set( "halfCm", remote::centimetres( { 12.f, 12.f, 2.f } ) )
											  .set( "rotation", remote::vector( simd_float4{ 0.f, 0.f, 0.f, 1.f } ) )
											  .set( "asleep", false ) );
		for ( uint32_t i = 0; i < uint32_t( links_ ); ++i ) {
			const auto& link = world_->linkWorldState( chain_, i );
			const simd_quatf turn = simd_quaternion( link.rotX, link.rotY, link.rotZ, link.rotW );
			const simd_float3 half{ thick, thick, float( length_ / 2. ) };
			const simd_float3 at = simd_float3{ link.posX, link.posY, link.posZ } +
								   simd_act( turn, simd_float3{ 0.f, 0.f, -half.z } );
			shapes.push( Json::object()
							 .set( "id", std::to_string( i ) )
							 .set( "kind", "body" )
							 .set( "shape", "box" )
							 .set( "positionCm", remote::centimetres( 100.f * at ) )
							 .set( "halfCm", remote::centimetres( 100.f * half ) )
							 .set( "rotation", remote::vector( turn.vector ) )
							 .set( "asleep", false ) );
		}
		out.set( "seconds", rounded( double( steps_ ) * frame, 100. ) )
			.set( "stepMs", rounded( stepMs_, 1000. ) )
			.set( "energyJ", rounded( energy_, 1000. ) )
			.set( "energyDriftPercent", rounded( drift_, 1.e6 ) )
			.set( "jointGapMm", rounded( world_->measureMaxJointSeparationM( chain_ ) * 1000., 1.e6 ) )
			.set( "shapes", std::move( shapes ) );
		if ( history_.points.size() > 1 )
			out.set( "charts", Json::array().push(
								   chart( "Energy gained or lost", "Seconds", "Percent", { history_ } ) ) );
	}

	void actions( Registry& methods, const std::string& owner ) override {
		methods.add( Method{ owner + ".reset", "Holds the chain where it started and lets go again.",
							 Access::Write, schema::nothing(), schema::any(), [this]( const Json&, Call& ) {
								 reset();
								 return remote::ok( state() );
							 } } );
		methods.add(
			Method{ owner + ".step", "Moves time on by a number of sixtieths of a second.", Access::Write,
					schema::object( { { "frames", from( schema::integer( 1, 1800, "How many sixtieths." ), 60 ) } } ),
					schema::any(), [this]( const Json& params, Call& ) {
						for ( int64_t i = 0; i < params.at( "frames" ).integer(); ++i )
							step();
						return remote::ok( state() );
					} } );
	}

private:
	using World = ::engine::physics::rigid::frontier::FeatherstoneArticulationWorld;
	using Settings = ::engine::physics::rigid::frontier::FeatherstoneArticulationConfig;
	using Link = ::engine::physics::rigid::frontier::ArticulationLinkDesc;
	using Joint = ::engine::physics::rigid::frontier::ArticulationJointType;
	using Steps = ::engine::physics::rigid::frontier::ArticulationIntegrator;
	using Turn = ::engine::physics::rigid::frontier::Quatd;
	static constexpr double frame = 1. / 60.;
	static constexpr float thick = .025f;

	struct Made {
		int64_t links = 0;
		std::string kind;
		double length = 0., mass = 0., start = 0., gravity = 0.;
		bool operator==( const Made& ) const = default;
	};

	// How high the first link hangs, in metres: enough for the whole chain to clear the ground.
	[[nodiscard]] float hook() const { return float( double( links_ ) * length_ + .2 ); }

	[[nodiscard]] Settings settings() const {
		Settings out;
		out.substepsPerFrame = uint32_t( substeps_ );
		out.integrator = method_ == "euler"		 ? Steps::SemiImplicitEuler
						 : method_ == "midpoint" ? Steps::Rk2Midpoint
												 : Steps::Rk4;
		out.gravityMps2 = -float( gravity_ );
		out.jointDamping = float( damping_ );
		out.enableParallel = false;
		return out;
	}

	void reset() {
		world_ = std::make_unique<World>( settings() );
		const double angle = start_ * M_PI / 180.;
		const double across = mass_ * ( 3. * thick * thick + length_ * length_ ) / 12.;
		const double round = mass_ * thick * thick / 2.;
		std::vector<Link> chain;
		for ( int64_t i = 0; i < links_; ++i ) {
			Link link;
			link.parentLocalIndex = int32_t( i ) - 1;
			link.jointType = kind_ == "balls" ? Joint::Spherical : Joint::Revolute;
			link.parentToJointPosM =
				i ? ::engine::physics::rigid::frontier::Vec3d{ 0., 0., -length_ }
				  : ::engine::physics::rigid::frontier::Vec3d{ 0., 0., double( hook() ) };
			link.jointAxis = { 0., 1., 0. };
			link.massKg = mass_;
			link.comLocalM = { 0., 0., -length_ / 2. };
			link.inertiaComKgM2 = { across, 0., 0., across, 0., round };
			if ( !i ) {
				link.initialQ = angle;
				link.initialQuat = Turn::fromAxisAngle( { 0., 1., 0. }, angle );
			} else if ( kind_ == "balls" && i == 1 ) {
				// A little out of the plane, or a chain of balls would swing like one of hinges.
				link.initialQuat = Turn::fromAxisAngle( { 1., 0., 0. }, .25 );
			}
			chain.push_back( link );
		}
		chain_ = world_->addArticulation( chain );
		history_ = { "Energy", {} };
		steps_ = 0;
		stepMs_ = owed_ = drift_ = 0.;
		first_ = energy_ = world_->computeMechanicalEnergyJ( chain_ );
	}

	void step() {
		const auto began = std::chrono::steady_clock::now();
		world_->step( frame );
		const double took =
			std::chrono::duration<double, std::milli>( std::chrono::steady_clock::now() - began ).count();
		stepMs_ = steps_ ? .9 * stepMs_ + .1 * took : took;
		++steps_;
		energy_ = world_->computeMechanicalEnergyJ( chain_ );
		// Against what the chain could ever trade between height and speed, which does not depend on where
		// height is measured from.
		const double stake =
			std::max( double( links_ * links_ ) * mass_ * std::max( gravity_, .1 ) * length_, 1.e-9 );
		drift_ = 100. * ( energy_ - first_ ) / stake;
		if ( steps_ % 4 == 0 && history_.points.size() < 900 )
			history_.points.push_back( { double( steps_ ) * frame, drift_ } );
	}

	int64_t links_ = 8, substeps_ = 4;
	std::string kind_ = "hinges", method_ = "rk4";
	double length_ = .25, mass_ = 1., start_ = 90., gravity_ = 9.80665, damping_ = 0.;
	bool running_ = true;

	Made made_;
	std::unique_ptr<World> world_;
	uint32_t chain_ = 0;
	Curve history_;
	uint64_t steps_ = 0;
	double owed_ = 0., stepMs_ = 0., first_ = 0., energy_ = 0., drift_ = 0.;
};

} // namespace orra::bench
