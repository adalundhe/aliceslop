#pragma once
#include <set>
namespace orra::construction {
namespace detail {
inline const Object& object( const Value& v ) {
	require( v.isObject(), "non-object document or row" );
	return v.asObject();
}

inline void complete( const Reader& reader ) {
	(void)::engine::core::requireConfigOrThrow( reader.finishStrict() );
}

inline std::optional<std::string> optionalText( Reader& reader, const Object& data,
											  std::string_view field ) {
	if ( data.contains( field ) )
		return reader.requireString( field );
	return {};
}

template <class F>
inline void objects( Reader& reader, std::string_view key, size_t limit, F&& visit ) {
	const auto* array = reader.requireArray( key, 1, limit );
	if ( !array ) {
		complete( reader );
		throw std::invalid_argument( "Expected construction array" );
	}
	for ( size_t i = 0; i < array->size(); ++i ) {
		const auto& row = object( ( *array )[i] );
		const auto path = std::string( reader.prefixPath() ) + "." + std::string( key )
						  + "[" + std::to_string( i ) + "]";
		Reader child( row, reader.filePath(), path );
		visit( child, row, static_cast<uint32_t>( i ) );
		complete( child );
	}
}
// Schedules contain only interchangeable physical stocks for a single cut.
// Make topology independent of option order. Distinct dye, point, exposure or
// seed alone never creates another assembly. The packet stays fully explicit.
inline Digest orderedStock( const Recipe& r ) {
	Hash h;
	for ( const auto& layer : r.layers )
		h.update( layer.uuid.bytes.data(), layer.uuid.bytes.size() );
	return h.finalize();
}

template <class Emit>
void expand( const Recipe& base, const std::vector<std::vector<Layer>>& cuts,
			 size_t remainingRows, size_t remainingLayers, Emit&& emit ) {
	require( token( base.key ) && base.key.size() <= 190, "invalid schedule key" );
	require( base.scope && base.limit, "unspecified construction scope" );
	require( cuts.size() >= 2, "a schedule needs distinct strata" );
	// Fail before allocation even for maliciously large option products.
	const auto bound = std::min( remainingRows, remainingLayers / cuts.size() );
	size_t count = 1;
	for ( const auto& candidates : cuts ) {
		require( !candidates.empty() && count <= bound / candidates.size(), "construction census exceeds OCN1" );
		count *= candidates.size();
	}
	Recipe expanded = base;
	expanded.layers.resize( cuts.size() );
	for ( size_t index = 0; index < count; ++index ) {
		size_t which = index;
		for ( size_t i = 0; i < cuts.size(); ++i ) {
			expanded.layers[i] = cuts[i][which % cuts[i].size()];
			which /= cuts[i].size();
		}
		expanded.key = base.key + "_" + hexDigest( orderedStock( expanded ) );
		emit( expanded );
	}
}
} // namespace detail

inline void Catalogue::append( const stockroom::Book& book, const Plan& plan, std::set<Digest>& expanded ) {
	using namespace detail;
	require( token( plan.name ) && !plan.json.empty(), "unnamed or empty plan" );
	Hash hash;
	hash.update( plan.json.data(), plan.json.size() );
	Source source{ std::string( plan.name ), hash.finalize(), 0 };
	require( hexDigest( source.digest ) == plan.expectedSHA256, "unapproved plan bytes" );
	auto data = ::engine::core::requireConfigOrThrow(
		::engine::core::parseConfigJson( plan.json, plan.name ) );
	Reader root( object( data ), plan.name );
	(void)root.requireSchemaVersion( 1 );
	const bool scheduled = data.asObject().contains( "schedules" );
	objects( root, scheduled ? "schedules" : "recipes", countLimit, [&]( Reader& form, const Object& raw, uint32_t ) {
		require( rows_.size() < countLimit, "too many recipes" );
		Recipe r;
		r.source = static_cast<uint32_t>( sources_.size() );
		r.key = form.requireString( "key" );
		r.role = form.requireString( "role" );
		r.face = form.requireString( "face" );
		r.process = form.requireString( "process" );
		r.evidence = form.requireString( "evidence" );
		r.draft = optionalText( form, raw, "draft" );
		r.finish = optionalText( form, raw, "finish" );
		r.scope = optionalText( form, raw, "scope" );
		r.limit = optionalText( form, raw, "limits" );
		std::vector<std::vector<Layer>> cuts;
		objects( form, "layers", depthLimit, [&]( Reader& item, const Object& row, uint32_t ordinal ) {
			Layer layer;
			layer.ordinal = ordinal;
			layer.role = item.requireString( "role" );
			if ( row.contains( "thickness_m" ) )
				layer.thicknessM = item.requireDouble( "thickness_m", 0., std::numeric_limits<double>::max() );
			if ( !scheduled ) {
				require( layers_ + r.layers.size() < countLimit, "too many layers" );
				layer.uuid = fromUuid( item.requireString( "uuid" ) );
				detail::bind( layer, book );
				r.layers.push_back( std::move( layer ) );
				return;
			}
			auto& options = cuts.emplace_back();
			std::set<std::string> seen;
			for ( const auto& uuid : item.requireStringVector( "options", 1, countLimit ) ) {
				require( seen.insert( uuid ).second, "repeated stock in a cut" );
				layer.uuid = fromUuid( uuid );
				detail::bind( layer, book );
				options.push_back( layer );
			}
		} );
		const auto emit = [&]( Recipe recipe ) {
			if ( scheduled )
				expanded.insert( detail::orderedStock( recipe ) );
			layers_ += static_cast<uint32_t>( recipe.layers.size() );
			rows_.push_back( std::move( recipe ) );
			++source.count;
		};
		if ( scheduled )
			detail::expand( r, cuts, countLimit - rows_.size(), countLimit - layers_, emit );
		else
			emit( std::move( r ) );
	} );
	complete( root );
	sources_.push_back( std::move( source ) );
}

inline Catalogue Catalogue::compile( const stockroom::Book& book, std::span<const Plan> plans ) {
	detail::require( !plans.empty() && plans.size() <= detail::sourceLimit, "missing or excess plans" );
	std::vector<Plan> ordered( plans.begin(), plans.end() );
	std::sort( ordered.begin(), ordered.end(), []( const Plan& a, const Plan& b ) { return a.name < b.name; } );
	Catalogue out;
	std::set<Digest> expanded;
	out.stock_ = detail::stockFingerprint( book );
	for ( const Plan& plan : ordered ) {
		detail::require( out.sources_.empty() || out.sources_.back().name != plan.name,
						 "repeated source" );
		out.append( book, plan, expanded );
	}
	std::sort( out.rows_.begin(), out.rows_.end(),
			   []( const Recipe& a, const Recipe& b ) { return a.key < b.key; } );
	// Original explicit recipes can carry several process/role labels for
	// the same ordered stock. A schedule may never inflate those counts.
	std::set<Digest> occupied;
	for ( const Recipe& r : out.rows_ ) {
		const auto id = detail::orderedStock( r );
		if ( expanded.contains( id ) && !occupied.insert( id ).second )
			throw std::invalid_argument( "schedule overlaps another occupied section: " + r.key );
	}
	out.validate();
	return out;
}
} // namespace orra::construction
