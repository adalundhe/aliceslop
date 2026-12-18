#pragma once

// The soft-contact rigid body solver, in scenes that show what its settings do.

#include "Bench.hpp"
#include "Engine/Physics/Rigid/Frontier/TgsSoftCcdSolver.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <memory>

namespace orra::bench {

class RigidLab final : public Lab {
public:
	[[nodiscard]] Card card() const override {
		return { "rigid", "Rigid bodies",
				 "the soft-contact solver: stacks, piles, a spinning block and a fast shot at a thin wall.",
				 "OrraMetal/Engine/Physics/Rigid/Frontier/TgsSoftCcdSolver.hpp" };
	}

	bool advance( double seconds ) override {
		if ( !running_ || !solver_ )
			return false;
		// No more than three steps at once: a bench that fell behind should slow down and not stall.
		owed_ = std::min( owed_ + seconds, 3. * frame );
		while ( owed_ >= frame ) {
			owed_ -= frame;
			step();
		}
		return true;
	}

protected:
	void describe( Knobs& knobs ) override {
		knobs.choice( "scene", scene_, { "tower", "pile", "spinner", "shot" },
					  "What is set up: a tower of blocks, a pile that falls, a block spinning about its middle "
					  "axis, or a fast shot at a wall two centimetres thick." );
		knobs.whole( "blocks", blocks_, 2, 160, "How many blocks the tower or the pile has." );
		knobs.flag( "running", running_, "Whether time passes." );
		knobs.whole( "substeps", substeps_, 1, 16, "Solver steps in each sixtieth of a second." );
		knobs.whole( "velocityIterations", velocity_, 1, 32, "Passes over the contacts in each substep." );
		knobs.whole( "relaxIterations", relax_, 0, 16,
					 "Passes that take out the speed the contacts' springs added." );
		knobs.number( "gravityMps2", gravity_, 0., 30., "The pull downwards." );
		knobs.number( "friction", friction_, 0., 1.5, "The grip between surfaces." );
		knobs.number( "restitution", restitution_, 0., .95, "How much of a bounce comes back." );
		knobs.flag( "sleeping", sleeping_, "Whether bodies at rest stop being solved." );
		knobs.flag( "continuous", continuous_,
					"Whether fast bodies are swept, so they cannot pass through thin ones." );
	}

	// A setting of the solver takes hold of the scene as it stands. Only what the scene is made of sets it up
	// again.
	void changed() override {
		const Made wanted{ scene_, blocks_, friction_, restitution_, continuous_ };
		if ( !solver_ || wanted != made_ ) {
			made_ = wanted;
			reset();
			return;
		}
		const Settings next = settings();
		const Settings& now = solver_->config();
		if ( next.substepsPerFrame == now.substepsPerFrame &&
			 next.velocityIterations == now.velocityIterations && next.relaxIterations == now.relaxIterations &&
			 next.gravityMps2 == now.gravityMps2 && next.enableSleeping == now.enableSleeping )
			return;
		solver_->setConfig( next );
		for ( const Piece& piece : pieces_ )
			if ( !piece.fixed )
				solver_->wakeBody( piece.index );
	}

	void results( Json& out ) const override {
		using remote::vector;
		const auto& stats = solver_->lastStats();
		Json shapes = Json::array();
		float highest = 0.f;
		for ( const Piece& piece : pieces_ ) {
			const auto at = solver_->positionCm( piece.index );
			if ( !piece.fixed )
				highest = std::max( highest, at.z );
			shapes.push( Json::object()
							 .set( "id", std::to_string( piece.index ) )
							 .set( "kind", piece.fixed ? "static" : "body" )
							 .set( "shape", "box" )
							 .set( "positionCm", remote::centimetres( at ) )
							 .set( "halfCm", remote::centimetres( piece.halfCm ) )
							 .set( "rotation", vector( solver_->rotation( piece.index ) ) )
							 .set( "asleep", !piece.fixed && solver_->isAsleep( piece.index ) ) );
		}
		out.set( "seconds", rounded( double( steps_ ) * frame, 100. ) )
			.set( "stepMs", rounded( stepMs_, 1000. ) )
			.set( "bodiesAwake", stats.activeBodies )
			.set( "bodiesAsleep", stats.sleepingBodies )
			.set( "contactPoints", stats.contactPointCount )
			.set( "sweptHits", sweptHits_ )
			.set( "highestCm", rounded( highest, 100. ) )
			.set( "shapes", std::move( shapes ) );
		if ( scene_ == "spinner" && spin_.points.size() > 1 )
			out.set( "charts", Json::array().push( chart( "Spin about the middle axis", "Seconds",
														  "Radians a second", { spin_ } ) ) );
	}

	void actions( Registry& methods, const std::string& owner ) override {
		methods.add( Method{ owner + ".reset", "Sets the scene up again from the start.", Access::Write,
							 schema::nothing(), schema::any(), [this]( const Json&, Call& ) {
								 reset();
								 return remote::ok( state() );
							 } } );
		methods.add( Method{
			owner + ".blast", "Throws the blocks outwards from a point on the floor.", Access::Write,
			schema::object(
				{ { "strengthNs",
					from( schema::number( 1., 5000., "The push on a block at the centre." ), 1500. ) },
				  { "radiusCm", from( schema::number( 50., 2000., "How far it reaches." ), 500. ), false } } ),
			schema::any(), [this]( const Json& params, Call& ) {
				solver_->applyShockwave( { 40.f, 25.f, 0.f }, float( params.at( "radiusCm" ).number( 500. ) ),
										 float( params.at( "strengthNs" ).number() ) );
				return remote::ok( state() );
			} } );
		methods.add(
			Method{ owner + ".step", "Moves time on by a number of sixtieths of a second.", Access::Write,
					schema::object( { { "frames", from( schema::integer( 1, 600, "How many sixtieths." ), 60 ) } } ),
					schema::any(), [this]( const Json& params, Call& ) {
						for ( int64_t i = 0; i < params.at( "frames" ).integer(); ++i )
							step();
						return remote::ok( state() );
					} } );
	}

private:
	using Solver = ::engine::physics::rigid::frontier::TgsSoftCcdSolver;
	using Settings = ::engine::physics::rigid::frontier::TgsSoftCcdSolverConfig;
	using Body = ::engine::physics::rigid::frontier::TgsBodyDesc;
	using Shape = ::engine::physics::collision::ConvexShape;
	static constexpr double frame = 1. / 60.;

	struct Piece {
		uint32_t index = 0;
		simd_float3 halfCm{};
		bool fixed = false;
	};

	// What the scene is made of.
	struct Made {
		std::string scene;
		int64_t blocks = 0;
		double friction = 0., restitution = 0.;
		bool continuous = false;
		bool operator==( const Made& ) const = default;
	};

	uint32_t place( Body body, simd_float3 halfCm ) {
		body.id = pieces_.size() + 1;
		body.shape = Shape::makeBox( halfCm );
		body.friction = float( friction_ );
		body.restitution = float( restitution_ );
		body.enableCcd = continuous_;
		const uint32_t index = solver_->addBody( body );
		pieces_.push_back( { index, halfCm, body.isStatic } );
		return index;
	}

	void fixed( simd_float3 at, simd_float3 halfCm ) {
		Body body{};
		body.positionCm = at;
		body.isStatic = true;
		place( body, halfCm );
	}

	[[nodiscard]] Settings settings() const {
		Settings out;
		out.substepsPerFrame = uint32_t( substeps_ );
		out.velocityIterations = uint32_t( velocity_ );
		out.relaxIterations = uint32_t( relax_ );
		out.gravityMps2 = scene_ == "spinner" || scene_ == "shot" ? 0.f : -float( gravity_ );
		out.enableSleeping = sleeping_;
		out.enableCcd = continuous_;
		// The bench shares the machine with the game, so it keeps to its own thread.
		out.enableParallel = false;
		return out;
	}

	void reset() {
		solver_ = std::make_unique<Solver>( settings() );
		pieces_.clear();
		spin_ = { "Spin", {} };
		steps_ = sweptHits_ = 0;
		stepMs_ = owed_ = 0.;

		if ( scene_ == "spinner" ) {
			Body block{};
			block.positionCm = { 0.f, 0.f, 100.f };
			block.explicitMassKg = 5.f;
			// A body is unsteady about its middle axis of inertia, and turns over again and again.
			block.explicitLocalInertiaDiag = { 1.f, 3.f, 5.f };
			block.angularVelocityRadS = { .15f, 16.f, 0.f };
			place( block, { 30.f, 20.f, 10.f } );
			return;
		}
		if ( scene_ == "shot" ) {
			fixed( { 0.f, 0.f, 100.f }, { 1.f, 150.f, 100.f } );
			Body shot{};
			shot.positionCm = { -400.f, 0.f, 100.f };
			shot.velocityMps = { 200.f, 0.f, 0.f };
			place( shot, { 8.f, 4.f, 4.f } );
			return;
		}
		fixed( { 0.f, 0.f, -50.f }, { 2000.f, 2000.f, 50.f } );
		const bool tower = scene_ == "tower";
		const int across = tower ? 1 : std::max( 1, int( std::round( std::cbrt( double( blocks_ ) ) ) ) );
		for ( int i = 0; i < blocks_; ++i ) {
			Body block{};
			if ( tower ) {
				block.positionCm = { 0.f, 0.f, 25.f + 50.f * float( i ) };
				place( block, { 25.f, 25.f, 25.f } );
				continue;
			}
			// Set apart and turned a little, each by its own number, so that the pile falls the same way twice.
			const int layer = i / ( across * across ), row = i / across % across, column = i % across;
			const float lean = float( ( i * 37 ) % 100 ) / 100.f - .5f;
			block.positionCm = { 64.f * ( float( column ) - .5f * float( across - 1 ) ) + 9.f * lean,
								 64.f * ( float( row ) - .5f * float( across - 1 ) ) - 7.f * lean,
								 60.f + 66.f * float( layer ) };
			block.rotation = { 0.f, 0.f, std::sin( .3f * lean ), std::cos( .3f * lean ) };
			place( block, { 26.f, 18.f + 8.f * std::abs( lean ), 20.f } );
		}
	}

	void step() {
		const auto began = std::chrono::steady_clock::now();
		solver_->step( float( frame ) );
		const double took =
			std::chrono::duration<double, std::milli>( std::chrono::steady_clock::now() - began ).count();
		stepMs_ = steps_ ? .9 * stepMs_ + .1 * took : took;
		++steps_;
		sweptHits_ += solver_->lastStats().ccdHits;
		if ( scene_ == "spinner" && steps_ <= 1800 ) {
			const auto turned = simd_quaternion( solver_->rotation( pieces_.front().index ) );
			const auto spin =
				simd_act( simd_inverse( turned ), solver_->angularVelocityRadS( pieces_.front().index ) );
			spin_.points.push_back( { double( steps_ ) * frame, spin.y } );
		}
	}

	std::string scene_ = "tower";
	int64_t blocks_ = 24, substeps_ = 4, velocity_ = 6, relax_ = 2;
	double gravity_ = 9.80665, friction_ = .6, restitution_ = 0.;
	bool running_ = true, sleeping_ = true, continuous_ = true;

	Made made_;
	std::unique_ptr<Solver> solver_;
	std::vector<Piece> pieces_;
	Curve spin_;
	uint64_t steps_ = 0, sweptHits_ = 0;
	double owed_ = 0., stepMs_ = 0.;
};

} // namespace orra::bench
