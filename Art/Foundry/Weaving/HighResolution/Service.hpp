#pragma once
// Working cloth. One material chart uses centimetres in its actual article.
// Service paths are finite authored features. Never tile them as a print motif.
#include <array>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <limits>
namespace orra::weaver {
using orra::spindle::Sample;
struct RGB {
	float r{}, g{}, b{};
};
inline RGB operator*( RGB a, float t ) {
	return { a.r * t, a.g * t, a.b * t };
}
inline RGB operator+( RGB a, RGB b ) {
	return { a.r + b.r, a.g + b.g, a.b + b.b };
}
struct P {
	float x{}, y{};
};
inline P operator+( P a, P b ) {
	return { a.x + b.x, a.y + b.y };
}
inline P operator-( P a, P b ) {
	return { a.x - b.x, a.y - b.y };
}
inline P operator*( P a, float t ) {
	return { a.x * t, a.y * t };
}
inline float dot( P a, P b ) {
	return a.x * b.x + a.y * b.y;
}
inline float length( P a ) {
	return std::sqrt( dot( a, a ) );
}
inline float saturate( float x ) {
	return std::clamp( x, 0.f, 1.f );
}
inline float blend( float a, float b, float s ) {
	return a + ( b - a ) * s;
}
inline RGB tint( RGB a, RGB b, float s ) {
	return a * ( 1 - s ) + b * s;
}
inline float wave( float x ) {
	return std::sin( 6.283185307f * x );
}
inline float phase( float x ) {
	return x - std::floor( x );
}
inline float smooth( float x ) {
	x = saturate( x );
	return x * x * ( 3 - 2 * x );
}
inline float band( float x, float r, float aa ) {
	return smooth( .5f + ( r - std::abs( x ) ) / aa );
}
inline float bell( float x ) {
	float b = saturate( 1 - x * x );
	return b * b;
}
inline float grain( int x, int y ) {
	uint32_t a = uint32_t( x ) * 0xe7101addu + uint32_t( y ) * 0xa3d8f4c9u;
	a ^= a >> 16;
	a *= 0x7feb352du;
	a ^= a >> 15;
	a *= 0x846ca68bu;
	a ^= a >> 16;
	return float( a >> 8 ) / 16777216.f;
}
inline float wander( float x, float y ) {
	int i = int( std::floor( x ) ), j = int( std::floor( y ) );
	float s = smooth( x - i ), t = smooth( y - j );
	return blend( blend( grain( i, j ), grain( i + 1, j ), s ),
				  blend( grain( i, j + 1 ), grain( i + 1, j + 1 ), s ), t );
}
enum Role { Fold, Braid, Lock, Crease, Tide, Pull, Mend, Patch, Darn, Score, Over, Burnish, Gather, Pierce };
enum Article { Blind = 1, Household, Cover, Sack, Veil, Raised, Puckered };
struct Segment {
	P start, axis;
	float at, len;
};
struct Distance {
	float along{}, side{}, distance = 1.e12f, cap{};
	P axis{};
	bool inside = false;
};
struct Route {
	int role{};
	float width{}, pitch{}, rise{}, month{}, total{};
	std::vector<Segment> line;
	// Bounded, finite path projection. Arc length passes through corners,
	// so stitch pitch and braid crossings run continuously around a patch.
	Distance closest( P p ) const {
		Distance out;
		for ( const auto& s : line ) {
			P rel = p - s.start;
			float t = dot( rel, s.axis );
			float a = std::clamp( t, 0.f, s.len );
			P residual = rel - s.axis * a;
			float d = dot( residual, residual );
			if ( d < out.distance ) {
				out.distance = d;
				out.side = rel.y * s.axis.x - rel.x * s.axis.y;
				out.axis = s.axis;
				out.along = s.at + a;
				out.cap = std::abs( t - a );
			}
			if ( role == Patch && ( s.start.y > p.y ) != ( ( s.start.y + s.axis.y * s.len ) > p.y ) &&
				 rel.x < rel.y * s.axis.x / s.axis.y )
				out.inside = !out.inside;
		}
		out.distance = std::sqrt( out.distance );
		return out;
	}
};
struct Working {
	P slip{};
	float brushed = 0, loft = 0, bight = 0, holes = 0;
	P comb{ 0, 1 };
	float depth = 0, extra = 0, kink = 0, wear = 0, deposit = 0, tide = 0;
	float fray = 0, gap = 0, rub = 0, patch = 0, turned = 0;
	// Highest visible thread covers the piece underneath it.
	RGB thread{};
	float cover = 0, crown = 0, fibreGloss = 0;
	P axis{ 1, 0 };
	void lay( RGB rgb, float area, float radius, float rough, P t ) {
		area = saturate( area );
		if ( area <= 0 )
			return;
		float amount = area + ( 1 - area ) * cover, weight = area / amount;
		thread = tint( thread, rgb, weight );
		crown = blend( crown, radius, weight );
		fibreGloss = blend( fibreGloss, rough, weight );
		if ( weight > .5f )
			axis = t;
		cover = amount;
	}
};
class Panel {
	orra::spindle::Cloth base;
	int type = 0;
	float months = 0, cycles = 0, exposure = 0, soil = 0, bleach = 0;
	float w = 0, h = 0, depth = 0, sw = 0, sh = 0, sd = 0;
	float handling = 0, age = 0;
	RGB thread{}, repair{}, ground{};
	std::vector<Route> paths;

	void sewing( Working& s, const Route& path, const Distance& d, float pixel, float seed ) const {
		// Count by true length including the corners. Short and long repairs
		// use different piercing depths, angles and thread diameters.
		bool angle = path.role == Mend || path.role == Over || path.role == Darn;
		bool edge = path.role == Patch;
		float radius = edge ? .079f * path.width : .5f * path.width;
		float pitch = path.pitch;
		float phase0 = d.along / pitch;
		float index = phase0 + .059f * wave( phase0 * .17f + seed ) + .031f * wave( phase0 * .33f );
		float f = phase( index ) - .5f;
		float off = d.side + ( edge ? -.27f * path.width : 0 );
		float jump = grain( int( std::floor( index ) ), int( 211 * seed ) ) - .5f;
		off += ( .28f * jump + .14f * wave( .7f * phase0 ) ) * radius;
		float breadth = angle ? ( path.role == Darn ? .91f : 1.77f ) * pitch : 0;
		float length = std::sqrt( pitch * pitch + breadth * breadth );
		float local = f * pitch;
		float tangent = ( pitch * local + breadth * off ) / length;
		float radial = ( pitch * off - breadth * local ) / length;
		float foot = angle ? .46f : .405f;
		float end = std::max( 0.f, std::abs( tangent ) - foot * length );
		float range = std::sqrt( end * end + radial * radial );
		float hole = bell( ( range - radius * .47f ) / ( radius * 1.92f ) ) *
					 bell( ( std::abs( tangent ) - foot * length ) / ( 2.3f * radius ) );
		s.depth -= hole * .57f * path.rise;
		s.deposit += .33f * hole;
		s.slip = s.slip + d.axis * ( hole * .38f * radius * std::copysign( 1.f, tangent ) );
		float cover = band( range, radius * ( 1 + .12f * jump ), pixel ) * band( d.cap, .67f * radius, pixel );
		if ( cover <= 0 )
			return;
		P normal{ -d.axis.y, d.axis.x };
		P axis = ( d.axis * pitch + normal * breadth ) * ( 1.f / length );
		float twist = wave( 2.4f * tangent / pitch + radial / ( 1.64f * radius ) + jump );
		float raised = std::sqrt( saturate( 1 - ( range / radius ) * ( range / radius ) ) );
		float lay = .23f + .77f * raised;
		RGB yarn = path.month > 0 ? repair : thread;
		float handled = handling * ( path.month > 0 ? .33f : 1.f );
		s.lay( yarn * ( 1.f + .099f * twist + .23f * jump - .27f * handled ), cover,
			   path.rise * ( lay + .095f * twist ), .71f - .15f * handled + .061f * twist, axis );
	}

	Working treatment( P p, float pixel ) const {
		Working s;
		for ( size_t i = 0; i < paths.size(); ++i ) {
			const Route& a = paths[i];
			if ( months < a.month )
				continue;
			Distance d = a.closest( p );
			float z = a.rise, r = a.width, seed = float( i ) * .37f + .73f;
			float use = a.month > 0 ? saturate( ( months - a.month + 1 ) * .29f ) : 1.f;
			P across{ -d.axis.y, d.axis.x };
			float waviness = wave( 2.4f * d.along + seed ) + .38f * wave( 5.7f * d.along - seed );
			float side = d.side + .034f * r * waviness;
			float t = d.distance / r;
			if ( a.role == Patch ) {
				s.patch = std::max( s.patch, smooth( .5f + ( d.inside ? 1 : -1 ) * d.distance / pixel ) );
			}
			if ( a.role == Fold && type == Veil && d.side > 0 )
				s.turned = 1;
			if ( a.role == Tide ) {
				float tide = d.side + r * ( .22f * wave( .77f * d.along ) + .09f * wave( 3.1f * d.along ) );
				s.tide = std::max(
					s.tide,
					use * exposure * ( .85f * bell( tide / ( .31f * r ) ) + .43f * smooth( .5f - tide / r ) ) );
				continue;
			}
			if ( t > 3.2f && a.role != Mend && a.role != Over && a.role != Darn )
				continue;
			if ( d.distance > std::max( 3.2f * r, 1.25f * a.pitch ) )
				continue;
			float taper = bell( d.cap / ( 1.7f * r ) );
			switch ( a.role ) {
				case Burnish: {
					// Pressure compresses the pile along a hand-shaped pass.
					// Adjacent lifted edges and combed lanes follow the same
					// projected path. Distances, extent, lift and pitch are cm.
					float lift = handling * use;
					float local = side / r;
					float end = bell( d.cap / ( .62f * r ) );
					float stroke = d.along / ( 3.f * a.pitch );
					float tracks = wave( side / a.pitch + .12f * wave( stroke + seed ) );
					float load =
						lift * end * bell( 1.76f * local ) * ( .9f + .07f * tracks + .03f * wave( stroke ) );
					float lip = lift * end * bell( ( std::abs( local ) - .52f ) / .21f );
					if ( load > s.brushed ) {
						s.brushed = load;
						s.comb = d.axis;
					}
					s.loft = std::max( s.loft, lip );
					s.wear += load;
					s.depth += z * ( .24f * lip - .57f * load );
					s.slip = s.slip + d.axis * ( .19f * a.pitch * load );
					break;
				}
				case Gather: {
					// A sewn heading takes up slack in alternating narrow
					// flutes. Crowns follow the pitch while the troughs catch
					// deposits. Their reach fades before the main drape.
					float q = d.along / a.pitch;
					float angle = q + .084f * wave( .23f * q + seed ) + .2f * side / r;
					float rib = wave( angle );
					float compression = bell( .97f * side / r ) * taper;
					float fold = compression * ( .5f - .5f * rib );
					s.depth += z * compression * ( .67f * rib + .12f * wave( 2 * angle + .14f ) );
					s.bight = std::max( s.bight, fold );
					s.deposit += .41f * fold;
					s.slip = s.slip + d.axis * ( .081f * a.pitch * compression * wave( angle + .25f ) );
					break;
				}
				case Pierce: {
					// Old stitching leaves finite punctures and a displaced
					// raised lip. Spacing survives around an edited corner.
					const float lane = d.along / a.pitch;
					const float index = std::floor( lane );
					const float offset = grain( int( index ), int( 43 * seed ) ) - .5f;
					const float normal = side + r * .31f * offset;
					const float along = ( lane - index - .5f + .18f * offset ) * a.pitch;
					const float radius = r * ( .39f + .12f * offset );
					const float dist = std::hypot( normal, along );
					float aperture = band( dist, radius, pixel ) * use * taper;
					float edge = bell( ( dist - 1.4f * radius ) / ( .74f * radius ) ) * use * taper;
					s.holes = std::max( s.holes, aperture );
					s.depth += z * ( .55f * edge - .35f * aperture );
					s.deposit += .22f * edge;
					s.slip = s.slip + across * ( .19f * r * edge * std::copysign( 1.f, normal ) );
					break;
				}
				case Patch:
				case Fold: {
					float lip = bell( t * 1.62f );
					float channel = bell( ( t - .56f ) * 3.12f );
					s.depth += z * ( .69f * lip - .31f * channel );
					s.deposit += .23f * channel;
					s.wear += .55f * lip;
					s.slip = s.slip + across * ( .12f * r * bell( t ) * wave( .45f * side / r ) );
					if ( a.role == Patch )
						sewing( s, a, d, pixel, seed );
					break;
				}
				case Braid: {
					float local = side / r;
					float arm = d.along / a.pitch - std::abs( local ) * 2.87f;
					float rib = wave( arm );
					float weft = wave( local * 22 + arm * .14f );
					float cable = bell( ( std::abs( local ) - .424f ) / .049f );
					float fine = wave( arm * 3.03f + local * 2 );
					RGB tone = thread * ( .83f + .125f * rib + .073f * weft + .04f * fine + .11f * cable );
					s.lay( tone, band( side, r * .5f, pixel ) * taper,
						   z * ( .51f + .145f * rib + .07f * fine + .26f * cable ), .69f + .047f * weft,
						   d.axis );
					break;
				}
				case Crease: {
					float tension = ( type == Veil ? .72f : .12f ) + .88f * handling;
					float fold = bell( side / ( .58f * r ) ) * taper * tension;
					float curl = bell( ( std::abs( side ) - .57f * r ) / ( .47f * r ) ) * tension * taper;
					s.kink += fold;
					s.depth += z * ( .48f * curl - .68f * fold );
					s.deposit += .39f * fold;
					s.wear += .53f * curl;
					s.slip =
						s.slip + across * ( .24f * r * tension * bell( t * .61f ) * wave( .37f * side / r ) );
					break;
				}
				case Score: {
					float broken = bell( ( side + .17f * r * wave( 2 * d.along ) ) / r ) * use * taper;
					float crack = broken * smooth( 2.8f * ( wander( d.along * 9, seed ) - .24f ) );
					s.depth -= z * crack;
					s.rub += crack;
					break;
				}
				case Pull: {
					float strand = wave( ( side + .12f * wave( d.along / .37f ) * r ) / a.pitch );
					float reach = use * bell( t * .38f ) * taper;
					s.fray += reach;
					s.slip = s.slip + across * ( .45f * r * reach * wave( .21f * d.along + seed ) );
					float lost = reach * band( side, .39f * r, pixel ) * ( .67f + .33f * strand );
					s.gap = std::max( s.gap, lost );
					s.cover *= 1 - lost;
					s.depth -= lost * z;
					break;
				}
				default:
					sewing( s, a, d, pixel, seed );
					break;
			}
		}
		return s;
	}

	RGB pigment( const Sample& q, P p, float u, float v, const Working& work, float yarn, float dust,
				 float light, float scuff, float crack, float die ) const {
		RGB col{ q.r, q.g, q.b };
		if ( type == Blind ) {
			// The covering is woven in broad bands. Individual cotton ends,
			// including a pair of guard ends, carry a different dye.
			float each = w * .5f;
			const float pitch = sw / base.warpEnds();
			float lane = ( std::floor( p.x / pitch ) + .5f ) * pitch;
			float dist = std::abs( phase( lane / each + .147f ) - .5f );
			float red = 1 - smooth( 77 * ( dist - .29f ) );
			float border = band( dist - .336f, .008f, .004f );
			float alternate = saturate( red + .91f * border );
			float rib = q.warp;
			RGB body = tint( RGB{ .556f, .435f, .245f }, ground, alternate );
			col = tint( body * ( .83f + rib * .24f ), col, .083f );
			col = tint( col, RGB{ .47f, .326f, .189f }, light * bleach * ( .46f * red + .15f ) );
			col = col * ( 1 - .63f * dust - .14f * work.tide );
		} else if ( type == Household ) {
			RGB washed = tint( col, ground, .53f );
			col = tint( washed, repair * ( .91f + .09f * q.warp ), work.patch * .81f );
			float yellow = light * bleach * ( .12f + .74f * work.kink + .14f * scuff );
			col = tint( col, RGB{ .59f, .399f, .19f }, saturate( yellow ) );
			col = col * ( 1 - .43f * dust * ( 1 - .72f * work.patch ) );
		} else if ( type == Cover ) {
			// Wax brightens where repeated folding opens the coating and
			// shows a quieter burnish on the shoulder between those marks.
			float open = saturate( crack * .84f + ( .23f + .24f * die ) * scuff );
			col = tint( col, RGB{ .52f, .389f, .205f }, .73f * open );
			col = col * ( 1 - .51f * dust );
		} else if ( type == Sack ) {
			float coal = saturate( dust * .9f + work.tide * .47f + age * .27f * ( 1 - v ) );
			col = tint( col, ground, .19f + .19f * scuff );
			col = tint( col, RGB{ .009f, .009f, .008f }, .93f * coal );
			col = col * ( 1 + .44f * yarn );
		} else if ( type == Raised ) {
			// Exposed roots and flattened pile darken differently. Repair
			// thread stays independent until the final sewing coverage.
			col = tint( col, ground, saturate( .37f * work.brushed + .46f * light * bleach ) );
			col = col * ( 1 - .39f * dust - .15f * work.brushed + .076f * work.loft );
		} else if ( type == Puckered ) {
			float fading = saturate( light * bleach * ( .83f + .25f * work.kink ) * ( 1 - .72f * work.bight ) );
			col = tint( col, ground, fading );
			col = col * ( 1 - .51f * dust + .055f * work.fray );
		} else {
			// The window edge protects a strip. Exposed yarns yellow, the
			// turned edge doubles locally but the open field admits light.
			float yellow =
				saturate( light * bleach * ( .54f + .46f * work.kink ) * smooth( ( u - .10f ) * 18 ) );
			col = tint( col, RGB{ .671f, .467f, .183f }, yellow );
			col = col * ( 1 - .4f * dust );
		}
		return col;
	}

public:
	std::string source;
	void verifyScene( const std::string& name, const std::string& uid ) const {
		require( base.warpEnds() && base.weftPicks() &&
					 std::abs( base.warpEnds() - sw * scene::plug( name + ".endsCm" ).asDouble() ) < 1.e-4 &&
					 std::abs( base.weftPicks() - sh * scene::plug( name + ".picksCm" ).asDouble() ) < 1.e-4,
				 "Article sett differs from reopened guide periods" );
		auto rootPlug = scene::plug( name + ".workedFace" ).source();
		require( !rootPlug.isNull(), "Detached service set" );
		auto object = rootPlug.node();
		MFnDependencyNode root( object );
		auto id = [&]( const char* tag ) {
			std::string key = scene::property( root, tag ).asString().asChar();
			key.erase( std::remove( key.begin(), key.end(), '-' ), key.end() );
			return key;
		};
		require( id( "baseID" ) == source && id( "articleID" ) == uid &&
					 scene::property( root, "purpose" ).asInt() == type,
				 "Replaced service chart" );
		auto test = []( MFnDependencyNode& node, const char* label, float value ) {
			double live = scene::property( node, label ).asDouble();
			require( std::abs( live - value ) <= 1.e-6 * std::max( 1., std::abs( live ) ),
					 "Changed service parameter" );
		};
		test( root, "widthCm", w );
		test( root, "heightCm", h );
		test( root, "spanCm", depth );
		test( root, "months", months );
		test( root, "cycles", cycles );
		test( root, "exposure", exposure );
		test( root, "deposit", soil );
		test( root, "fading", bleach );
		auto dyeCheck = [&]( std::string tag, RGB color ) {
			test( root, ( tag + "R" ).c_str(), color.r );
			test( root, ( tag + "G" ).c_str(), color.g );
			test( root, ( tag + "B" ).c_str(), color.b );
		};
		dyeCheck( "sew", thread );
		dyeCheck( "fresh", repair );
		dyeCheck( "ground", ground );
		auto a = scene::property( root, "strokes" );
		require( a.evaluateNumElements() == paths.size(), "Lost repair line" );
		for ( unsigned i = 0; i < paths.size(); ++i ) {
			auto driver = a.elementByLogicalIndex( i ).source();
			require( !driver.isNull(), "Detached repair" );
			auto matrix = driver.node();
			MFnDagNode guide( matrix );
			const auto& path = paths[i];
			require( guide.childCount() == 1 && scene::property( guide, "purpose" ).asInt() == path.role,
					 "Changed repair" );
			test( guide, "breadthCm", path.width );
			test( guide, "pitchCm", path.pitch );
			test( guide, "riseCm", path.rise );
			test( guide, "month", path.month );
			auto shape = guide.child( 0 );
			MStatus ok;
			MFnNurbsCurve curve( shape, &ok );
			require( ok == MS::kSuccess && curve.degree() == 1 &&
						 unsigned( curve.numCVs() ) == path.line.size() + 1,
					 "Changed path topology" );
			for ( unsigned k = 0; k <= path.line.size(); ++k ) {
				const auto& last = path.line.back();
				P q = k < path.line.size() ? path.line[k].start : last.start + last.axis * last.len;
				MPoint p;
				require( curve.getCV( k, p, MSpace::kObject ) == MS::kSuccess &&
							 std::abs( p.x - q.x ) < .00001 && std::abs( p.y - q.y ) < .00001 &&
							 std::abs( p.z ) < .00001,
						 "Detached service control point" );
			}
		}
	}
	float stockW() const { return sw; }
	float stockH() const { return sh; }
	float stockDepth() const { return sd; }
	orra::spindle::Cloth& stock() { return base; }
	size_t strands() const { return base.strands(); }
	size_t sections() const { return base.sections(); }
	size_t entries() const { return base.entries(); }
	void read( const std::filesystem::path& path, const std::string& id, float width, float height,
			   float thickness ) {
		std::ifstream f( path );
		std::string magic, uid;
		int count = 0;
		f >> magic >> uid >> source >> type >> sw >> sh >> sd >> w >> h >> depth >> months >> cycles >>
			exposure >> soil >> bleach;
		require( f && magic == "GOODS1" && uid == id && source.size() == 32 && type >= Blind &&
					 type <= Puckered && std::abs( w - width ) < .00001f && std::abs( h - height ) < .00001f &&
					 std::abs( depth - thickness ) < .00001f && w >= 5 && h >= 5 && w <= 40 && h <= 40 &&
					 sw > 0 && sh > 0 && sd > 0 && sd <= depth && months >= 0 && months <= 240 && cycles >= 0 &&
					 cycles <= 50000 && exposure >= 0 && exposure <= 1 && soil >= 0 && soil <= 1 &&
					 bleach >= 0 && bleach <= 1,
				 "Invalid service registration" );
		for ( RGB* rgb : { &thread, &repair, &ground } ) {
			f >> rgb->r >> rgb->g >> rgb->b;
			require( f && rgb->r >= 0 && rgb->r <= 1 && rgb->g >= 0 && rgb->g <= 1 && rgb->b >= 0 &&
						 rgb->b <= 1,
					 "Invalid thread colour" );
		}
		f >> count;
		require( f && count >= 2 && count <= 24, "Missing service paths" );
		for ( int i = 0; i < count; ++i ) {
			int points = 0;
			Route a;
			f >> a.role >> a.width >> a.pitch >> a.rise >> a.month >> points;
			require( f && a.role >= Fold && a.role <= Pierce && points >= 2 && points <= 40 &&
						 a.width >= .01f && a.width <= 2 && a.pitch >= 0 && a.pitch <= 2 &&
						 ( a.pitch >= .03f || a.role == Fold || a.role == Tide || a.role == Crease ) &&
						 a.rise >= .001f && a.rise <= depth && a.month >= 0 && a.month <= 240,
					 "Bad handwork" );
			require( ( a.role != Pierce || a.pitch > 2.5f * a.width ) &&
						 ( a.role != Gather || ( a.pitch >= .12f * a.width && a.pitch <= .8f * a.width ) ) &&
						 ( a.role != Burnish || a.pitch <= .33f * a.width ),
					 "Impossible surface pitch" );
			P last{};
			for ( int j = 0; j < points; ++j ) {
				P p;
				f >> p.x >> p.y;
				require( f && p.x >= 0 && p.y >= 0 && p.x <= w + .001f && p.y <= h + .001f, "Bad path" );
				if ( j ) {
					float len = length( p - last );
					require( len > .01f, "Collapsed path" );
					a.line.push_back( { last, ( p - last ) * ( 1 / len ), a.total, len } );
					a.total += len;
				}
				last = p;
			}
			if ( a.role == Patch )
				require( length( a.line.front().start - last ) < .0001f, "Open patch" );
			paths.push_back( std::move( a ) );
		}
		std::string extra;
		require( !( f >> extra ), "Unexpected path data" );
		handling = cycles / ( cycles + ( type == Household ? 72.f : 260.f ) );
		age = months / ( months + 14.f );
	}
	Sample sample( float u, float v, unsigned side ) const {
		P p{ u * w, v * h };
		float pixel = .5f * ( w + h ) / side;
		auto effect = treatment( p, pixel );
		P loc = p + effect.slip;
		// Slow variations of sett, higher-tension paired ends near seams.
		// Each chart reuses the stock's physical yarn density.
		const float dx = sw / base.warpEnds(), dy = sh / base.weftPicks();
		float drift = .61f * wave( .37f * loc.y + .12f * wave( .31f * loc.x ) ) +
					  .39f * wave( .122f * loc.x + .117f * loc.y );
		loc.x += dx * ( .18f + .24f * handling ) * drift;
		loc.y += dy * ( .19f + .13f * handling ) * wave( .39f * loc.x + .11f * wave( .63f * loc.y ) );
		// Local tension wanders along each group of adjacent ends, with a
		// different run length along picks. This domain spans the whole cut.
		// Its identity survives the change from issued to exposed cloth.
		const float sourceU = float( base.stockSeed() & 4095u ) * .125f;
		const float sourceV = float( ( base.stockSeed() >> 12 ) & 4095u ) * .125f;
		const float warpSet = wander( sourceU + .31f * loc.x / dx, sourceV + .043f * loc.y / dy ) - .5f;
		const float pickSet = wander( sourceV + .034f * loc.x / dx, sourceU + .42f * loc.y / dy ) - .5f;
		loc.x += dx * .26f * warpSet;
		loc.y += dy * .19f * pickSet;
		const float px = w / side, py = h / side;
		float a = loc.x / sw, b = loc.y / sh;
		// A new piece was cut on the same grain, with its own registration.
		// A turned gauze edge brings a second, reflected mesh over the first.
		if ( effect.patch > .5f ) {
			a += .417f + .012f * b;
			b += .171f - .012f * a;
		}
		Sample q = base.sampleCm( a, b, px, py, type == Blind );
		if ( effect.turned > .5f ) {
			auto r = base.sampleCm( .325f - a, .113f + b, px, py );
			// Fold the rear layer into the exposed apertures. Mirror its
			// tangent and signed cross-section with the X coordinate.
			const float under = ( 1 - q.opacity ) * r.opacity;
			const float total = q.opacity + under;
			const float weight = under / std::max( total, 1.e-8f );
			q.r = blend( q.r, r.r, weight );
			q.g = blend( q.g, r.g, weight );
			q.b = blend( q.b, r.b, weight );
			q.roughness = blend( q.roughness, r.roughness, weight );
			q.height = blend( q.height, .73f * r.height, weight );
			if ( weight > .5f ) {
				q.dx = -r.dx;
				q.dy = r.dy;
				q.warp = r.warp;
				q.helix = -r.helix;
				q.across = -r.across;
				q.widthCm = r.widthCm;
			}
			q.opacity = total;
			effect.extra += .16f * depth;
		}
		float height = q.height;
		float lane = mixAxis( q.warp, loc.x / dx, loc.y / dy );
		float run = mixAxis( q.warp, loc.y, loc.x );
		float lateral = q.across;
		float strand = grain( int( std::floor( lane ) ), int( 74 + type * 9 + q.warp * 173 ) ) - .5f;
		float slub = wander( lane + .5f, .97f * run + type ) - .5f;
		float yarn = .56f * strand + .48f * slub;
		float die = wander( .64f * loc.x, .43f * loc.y );
		float crown = 1 - std::abs( lateral );
		float roughKnot = saturate( .69f * effect.wear + .52f * effect.fray );
		float scuff = handling * saturate( roughKnot + .19f * die + .11f * crown );
		float light = exposure * age * saturate( .43f + .48f * die + .28f * crown + .15f * yarn + .17f * v );
		float cracks =
			handling * saturate( .92f * effect.rub + .32f * effect.kink * ( .74f + .26f * wave( lane ) ) );
		float valley = saturate( 1 - height + .21f * std::abs( lateral ) );
		float trapped =
			age * soil * ( .18f + .29f * die + .25f * valley + .31f * effect.deposit + .14f * slub );
		float dirt = saturate( effect.tide * .44f + trapped + exposure * age * .15f * valley );
		RGB rgb = pigment( q, loc, u, v, effect, yarn, dirt, light, scuff, cracks, die );
		float strandTone =
			yarn * ( type == Veil ? .127f : .216f ) + ( .079f + .06f * scuff ) * ( crown - .49f );
		rgb = rgb * ( 1 + strandTone - .11f * effect.kink );
		float comb = wave( 4 * q.helix + 2.6f * lateral + run * 1.63f ) * saturate( q.widthCm / ( 8 * pixel ) );
		float guard = .19f * effect.patch + .076f * effect.kink;
		float relief = .245f * depth + sd * ( height - .23f + .072f * yarn + .036f * comb ) + effect.depth +
					   effect.extra + guard * depth;
		float rough = q.roughness + .057f * yarn + .073f * dirt + .049f * scuff;
		if ( effect.brushed > 0 || effect.loft > 0 ) {
			const float angle = std::abs( effect.comb.x * q.dx + effect.comb.y * q.dy );
			// Relax high-frequency pile only inside the swept footprint.
			relief -= sd * ( height - .47f ) * effect.brushed * ( .47f + .26f * angle );
			rough += effect.loft * .064f - effect.brushed * ( .082f + .092f * angle );
		}
		if ( type == Puckered )
			rough += .052f * effect.bight;
		q.opacity *= 1 - saturate( effect.holes );
		if ( type == Cover )
			rough += .31f * cracks - .13f * handling * crown * ( 1 - cracks );
		if ( type == Sack )
			rough -= .16f * dirt * handling * height;
		if ( effect.fray > 0 ) {
			float cords = .5f + .5f * wave( 2.64f * lateral + q.helix * 3 + lane + .7f * run );
			float open = saturate( effect.gap * ( 1.05f - .61f * cords ) );
			float fluff = saturate( effect.fray * cords * ( 1 - open ) );
			relief += .23f * sd * fluff;
			rgb = tint( rgb, repair, .293f * fluff );
			rough += .105f * fluff;
			if ( type == Sack || type == Veil )
				q.opacity *= 1 - smooth( open * 1.5f );
		}
		if ( effect.cover > 0 ) {
			float blended = effect.cover + ( 1 - effect.cover ) * q.opacity;
			float weight = effect.cover / std::max( .000001f, blended );
			rgb = tint( rgb, effect.thread, weight );
			rough = blend( rough, effect.fibreGloss, weight );
			q.opacity = blended;
			relief += effect.crown * effect.cover;
			if ( weight > .5f ) {
				q.dx = effect.axis.x;
				q.dy = effect.axis.y;
			}
		}
		q.r = saturate( rgb.r );
		q.g = saturate( rgb.g );
		q.b = saturate( rgb.b );
		q.roughness = saturate( rough );
		q.height = saturate( relief / depth );
		return q;
	}

private:
	static float mixAxis( float warp, float x, float y ) { return y + ( x - y ) * warp; }
};
} // namespace orra::weaver
