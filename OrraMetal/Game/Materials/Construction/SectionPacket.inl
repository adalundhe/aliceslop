#pragma once
namespace orra::construction {
namespace detail {
// Little-endian, no raw struct copies, no host file paths. The book body is
// authenticated once. The UUID still appears at every separate occurrence.
constexpr uint32_t signature = 0x314e434fu; // OCN1
static_assert( sizeof( double ) == 8 && std::numeric_limits<double>::is_iec559 );

struct Output {
	std::vector<uint8_t> data;
	void bytes( Bytes b ) { data.insert( data.end(), b.begin(), b.end() ); }
	void word( uint32_t x ) {
		for ( unsigned shift = 0; shift < 32; shift += 8 )
			data.push_back( static_cast<uint8_t>( x >> shift ) );
	}
	void text( std::string_view s ) {
		require( s.size() <= textLimit, "overlong text" );
		word( static_cast<uint32_t>( s.size() ) );
		bytes( { reinterpret_cast<const uint8_t*>( s.data() ), s.size() } );
	}
	void paired( const std::optional<std::string>& x, const std::optional<std::string>& y ) {
		word( x ? 1u : 0u );
		if ( x ) {
			text( *x );
			text( y.value() );
		}
	}
	void item( const Layer& layer ) {
		word( layer.ordinal );
		text( layer.role );
		bytes( layer.uuid.bytes );
		word( layer.thicknessM ? 1u : 0u );
		if ( layer.thicknessM ) {
			const auto bits = std::bit_cast<uint64_t>( *layer.thicknessM );
			word( static_cast<uint32_t>( bits ) );
			word( static_cast<uint32_t>( bits >> 32 ) );
		}
	}
};

struct Input {
	Bytes rest;
	Bytes pop( size_t count ) {
		require( count <= rest.size(), "truncated packet" );
		auto a = rest.first( count );
		rest = rest.subspan( count );
		return a;
	}
	template <size_t N> std::array<uint8_t, N> fixed() {
		auto input = pop( N );
		std::array<uint8_t, N> a{};
		std::copy( input.begin(), input.end(), a.begin() );
		return a;
	}
	uint32_t word() {
		const auto b = pop( 4 );
		return uint32_t( b[0] ) | uint32_t( b[1] ) << 8 | uint32_t( b[2] ) << 16 | uint32_t( b[3] ) << 24;
	}
	uint32_t count( uint32_t limit ) {
		const auto n = word();
		require( n > 0 && n <= limit && n <= rest.size(), "invalid count" );
		return n;
	}
	bool present() {
		auto value = word();
		require( value <= 1, "invalid presence bit" );
		return value != 0;
	}
	std::string text() {
		const auto b = pop( count( textLimit ) );
		return { reinterpret_cast<const char*>( b.data() ), b.size() };
	}
	void paired( std::optional<std::string>& x, std::optional<std::string>& y ) {
		if ( present() ) {
			x = text();
			y = text();
		}
	}
	Layer item( const stockroom::Book& book ) {
		Layer result;
		result.ordinal = word();
		result.role = text();
		result.uuid.bytes = fixed<16>();
		if ( present() ) {
			uint64_t bits = word();
			bits |= uint64_t( word() ) << 32;
			result.thicknessM = std::bit_cast<double>( bits );
		}
		detail::bind( result, book );
		return result;
	}
};
} // namespace detail

inline std::vector<uint8_t> Catalogue::encode() const {
	validate();
	detail::Output body;
	for ( const auto& src : sources_ ) {
		body.text( src.name );
		body.bytes( src.digest );
		body.word( src.count );
	}
	for ( const auto& r : rows_ ) {
		body.word( r.source );
		body.text( r.key );
		body.text( r.role );
		body.text( r.face );
		body.text( r.process );
		body.text( r.evidence );
		body.paired( r.draft, r.finish );
		body.paired( r.scope, r.limit );
		body.word( static_cast<uint32_t>( r.layers.size() ) );
		for ( const auto& layer : r.layers )
			body.item( layer );
	}
	detail::require( body.data.size() <= std::numeric_limits<uint32_t>::max(), "oversized packet" );
	detail::Output out;
	out.word( detail::signature );
	out.word( 1 );
	out.word( static_cast<uint32_t>( sources_.size() ) );
	out.word( static_cast<uint32_t>( rows_.size() ) );
	out.word( layers_ );
	out.word( static_cast<uint32_t>( body.data.size() ) );
	out.bytes( stock_ );
	out.bytes( detail::Hash::hash( body.data ) );
	out.bytes( body.data );
	return std::move( out.data );
}

inline Catalogue Catalogue::read( const stockroom::Book& book, Bytes bytes,
								  std::string_view expectedPayloadSHA256 ) {
	using detail::require;
	require( hexDigest( detail::Hash::hash( bytes ) ) == expectedPayloadSHA256, "unapproved packet bytes" );
	detail::Input src{ bytes };
	require( src.word() == detail::signature && src.word() == 1, "wrong section format" );
	const uint32_t sources = src.count( detail::sourceLimit );
	const uint32_t recipes = src.count( detail::countLimit );
	Catalogue out;
	out.layers_ = src.count( detail::countLimit );
	require( sources <= recipes && recipes <= out.layers_, "invalid section counts" );
	const auto length = src.word();
	out.stock_ = src.fixed<32>();
	require( out.stock_ == detail::stockFingerprint( book ), "different installed stock library" );
	const auto expected = src.fixed<32>();
	require( length == src.rest.size() && detail::Hash::hash( src.rest ) == expected,
			 "different section body" );
	// Minimum byte requirements for non-empty strings and one occurrence.
	// Refuse an allocation based solely on a claimed entry count.
	require( size_t( sources ) * 41 + size_t( recipes ) * 41 + size_t( out.layers_ ) * 29 <= length,
			 "unbacked section counts" );
	out.sources_.reserve( sources );
	out.rows_.reserve( recipes );
	for ( uint32_t i = 0; i < sources; ++i ) {
		Source s;
		s.name = src.text();
		s.digest = src.fixed<32>();
		s.count = src.count( recipes );
		out.sources_.push_back( std::move( s ) );
	}
	uint32_t remaining = out.layers_;
	for ( uint32_t i = 0; i < recipes; ++i ) {
		Recipe r;
		r.source = src.word();
		r.key = src.text();
		r.role = src.text();
		r.face = src.text();
		r.process = src.text();
		r.evidence = src.text();
		src.paired( r.draft, r.finish );
		src.paired( r.scope, r.limit );
		const uint32_t n = src.count( std::min( remaining, detail::depthLimit ) );
		require( size_t( n ) * 29 <= src.rest.size(), "truncated layers" );
		r.layers.reserve( n );
		for ( uint32_t j = 0; j < n; ++j )
			r.layers.push_back( src.item( book ) );
		remaining -= n;
		out.rows_.push_back( std::move( r ) );
	}
	require( src.rest.empty() && !remaining, "trailing data or unpaid layer count" );
	out.validate();
	return out;
}
} // namespace orra::construction
