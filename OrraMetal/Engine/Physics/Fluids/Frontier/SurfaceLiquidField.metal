#include <metal_stdlib>
#ifndef ORRA_ENGINE_COLOR_SPECTRAL_OPTICS_H
#include "Engine/Color/SpectralOptics.h"
#endif
#ifndef ORRA_ENGINE_PHYSICS_THERMO_LIQUID_SPECIES_H
#include "Engine/Physics/Thermo/LiquidSpecies.h"
#endif
#ifndef ORRA_ENGINE_PHYSICS_FLUIDS_FRONTIER_SURFACE_LIQUID_FIELD_H
#include "Engine/Physics/Fluids/Frontier/SurfaceLiquidField.h"
#endif

using namespace metal;
using namespace engine::physics::thermo;
using namespace engine::physics::fluids::frontier;

inline uint slfCellIdx( uint x, uint y, constant SurfaceLiquidSimParams& p ) {
	return y * p.dimX + x;
}

inline LiquidSpeciesGpu slfFetchSpecies( device const LiquidSpeciesGpu* species, uint speciesCount,
										 uint speciesId ) {
	if ( speciesCount == 0u || speciesId >= speciesCount || speciesId == kSurfaceLiquidSpeciesNone ) {
		return makeBuiltinLiquidSpecies( kLiquidSpeciesFreshWater );
	}
	return species[speciesId];
}

inline PorousSubstrateDesc slfFetchSubstrate( device const PorousSubstrateDesc* substrates, uint substrateCount,
											  uint substrateId ) {
	if ( substrateCount == 0u || substrateId >= substrateCount ) {
		return makeBuiltinPorousSubstrate( kSubstrateImpermeableGlass );
	}
	return substrates[substrateId];
}

inline float slfDryNeighborFrac( uint x, uint y, device const SurfaceLiquidCell* cells,
								 constant SurfaceLiquidSimParams& p ) {
	uint dryCount = 0u;
	if ( x > 0u && cells[slfCellIdx( x - 1u, y, p )].hFilmM <= kSlfMinActiveDepthM ) {
		++dryCount;
	}
	if ( x + 1u < p.dimX && cells[slfCellIdx( x + 1u, y, p )].hFilmM <= kSlfMinActiveDepthM ) {
		++dryCount;
	}
	if ( y > 0u && cells[slfCellIdx( x, y - 1u, p )].hFilmM <= kSlfMinActiveDepthM ) {
		++dryCount;
	}
	if ( y + 1u < p.dimY && cells[slfCellIdx( x, y + 1u, p )].hFilmM <= kSlfMinActiveDepthM ) {
		++dryCount;
	}
	return static_cast<float>( dryCount ) * 0.25f;
}

// ----------------------------------------------------------------------------
// Kernel 1: Thin-Film & Rivulet Transport (Gravity, Pinning, Rheology, Wind)
// ----------------------------------------------------------------------------
kernel void surfaceLiquidTransportKernel( device const SurfaceLiquidCell* cellsIn [[buffer( 0 )]],
										  device SurfaceLiquidCell* cellsOut [[buffer( 1 )]],
										  device const SurfaceCellGeometry* geom [[buffer( 2 )]],
										  device const SurfaceCellForcing* forcing [[buffer( 3 )]],
										  device const LiquidSpeciesGpu* species [[buffer( 4 )]],
										  device const PorousSubstrateDesc* substrates [[buffer( 5 )]],
										  constant SurfaceLiquidSimParams& p [[buffer( 6 )]],
										  uint2 tid [[thread_position_in_grid]] ) {
	if ( tid.x >= p.dimX || tid.y >= p.dimY ) {
		return;
	}
	const uint idx = slfCellIdx( tid.x, tid.y, p );
	const SurfaceLiquidCell cC = cellsIn[idx];
	if ( ( p.featureFlags & kSlfFeatureRivuletTransport ) == 0u ) {
		cellsOut[idx] = cC;
		return;
	}

	const SurfaceLiquidSimParams lp = p;
	const SurfaceCellGeometry gC = geom[idx];
	const SurfaceCellForcing fC = forcing[idx];
	const LiquidSpeciesGpu spC = slfFetchSpecies( species, lp.speciesCount, cellPrimarySpecies( cC ) );
	const PorousSubstrateDesc subC = slfFetchSubstrate( substrates, lp.substrateCount, geomSubstrateId( gC ) );

	ThinFilmFaceFlux fW{ 0.0f, 0.0f, 0.0f };
	ThinFilmFaceFlux fE{ 0.0f, 0.0f, 0.0f };
	ThinFilmFaceFlux fS{ 0.0f, 0.0f, 0.0f };
	ThinFilmFaceFlux fN{ 0.0f, 0.0f, 0.0f };

	SurfaceLiquidCell cW = cC;
	SurfaceLiquidCell cE = cC;
	SurfaceLiquidCell cS = cC;
	SurfaceLiquidCell cN = cC;

	if ( tid.x > 0u ) {
		const uint iW = slfCellIdx( tid.x - 1u, tid.y, p );
		cW = cellsIn[iW];
		const SurfaceCellGeometry gW = geom[iW];
		fW = computeThinFilmFaceFlux(
			cW, cC, gW, gC, forcing[iW], fC,
			slfFetchSpecies( species, lp.speciesCount, cellPrimarySpecies( cW ) ), spC,
			slfFetchSubstrate( substrates, lp.substrateCount, geomSubstrateId( gW ) ), subC, 0u, lp );
	}
	if ( tid.x + 1u < lp.dimX ) {
		const uint iE = slfCellIdx( tid.x + 1u, tid.y, p );
		cE = cellsIn[iE];
		const SurfaceCellGeometry gE = geom[iE];
		fE = computeThinFilmFaceFlux(
			cC, cE, gC, gE, fC, forcing[iE], spC,
			slfFetchSpecies( species, lp.speciesCount, cellPrimarySpecies( cE ) ), subC,
			slfFetchSubstrate( substrates, lp.substrateCount, geomSubstrateId( gE ) ), 0u, lp );
	}
	if ( tid.y > 0u ) {
		const uint iS = slfCellIdx( tid.x, tid.y - 1u, p );
		cS = cellsIn[iS];
		const SurfaceCellGeometry gS = geom[iS];
		fS = computeThinFilmFaceFlux(
			cS, cC, gS, gC, forcing[iS], fC,
			slfFetchSpecies( species, lp.speciesCount, cellPrimarySpecies( cS ) ), spC,
			slfFetchSubstrate( substrates, lp.substrateCount, geomSubstrateId( gS ) ), subC, 1u, lp );
	}
	if ( tid.y + 1u < lp.dimY ) {
		const uint iN = slfCellIdx( tid.x, tid.y + 1u, p );
		cN = cellsIn[iN];
		const SurfaceCellGeometry gN = geom[iN];
		fN = computeThinFilmFaceFlux(
			cC, cN, gC, gN, fC, forcing[iN], spC,
			slfFetchSpecies( species, lp.speciesCount, cellPrimarySpecies( cN ) ), subC,
			slfFetchSubstrate( substrates, lp.substrateCount, geomSubstrateId( gN ) ), 1u, lp );
	}

	const float netVol = ( fW.volM - fE.volM ) + ( fS.volM - fN.volM );
	const float netSol = ( fW.soluteM - fE.soluteM ) + ( fS.soluteM - fN.soluteM );

	const float inW = max( fW.volM, 0.0f );
	const float outW = max( -fW.volM, 0.0f );
	const float inE = max( -fE.volM, 0.0f );
	const float outE = max( fE.volM, 0.0f );
	const float inS = max( fS.volM, 0.0f );
	const float outS = max( -fS.volM, 0.0f );
	const float inN = max( -fN.volM, 0.0f );
	const float outN = max( fN.volM, 0.0f );

	const float volIn = inW + inE + inS + inN;
	const float volOut = outW + outE + outS + outN;
	const float remainMass = max( 0.0f, ( cC.hFilmM - volOut ) + cC.hSubM );
	const float hFilmNew = max( 0.0f, cC.hFilmM + netVol );
	const float solNew = max( 0.0f, cC.soluteMassM + netSol );
	const float totalNew = hFilmNew + cC.hSubM;

	const float ageMomIn = inW * cW.ageSec + inE * cE.ageSec + inS * cS.ageSec + inN * cN.ageSec;
	float ageNew = cC.ageSec;
	if ( totalNew > 1.0e-10f ) {
		ageNew = ( cC.ageSec * remainMass + ageMomIn ) / max( remainMass + volIn, 1.0e-10f );
	}

	uint32_t spPack = cC.speciesPack;
	float massAcc = remainMass;
	if ( inW > 1.0e-12f ) {
		spPack = mergeSpeciesPack( spPack, massAcc, cW.speciesPack, inW );
		massAcc += inW;
	}
	if ( inE > 1.0e-12f ) {
		spPack = mergeSpeciesPack( spPack, massAcc, cE.speciesPack, inE );
		massAcc += inE;
	}
	if ( inS > 1.0e-12f ) {
		spPack = mergeSpeciesPack( spPack, massAcc, cS.speciesPack, inS );
		massAcc += inS;
	}
	if ( inN > 1.0e-12f ) {
		spPack = mergeSpeciesPack( spPack, massAcc, cN.speciesPack, inN );
	}

	float vxAcc = 0.0f;
	float vxW = 0.0f;
	if ( fabs( fW.velMps ) > 0.0f ) {
		vxAcc += fW.velMps;
		vxW += 1.0f;
	}
	if ( fabs( fE.velMps ) > 0.0f ) {
		vxAcc += fE.velMps;
		vxW += 1.0f;
	}
	float vyAcc = 0.0f;
	float vyW = 0.0f;
	if ( fabs( fS.velMps ) > 0.0f ) {
		vyAcc += fS.velMps;
		vyW += 1.0f;
	}
	if ( fabs( fN.velMps ) > 0.0f ) {
		vyAcc += fN.velMps;
		vyW += 1.0f;
	}
	const float newVx = ( hFilmNew > kSlfMinActiveDepthM && vxW > 0.0f ) ? ( vxAcc / vxW ) : 0.0f;
	const float newVy = ( hFilmNew > kSlfMinActiveDepthM && vyW > 0.0f ) ? ( vyAcc / vyW ) : 0.0f;

	SurfaceLiquidCell out = cC;
	out.hFilmM = hFilmNew;
	out.ageSec = ageNew;
	out.soluteMassM = solNew;
	out.speciesPack = spPack;
	out.velPack = packCellVelocity( newVx, newVy );
	cellsOut[idx] = out;
}

// ----------------------------------------------------------------------------
// Kernel 2: Porous Seepage, Anisotropic Wicking & Chromatographic Retardation
// ----------------------------------------------------------------------------
kernel void surfaceLiquidSeepageKernel( device const SurfaceLiquidCell* cellsIn [[buffer( 0 )]],
										device SurfaceLiquidCell* cellsOut [[buffer( 1 )]],
										device const SurfaceCellGeometry* geom [[buffer( 2 )]],
										device const SurfaceCellForcing* forcing [[buffer( 3 )]],
										device const LiquidSpeciesGpu* species [[buffer( 4 )]],
										device const PorousSubstrateDesc* substrates [[buffer( 5 )]],
										constant SurfaceLiquidSimParams& p [[buffer( 6 )]],
										uint2 tid [[thread_position_in_grid]] ) {
	if ( tid.x >= p.dimX || tid.y >= p.dimY ) {
		return;
	}
	const uint idx = slfCellIdx( tid.x, tid.y, p );
	const SurfaceLiquidCell cC = cellsIn[idx];
	if ( ( p.featureFlags & kSlfFeaturePorousSeepage ) == 0u ) {
		cellsOut[idx] = cC;
		return;
	}

	const SurfaceLiquidSimParams lp = p;
	const SurfaceCellGeometry gC = geom[idx];
	const SurfaceCellForcing fC = forcing[idx];
	const LiquidSpeciesGpu spC = slfFetchSpecies( species, lp.speciesCount, cellPrimarySpecies( cC ) );
	const PorousSubstrateDesc subC = slfFetchSubstrate( substrates, lp.substrateCount, geomSubstrateId( gC ) );

	const float dhImb = computeVerticalImbibitionM( cC, gC, fC, spC, subC, lp );

	PorousWickFaceFlux fW{ 0.0f, 0.0f };
	PorousWickFaceFlux fE{ 0.0f, 0.0f };
	PorousWickFaceFlux fS{ 0.0f, 0.0f };
	PorousWickFaceFlux fN{ 0.0f, 0.0f };

	SurfaceLiquidCell cW = cC;
	SurfaceLiquidCell cE = cC;
	SurfaceLiquidCell cS = cC;
	SurfaceLiquidCell cN = cC;

	if ( tid.x > 0u ) {
		const uint iW = slfCellIdx( tid.x - 1u, tid.y, p );
		cW = cellsIn[iW];
		const SurfaceCellGeometry gW = geom[iW];
		fW = computePorousWickFaceFlux(
			cW, cC, gW, gC, forcing[iW], fC,
			slfFetchSpecies( species, lp.speciesCount, cellPrimarySpecies( cW ) ), spC,
			slfFetchSubstrate( substrates, lp.substrateCount, geomSubstrateId( gW ) ), subC, 0u, lp );
	}
	if ( tid.x + 1u < lp.dimX ) {
		const uint iE = slfCellIdx( tid.x + 1u, tid.y, p );
		cE = cellsIn[iE];
		const SurfaceCellGeometry gE = geom[iE];
		fE = computePorousWickFaceFlux(
			cC, cE, gC, gE, fC, forcing[iE], spC,
			slfFetchSpecies( species, lp.speciesCount, cellPrimarySpecies( cE ) ), subC,
			slfFetchSubstrate( substrates, lp.substrateCount, geomSubstrateId( gE ) ), 0u, lp );
	}
	if ( tid.y > 0u ) {
		const uint iS = slfCellIdx( tid.x, tid.y - 1u, p );
		cS = cellsIn[iS];
		const SurfaceCellGeometry gS = geom[iS];
		fS = computePorousWickFaceFlux(
			cS, cC, gS, gC, forcing[iS], fC,
			slfFetchSpecies( species, lp.speciesCount, cellPrimarySpecies( cS ) ), spC,
			slfFetchSubstrate( substrates, lp.substrateCount, geomSubstrateId( gS ) ), subC, 1u, lp );
	}
	if ( tid.y + 1u < lp.dimY ) {
		const uint iN = slfCellIdx( tid.x, tid.y + 1u, p );
		cN = cellsIn[iN];
		const SurfaceCellGeometry gN = geom[iN];
		fN = computePorousWickFaceFlux(
			cC, cN, gC, gN, fC, forcing[iN], spC,
			slfFetchSpecies( species, lp.speciesCount, cellPrimarySpecies( cN ) ), subC,
			slfFetchSubstrate( substrates, lp.substrateCount, geomSubstrateId( gN ) ), 1u, lp );
	}

	const float netSub = ( fW.volM - fE.volM ) + ( fS.volM - fN.volM );
	const float netSol = ( fW.soluteM - fE.soluteM ) + ( fS.soluteM - fN.soluteM );

	const float inW = max( fW.volM, 0.0f );
	const float outW = max( -fW.volM, 0.0f );
	const float inE = max( -fE.volM, 0.0f );
	const float outE = max( fE.volM, 0.0f );
	const float inS = max( fS.volM, 0.0f );
	const float outS = max( -fS.volM, 0.0f );
	const float inN = max( -fN.volM, 0.0f );
	const float outN = max( fN.volM, 0.0f );

	const float volIn = inW + inE + inS + inN;
	const float volOut = outW + outE + outS + outN;
	const float hFilmNew = max( 0.0f, cC.hFilmM - dhImb );
	const float hSubNew = max( 0.0f, cC.hSubM + dhImb + netSub );
	const float solNew = max( 0.0f, cC.soluteMassM + netSol );

	const float remainMass = max( 0.0f, cC.hFilmM + ( cC.hSubM - volOut ) );
	const float totalNew = hFilmNew + hSubNew;
	const float ageMomIn = inW * cW.ageSec + inE * cE.ageSec + inS * cS.ageSec + inN * cN.ageSec;
	float ageNew = cC.ageSec;
	if ( totalNew > 1.0e-10f ) {
		ageNew = ( cC.ageSec * remainMass + ageMomIn ) / max( remainMass + volIn, 1.0e-10f );
	}

	uint32_t spPack = cC.speciesPack;
	float massAcc = remainMass;
	if ( inW > 1.0e-12f ) {
		spPack = mergeSpeciesPack( spPack, massAcc, cW.speciesPack, inW );
		massAcc += inW;
	}
	if ( inE > 1.0e-12f ) {
		spPack = mergeSpeciesPack( spPack, massAcc, cE.speciesPack, inE );
		massAcc += inE;
	}
	if ( inS > 1.0e-12f ) {
		spPack = mergeSpeciesPack( spPack, massAcc, cS.speciesPack, inS );
		massAcc += inS;
	}
	if ( inN > 1.0e-12f ) {
		spPack = mergeSpeciesPack( spPack, massAcc, cN.speciesPack, inN );
	}

	SurfaceLiquidCell out = cC;
	out.hFilmM = hFilmNew;
	out.hSubM = hSubNew;
	out.ageSec = ageNew;
	out.soluteMassM = solNew;
	out.speciesPack = spPack;
	cellsOut[idx] = out;
}

// ----------------------------------------------------------------------------
// Kernel 3: Evaporation, Deegan Coffee-Ring Outflow, Aging, Crust & Acid Etch
// ----------------------------------------------------------------------------
kernel void surfaceLiquidDryAgeKernel( device const SurfaceLiquidCell* cellsIn [[buffer( 0 )]],
									   device SurfaceLiquidCell* cellsOut [[buffer( 1 )]],
									   device const SurfaceCellGeometry* geom [[buffer( 2 )]],
									   device const SurfaceCellForcing* forcing [[buffer( 3 )]],
									   device const LiquidSpeciesGpu* species [[buffer( 4 )]],
									   device const PorousSubstrateDesc* substrates [[buffer( 5 )]],
									   constant SurfaceLiquidSimParams& p [[buffer( 6 )]],
									   uint2 tid [[thread_position_in_grid]] ) {
	if ( tid.x >= p.dimX || tid.y >= p.dimY ) {
		return;
	}
	const uint idx = slfCellIdx( tid.x, tid.y, p );
	const SurfaceLiquidCell cC = cellsIn[idx];
	const SurfaceLiquidSimParams lp = p;
	const SurfaceCellGeometry gC = geom[idx];
	const SurfaceCellForcing fC = forcing[idx];
	const uint32_t primId = cellPrimarySpecies( cC );
	const bool hasPrimary = ( primId != kSurfaceLiquidSpeciesNone && primId < lp.speciesCount );
	const LiquidSpeciesGpu spC = slfFetchSpecies( species, lp.speciesCount, primId );
	const PorousSubstrateDesc subC = slfFetchSubstrate( substrates, lp.substrateCount, geomSubstrateId( gC ) );

	const float dryC = slfDryNeighborFrac( tid.x, tid.y, cellsIn, p );
	const float windC = sqrt( fC.windTanUMps * fC.windTanUMps + fC.windTanVMps * fC.windTanVMps );
	const float evapC = ( ( lp.featureFlags & kSlfFeatureEvapAndAging ) != 0u && hasPrimary )
							? evalSpeciesEvapRateMps( spC, fC.tempC, fC.relativeHumidity01, windC, lp )
							: 0.0f;

	CoffeeRingFaceFlux crW{ 0.0f, 0.0f };
	CoffeeRingFaceFlux crE{ 0.0f, 0.0f };
	CoffeeRingFaceFlux crS{ 0.0f, 0.0f };
	CoffeeRingFaceFlux crN{ 0.0f, 0.0f };

	SurfaceLiquidCell cW = cC;
	SurfaceLiquidCell cE = cC;
	SurfaceLiquidCell cS = cC;
	SurfaceLiquidCell cN = cC;

	if ( ( lp.featureFlags & kSlfFeatureCoffeeRing ) != 0u &&
		 ( lp.featureFlags & kSlfFeatureEvapAndAging ) != 0u ) {
		if ( tid.x > 0u ) {
			const uint iW = slfCellIdx( tid.x - 1u, tid.y, p );
			cW = cellsIn[iW];
			const SurfaceCellForcing forW = forcing[iW];
			const uint32_t idW = cellPrimarySpecies( cW );
			const LiquidSpeciesGpu spW = slfFetchSpecies( species, lp.speciesCount, idW );
			const float wW = sqrt( forW.windTanUMps * forW.windTanUMps + forW.windTanVMps * forW.windTanVMps );
			const float eW = ( idW != kSurfaceLiquidSpeciesNone && idW < lp.speciesCount )
								 ? evalSpeciesEvapRateMps( spW, forW.tempC, forW.relativeHumidity01, wW, lp )
								 : 0.0f;
			crW = computeCoffeeRingFaceFlux( cW, cC, slfDryNeighborFrac( tid.x - 1u, tid.y, cellsIn, p ), dryC,
											 eW, evapC, spW, spC, lp );
		}
		if ( tid.x + 1u < lp.dimX ) {
			const uint iE = slfCellIdx( tid.x + 1u, tid.y, p );
			cE = cellsIn[iE];
			const SurfaceCellForcing forE = forcing[iE];
			const uint32_t idE = cellPrimarySpecies( cE );
			const LiquidSpeciesGpu spE = slfFetchSpecies( species, lp.speciesCount, idE );
			const float wE = sqrt( forE.windTanUMps * forE.windTanUMps + forE.windTanVMps * forE.windTanVMps );
			const float eE = ( idE != kSurfaceLiquidSpeciesNone && idE < lp.speciesCount )
								 ? evalSpeciesEvapRateMps( spE, forE.tempC, forE.relativeHumidity01, wE, lp )
								 : 0.0f;
			crE = computeCoffeeRingFaceFlux( cC, cE, dryC, slfDryNeighborFrac( tid.x + 1u, tid.y, cellsIn, p ),
											 evapC, eE, spC, spE, lp );
		}
		if ( tid.y > 0u ) {
			const uint iS = slfCellIdx( tid.x, tid.y - 1u, p );
			cS = cellsIn[iS];
			const SurfaceCellForcing forS = forcing[iS];
			const uint32_t idS = cellPrimarySpecies( cS );
			const LiquidSpeciesGpu spS = slfFetchSpecies( species, lp.speciesCount, idS );
			const float wS = sqrt( forS.windTanUMps * forS.windTanUMps + forS.windTanVMps * forS.windTanVMps );
			const float eS = ( idS != kSurfaceLiquidSpeciesNone && idS < lp.speciesCount )
								 ? evalSpeciesEvapRateMps( spS, forS.tempC, forS.relativeHumidity01, wS, lp )
								 : 0.0f;
			crS = computeCoffeeRingFaceFlux( cS, cC, slfDryNeighborFrac( tid.x, tid.y - 1u, cellsIn, p ), dryC,
											 eS, evapC, spS, spC, lp );
		}
		if ( tid.y + 1u < lp.dimY ) {
			const uint iN = slfCellIdx( tid.x, tid.y + 1u, p );
			cN = cellsIn[iN];
			const SurfaceCellForcing forN = forcing[iN];
			const uint32_t idN = cellPrimarySpecies( cN );
			const LiquidSpeciesGpu spN = slfFetchSpecies( species, lp.speciesCount, idN );
			const float wN = sqrt( forN.windTanUMps * forN.windTanUMps + forN.windTanVMps * forN.windTanVMps );
			const float eN = ( idN != kSurfaceLiquidSpeciesNone && idN < lp.speciesCount )
								 ? evalSpeciesEvapRateMps( spN, forN.tempC, forN.relativeHumidity01, wN, lp )
								 : 0.0f;
			crN = computeCoffeeRingFaceFlux( cC, cN, dryC, slfDryNeighborFrac( tid.x, tid.y + 1u, cellsIn, p ),
											 evapC, eN, spC, spN, lp );
		}
	}

	const float netFilm = ( crW.volM - crE.volM ) + ( crS.volM - crN.volM );
	const float netSol = ( crW.soluteM - crE.soluteM ) + ( crS.soluteM - crN.soluteM );

	const float inW = max( crW.volM, 0.0f );
	const float outW = max( -crW.volM, 0.0f );
	const float inE = max( -crE.volM, 0.0f );
	const float outE = max( crE.volM, 0.0f );
	const float inS = max( crS.volM, 0.0f );
	const float outS = max( -crS.volM, 0.0f );
	const float inN = max( -crN.volM, 0.0f );
	const float outN = max( crN.volM, 0.0f );

	const float volIn = inW + inE + inS + inN;
	const float volOut = outW + outE + outS + outN;
	const float ageMomIn = inW * cW.ageSec + inE * cE.ageSec + inS * cS.ageSec + inN * cN.ageSec;

	uint32_t inSpPack = packCellSpecies( kSurfaceLiquidSpeciesNone, kSurfaceLiquidSpeciesNone, 0.0f );
	float inMassAcc = 0.0f;
	if ( inW > 1.0e-12f ) {
		inSpPack = mergeSpeciesPack( inSpPack, inMassAcc, cW.speciesPack, inW );
		inMassAcc += inW;
	}
	if ( inE > 1.0e-12f ) {
		inSpPack = mergeSpeciesPack( inSpPack, inMassAcc, cE.speciesPack, inE );
		inMassAcc += inE;
	}
	if ( inS > 1.0e-12f ) {
		inSpPack = mergeSpeciesPack( inSpPack, inMassAcc, cS.speciesPack, inS );
		inMassAcc += inS;
	}
	if ( inN > 1.0e-12f ) {
		inSpPack = mergeSpeciesPack( inSpPack, inMassAcc, cN.speciesPack, inN );
	}

	const uint32_t secId = cellSecondarySpecies( cC );
	const bool hasSecondary = ( secId != kSurfaceLiquidSpeciesNone && secId < lp.speciesCount );
	const float stainWashSol =
		hasSecondary ? min( spC.stainSRgbWashout.w,
							slfFetchSpecies( species, lp.speciesCount, secId ).stainSRgbWashout.w )
					 : spC.stainSRgbWashout.w;

	cellsOut[idx] = evalSurfaceLiquidDryAgeCell( cC, gC, fC, spC, hasPrimary, stainWashSol, subC, dryC, netFilm,
												 netSol, ageMomIn, volIn, volOut, inSpPack, lp );
}

// ----------------------------------------------------------------------------
// Kernel 4: Spectral Stain, Wet Darkening, Airy Iridescence & Friction Resolve
// ----------------------------------------------------------------------------
kernel void surfaceLiquidResolveOpticsKernel( device const SurfaceLiquidCell* cellsIn [[buffer( 0 )]],
											  device SurfaceLiquidOpticalState* opticalOut [[buffer( 1 )]],
											  device const SurfaceCellGeometry* geom [[buffer( 2 )]],
											  device const SurfaceCellForcing* forcing [[buffer( 3 )]],
											  device const LiquidSpeciesGpu* species [[buffer( 4 )]],
											  device const PorousSubstrateDesc* substrates [[buffer( 5 )]],
											  constant SurfaceLiquidSimParams& p [[buffer( 6 )]],
											  uint2 tid [[thread_position_in_grid]] ) {
	if ( tid.x >= p.dimX || tid.y >= p.dimY ) {
		return;
	}
	const uint idx = slfCellIdx( tid.x, tid.y, p );
	const SurfaceLiquidCell cC = cellsIn[idx];
	const SurfaceLiquidSimParams lp = p;
	const SurfaceCellGeometry gC = geom[idx];
	const SurfaceCellForcing fC = forcing[idx];

	const uint32_t primId = cellPrimarySpecies( cC );
	const uint32_t secId = cellSecondarySpecies( cC );
	const bool hasPrimary = ( primId != kSurfaceLiquidSpeciesNone && primId < lp.speciesCount );
	const bool hasSecondary = ( secId != kSurfaceLiquidSpeciesNone && secId < lp.speciesCount );
	const LiquidSpeciesGpu sp0 = slfFetchSpecies( species, lp.speciesCount, primId );
	const LiquidSpeciesGpu sp1 = slfFetchSpecies( species, lp.speciesCount, secId );
	const PorousSubstrateDesc subC = slfFetchSubstrate( substrates, lp.substrateCount, geomSubstrateId( gC ) );

	const float hW = ( tid.x > 0u ) ? cellsIn[slfCellIdx( tid.x - 1u, tid.y, p )].hFilmM : cC.hFilmM;
	const float hE = ( tid.x + 1u < lp.dimX ) ? cellsIn[slfCellIdx( tid.x + 1u, tid.y, p )].hFilmM : cC.hFilmM;
	const float hS = ( tid.y > 0u ) ? cellsIn[slfCellIdx( tid.x, tid.y - 1u, p )].hFilmM : cC.hFilmM;
	const float hN = ( tid.y + 1u < lp.dimY ) ? cellsIn[slfCellIdx( tid.x, tid.y + 1u, p )].hFilmM : cC.hFilmM;

	const float spanU = ( tid.x > 0u && tid.x + 1u < lp.dimX ) ? ( 2.0f * lp.cellSizeM ) : lp.cellSizeM;
	const float spanV = ( tid.y > 0u && tid.y + 1u < lp.dimY ) ? ( 2.0f * lp.cellSizeM ) : lp.cellSizeM;
	const float slopeU = ( hE - hW ) / max( spanU, 1.0e-5f );
	const float slopeV = ( hN - hS ) / max( spanV, 1.0e-5f );

	opticalOut[idx] = evalSurfaceLiquidOpticalCell( cC, gC, fC, sp0, sp1, hasPrimary, hasSecondary, subC,
													slopeU, slopeV, lp );
}
