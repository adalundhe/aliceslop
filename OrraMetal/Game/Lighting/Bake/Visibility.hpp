#pragma once
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Game/Lighting/Bake/Geometry.hpp"
#include <array>
#include <bit>
#include <vector>

namespace orra::bake::transfer {
// A relit sky field shares the same descriptors as the gas field.
enum class Coverage { Radiance, All };
// A row directory addresses only occupied interpolation cubes. Each
// payload is either two complete planes, one or two clipped primitives,
// a pair of references to four clipped primitives, or the twelve face
// bits with signed crossing phases. The last form bounds dense corners.
struct Visibility {
	static constexpr unsigned cubes = ( Width - 1 ) * ( Width - 1 ) * ( Height - 1 );
	static constexpr unsigned directory = 1 + 4 * ( Width - 1 ) * ( Height - 1 );
	static constexpr unsigned extraWords = 32768;
	static constexpr unsigned maxBytes = 4 * ( directory + cubes + extraWords );
	static_assert( Width == 64 && maxBytes <= 448 * 1024 );
	const Geometry& source;
	std::vector<uint16_t> ids;
	std::vector<uint32_t> extra;
	explicit Visibility( const Geometry& g ) : source( g ), ids( g.panels.size() ) {}

	static bool same( const Panel& a, const Panel& b ) {
		return a.axis == b.axis && a.d == b.d && a.du == b.du && a.dv == b.dv;
	}
	static bool equal( const Panel& a, const Panel& b ) {
		return same( a, b ) && a.u == b.u && a.U == b.U && a.v == b.v && a.V == b.V;
	}
	uint32_t reference( unsigned id ) {
		if ( ids[id] )
			return ids[id];
		if ( extra.size() + 4 > extraWords )
			return 0;
		const auto& q = source.panels[id];
		const uint16_t first = uint16_t( extra.size() + 1 );
		ids[id] = first;
		// Four 18-bit endpoints and two signed Q12 gradients. The
		// intercept uses a district-local signed fixed point value.
		const unsigned offset = unsigned( int( q.d * precision ) + ( 1 << 21 ) );
		extra.push_back( unsigned( q.u * precision ) | ( unsigned( 4096 + int( q.du * precision ) ) << 18 ) );
		extra.push_back( ( unsigned( q.U * precision ) - 1u ) |
						 ( unsigned( 4096 + int( q.dv * precision ) ) << 18 ) );
		extra.push_back( unsigned( q.v * precision ) | ( q.axis << 18 ) | ( offset << 20 ) );
		extra.push_back( ( unsigned( q.V * precision ) - 1u ) | ( ( offset >> 12 ) << 18 ) );
		return first;
	}
	static unsigned fullPhase( unsigned a, float d ) {
		return ( a << 12 ) | ( std::clamp( unsigned( d * precision ), 1u, 4096u ) - 1u );
	}
	struct Faces {
		unsigned mask[3]{};
		float sum[3]{};
		unsigned used{};
		uint32_t encode() const {
			if ( !used )
				return 0;
			unsigned out = 0xc0000000u | mask[0] | ( mask[1] << 4 ) | ( mask[2] << 8 );
			const unsigned bits = used == 3 ? 6u : 9u;
			unsigned shift = 12;
			for ( int a = 0; a < 3; a++ )
				if ( mask[a] ) {
					float q = sum[a] / float( std::popcount( mask[a] ) );
					unsigned phase = unsigned( std::clamp( q, 0.f, 1.f ) * float( ( 1u << bits ) - 1u ) + .5f );
					out |= phase << shift;
					shift += bits;
				}
			return out;
		}
	};
	// A geometric panel participates in a cube only if its plane
	// separates a donor pair and its tangential footprint touches the
	// union of their unit-square kernels. Emit a panel once per cube.
	// The cap bounds pathological joins deterministically.
	struct Slot {
		uint16_t selected[4]{};
		uint16_t n = 0;
		void add( const std::vector<Panel>& shapes, unsigned id ) {
			if ( n > 4 )
				return;
			const auto& p = shapes[id];
			unsigned here = 0;
			while ( here < n && !equal( p, shapes[selected[here]] ) )
				++here;
			if ( here < n )
				return;
			if ( ++n > 4 )
				return;
			// Coplanar pieces around openings form a single mask.
			while ( here > 0 && !same( p, shapes[selected[here - 1]] ) ) {
				selected[here] = selected[here - 1];
				--here;
			}
			selected[here] = uint16_t( id );
		}
	};
	static_assert( sizeof( Slot ) == 10 );
	void project( Slot* slots, unsigned id ) const {
		const auto& p = source.panels[id];
		const int a = p.axis, b = p.b(), c = p.c();
		const int x0 = std::max( 0, int( p.u ) - 1 ), x1 = std::min( limit[b] - 1, int( std::ceil( p.U ) ) );
		const int y0 = std::max( 0, int( p.v ) - 1 ), y1 = std::min( limit[c] - 1, int( std::ceil( p.V ) ) );
		if ( p.aligned() ) {
			const int k = int( std::ceil( p.d - .5f ) ) - 1;
			if ( k < 0 || k >= limit[a] - 1 )
				return;
			for ( int j = y0; j < y1; ++j ) {
				int out = k * pitch[a] + j * pitch[c] + x0 * pitch[b];
				for ( int i = x0; i < x1; ++i, out += pitch[b] )
					slots[out].add( source.panels, id );
			}
			return;
		}
		const float low = std::min( 0.f, p.du ) + std::min( 0.f, p.dv );
		const float high = std::max( 0.f, p.du ) + std::max( 0.f, p.dv );
		for ( int y = y0; y < y1; y++ )
			for ( int x = x0; x < x1; x++ ) {
				float d = p.at( x + .5f, y + .5f );
				int k0 = std::max( 0, int( std::ceil( d + low - 1.5f ) ) );
				int k1 = std::min( limit[a] - 1, int( std::ceil( d + high - .5f ) ) );
				int out = x * pitch[b] + y * pitch[c] + k0 * pitch[a];
				for ( int k = k0; k < k1; k++, out += pitch[a] )
					slots[out].add( source.panels, id );
			}
	}
	Faces boundaries( int base, V3 low, bool& irregular ) const {
		const auto& cells = source.cells;
		Faces faces;

		for ( int a = 0; a < 3; a++ ) {
			int b = ( a + 1 ) % 3, c = ( a + 2 ) % 3;
			for ( int k = 0; k < 4; k++ ) {
				auto wall = cells[base + pitch[a] + pitch[b] * ( k & 1 ) + pitch[c] * ( k >> 1 )].wall[a];
				if ( !wall )
					continue;
				float d = .5f;
				if ( exact( wall ) ) {
					const auto& panel = source.resolve( wall );
					if ( int( panel.axis ) == a )
						d = panel.at( low[b] + float( k & 1 ), low[c] + float( k >> 1 ) ) - low[a];
				} else
					irregular = true;
				faces.sum[a] += d;
				faces.mask[a] |= 1u << k;
			}
			faces.used += faces.mask[a] != 0u;
		}
		return faces;
	}
	uint32_t encode( int base, V3 low, const Slot& slot, bool sampled ) {
		const auto n = slot.n;
		const auto* selected = slot.selected;
		bool irregular = false;
		if ( n > 4 || sampled ) {
			auto faces = boundaries( base, low, irregular );
			if ( n > 4 || irregular )
				return faces.encode();
		}
		if ( !n )
			return 0;
		if ( n <= 2 ) {
			bool closed = true;
			uint32_t out = 0x20000000u;
			for ( unsigned j = 0; j < n; j++ ) {
				const auto& p = source.panels[selected[j]];
				if ( !p.aligned() || p.u > low[p.b()] - .5f || p.U < low[p.b()] + 1.5f ||
					 p.v > low[p.c()] - .5f || p.V < low[p.c()] + 1.5f ) {
					closed = false;
					break;
				}
				out |= fullPhase( p.axis, p.d - low[p.axis] ) << ( 14 * j );
			}
			if ( closed )
				return n == 2 ? ( out | ( 1u << 28 ) ) : out;
		}
		uint32_t refs[4]{};
		for ( unsigned i = 0; i < n; i++ ) {
			refs[i] = reference( selected[i] );
			if ( !refs[i] )
				return boundaries( base, low, irregular ).encode();
		}
		uint32_t pair = refs[0] | ( refs[1] << 15 );
		if ( n <= 2 )
			return 0x40000000u | pair;
		if ( extra.size() + 2 > extraWords )
			return boundaries( base, low, irregular ).encode();
		const uint32_t loc = uint32_t( extra.size() );
		extra.push_back( pair );
		extra.push_back( refs[2] | ( refs[3] << 15 ) );
		return 0x80000000u | loc;
	}

	std::vector<Slot> slots;
	using Rows = std::array<uint64_t, Width * Height>;
	Rows active{}, projected{};

	void projectSlice( Slot* dst, unsigned id, int zTarget ) const {
		const auto& p = source.panels[id];
		const int a = p.axis, b = p.b(), c = p.c();
		const int x0 = std::max( 0, int( p.u ) - 1 ), x1 = std::min( limit[b] - 1, int( std::ceil( p.U ) ) );
		const int y0 = std::max( 0, int( p.v ) - 1 ), y1 = std::min( limit[c] - 1, int( std::ceil( p.V ) ) );
		if ( p.aligned() ) {
			const int k = int( std::ceil( p.d - .5f ) ) - 1;
			if ( k < 0 || k >= limit[a] - 1 )
				return;
			if ( a == 2 ) {
				if ( k != zTarget )
					return;
				for ( int j = y0; j < y1; ++j ) {
					int out = k * pitch[a] + j * pitch[c] + x0 * pitch[b];
					for ( int i = x0; i < x1; ++i, out += pitch[b] )
						dst[out].add( source.panels, id );
				}
			} else if ( b == 2 ) {
				if ( zTarget < x0 || zTarget >= x1 )
					return;
				const int base = k * pitch[a] + zTarget * pitch[b];
				for ( int j = y0; j < y1; ++j )
					dst[base + j * pitch[c]].add( source.panels, id );
			} else {
				if ( zTarget < y0 || zTarget >= y1 )
					return;
				const int base = k * pitch[a] + zTarget * pitch[c];
				for ( int i = x0; i < x1; ++i )
					dst[base + i * pitch[b]].add( source.panels, id );
			}
			return;
		}
		const float low = std::min( 0.f, p.du ) + std::min( 0.f, p.dv );
		const float high = std::max( 0.f, p.du ) + std::max( 0.f, p.dv );
		const int ys = ( c == 2 ) ? std::max( y0, zTarget ) : y0;
		const int ye = ( c == 2 ) ? std::min( y1, zTarget + 1 ) : y1;
		const int xs = ( b == 2 ) ? std::max( x0, zTarget ) : x0;
		const int xe = ( b == 2 ) ? std::min( x1, zTarget + 1 ) : x1;
		for ( int y = ys; y < ye; ++y )
			for ( int x = xs; x < xe; ++x ) {
				const float d = p.at( x + .5f, y + .5f );
				int k0 = std::max( 0, int( std::ceil( d + low - 1.5f ) ) );
				int k1 = std::min( limit[a] - 1, int( std::ceil( d + high - .5f ) ) );
				if ( a == 2 ) {
					k0 = std::max( k0, zTarget );
					k1 = std::min( k1, zTarget + 1 );
				}
				int out = x * pitch[b] + y * pitch[c] + k0 * pitch[a];
				for ( int k = k0; k < k1; ++k, out += pitch[a] )
					dst[out].add( source.panels, id );
			}
	}

	void prepare() {
		if ( !slots.empty() )
			return;
		slots.resize( count );
		const size_t nPanels = source.panels.size();
		if ( nPanels >= 64 && engine::core::allCoreTeam().maxThreads() > 1u ) {
			// Flat CSR bucket table by Z slice: 1 compact heap buffer instead of 31 separate vectors!
			std::array<uint32_t, Height> zOffsets{};
			std::vector<std::pair<uint8_t, uint8_t>> zRanges( nPanels, { 0u, 0u } );
			for ( uint32_t id = 0; id < uint32_t( nPanels ); ++id ) {
				const auto& p = source.panels[id];
				const int a = p.axis, b = p.b(), c = p.c();
				int z0 = 0, z1 = 0;
				if ( a == 2 ) {
					if ( p.aligned() ) {
						const int k = int( std::ceil( p.d - .5f ) ) - 1;
						if ( k < 0 || k >= Height - 1 )
							continue;
						z0 = k;
						z1 = k + 1;
					} else {
						const int x0 = std::max( 0, int( p.u ) - 1 );
						const int x1 = std::min( limit[b] - 1, int( std::ceil( p.U ) ) );
						const int y0 = std::max( 0, int( p.v ) - 1 );
						const int y1 = std::min( limit[c] - 1, int( std::ceil( p.V ) ) );
						if ( x0 >= x1 || y0 >= y1 )
							continue;
						const float ux0 = float( x0 ) + .5f, ux1 = float( x1 - 1 ) + .5f;
						const float vy0 = float( y0 ) + .5f, vy1 = float( y1 - 1 ) + .5f;
						const float low = std::min( 0.f, p.du ) + std::min( 0.f, p.dv );
						const float high = std::max( 0.f, p.du ) + std::max( 0.f, p.dv );
						const float loD =
							p.d + std::min( p.du * ux0, p.du * ux1 ) + std::min( p.dv * vy0, p.dv * vy1 ) + low;
						const float hiD = p.d + std::max( p.du * ux0, p.du * ux1 ) +
										  std::max( p.dv * vy0, p.dv * vy1 ) + high;
						z0 = std::max( 0, int( std::ceil( loD - 1.5f ) ) );
						z1 = std::min( Height - 1, int( std::ceil( hiD - .5f ) ) );
					}
				} else if ( b == 2 ) {
					z0 = std::max( 0, int( p.u ) - 1 );
					z1 = std::min( Height - 1, int( std::ceil( p.U ) ) );
				} else {
					z0 = std::max( 0, int( p.v ) - 1 );
					z1 = std::min( Height - 1, int( std::ceil( p.V ) ) );
				}
				if ( z0 < z1 ) {
					zRanges[id] = { uint8_t( z0 ), uint8_t( z1 ) };
					for ( int z = z0; z < z1; ++z )
						++zOffsets[size_t( z ) + 1u];
				}
			}
			for ( int z = 0; z < Height - 1; ++z )
				zOffsets[size_t( z ) + 1u] += zOffsets[size_t( z )];
			std::vector<uint32_t> byZFlat( zOffsets[Height - 1] );
			auto zCursor = zOffsets;
			for ( uint32_t id = 0; id < uint32_t( nPanels ); ++id ) {
				const auto [z0, z1] = zRanges[id];
				for ( int z = z0; z < z1; ++z )
					byZFlat[zCursor[size_t( z )]++] = id;
			}
			// Project panels AND build active/projected bitmasks per Z-slice in one 18-core pass!
			engine::core::allCoreTeam().parallelForDeterministic( Height, [&]( size_t zs ) {
				const int z = int( zs );
				if ( z < Height - 1 ) {
					const uint32_t beg = zOffsets[size_t( z )];
					const uint32_t end = zOffsets[size_t( z ) + 1u];
					for ( uint32_t idx = beg; idx < end; ++idx )
						projectSlice( slots.data(), byZFlat[idx], z );
				}
				const int j0 = z * Width;
				const auto* cells = source.cells.data();
				const auto* slotPtr = slots.data();
				for ( int y = 0; y < Width; ++y ) {
					const int j = j0 + y;
					uint64_t occupied = 0, touched = 0;
					const int rowBase = j * Width;
					for ( int x = 0; x < Width; ++x ) {
						const int i = rowBase + x;
						const auto& c = cells[i];
						occupied |= uint64_t( ( ( c.wall[0] | c.wall[1] | c.wall[2] ) & 0xfe000000u ) != 0 )
									<< x;
						touched |= uint64_t( slotPtr[i].n != 0 ) << x;
					}
					active[j] = occupied | ( occupied >> 1 );
					projected[j] = touched;
				}
			} );
			return;
		}
		for ( unsigned i = 0; i < nPanels; i++ )
			project( slots.data(), i );
		// These predicates depend on geometry alone. Prepare them
		// while the path jobs run. Unlit rows are rejected later.
		for ( int j = 0; j < Width * Height; ++j ) {
			uint64_t occupied = 0, touched = 0;
			for ( int x = 0; x < Width; ++x ) {
				const int i = j * Width + x;
				const auto& c = source.cells[i];
				occupied |= uint64_t( ( ( c.wall[0] | c.wall[1] | c.wall[2] ) & 0xfe000000u ) != 0 ) << x;
				touched |= uint64_t( slots[i].n != 0 ) << x;
			}
			active[j] = occupied | ( occupied >> 1 );
			projected[j] = touched;
		}
	}
	std::vector<uint32_t> buildAll() { return build( {}, Coverage::All ); }
	std::vector<uint32_t> build( std::span<const Texel> field, Coverage coverage = Coverage::Radiance ) {
		const bool all = coverage == Coverage::All;
		if ( !all && field.size() != size_t( count ) )
			throw std::invalid_argument( "Incomplete static radiance field" );
		if ( !extra.empty() ) {
			extra.clear();
			std::fill( ids.begin(), ids.end(), 0 );
		}
		// A plan uses the same eight donors as a hardware sample. A cube
		// with no potential crossing needs no extra data. In gas-only mode
		// also reject unlit cubes. Shared sky visibility is independent of gas.
		Rows lit{};
		prepare();
		if ( all ) {
			lit.fill( ~uint64_t( 0 ) );
		} else {
			engine::core::allCoreTeam().parallelForRangesDynamic(
				Width * Height, 32, [&]( size_t begin, size_t end, uint32_t ) noexcept {
					for ( size_t j = begin; j < end; ++j ) {
						uint64_t light = 0;
						const size_t base = j * Width;
						for ( int x = 0; x < Width; ++x )
							light |= uint64_t( std::bit_cast<uint64_t>( field[base + x] ) != 0u ) << x;
						lit[j] = light | ( light >> 1 );
					}
				} );
		}

		auto expand = []( const auto& rows, int j ) noexcept {
			return rows[j] | rows[j + 1] | rows[j + Width] | rows[j + Width + 1];
		};

		// Parallelize per-Z-slice classification, boundaries(), and closed-plane encoding across 18 cores;
		// resolve shared `extra` table entries serially in exact (z, y, x) order for 100% bit-exactness!
		struct Patch {
			uint32_t wordIdx;
			int cellIdx;
		};
		struct SliceOut {
			std::array<uint32_t, 2 * ( Width - 1 )> masks{};
			std::array<uint32_t, 2 * ( Width - 1 )> partStarts{};
			std::array<uint8_t, 2 * ( Width - 1 )> hasCand{};
			std::vector<uint32_t> localWords;
			std::vector<Patch> patches;
		};
		std::array<SliceOut, Height - 1> slices{};
		engine::core::allCoreTeam().parallelForDeterministic( Height - 1, [&]( size_t zs ) {
			const int z = int( zs );
			auto& so = slices[zs];
			// Skip empty upper Z slices completely with zero heap allocations!
			uint64_t sliceAny = 0;
			for ( int y = 0; y < Width - 1; ++y ) {
				const int row = y + Width * z;
				sliceAny |= expand( active, row ) | projected[row];
			}
			if ( !sliceAny )
				return;
			so.localWords.reserve( 256 );
			for ( int y = 0; y < Width - 1; ++y ) {
				const int row = y + Width * z;
				const uint64_t sampled = expand( active, row );
				const uint64_t candidates = expand( lit, row ) & ( ( uint64_t( 1 ) << 63 ) - 1 );
				for ( int part = 0; part < 2; ++part ) {
					const unsigned pSlot = unsigned( part + 2 * y );
					so.partStarts[pSlot] = uint32_t( so.localWords.size() );
					uint32_t remaining = uint32_t( candidates >> ( 32 * part ) );
					if ( !remaining )
						continue;
					so.hasCand[pSlot] = 1;
					uint32_t mask = 0;
					remaining &= uint32_t( ( sampled | projected[row] ) >> ( 32 * part ) );
					for ( ; remaining; remaining &= remaining - 1u ) {
						const int bit = std::countr_zero( remaining );
						const int x = part * 32 + bit, i = address( x, y, z );
						const bool raster = ( sampled >> x ) & 1;
						const Slot& slot = slots[i];
						const auto n = slot.n;
						const V3 low = probe( i );
						uint32_t entry = 0;
						bool needExtra = false;
						bool irregular = false;
						if ( n > 4 || raster ) {
							const auto faces = boundaries( i, low, irregular );
							if ( n > 4 || irregular )
								entry = faces.encode();
						}
						if ( !entry && n && !( n > 4 || irregular ) ) {
							bool resolved = false;
							if ( n <= 2 ) {
								bool closed = true;
								uint32_t out = 0x20000000u;
								for ( unsigned j = 0; j < n; ++j ) {
									const auto& p = source.panels[slot.selected[j]];
									if ( !p.aligned() || p.u > low[p.b()] - .5f || p.U < low[p.b()] + 1.5f ||
										 p.v > low[p.c()] - .5f || p.V < low[p.c()] + 1.5f ) {
										closed = false;
										break;
									}
									out |= fullPhase( p.axis, p.d - low[p.axis] ) << ( 14 * j );
								}
								if ( closed ) {
									entry = n == 2 ? ( out | ( 1u << 28 ) ) : out;
									resolved = true;
								}
							}
							if ( !resolved )
								needExtra = true;
						}
						if ( !needExtra && !entry )
							continue;
						mask |= 1u << bit;
						if ( needExtra )
							so.patches.push_back( { uint32_t( so.localWords.size() ), i } );
						so.localWords.push_back( entry );
					}
					so.masks[pSlot] = mask;
				}
			}
		} );

		// Serial deterministic merge & extra-table resolution in exact (z, y, x) order.
		size_t totalLocalWords = 0;
		for ( const auto& so : slices )
			totalLocalWords += so.localWords.size();
		if ( totalLocalWords == 0 )
			return { 0 };

		std::vector<uint32_t> words;
		words.reserve( directory + totalLocalWords + 4096 );
		words.resize( directory );

		for ( int z = 0; z < Height - 1; ++z ) {
			auto& so = slices[size_t( z )];
			for ( const Patch& pt : so.patches ) {
				const int i = pt.cellIdx;
				const Slot& slot = slots[i];
				const V3 low = probe( i );
				const auto n = slot.n;
				uint32_t refs[4]{};
				bool overflow = false;
				for ( unsigned k = 0; k < n; ++k ) {
					refs[k] = reference( slot.selected[k] );
					if ( !refs[k] ) {
						overflow = true;
						break;
					}
				}
				uint32_t entry = 0;
				if ( overflow ) {
					bool dummy = false;
					entry = boundaries( i, low, dummy ).encode();
				} else {
					const uint32_t pair = refs[0] | ( refs[1] << 15 );
					if ( n <= 2 ) {
						entry = 0x40000000u | pair;
					} else if ( extra.size() + 2 > extraWords ) {
						bool dummy = false;
						entry = boundaries( i, low, dummy ).encode();
					} else {
						const uint32_t loc = uint32_t( extra.size() );
						extra.push_back( pair );
						extra.push_back( refs[2] | ( refs[3] << 15 ) );
						entry = 0x80000000u | loc;
					}
				}
				so.localWords[pt.wordIdx] = entry;
			}
			const uint32_t base = uint32_t( words.size() );
			for ( int y = 0; y < Width - 1; ++y ) {
				for ( int part = 0; part < 2; ++part ) {
					const unsigned pSlot = unsigned( part + 2 * y );
					if ( !so.hasCand[pSlot] )
						continue;
					const unsigned offset = 1 + 2 * ( part + 2 * ( y + ( Width - 1 ) * z ) );
					words[offset] = so.masks[pSlot];
					words[offset + 1] = base + so.partStarts[pSlot];
				}
			}
			words.insert( words.end(), so.localWords.begin(), so.localWords.end() );
		}
		if ( words.size() == directory )
			return { 0 };
		words[0] = uint32_t( words.size() );
		words.insert( words.end(), extra.begin(), extra.end() );
		return words;
	}
};
} // namespace orra::bake::transfer
