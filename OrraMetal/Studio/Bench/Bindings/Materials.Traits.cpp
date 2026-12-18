// Materials: the stone, brick and iron a street is built of, and what wear and weather make of them.

#include "Studio/Bench/Bind.hpp"
#include "Engine/Materials/MaterialTraits.hpp"

#include <array>

using namespace engine::materials;

namespace {

// A LocalMaterialQuery, by what its parts are. Wet stone on the way to freezing.
struct Place {
	simd_float3 worldPosCm{ 1240.f, -310.f, 4.f };
	float tideCm = -600.f;
	StreetZone zone = ZoneCarriageway;
	uint32_t districtId = 0;
	float shelterExposure01 = 1.f, ageYears = 35.f, wear01 = .4f;
	float wetness01 = .8f, wetDurationSec = 1200.f, surfaceTempK = 272.15f, salinityGkg = 0.f;
	float frostCover01 = 0.f, mudSnowCover01 = 0.f;
	uint32_t variationSeed = 7;
};

// What a LocalMaterialProfile says that somebody walking there would notice.
struct Underfoot {
	StockKind primaryStock{}, depositStock{};
	simd_float3 albedoRgb{};
	float roughness = 0.f, metallic01 = 0.f;
	float effectiveFriction = 0.f, dryFriction = 0.f, wetFriction = 0.f;
	float poreSaturation01 = 0.f, iceFraction01 = 0.f, patina01 = 0.f, biofilmTide01 = 0.f, polish01 = 0.f;
	float washburnDepthMm = 0.f, dustDepthMm = 0.f;
	float densityKgM3 = 0.f, youngsModulusPa = 0.f, fractureToughnessJM2 = 0.f;
	float impedanceRayl = 0.f, ringFrequencyHz = 0.f, dampingRatio = 0.f, iceCrackThresholdPa = 0.f;
};

// One entry of the catalogue, with the traits that it has.
struct Archetype {
	uint32_t id = 0, groupId = 0;
	std::string uuid;
	bool porous = false, textile = false, deposit = false, liquid = false;
	float densityKgM3 = 0.f, soundSpeedMps = 0.f;
	float dryFriction = 0.f, wetFriction = 0.f, restitution = 0.f;
	float connectedPorosity = 0.f, sorptivityKgM2RootS = 0.f, thermalConductivityWmK = 0.f;
	simd_float3 albedoRgb{};
	float roughness = 0.f;
};

// A hash table that fills up: the catalogue's own entries, and as many more again as somebody asks for.
struct Growth {
	uint32_t customMaterials = 0;
};

struct Catalogue {
	size_t count = 0, tableCapacity = 0;
	float loadFactor = 0.f;
	size_t porousTraits = 0, textileTraits = 0, depositTraits = 0;
	std::vector<Archetype> archetypes;
};

const orra::bench::Bound traits{ []( orra::bench::Bindings& bind ) {
	bind.at( "OrraMetal/Engine/Materials/MaterialTraits.hpp", "Street stone friction, wetting and black ice by place" )
		.config<MaterialTraitsConfig>()
		.input<Place>()
		.limit( "districtId", 0, 5 )
		.limit( "surfaceTempK", 250., 320. )
		.limit( "salinityGkg", 0., 42. )
		.limit( "ageYears", 0., 200. )
		.limit( "wetDurationSec", 0., 86400. )
		.make( []( const MaterialTraitsConfig& config ) { return MaterialLibrary::buildFromConfig( config ); } )
		.answer( []( const MaterialLibrary& library, const Place& in ) {
			LocalMaterialQuery asked{};
			asked.worldPosCmAndTide = simd_make_float4( in.worldPosCm, in.tideCm );
			asked.districtId = in.districtId;
			asked.zone = in.zone;
			asked.shelterExposure = in.shelterExposure01;
			asked.ageYears = in.ageYears;
			asked.wear01 = in.wear01;
			asked.wetness01 = in.wetness01;
			asked.wetDurationS = in.wetDurationSec;
			asked.surfaceTempK = in.surfaceTempK;
			asked.salinityGkg = in.salinityGkg;
			asked.frostCover01 = in.frostCover01;
			asked.mudSnowCover01 = in.mudSnowCover01;
			asked.variationSeed = in.variationSeed;
			const LocalMaterialProfile told = library.synthesizeLocalMaterial( asked );
			Underfoot out;
			out.primaryStock = StockKind( told.primaryStockId );
			out.depositStock = StockKind( told.depositStockId );
			out.albedoRgb = told.optical.albedoRoughness.xyz;
			out.roughness = told.optical.albedoRoughness.w;
			out.metallic01 = told.optical.metallic;
			out.effectiveFriction = told.depositMetrics.z;
			out.dryFriction = told.mechanical.dryFriction;
			out.wetFriction = told.mechanical.wetFriction;
			out.poreSaturation01 = told.phaseMetrics.x;
			out.iceFraction01 = told.phaseMetrics.y;
			out.patina01 = told.phaseMetrics.z;
			out.biofilmTide01 = told.phaseMetrics.w;
			out.polish01 = told.stateMetrics.z;
			out.washburnDepthMm = told.depositMetrics.y;
			out.dustDepthMm = told.depositMetrics.x;
			out.densityKgM3 = told.bulk.densityKgM3;
			out.youngsModulusPa = told.mechanical.youngsModulusPa;
			out.fractureToughnessJM2 = told.mechanical.fractureToughnessJm2;
			out.impedanceRayl = told.acoustic.impedanceRayl;
			out.ringFrequencyHz = told.acoustic.ringFrequencyHz;
			out.dampingRatio = told.acoustic.dampingRatio;
			out.iceCrackThresholdPa = told.acoustic.iceCrackThresholdPa;
			return out;
		} )
		.sweep( "surfaceTempK", 268.15, 276.15 );

	bind.at( "OrraMetal/Engine/Materials/MaterialTraits.hpp", "Material registry, its traits and hash table growth", "Registry" )
		.config<MaterialTraitsConfig>()
		.input<Growth>()
		.limit( "customMaterials", 0, 2000 )
		.answer( []( const MaterialTraitsConfig& config, const Growth& in ) {
			MaterialLibrary library = MaterialLibrary::buildFromConfig( config );
			Catalogue out;
			for ( const MaterialArchetype& from : library.archetypes() ) {
				Archetype each;
				each.id = from.id;
				each.groupId = from.groupId;
				each.uuid = engine::remote::uuidText( library.uuidOf( from.id ) );
				each.porous = from.traits & TraitPorous;
				each.textile = from.traits & TraitTextile;
				each.deposit = from.traits & TraitDeposit;
				each.liquid = from.traits & TraitLiquid;
				if ( const BulkTrait* bulk = library.bulk( from.id ) ) {
					each.densityKgM3 = bulk->densityKgM3;
					each.soundSpeedMps = bulk->soundSpeedMps;
				}
				if ( const MechanicalTrait* mechanical = library.mechanical( from.id ) ) {
					each.dryFriction = mechanical->dryFriction;
					each.wetFriction = mechanical->wetFriction;
					each.restitution = mechanical->restitution;
				}
				if ( const PorousTrait* porous = library.porous( from.id ) ) {
					each.connectedPorosity = porous->connectedPorosity;
					each.sorptivityKgM2RootS = porous->sorptivityKgM2RootS;
				}
				if ( const ThermalTrait* thermal = library.thermal( from.id ) )
					each.thermalConductivityWmK = thermal->thermalConductivityWmK;
				if ( const OpticalTrait* optical = library.optical( from.id ) ) {
					each.albedoRgb = optical->albedoRoughness.xyz;
					each.roughness = optical->albedoRoughness.w;
				}
				out.archetypes.push_back( each );
			}
			// More of the first one, each under an id of its own.
			for ( uint32_t i = 0; i < in.customMaterials; ++i ) {
				engine::core::Uuid id{};
				std::memcpy( id.bytes.data(), &i, sizeof( i ) );
				id.bytes.back() = 0xC5;
				library.registerCustomMaterial( id, library.bulk( 0 ), library.mechanical( 0 ), library.thermal( 0 ),
												library.optical( 0 ) );
			}
			out.count = library.count();
			out.tableCapacity = library.tableCapacity();
			out.loadFactor = library.loadFactor();
			out.porousTraits = library.porousTable().size();
			out.textileTraits = library.textileTable().size();
			out.depositTraits = library.depositTable().size();
			return out;
		} )
		.sweep( "customMaterials", 0, 1200 );
} };

} // namespace
