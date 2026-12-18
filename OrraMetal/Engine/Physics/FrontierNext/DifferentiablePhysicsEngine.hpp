#pragma once
// Host C++20 Analytical Reverse-Mode Differentiable Physics Engine:
//   - Pre-allocated fixed-capacity AdjointTape (ZERO steady-state heap allocations)
//   - Exact analytical VJPs through:
//       1. Ballistic Projectile with Quadratic Drag & Wind
//       2. 3D Rigid Body Impulses & Ground Bounce with Exact TOI + Coulomb Friction
//       3. 2-Link / N-Link Coupled Lagrangian Articulated Limb Torque + PD Rollout
//       4. 3D Mass-Spring / Cloth Silhouette Rollout (Kelvin-Voigt Axial Springs + Wind)
//   - Built-in Zero-Alloc Adam & L-BFGS Gradient Optimizers + Inverse-Design Solvers

#include "Engine/Core/Config.hpp"
#include "Engine/Physics/FrontierNext/DifferentiablePhysicsEngine.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace engine::physics::frontier {

// ============================================================================
// Strict Engine Config Schema
// ============================================================================
struct DifferentiablePhysicsEngineConfig {
	bool enabled = true;
	uint32_t maxTapeSteps = 512u;
	uint32_t maxArticulatedLinks = 8u;
	uint32_t maxClothNodes = 256u;
	uint32_t maxClothSprings = 1024u;
	uint32_t maxOptimizerParams = 512u;
	uint32_t lbfgsHistory = 8u;
	double adamBeta1 = 0.9;
	double adamBeta2 = 0.999;
	double adamEpsilon = 1.0e-8;
	double gradClipNorm = 100000.0;
	double smoothNormEpsilon = 1.0e-8;
	double finiteDiffEpsilon = 1.0e-6;

	[[nodiscard]] static engine::core::ConfigResult<DifferentiablePhysicsEngineConfig>
	fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
		engine::core::ConfigReader r( obj, filePath );
		(void)r.requireSchemaVersion( 1u );
		DifferentiablePhysicsEngineConfig c{};
		c.enabled = r.requireBool( "enabled" );
		c.maxTapeSteps = r.requireUint( "max_tape_steps", 8u, 16384u );
		c.maxArticulatedLinks = r.requireUint( "max_articulated_links", 1u, kDiffMaxArticulatedLinks );
		c.maxClothNodes = r.requireUint( "max_cloth_nodes", 4u, 8192u );
		c.maxClothSprings = r.requireUint( "max_cloth_springs", 4u, 32768u );
		c.maxOptimizerParams = r.requireUint( "max_optimizer_params", 1u, kDiffMaxOptimizerParams );
		c.lbfgsHistory = r.requireUint( "lbfgs_history", 1u, kDiffMaxLbfgsHistory );
		c.adamBeta1 = r.requireDouble( "adam_beta1", 0.0, 0.9999 );
		c.adamBeta2 = r.requireDouble( "adam_beta2", 0.0, 0.99999 );
		c.adamEpsilon = r.requireDouble( "adam_epsilon", 1.0e-12, 1.0e-2 );
		c.gradClipNorm = r.requireDouble( "grad_clip_norm", 1.0, 1.0e12 );
		c.smoothNormEpsilon = r.requireDouble( "smooth_norm_epsilon", 1.0e-12, 1.0e-3 );
		c.finiteDiffEpsilon = r.requireDouble( "finite_diff_epsilon", 1.0e-9, 1.0e-2 );
		if ( auto st = r.finishStrict(); !st ) {
			return engine::core::configErr<DifferentiablePhysicsEngineConfig>( std::move( st ).error() );
		}
		return engine::core::configOk<DifferentiablePhysicsEngineConfig>( c );
	}

	[[nodiscard]] static engine::core::ConfigResult<const DifferentiablePhysicsEngineConfig*>
	loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
		return registry.loadEngine<DifferentiablePhysicsEngineConfig>( "Physics/FrontierNext/DifferentiablePhysicsEngine" );
	}
};

// ============================================================================
// Pre-Allocated Fixed-Capacity Reverse-Mode AdjointTape (Zero Runtime Allocs)
// ============================================================================
template <class StepRecord>
	requires std::is_trivially_copyable_v<StepRecord>
class AdjointTape {
	std::vector<StepRecord> storage_{};
	uint32_t count_ = 0u;
	bool overflowed_ = false;

public:
	AdjointTape() = default;

	void allocateFixedCapacity( uint32_t capacity ) {
		storage_.assign( capacity, StepRecord{} );
		count_ = 0u;
		overflowed_ = false;
	}

	void reset() noexcept {
		count_ = 0u;
		overflowed_ = false;
	}

	[[nodiscard]] bool push( const StepRecord& rec ) noexcept {
		if ( count_ >= storage_.size() ) {
			overflowed_ = true;
			return false;
		}
		storage_[count_++] = rec;
		return true;
	}

	[[nodiscard]] uint32_t size() const noexcept { return count_; }
	[[nodiscard]] uint32_t capacity() const noexcept { return static_cast<uint32_t>( storage_.size() ); }
	[[nodiscard]] bool overflowed() const noexcept { return overflowed_; }

	[[nodiscard]] const StepRecord& operator[]( uint32_t idx ) const noexcept { return storage_[idx]; }
	[[nodiscard]] StepRecord& operator[]( uint32_t idx ) noexcept { return storage_[idx]; }
};

// ============================================================================
// Pre-Allocated Cloth Scene for Differentiable Silhouette Rollouts
// ============================================================================
struct DiffClothScene {
	std::vector<DiffVec3> initPos{};
	std::vector<DiffVec3> initVel{};
	std::vector<DiffVec3> targetPos{};
	std::vector<double> invMass{};
	std::vector<double> windArea{};
	std::vector<double> targetWeight{};
	std::vector<DiffClothSpring> springs{};

	void buildGrid( uint32_t nx, uint32_t ny, double widthM, double heightM, double nodeMassKg = 0.08 ) {
		const uint32_t vx = nx + 1u;
		const uint32_t vy = ny + 1u;
		const uint32_t nNodes = vx * vy;
		initPos.resize( nNodes );
		initVel.assign( nNodes, DiffVec3{ 0.0, 0.0, 0.0 } );
		targetPos.resize( nNodes );
		invMass.resize( nNodes );
		windArea.assign( nNodes, ( widthM * heightM ) / static_cast<double>( nNodes ) );
		targetWeight.assign( nNodes, 1.0 );
		springs.clear();

		for ( uint32_t iy = 0u; iy <= ny; ++iy ) {
			const double fy = static_cast<double>( iy ) / static_cast<double>( ny );
			for ( uint32_t ix = 0u; ix <= nx; ++ix ) {
				const double fx = static_cast<double>( ix ) / static_cast<double>( nx );
				const uint32_t id = iy * vx + ix;
				const DiffVec3 p{ ( fx - 0.5 ) * widthM, 0.0, ( 1.0 - fy ) * heightM };
				initPos[id] = p;
				targetPos[id] = p;
				// Pin the top row (iy == 0) so the cloth hangs like a banner/garment sheet.
				invMass[id] = ( iy == 0u ) ? 0.0 : ( 1.0 / std::max( 1.0e-6, nodeMassKg ) );
			}
		}

		auto addSpring = [&]( uint32_t a, uint32_t b, double weight ) {
			const double rest = diffNorm( initPos[b] - initPos[a] );
			springs.push_back( DiffClothSpring{ a, b, rest, weight } );
		};

		for ( uint32_t iy = 0u; iy <= ny; ++iy ) {
			for ( uint32_t ix = 0u; ix <= nx; ++ix ) {
				const uint32_t id = iy * vx + ix;
				if ( ix + 1u <= nx ) {
					addSpring( id, id + 1u, 1.0 );
				}
				if ( iy + 1u <= ny ) {
					addSpring( id, id + vx, 1.0 );
				}
				if ( ix + 1u <= nx && iy + 1u <= ny ) {
					addSpring( id, id + vx + 1u, 0.5 );
					addSpring( id + 1u, id + vx, 0.5 );
				}
			}
		}
	}
};

// ============================================================================
// Built-In Zero-Alloc Adam & L-BFGS Optimizers
// ============================================================================
class DiffAdamOptimizer {
	std::array<double, kDiffMaxOptimizerParams> m_{};
	std::array<double, kDiffMaxOptimizerParams> v_{};
	double beta1_ = 0.9;
	double beta2_ = 0.999;
	double eps_ = 1.0e-8;
	double gradClip_ = 100000.0;
	uint32_t stepCount_ = 0u;

public:
	void configure( const DifferentiablePhysicsEngineConfig& cfg ) noexcept {
		beta1_ = cfg.adamBeta1;
		beta2_ = cfg.adamBeta2;
		eps_ = cfg.adamEpsilon;
		gradClip_ = cfg.gradClipNorm;
		reset();
	}

	void reset() noexcept {
		m_.fill( 0.0 );
		v_.fill( 0.0 );
		stepCount_ = 0u;
	}

	void step( std::span<double> params, std::span<const double> grads, double learningRate,
			   std::span<const double> loBounds = {}, std::span<const double> hiBounds = {} ) noexcept {
		const size_t n = std::min<size_t>( params.size(), std::min<size_t>( grads.size(), kDiffMaxOptimizerParams ) );
		if ( n == 0u ) {
			return;
		}
		++stepCount_;

		double gNormSq = 0.0;
		for ( size_t i = 0u; i < n; ++i ) {
			gNormSq += grads[i] * grads[i];
		}
		const double gNorm = std::sqrt( gNormSq );
		const double clipScale = ( gNorm > gradClip_ && gNorm > 0.0 ) ? ( gradClip_ / gNorm ) : 1.0;

		const double b1Pow = std::pow( beta1_, static_cast<double>( stepCount_ ) );
		const double b2Pow = std::pow( beta2_, static_cast<double>( stepCount_ ) );
		const double invOneMinusB1 = 1.0 / std::max( 1.0e-12, 1.0 - b1Pow );
		const double invOneMinusB2 = 1.0 / std::max( 1.0e-12, 1.0 - b2Pow );

		for ( size_t i = 0u; i < n; ++i ) {
			const double g = grads[i] * clipScale;
			m_[i] = beta1_ * m_[i] + ( 1.0 - beta1_ ) * g;
			v_[i] = beta2_ * v_[i] + ( 1.0 - beta2_ ) * g * g;
			const double mHat = m_[i] * invOneMinusB1;
			const double vHat = v_[i] * invOneMinusB2;
			double nextVal = params[i] - learningRate * mHat / ( std::sqrt( vHat ) + eps_ );
			if ( i < loBounds.size() && nextVal < loBounds[i] ) {
				nextVal = loBounds[i];
			}
			if ( i < hiBounds.size() && nextVal > hiBounds[i] ) {
				nextVal = hiBounds[i];
			}
			params[i] = nextVal;
		}
	}
};

struct DiffOptSummary {
	double initialLoss = 0.0;
	double finalLoss = 0.0;
	uint32_t iterationsRun = 0u;
	bool converged = false;
};

class DiffLbfgsOptimizer {
	uint32_t maxHistory_ = 8u;
	uint32_t histCount_ = 0u;
	uint32_t histHead_ = 0u;

	std::array<std::array<double, kDiffMaxOptimizerParams>, kDiffMaxLbfgsHistory> sHist_{};
	std::array<std::array<double, kDiffMaxOptimizerParams>, kDiffMaxLbfgsHistory> yHist_{};
	std::array<double, kDiffMaxLbfgsHistory> rhoHist_{};
	std::array<double, kDiffMaxLbfgsHistory> alphaScratch_{};
	std::array<double, kDiffMaxOptimizerParams> qScratch_{};
	std::array<double, kDiffMaxOptimizerParams> dirScratch_{};
	std::array<double, kDiffMaxOptimizerParams> xTrial_{};
	std::array<double, kDiffMaxOptimizerParams> gCurr_{};
	std::array<double, kDiffMaxOptimizerParams> gNext_{};
	std::array<double, kDiffMaxOptimizerParams> xBest_{};
	std::array<double, kDiffMaxOptimizerParams> gBest_{};

public:
	void configure( const DifferentiablePhysicsEngineConfig& cfg ) noexcept {
		maxHistory_ = std::clamp( cfg.lbfgsHistory, 1u, kDiffMaxLbfgsHistory );
		reset();
	}

	void reset() noexcept {
		histCount_ = 0u;
		histHead_ = 0u;
		rhoHist_.fill( 0.0 );
	}

	// Zero-allocation two-loop L-BFGS with Armijo backtracking line search & box constraints.
	template <class EvalFn>
	[[nodiscard]] DiffOptSummary minimize( std::span<double> params, EvalFn&& evalLossAndGrad,
										   uint32_t maxIters, double lossTol,
										   std::span<const double> loBounds = {},
										   std::span<const double> hiBounds = {} ) noexcept {
		DiffOptSummary sum{};
		const size_t n = std::min<size_t>( params.size(), kDiffMaxOptimizerParams );
		if ( n == 0u ) {
			return sum;
		}
		reset();

		double fCurr = evalLossAndGrad( std::span<const double>( params.data(), n ),
										std::span<double>( gCurr_.data(), n ) );
		sum.initialLoss = fCurr;
		sum.finalLoss = fCurr;

		for ( uint32_t iter = 0u; iter < maxIters; ++iter ) {
			sum.iterationsRun = iter + 1u;
			if ( fCurr <= lossTol ) {
				sum.converged = true;
				break;
			}
			double gNormSq = 0.0;
			for ( size_t i = 0u; i < n; ++i ) {
				gNormSq += gCurr_[i] * gCurr_[i];
			}
			if ( gNormSq <= 1.0e-22 ) {
				sum.converged = true;
				break;
			}

			// Two-loop L-BFGS recursion for search direction p = -H_k * g_k.
			for ( size_t i = 0u; i < n; ++i ) {
				qScratch_[i] = gCurr_[i];
			}
			for ( uint32_t k = 0u; k < histCount_; ++k ) {
				const uint32_t slot = ( histHead_ + maxHistory_ - 1u - k ) % maxHistory_;
				double dotSq = 0.0;
				for ( size_t i = 0u; i < n; ++i ) {
					dotSq += sHist_[slot][i] * qScratch_[i];
				}
				const double a = rhoHist_[slot] * dotSq;
				alphaScratch_[k] = a;
				for ( size_t i = 0u; i < n; ++i ) {
					qScratch_[i] -= a * yHist_[slot][i];
				}
			}

			double gamma = 1.0;
			if ( histCount_ > 0u ) {
				const uint32_t newest = ( histHead_ + maxHistory_ - 1u ) % maxHistory_;
				double sy = 0.0;
				double yy = 0.0;
				for ( size_t i = 0u; i < n; ++i ) {
					sy += sHist_[newest][i] * yHist_[newest][i];
					yy += yHist_[newest][i] * yHist_[newest][i];
				}
				if ( yy > 1.0e-18 && sy > 0.0 ) {
					gamma = std::clamp( sy / yy, 1.0e-6, 1.0e6 );
				}
			} else {
				gamma = 1.0 / std::max( 1.0, std::sqrt( gNormSq ) );
			}

			for ( size_t i = 0u; i < n; ++i ) {
				dirScratch_[i] = gamma * qScratch_[i];
			}

			for ( uint32_t rev = histCount_; rev > 0u; --rev ) {
				const uint32_t k = rev - 1u;
				const uint32_t slot = ( histHead_ + maxHistory_ - 1u - k ) % maxHistory_;
				double dotYr = 0.0;
				for ( size_t i = 0u; i < n; ++i ) {
					dotYr += yHist_[slot][i] * dirScratch_[i];
				}
				const double beta = rhoHist_[slot] * dotYr;
				const double diff = alphaScratch_[k] - beta;
				for ( size_t i = 0u; i < n; ++i ) {
					dirScratch_[i] += sHist_[slot][i] * diff;
				}
			}

			const double gNorm = std::sqrt( gNormSq );
			auto setSteepestDescentDir = [&]() noexcept -> double {
				const double invScale = 1.0 / std::max( 1.0, gNorm );
				double gp = 0.0;
				for ( size_t i = 0u; i < n; ++i ) {
					dirScratch_[i] = -gCurr_[i] * invScale;
					gp += gCurr_[i] * dirScratch_[i];
				}
				return gp;
			};

			double gDotP = 0.0;
			double pNormSq = 0.0;
			for ( size_t i = 0u; i < n; ++i ) {
				dirScratch_[i] = -dirScratch_[i];
				gDotP += gCurr_[i] * dirScratch_[i];
				pNormSq += dirScratch_[i] * dirScratch_[i];
			}
			const double pNorm = std::sqrt( std::max( 0.0, pNormSq ) );
			if ( !std::isfinite( gDotP ) || !std::isfinite( pNorm ) || pNorm <= 1.0e-15 ||
				 gDotP >= -1.0e-10 * gNorm * pNorm ) {
				reset();
				gDotP = setSteepestDescentDir();
			} else if ( pNorm > 1.0e4 ) {
				const double clampScale = 1.0e4 / pNorm;
				for ( size_t i = 0u; i < n; ++i ) {
					dirScratch_[i] *= clampScale;
				}
				gDotP *= clampScale;
			}

			// Projected Wolfe-guided line search: expands when Armijo succeeds with steep/concave
			// slope (ensuring s.y > 0 for L-BFGS curvature updates) and backtracks if initial step overshoots.
			auto evalAtAlpha = [&]( double alpha, double& outF ) noexcept -> double {
				for ( size_t i = 0u; i < n; ++i ) {
					double v = params[i] + alpha * dirScratch_[i];
					if ( i < loBounds.size() && v < loBounds[i] ) {
						v = loBounds[i];
					}
					if ( i < hiBounds.size() && v > hiBounds[i] ) {
						v = hiBounds[i];
					}
					xTrial_[i] = v;
				}
				outF = evalLossAndGrad( std::span<const double>( xTrial_.data(), n ),
										std::span<double>( gNext_.data(), n ) );
				double gNewDotP = 0.0;
				for ( size_t i = 0u; i < n; ++i ) {
					gNewDotP += gNext_[i] * dirScratch_[i];
				}
				return gNewDotP;
			};

			auto runLineSearch = [&]( double slope, double& outFNext ) noexcept -> bool {
				constexpr double kC1 = 1.0e-4;
				constexpr double kC2 = 0.9;

				double dirNormSq = 0.0;
				for ( size_t i = 0u; i < n; ++i ) {
					dirNormSq += dirScratch_[i] * dirScratch_[i];
				}
				const double dirNorm = std::sqrt( std::max( 0.0, dirNormSq ) );

				double stepAlpha = 1.0;
				double fTrial = fCurr;
				const double gTrialDotP = evalAtAlpha( stepAlpha, fTrial );

				if ( std::isfinite( fTrial ) && fTrial <= fCurr + kC1 * stepAlpha * slope ) {
					if ( std::isfinite( gTrialDotP ) && gTrialDotP >= kC2 * slope ) {
						outFNext = fTrial;
						return true;
					}

					double bestAlpha = stepAlpha;
					double fBest = fTrial;
					for ( size_t i = 0u; i < n; ++i ) {
						xBest_[i] = xTrial_[i];
						gBest_[i] = gNext_[i];
					}

					double hiAlpha = 0.0;
					bool bracketed = false;
					const double maxStepAlpha = ( dirNorm > 1.0e-12 ) ? ( 1.0e5 / dirNorm ) : 1.0e6;

					for ( uint32_t expIt = 0u; expIt < 24u; ++expIt ) {
						const double nextAlpha = stepAlpha * 2.0;
						if ( nextAlpha > maxStepAlpha ) {
							break;
						}
						stepAlpha = nextAlpha;
						double fExp = fCurr;
						const double gExpDotP = evalAtAlpha( stepAlpha, fExp );

						bool moved = false;
						for ( size_t i = 0u; i < n; ++i ) {
							if ( std::abs( xTrial_[i] - xBest_[i] ) > 1.0e-15 ) {
								moved = true;
								break;
							}
						}
						if ( !moved ) {
							break;
						}

						if ( !std::isfinite( fExp ) || fExp > fCurr + kC1 * stepAlpha * slope || fExp >= fBest ) {
							hiAlpha = stepAlpha;
							bracketed = true;
							break;
						}

						bestAlpha = stepAlpha;
						fBest = fExp;
						for ( size_t i = 0u; i < n; ++i ) {
							xBest_[i] = xTrial_[i];
							gBest_[i] = gNext_[i];
						}
						if ( std::isfinite( gExpDotP ) && gExpDotP >= kC2 * slope ) {
							break;
						}
					}

					if ( bracketed ) {
						double loAlpha = bestAlpha;
						for ( uint32_t zIt = 0u; zIt < 6u; ++zIt ) {
							const double midAlpha = 0.5 * ( loAlpha + hiAlpha );
							double fMid = fCurr;
							const double gMidDotP = evalAtAlpha( midAlpha, fMid );
							if ( std::isfinite( fMid ) && fMid <= fCurr + kC1 * midAlpha * slope && fMid < fBest ) {
								fBest = fMid;
								loAlpha = midAlpha;
								for ( size_t i = 0u; i < n; ++i ) {
									xBest_[i] = xTrial_[i];
									gBest_[i] = gNext_[i];
								}
								if ( std::isfinite( gMidDotP ) && gMidDotP >= kC2 * slope ) {
									break;
								}
							} else {
								hiAlpha = midAlpha;
							}
						}
					}

					for ( size_t i = 0u; i < n; ++i ) {
						xTrial_[i] = xBest_[i];
						gNext_[i] = gBest_[i];
					}
					outFNext = fBest;
					return true;
				}

				stepAlpha *= 0.5;
				for ( uint32_t ls = 1u; ls < 26u; ++ls ) {
					double fBack = fCurr;
					(void)evalAtAlpha( stepAlpha, fBack );
					if ( std::isfinite( fBack ) &&
						 ( fBack <= fCurr + kC1 * stepAlpha * slope || ( ls >= 20u && fBack < fCurr ) ) ) {
						outFNext = fBack;
						return true;
					}
					stepAlpha *= 0.5;
				}
				return false;
			};

			double fNext = fCurr;
			bool accepted = runLineSearch( gDotP, fNext );
			if ( !accepted && histCount_ > 0u ) {
				// L-BFGS curvature history became stale on a non-convex region: reset & retry steepest descent.
				reset();
				gDotP = setSteepestDescentDir();
				accepted = runLineSearch( gDotP, fNext );
			}
			if ( !accepted ) {
				reset();
				break;
			}

			// Push curvature pair (s_k, y_k) only when strictly well-conditioned & positive definite.
			double sy = 0.0;
			double ss = 0.0;
			double yy = 0.0;
			for ( size_t i = 0u; i < n; ++i ) {
				const double si = xTrial_[i] - params[i];
				const double yi = gNext_[i] - gCurr_[i];
				sy += si * yi;
				ss += si * si;
				yy += yi * yi;
			}
			if ( sy > 1.0e-8 * std::sqrt( ss * yy ) && sy > 1.0e-16 ) {
				const uint32_t slot = histHead_;
				for ( size_t i = 0u; i < n; ++i ) {
					sHist_[slot][i] = xTrial_[i] - params[i];
					yHist_[slot][i] = gNext_[i] - gCurr_[i];
				}
				rhoHist_[slot] = 1.0 / sy;
				histHead_ = ( histHead_ + 1u ) % maxHistory_;
				if ( histCount_ < maxHistory_ ) {
					++histCount_;
				}
			}

			for ( size_t i = 0u; i < n; ++i ) {
				params[i] = xTrial_[i];
				gCurr_[i] = gNext_[i];
			}
			fCurr = fNext;
			sum.finalLoss = fCurr;
			if ( fCurr <= lossTol ) {
				sum.converged = true;
				break;
			}
		}
		return sum;
	}
};

// ============================================================================
// DifferentiablePhysicsEngine — 4-Domain Exact Reverse-Mode Adjoint Solver
// ============================================================================
class DifferentiablePhysicsEngine {
	DifferentiablePhysicsEngineConfig cfg_{};
	bool initialized_ = false;

	AdjointTape<BallisticTapeRecord> ballisticTape_{};
	AdjointTape<RigidBounceTapeRecord> rigidTape_{};
	AdjointTape<ArticulatedTapeRecord> articulatedTape_{};

	// Pre-allocated flat cloth tape & adjoint scratch buffers (zero runtime heap allocations!).
	std::vector<DiffVec3> clothTapeX_{};
	std::vector<DiffVec3> clothTapeV_{};
	std::vector<DiffVec3> clothFinalX_{};
	std::vector<DiffVec3> clothFinalV_{};
	std::vector<DiffVec3> clothForce_{};
	std::vector<DiffVec3> clothAdjX_{};
	std::vector<DiffVec3> clothAdjV_{};
	std::vector<DiffVec3> clothAdjF_{};

	DiffAdamOptimizer adam_{};
	DiffLbfgsOptimizer lbfgs_{};

	static void choleskyFactorN( uint32_t N, const std::array<std::array<double, kDiffMaxArticulatedLinks>,
															  kDiffMaxArticulatedLinks>& M,
								 std::array<double, kDiffMaxArticulatedLinks * kDiffMaxArticulatedLinks>& L ) noexcept {
		for ( uint32_t i = 0u; i < N; ++i ) {
			for ( uint32_t j = 0u; j < N; ++j ) {
				L[i * N + j] = 0.0;
			}
		}
		for ( uint32_t i = 0u; i < N; ++i ) {
			for ( uint32_t j = 0u; j <= i; ++j ) {
				double sum = M[i][j];
				for ( uint32_t k = 0u; k < j; ++k ) {
					sum -= L[i * N + k] * L[j * N + k];
				}
				if ( i == j ) {
					L[i * N + j] = std::sqrt( std::max( 1.0e-12, sum ) );
				} else {
					L[i * N + j] = sum / L[j * N + j];
				}
			}
		}
	}

	static void choleskySolveN( uint32_t N,
								const std::array<double, kDiffMaxArticulatedLinks * kDiffMaxArticulatedLinks>& L,
								const std::array<double, kDiffMaxArticulatedLinks>& rhs,
								std::array<double, kDiffMaxArticulatedLinks>& outX ) noexcept {
		std::array<double, kDiffMaxArticulatedLinks> y{};
		for ( uint32_t i = 0u; i < N; ++i ) {
			double sum = rhs[i];
			for ( uint32_t k = 0u; k < i; ++k ) {
				sum -= L[i * N + k] * y[k];
			}
			y[i] = sum / L[i * N + i];
		}
		for ( uint32_t rev = N; rev > 0u; --rev ) {
			const uint32_t i = rev - 1u;
			double sum = y[i];
			for ( uint32_t k = i + 1u; k < N; ++k ) {
				sum -= L[k * N + i] * outX[k];
			}
			outX[i] = sum / L[i * N + i];
		}
	}

public:
	DifferentiablePhysicsEngine() = default;

	void initialize( const DifferentiablePhysicsEngineConfig& cfg ) {
		cfg_ = cfg;
		adam_.configure( cfg_ );
		lbfgs_.configure( cfg_ );

		if ( !cfg_.enabled ) {
			ballisticTape_.allocateFixedCapacity( 0u );
			rigidTape_.allocateFixedCapacity( 0u );
			articulatedTape_.allocateFixedCapacity( 0u );
			clothTapeX_.clear();
			clothTapeV_.clear();
			clothFinalX_.clear();
			clothFinalV_.clear();
			clothForce_.clear();
			clothAdjX_.clear();
			clothAdjV_.clear();
			clothAdjF_.clear();
			initialized_ = true;
			return;
		}

		ballisticTape_.allocateFixedCapacity( cfg_.maxTapeSteps );
		rigidTape_.allocateFixedCapacity( cfg_.maxTapeSteps );
		articulatedTape_.allocateFixedCapacity( cfg_.maxTapeSteps );

		const size_t clothTapeElems = static_cast<size_t>( cfg_.maxTapeSteps ) * cfg_.maxClothNodes;
		clothTapeX_.assign( clothTapeElems, DiffVec3{} );
		clothTapeV_.assign( clothTapeElems, DiffVec3{} );
		clothFinalX_.assign( cfg_.maxClothNodes, DiffVec3{} );
		clothFinalV_.assign( cfg_.maxClothNodes, DiffVec3{} );
		clothForce_.assign( cfg_.maxClothNodes, DiffVec3{} );
		clothAdjX_.assign( cfg_.maxClothNodes, DiffVec3{} );
		clothAdjV_.assign( cfg_.maxClothNodes, DiffVec3{} );
		clothAdjF_.assign( cfg_.maxClothNodes, DiffVec3{} );
		initialized_ = true;
	}

	[[nodiscard]] bool isEnabled() const noexcept { return initialized_ && cfg_.enabled; }
	[[nodiscard]] const DifferentiablePhysicsEngineConfig& config() const noexcept { return cfg_; }
	[[nodiscard]] DiffAdamOptimizer& adam() noexcept { return adam_; }
	[[nodiscard]] DiffLbfgsOptimizer& lbfgs() noexcept { return lbfgs_; }
	[[nodiscard]] std::span<const DiffVec3> lastClothFinalPositions() const noexcept { return clothFinalX_; }

	// ========================================================================
	// Domain 1: Ballistic Projectile with Quadratic Drag & Wind (Forward + VJP)
	// ========================================================================
	[[nodiscard]] BallisticAdjointResult forwardAndBackwardBallistic( const BallisticParams& p ) noexcept {
		BallisticAdjointResult res{};
		if ( !isEnabled() || p.steps == 0u || p.steps > ballisticTape_.capacity() ) {
			return res;
		}

		ballisticTape_.reset();
		const double cosTh = std::cos( p.launchAngleRad );
		const double sinTh = std::sin( p.launchAngleRad );
		const double cosPh = std::cos( p.launchAzimuthRad );
		const double sinPh = std::sin( p.launchAzimuthRad );

		DiffVec3 pos = p.initialPos;
		DiffVec3 vel{ p.launchSpeed * cosTh * cosPh, p.launchSpeed * cosTh * sinPh, p.launchSpeed * sinTh };
		const double epsSq = cfg_.smoothNormEpsilon * cfg_.smoothNormEpsilon;
		const double dragK = p.dragAreaOver2Mass * p.dragCoeffCd;
		const double dt = p.dtS;

		// Forward rollout recording into fixed-capacity AdjointTape (0 heap allocs).
		for ( uint32_t t = 0u; t < p.steps; ++t ) {
			const DiffVec3 vRel = vel - p.windVel;
			const double s = std::sqrt( diffDot( vRel, vRel ) + epsSq );
			(void)ballisticTape_.push( BallisticTapeRecord{ pos, vel, vRel, s } );

			const DiffVec3 acc = p.gravity - ( dragK * s ) * vRel;
			vel += dt * acc;
			pos += dt * vel;
		}

		const DiffVec3 posErr = pos - p.targetPos;
		const DiffVec3 velErr = vel - p.targetVel;
		res.finalPos = pos;
		res.finalVel = vel;
		res.loss = 0.5 * diffDot( posErr, posErr ) + 0.5 * p.terminalVelWeight * diffDot( velErr, velErr );

		// Reverse-mode analytical VJP sweep.
		DiffVec3 barPos = posErr;
		DiffVec3 barVel = p.terminalVelWeight * velErr;
		double barCd = 0.0;
		DiffVec3 barWind{};

		for ( uint32_t rev = p.steps; rev > 0u; --rev ) {
			const BallisticTapeRecord& rec = ballisticTape_[rev - 1u];
			const DiffVec3 barVelTot = barVel + dt * barPos;
			const DiffVec3 barAcc = dt * barVelTot;

			const double dotAv = diffDot( barAcc, rec.vRel );
			barCd += -p.dragAreaOver2Mass * rec.speedSmooth * dotAv;

			const DiffVec3 barVrel =
				-dragK * ( rec.speedSmooth * barAcc + ( dotAv / rec.speedSmooth ) * rec.vRel );
			barVel = barVelTot + barVrel;
			barWind -= barVrel;
		}

		res.dLoss_dInitialPos = barPos;
		res.dLoss_dDragCoeffCd = barCd;
		res.dLoss_dWindVel = barWind;
		res.dLoss_dLaunchSpeed = diffDot( barVel, DiffVec3{ cosTh * cosPh, cosTh * sinPh, sinTh } );
		res.dLoss_dLaunchAngle =
			diffDot( barVel, DiffVec3{ -p.launchSpeed * sinTh * cosPh, -p.launchSpeed * sinTh * sinPh,
									   p.launchSpeed * cosTh } );
		res.dLoss_dLaunchAzimuth =
			diffDot( barVel, DiffVec3{ -p.launchSpeed * cosTh * sinPh, p.launchSpeed * cosTh * cosPh, 0.0 } );
		res.valid = true;
		return res;
	}

	// ========================================================================
	// Domain 2: 3D Rigid Body Impulses & Ground Bounce with Friction (Exact TOI)
	// ========================================================================
	[[nodiscard]] RigidBounceAdjointResult forwardAndBackwardRigidBounce( const RigidBounceParams& p ) noexcept {
		RigidBounceAdjointResult res{};
		if ( !isEnabled() || p.steps == 0u || p.steps > rigidTape_.capacity() || p.massKg <= 0.0 ||
			 p.inertiaKgM2 <= 0.0 || p.radiusM <= 0.0 ) {
			return res;
		}

		rigidTape_.reset();
		DiffVec3 pos = p.initialPos;
		DiffVec3 vel = p.initialVel;
		DiffVec3 omega = p.initialOmega;
		const double dt = p.dtS;
		const double m = p.massKg;
		const double R = p.radiusM;
		const double I = p.inertiaKgM2;
		const double invM = 1.0 / m;
		const double invI = 1.0 / I;
		const double mt = 1.0 / ( invM + ( R * R ) * invI );
		const double epsSq = cfg_.smoothNormEpsilon * cfg_.smoothNormEpsilon;

		uint32_t bounces = 0u;
		for ( uint32_t t = 0u; t < p.steps; ++t ) {
			const DiffVec3 vPre = vel + dt * p.gravity;
			const DiffVec3 omegaPre = omega;
			const DiffVec3 pPre = pos + dt * vPre;

			RigidBounceTapeRecord rec{};
			rec.pos = pos;
			rec.vel = vel;
			rec.omega = omega;
			rec.vPre = vPre;
			rec.omegaPre = omegaPre;

			if ( pPre.z < R && vPre.z < -1.0e-6 ) {
				++bounces;
				rec.hit = 1u;
				const double denom = -dt * vPre.z;
				const double tauRaw = ( pos.z - R ) / denom;
				double tau = tauRaw;
				if ( tau <= 0.0 ) {
					tau = 0.0;
					rec.tauUnclamped = 0u;
				} else if ( tau >= 1.0 ) {
					tau = 1.0;
					rec.tauUnclamped = 0u;
				} else {
					rec.tauUnclamped = 1u;
				}
				rec.tau = tau;

				// Contact point velocity for bottom of sphere r = (0, 0, -R): v_c = v + omega x r.
				const double vtx = vPre.x - R * omegaPre.y;
				const double vty = vPre.y + R * omegaPre.x;
				const double sT = std::sqrt( vtx * vtx + vty * vty + epsSq );
				const double jn = -( 1.0 + p.restitutionE ) * m * vPre.z;

				rec.vtx = vtx;
				rec.vty = vty;
				rec.sT = sT;
				rec.jn = jn;

				double jtx = 0.0;
				double jty = 0.0;
				if ( mt * sT <= p.frictionMu * jn ) {
					rec.sliding = 0u;
					jtx = -mt * vtx;
					jty = -mt * vty;
				} else {
					rec.sliding = 1u;
					const double scale = -( p.frictionMu * jn ) / sT;
					jtx = scale * vtx;
					jty = scale * vty;
				}

				const DiffVec3 vPlus{ vPre.x + jtx * invM, vPre.y + jty * invM, vPre.z + jn * invM };
				const DiffVec3 omegaPlus{ omegaPre.x + R * jty * invI, omegaPre.y - R * jtx * invI, omegaPre.z };
				rec.vPlus = vPlus;

				(void)rigidTape_.push( rec );
				pos = pos + ( tau * dt ) * vPre + ( ( 1.0 - tau ) * dt ) * vPlus;
				vel = vPlus;
				omega = omegaPlus;
			} else {
				rec.hit = 0u;
				(void)rigidTape_.push( rec );
				pos = pPre;
				vel = vPre;
				omega = omegaPre;
			}
		}

		const DiffVec3 posErr = pos - p.targetPos;
		const DiffVec3 velErr = vel - p.targetVel;
		const DiffVec3 omgErr = omega - p.targetOmega;
		res.finalPos = pos;
		res.finalVel = vel;
		res.finalOmega = omega;
		res.bounceCount = bounces;
		res.loss = 0.5 * p.posWeight * diffDot( posErr, posErr ) + 0.5 * p.velWeight * diffDot( velErr, velErr ) +
				   0.5 * p.omegaWeight * diffDot( omgErr, omgErr );

		// Reverse-mode analytical VJP sweep.
		DiffVec3 barPos = p.posWeight * posErr;
		DiffVec3 barVel = p.velWeight * velErr;
		DiffVec3 barOmega = p.omegaWeight * omgErr;
		double barMu = 0.0;
		double barE = 0.0;

		for ( uint32_t rev = p.steps; rev > 0u; --rev ) {
			const RigidBounceTapeRecord& rec = rigidTape_[rev - 1u];
			if ( rec.hit == 0u ) {
				barVel += dt * barPos;
				continue;
			}

			// Step 1: p_{t+1} = p_t + tau*dt*vPre + (1-tau)*dt*vPlus
			DiffVec3 barVPlus = barVel + ( ( 1.0 - rec.tau ) * dt ) * barPos;
			DiffVec3 barVPre = ( rec.tau * dt ) * barPos;
			const double barTau = dt * diffDot( barPos, rec.vPre - rec.vPlus );
			const DiffVec3 barOmegaPlus = barOmega;

			// Step 2: TOI tau = (p_t.z - R) / (-dt * vPre.z)
			if ( rec.tauUnclamped != 0u ) {
				barPos.z += barTau / ( -dt * rec.vPre.z );
				barVPre.z += -barTau * rec.tau / rec.vPre.z;
			}

			// Step 3: Post-impulse velocities vPlus, omegaPlus
			barVPre += barVPlus;
			DiffVec3 barOmegaPre = barOmegaPlus;
			double barJn = barVPlus.z * invM;
			const double barJtx = barVPlus.x * invM - R * invI * barOmegaPlus.y;
			const double barJty = barVPlus.y * invM + R * invI * barOmegaPlus.x;

			// Step 4: Tangential Coulomb impulse J_t
			double barVtx = 0.0;
			double barVty = 0.0;
			if ( rec.sliding == 0u ) {
				barVtx = -mt * barJtx;
				barVty = -mt * barJty;
			} else {
				const double dJ = barJtx * rec.vtx + barJty * rec.vty;
				const double invS = 1.0 / rec.sT;
				const double invS2 = invS * invS;
				barMu += -( rec.jn * invS ) * dJ;
				barJn += -( p.frictionMu * invS ) * dJ;
				const double coeff = -( p.frictionMu * rec.jn ) * invS;
				barVtx = coeff * ( barJtx - dJ * invS2 * rec.vtx );
				barVty = coeff * ( barJty - dJ * invS2 * rec.vty );
			}

			// Step 5: Contact velocity vtx = vPre.x - R*omegaPre.y, vty = vPre.y + R*omegaPre.x
			barVPre.x += barVtx;
			barOmegaPre.y -= R * barVtx;
			barVPre.y += barVty;
			barOmegaPre.x += R * barVty;

			// Step 6: Normal impulse jn = -(1 + e) * m * vPre.z
			barE += -m * rec.vPre.z * barJn;
			barVPre.z += -( 1.0 + p.restitutionE ) * m * barJn;

			// Step 7: vPre = vel + dt*g
			barVel = barVPre;
			barOmega = barOmegaPre;
		}

		res.dLoss_dInitialVel = barVel;
		res.dLoss_dInitialOmega = barOmega;
		res.dLoss_dFrictionMu = barMu;
		res.dLoss_dRestitutionE = barE;
		res.valid = true;
		return res;
	}

	// ========================================================================
	// Domain 3: 2-Link / N-Link Articulated Pendulum/Limb Torque Rollout
	// Full coupled Lagrangian M(theta)*ddtheta + C(theta, dtheta) + G(theta) = tau_abs
	// ========================================================================
	[[nodiscard]] ArticulatedAdjointResult
	forwardAndBackwardArticulated( const ArticulatedLimbSpec& spec, std::span<const double> torquesFlat,
								   std::span<double> outGradTorquesFlat ) noexcept {
		ArticulatedAdjointResult res{};
		const uint32_t N = spec.linkCount;
		if ( !isEnabled() || N == 0u || N > cfg_.maxArticulatedLinks || spec.steps == 0u ||
			 spec.steps > articulatedTape_.capacity() || torquesFlat.size() < static_cast<size_t>( spec.steps ) * N ||
			 outGradTorquesFlat.size() < static_cast<size_t>( spec.steps ) * N ) {
			return res;
		}

		// Precompute exact symmetric mass-coupling matrix A[a][b] & gravity vector B[a].
		std::array<std::array<double, kDiffMaxArticulatedLinks>, kDiffMaxArticulatedLinks> A{};
		std::array<double, kDiffMaxArticulatedLinks> B{};
		for ( uint32_t a = 0u; a < N; ++a ) {
			double distalMass = 0.0;
			for ( uint32_t k = a + 1u; k < N; ++k ) {
				distalMass += spec.massesKg[k];
			}
			const double la = spec.lengthsM[a];
			const double ra = spec.comDistM[a];
			A[a][a] = spec.inertiasKgM2[a] + spec.massesKg[a] * ra * ra + distalMass * la * la;
			B[a] = spec.gravityMps2 * ( spec.massesKg[a] * ra + distalMass * la );
			for ( uint32_t b = a + 1u; b < N; ++b ) {
				double massBeyondB = 0.0;
				for ( uint32_t k = b + 1u; k < N; ++k ) {
					massBeyondB += spec.massesKg[k];
				}
				const double val = la * ( spec.massesKg[b] * spec.comDistM[b] + massBeyondB * spec.lengthsM[b] );
				A[a][b] = val;
				A[b][a] = val;
			}
		}

		// Convert initial relative joint angles q_i to absolute angles theta_a = sum_{j<=a} q_j.
		std::array<double, kDiffMaxArticulatedLinks> theta{};
		std::array<double, kDiffMaxArticulatedLinks> dtheta{};
		double runTh = 0.0;
		double runDth = 0.0;
		for ( uint32_t i = 0u; i < N; ++i ) {
			runTh += spec.initAnglesRad[i];
			runDth += spec.initVelRadS[i];
			theta[i] = runTh;
			dtheta[i] = runDth;
		}

		articulatedTape_.reset();
		const double dt = spec.dtS;
		double torqueRegLoss = 0.0;

		std::array<std::array<double, kDiffMaxArticulatedLinks>, kDiffMaxArticulatedLinks> M{};
		std::array<double, kDiffMaxArticulatedLinks> tauQ{};
		std::array<double, kDiffMaxArticulatedLinks> rhs{};
		std::array<double, kDiffMaxArticulatedLinks> ddtheta{};

		for ( uint32_t t = 0u; t < spec.steps; ++t ) {
			ArticulatedTapeRecord rec{};
			for ( uint32_t i = 0u; i < N; ++i ) {
				rec.theta[i] = theta[i];
				rec.dtheta[i] = dtheta[i];
				rec.qRel[i] = ( i == 0u ) ? theta[0] : ( theta[i] - theta[i - 1u] );
				rec.dqRel[i] = ( i == 0u ) ? dtheta[0] : ( dtheta[i] - dtheta[i - 1u] );
				const double tauTi = torquesFlat[static_cast<size_t>( t ) * N + i];
				torqueRegLoss += 0.5 * spec.torqueRegWeight * tauTi * tauTi;
				tauQ[i] = tauTi + spec.kp * ( spec.pdTargetAnglesRad[i] - rec.qRel[i] ) - spec.kd * rec.dqRel[i];
			}

			for ( uint32_t a = 0u; a < N; ++a ) {
				const double tauAbs = tauQ[a] - ( ( a + 1u < N ) ? tauQ[a + 1u] : 0.0 );
				double coriolis = 0.0;
				for ( uint32_t b = 0u; b < N; ++b ) {
					const double diff = theta[a] - theta[b];
					M[a][b] = A[a][b] * std::cos( diff );
					coriolis += A[a][b] * std::sin( diff ) * dtheta[b] * dtheta[b];
				}
				const double grav = B[a] * std::cos( theta[a] );
				rhs[a] = tauAbs - coriolis - grav;
			}

			// Implicit backward-Euler joint damping: (M(theta) + dt * kd * D^T D) * ddtheta = rhs.
			// D^T D is SPD tridiagonal (diag = 2 for a < N-1, 1 for a == N-1; off-diag = -1), so every
			// damping eigenmode lies strictly in (0, 1] for all 1..8 link chains and light distal inertias.
			const double dtKd = dt * spec.kd;
			for ( uint32_t a = 0u; a < N; ++a ) {
				M[a][a] += dtKd * ( ( a + 1u < N ) ? 2.0 : 1.0 );
				if ( a + 1u < N ) {
					M[a][a + 1u] -= dtKd;
					M[a + 1u][a] -= dtKd;
				}
			}

			choleskyFactorN( N, M, rec.cholL );
			choleskySolveN( N, rec.cholL, rhs, ddtheta );
			for ( uint32_t a = 0u; a < N; ++a ) {
				rec.ddtheta[a] = ddtheta[a];
				dtheta[a] += dt * ddtheta[a];
				theta[a] += dt * dtheta[a];
			}
			(void)articulatedTape_.push( rec );
		}

		// End-effector position & terminal loss.
		DiffVec2 ee{ 0.0, 0.0 };
		double velLoss = 0.0;
		for ( uint32_t a = 0u; a < N; ++a ) {
			ee.x += spec.lengthsM[a] * std::cos( theta[a] );
			ee.y += spec.lengthsM[a] * std::sin( theta[a] );
			velLoss += 0.5 * spec.terminalVelWeight * dtheta[a] * dtheta[a];
		}
		const DiffVec2 eeErr = ee - spec.targetEndEffector;
		res.finalEndEffector = ee;
		res.loss = 0.5 * diffDot( eeErr, eeErr ) + velLoss + torqueRegLoss;

		// Reverse-mode analytical VJP sweep via implicit Cholesky differentiation.
		std::array<double, kDiffMaxArticulatedLinks> barTheta{};
		std::array<double, kDiffMaxArticulatedLinks> barDtheta{};
		std::array<double, kDiffMaxArticulatedLinks> barDdtheta{};
		std::array<double, kDiffMaxArticulatedLinks> lambda{};
		std::array<double, kDiffMaxArticulatedLinks> nextBarTheta{};
		std::array<double, kDiffMaxArticulatedLinks> nextBarDtheta{};

		for ( uint32_t a = 0u; a < N; ++a ) {
			barTheta[a] = spec.lengthsM[a] * ( -eeErr.x * std::sin( theta[a] ) + eeErr.y * std::cos( theta[a] ) );
			barDtheta[a] = spec.terminalVelWeight * dtheta[a];
		}

		double gradKp = 0.0;
		double gradKd = 0.0;

		for ( uint32_t rev = spec.steps; rev > 0u; --rev ) {
			const uint32_t t = rev - 1u;
			const ArticulatedTapeRecord& rec = articulatedTape_[t];

			for ( uint32_t a = 0u; a < N; ++a ) {
				const double barDthTot = barDtheta[a] + dt * barTheta[a];
				barDdtheta[a] = dt * barDthTot;
				nextBarDtheta[a] = barDthTot;
				nextBarTheta[a] = barTheta[a];
			}

			// Implicit solve: M(theta) * lambda = barDdtheta.
			choleskySolveN( N, rec.cholL, barDdtheta, lambda );

			for ( uint32_t a = 0u; a < N; ++a ) {
				// Gravity derivative: -lambda_a * d(B_a cos(theta_a))/dtheta_a = +lambda_a * B_a * sin(theta_a)
				nextBarTheta[a] += lambda[a] * B[a] * std::sin( rec.theta[a] );
				for ( uint32_t b = 0u; b < N; ++b ) {
					const double diff = rec.theta[a] - rec.theta[b];
					const double s = std::sin( diff );
					const double c = std::cos( diff );
					const double Aab = A[a][b];
					// Mass matrix derivative: -lambda_a * ddtheta_b * d(Aab cos(theta_a - theta_b))/dtheta
					const double termM = lambda[a] * rec.ddtheta[b] * Aab * s;
					nextBarTheta[a] += termM;
					nextBarTheta[b] -= termM;
					// Coriolis derivatives: -lambda_a * d(Aab sin(theta_a - theta_b) * dtheta_b^2)
					const double dbSq = rec.dtheta[b] * rec.dtheta[b];
					const double termCth = lambda[a] * Aab * c * dbSq;
					nextBarTheta[a] -= termCth;
					nextBarTheta[b] += termCth;
					nextBarDtheta[b] -= 2.0 * lambda[a] * Aab * s * rec.dtheta[b];
				}
			}

			for ( uint32_t i = 0u; i < N; ++i ) {
				const double btq = lambda[i] - ( ( i > 0u ) ? lambda[i - 1u] : 0.0 );
				const double tauTi = torquesFlat[static_cast<size_t>( t ) * N + i];
				outGradTorquesFlat[static_cast<size_t>( t ) * N + i] = btq + spec.torqueRegWeight * tauTi;
				gradKp += btq * ( spec.pdTargetAnglesRad[i] - rec.qRel[i] );
				// Exact implicit-damping adjoint: d/dkd [ -kd * (dqRel + dt * ddqRel) ] = -(dqRel + dt * ddqRel).
				const double ddqRel = ( i == 0u ) ? rec.ddtheta[0] : ( rec.ddtheta[i] - rec.ddtheta[i - 1u] );
				gradKd -= btq * ( rec.dqRel[i] + dt * ddqRel );

				const double bq = -spec.kp * btq;
				const double bdq = -spec.kd * btq;
				nextBarTheta[i] += bq;
				nextBarDtheta[i] += bdq;
				if ( i > 0u ) {
					nextBarTheta[i - 1u] -= bq;
					nextBarDtheta[i - 1u] -= bdq;
				}
			}

			barTheta = nextBarTheta;
			barDtheta = nextBarDtheta;
		}

		res.dLoss_dKp = gradKp;
		res.dLoss_dKd = gradKd;
		bool allFinite = std::isfinite( res.loss ) && std::isfinite( res.finalEndEffector.x ) &&
						 std::isfinite( res.finalEndEffector.y ) && std::isfinite( res.dLoss_dKp ) &&
						 std::isfinite( res.dLoss_dKd );
		const size_t totalParams = static_cast<size_t>( spec.steps ) * N;
		for ( size_t k = 0u; allFinite && k < totalParams; ++k ) {
			if ( !std::isfinite( outGradTorquesFlat[k] ) ) {
				allFinite = false;
			}
		}
		res.valid = allFinite;
		return res;
	}

	// ========================================================================
	// Domain 4: 3D Mass-Spring / Cloth Silhouette Rollout (Forward + VJP)
	// ========================================================================
	[[nodiscard]] DiffClothAdjointResult forwardAndBackwardCloth( const DiffClothScene& scene,
																  const DiffClothParams& params ) noexcept {
		DiffClothAdjointResult res{};
		const uint32_t nNodes = static_cast<uint32_t>( scene.initPos.size() );
		const uint32_t nSprings = static_cast<uint32_t>( scene.springs.size() );
		if ( !isEnabled() || nNodes == 0u || nNodes > cfg_.maxClothNodes || nSprings > cfg_.maxClothSprings ||
			 params.steps == 0u || params.steps > cfg_.maxTapeSteps ) {
			return res;
		}

		const double dt = params.dtS;
		const double epsSq = cfg_.smoothNormEpsilon * cfg_.smoothNormEpsilon;

		for ( uint32_t i = 0u; i < nNodes; ++i ) {
			clothFinalX_[i] = scene.initPos[i];
			clothFinalV_[i] = scene.initVel[i];
		}

		// Forward rollout storing snapshots into pre-allocated flat clothTapeX_/V_ (0 heap allocs).
		for ( uint32_t t = 0u; t < params.steps; ++t ) {
			const size_t base = static_cast<size_t>( t ) * nNodes;
			for ( uint32_t i = 0u; i < nNodes; ++i ) {
				clothTapeX_[base + i] = clothFinalX_[i];
				clothTapeV_[base + i] = clothFinalV_[i];
				if ( scene.invMass[i] > 0.0 ) {
					const double mass = 1.0 / scene.invMass[i];
					clothForce_[i] = mass * params.gravity + scene.windArea[i] * params.windForce;
				} else {
					clothForce_[i] = DiffVec3{};
				}
			}

			for ( uint32_t s = 0u; s < nSprings; ++s ) {
				const DiffClothSpring& sp = scene.springs[s];
				const DiffVec3 d = clothFinalX_[sp.b] - clothFinalX_[sp.a];
				const DiffVec3 vRel = clothFinalV_[sp.b] - clothFinalV_[sp.a];
				const double s2 = diffDot( d, d ) + epsSq;
				const double r = std::sqrt( s2 );
				const double stretchCoeff = sp.stiffnessWeight * params.kStretch * ( 1.0 - sp.restLengthM / r );
				const double dampCoeff = sp.stiffnessWeight * params.cDamp * ( diffDot( d, vRel ) / s2 );
				const DiffVec3 fSpring = ( stretchCoeff + dampCoeff ) * d;
				clothForce_[sp.a] += fSpring;
				clothForce_[sp.b] -= fSpring;
			}

			for ( uint32_t i = 0u; i < nNodes; ++i ) {
				const double im = scene.invMass[i];
				if ( im > 0.0 ) {
					clothFinalV_[i] += ( dt * im ) * clothForce_[i];
					clothFinalX_[i] += dt * clothFinalV_[i];
				}
			}
		}

		// Silhouette MSE loss.
		double loss = 0.0;
		for ( uint32_t i = 0u; i < nNodes; ++i ) {
			const DiffVec3 err = clothFinalX_[i] - scene.targetPos[i];
			const double w = scene.targetWeight[i];
			loss += 0.5 * w * diffDot( err, err );
			clothAdjX_[i] = w * err;
			clothAdjV_[i] = DiffVec3{};
		}
		res.loss = loss;

		// Reverse-mode analytical VJP sweep.
		double barKStretch = 0.0;
		double barCDamp = 0.0;
		DiffVec3 barWind{};

		for ( uint32_t rev = params.steps; rev > 0u; --rev ) {
			const uint32_t t = rev - 1u;
			const size_t base = static_cast<size_t>( t ) * nNodes;

			for ( uint32_t i = 0u; i < nNodes; ++i ) {
				const double im = scene.invMass[i];
				if ( im > 0.0 ) {
					const DiffVec3 barVTot = clothAdjV_[i] + dt * clothAdjX_[i];
					const DiffVec3 barFi = ( dt * im ) * barVTot;
					clothAdjF_[i] = barFi;
					clothAdjV_[i] = barVTot;
					barWind += scene.windArea[i] * barFi;
				} else {
					clothAdjF_[i] = DiffVec3{};
					clothAdjV_[i] = DiffVec3{};
				}
			}

			for ( uint32_t s = 0u; s < nSprings; ++s ) {
				const DiffClothSpring& sp = scene.springs[s];
				const DiffVec3 d = clothTapeX_[base + sp.b] - clothTapeX_[base + sp.a];
				const DiffVec3 vRel = clothTapeV_[base + sp.b] - clothTapeV_[base + sp.a];
				const double s2 = diffDot( d, d ) + epsSq;
				const double r = std::sqrt( s2 );
				const double invR = 1.0 / r;
				const double invR3 = invR / s2;

				const DiffVec3 barFe = clothAdjF_[sp.a] - clothAdjF_[sp.b];
				const double beta = diffDot( barFe, d );
				const double alpha = diffDot( d, vRel );

				// Stretch VJP
				const double oneMinusLOverR = 1.0 - sp.restLengthM * invR;
				barKStretch += sp.stiffnessWeight * oneMinusLOverR * beta;
				DiffVec3 barD = ( sp.stiffnessWeight * params.kStretch ) *
								( oneMinusLOverR * barFe + ( sp.restLengthM * beta * invR3 ) * d );

				// Axial Kelvin-Voigt damping VJP
				const double invS2 = 1.0 / s2;
				barCDamp += sp.stiffnessWeight * ( alpha * beta ) * invS2;
				const double wc = sp.stiffnessWeight * params.cDamp;
				const DiffVec3 barVRel = ( wc * beta * invS2 ) * d;
				barD += wc * ( ( alpha * invS2 ) * barFe + ( beta * invS2 ) * vRel -
							   ( 2.0 * alpha * beta * invS2 * invS2 ) * d );

				clothAdjX_[sp.b] += barD;
				clothAdjX_[sp.a] -= barD;
				clothAdjV_[sp.b] += barVRel;
				clothAdjV_[sp.a] -= barVRel;
			}
		}

		res.dLoss_dKStretch = barKStretch;
		res.dLoss_dCDamp = barCDamp;
		res.dLoss_dWindForce = barWind;
		res.valid = true;
		return res;
	}

	// ========================================================================
	// Built-In Inverse-Design Solvers (Adam & L-BFGS)
	// ========================================================================
	[[nodiscard]] DiffOptSummary solveBallisticInterceptAdam( BallisticParams& params, uint32_t maxIters = 250u,
															  double learningRate = 0.08,
															  double posTolM = 0.005 ) noexcept {
		DiffOptSummary sum{};
		adam_.reset();
		// Optimize normalized (launchSpeed / 20.0, launchAngleRad, launchAzimuthRad) for uniform conditioning.
		constexpr double kSpeedScale = 20.0;
		std::array<double, 3> x = { params.launchSpeed / kSpeedScale, params.launchAngleRad,
									params.launchAzimuthRad };
		std::array<double, 3> g{};
		const std::array<double, 3> lo = { 0.05, -1.45, -3.14159265 };
		const std::array<double, 3> hi = { 8.0, 1.45, 3.14159265 };

		const double lossTol = 0.5 * posTolM * posTolM;
		for ( uint32_t it = 0u; it < maxIters; ++it ) {
			params.launchSpeed = x[0] * kSpeedScale;
			params.launchAngleRad = x[1];
			params.launchAzimuthRad = x[2];
			const BallisticAdjointResult r = forwardAndBackwardBallistic( params );
			if ( it == 0u ) {
				sum.initialLoss = r.loss;
			}
			sum.finalLoss = r.loss;
			sum.iterationsRun = it + 1u;
			if ( r.loss <= lossTol ) {
				sum.converged = true;
				break;
			}
			g[0] = r.dLoss_dLaunchSpeed * kSpeedScale;
			g[1] = r.dLoss_dLaunchAngle;
			g[2] = r.dLoss_dLaunchAzimuth;
			adam_.step( x, g, learningRate, lo, hi );
		}
		params.launchSpeed = x[0] * kSpeedScale;
		params.launchAngleRad = x[1];
		params.launchAzimuthRad = x[2];
		return sum;
	}

	[[nodiscard]] DiffOptSummary solveArticulatedReachLbfgs( const ArticulatedLimbSpec& spec,
															 std::span<double> torquesFlat,
															 uint32_t maxIters = 80u,
															 double posTolM = 0.005 ) noexcept {
		const size_t nParams = static_cast<size_t>( spec.steps ) * spec.linkCount;
		if ( nParams == 0u || nParams > kDiffMaxOptimizerParams || torquesFlat.size() < nParams ) {
			return DiffOptSummary{};
		}
		const double lossTol = 0.5 * posTolM * posTolM;
		return lbfgs_.minimize(
			torquesFlat.subspan( 0u, nParams ),
			[&]( std::span<const double> x, std::span<double> gradOut ) -> double {
				const ArticulatedAdjointResult r = forwardAndBackwardArticulated( spec, x, gradOut );
				return r.loss;
			},
			maxIters, lossTol );
	}

	[[nodiscard]] DiffOptSummary solveClothTargetPoseAdam( const DiffClothScene& scene, DiffClothParams& params,
														   uint32_t maxIters = 200u,
														   double learningRate = 0.08,
														   double lossTol = 1.0e-5 ) noexcept {
		DiffOptSummary sum{};
		adam_.reset();
		constexpr double kStretchScale = 100.0;
		constexpr double kDampScale = 2.0;
		constexpr double kWindScale = 2.0;

		std::array<double, 5> x = { params.kStretch / kStretchScale, params.cDamp / kDampScale,
									params.windForce.x / kWindScale, params.windForce.y / kWindScale,
									params.windForce.z / kWindScale };
		std::array<double, 5> g{};
		const std::array<double, 5> lo = { 0.05, 0.02, -25.0, -25.0, -25.0 };
		const std::array<double, 5> hi = { 20.0, 20.0, 25.0, 25.0, 25.0 };

		for ( uint32_t it = 0u; it < maxIters; ++it ) {
			params.kStretch = x[0] * kStretchScale;
			params.cDamp = x[1] * kDampScale;
			params.windForce = DiffVec3{ x[2] * kWindScale, x[3] * kWindScale, x[4] * kWindScale };
			const DiffClothAdjointResult r = forwardAndBackwardCloth( scene, params );
			if ( it == 0u ) {
				sum.initialLoss = r.loss;
			}
			sum.finalLoss = r.loss;
			sum.iterationsRun = it + 1u;
			if ( r.loss <= lossTol ) {
				sum.converged = true;
				break;
			}
			g[0] = r.dLoss_dKStretch * kStretchScale;
			g[1] = r.dLoss_dCDamp * kDampScale;
			g[2] = r.dLoss_dWindForce.x * kWindScale;
			g[3] = r.dLoss_dWindForce.y * kWindScale;
			g[4] = r.dLoss_dWindForce.z * kWindScale;
			adam_.step( x, g, learningRate, lo, hi );
		}
		params.kStretch = x[0] * kStretchScale;
		params.cDamp = x[1] * kDampScale;
		params.windForce = DiffVec3{ x[2] * kWindScale, x[3] * kWindScale, x[4] * kWindScale };
		return sum;
	}
};

} // namespace engine::physics::frontier
