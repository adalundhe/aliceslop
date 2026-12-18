#pragma once
#ifndef __METAL_VERSION__
#include "Engine/Core/Scene.hpp"
#include "Game/Core/EngineBindings.hpp"
#include <cmath>
namespace orra {
using ShellVector = V3;
using ShellArray = const unsigned short*;
#else
using ShellVector = float3;
using ShellArray = constant unsigned short*;
#endif

// Uniform, periodic samples of the outside radius. Each row is CCW from
// +X, centered at (axisX, 0) in local centimetres. No actor state or time.
struct RadialChart {
	unsigned columns, rows;
	float axisX, baseZ, rowsPerCm, cmPerUnit;
};
struct ShellSample {
	ShellVector radial, turn;
	float clearance, rate;
	bool valid;
};

struct ShellArc {
	float value, slope;
	ShellArc( float a, float b, float c, float d, float t ) {
		const float m = .5f * ( c - a ), l = .5f * ( d - b );
		const float v = 3.f * ( c - b ) - 2.f * m - l, w = m + l + 2.f * ( b - c );
		value = b + t * ( m + t * ( v + t * w ) );
		slope = m + t * ( 2.f * v + 3.f * t * w );
	}
};
inline ShellArc shellRow( ShellArray data, unsigned row, unsigned columns, unsigned a, unsigned b, unsigned c,
						  unsigned d, float t ) {
	const unsigned start = row * columns;
	return ShellArc( float( data[start + a] ), float( data[start + b] ), float( data[start + c] ),
					 float( data[start + d] ), t );
}
inline ShellSample radialSurface( RadialChart table, ShellArray data, ShellVector p, ShellVector tangent ) {
	const float row = ( p.z - table.baseZ ) * table.rowsPerCm;
	const float x = p.x - table.axisX, y = p.y;
	const float r2 = x * x + y * y;
	if ( !( table.columns >= 4 && table.rows >= 4 && table.rowsPerCm > 0 && table.cmPerUnit > 0 && row >= 0.f &&
			row < float( table.rows - 1 ) && r2 > 1.e-6f && r2 < 1.e8f ) )
		return {};
#ifdef __METAL_VERSION__
	const float angle = atan2( y, x );
	const float radius = sqrt( r2 );
#else
	const float angle = std::atan2( y, x );
	const float radius = std::sqrt( r2 );
#endif
	const float inv = 1.f / radius;
	const ShellVector n = { x * inv, y * inv, 0.f };
	const float radialRate = tangent.x * n.x + tangent.y * n.y;
	const float angleRate = ( n.x * tangent.y - n.y * tangent.x ) * inv;
	const ShellVector dn = ShellVector{ -n.y, n.x, 0 } * angleRate;
	const unsigned w = table.columns;
	const float scale = float( w ) * .159154943091895f;
	const float coord = angle * scale;
	const float col = coord < 0.f ? coord + float( w ) : coord;
	const unsigned i = unsigned( col ), b = i == w ? 0 : i, a = b ? b - 1 : w - 1, c = b + 1 == w ? 0 : b + 1,
				   d = c + 1 == w ? 0 : c + 1;
	const unsigned j = unsigned( row );
	const float s = col - float( i ), t = row - float( j );
	const auto u = shellRow( data, j ? j - 1 : j, w, a, b, c, d, s );
	const auto v = shellRow( data, j, w, a, b, c, d, s );
	const auto m = shellRow( data, j + 1, w, a, b, c, d, s );
	const auto l = shellRow( data, j + 2 < table.rows ? j + 2 : j + 1, w, a, b, c, d, s );
	const ShellArc z( u.value, v.value, m.value, l.value, t );
	const ShellArc rot( u.slope, v.slope, m.slope, l.slope, t );
	const float change = z.slope * table.rowsPerCm * tangent.z + rot.value * scale * angleRate;
	return { n, dn, radius - table.cmPerUnit * z.value, radialRate - table.cmPerUnit * change, true };
}

// C1 approach and release. The derivative also carries the moving normal
// and variation in the attachment weight along the shaft. Return actual
// displacement. A zero material share with zero slope is a true pin.
#ifndef __METAL_VERSION__
inline float pressRadial( ShellSample s, ShellVector& p, ShellVector& tangent, float share, float shareRate,
						  float gapCm, float softCm )
#else
inline float pressRadial( ShellSample s, thread ShellVector& p, thread ShellVector& tangent, float share,
						  float shareRate, float gapCm, float softCm )
#endif
{
	if ( !s.valid || !( softCm > 0.f ) || ( share == 0.f && shareRate == 0.f ) )
		return 0.f;
	const float lack = gapCm - s.clearance;
	if ( lack <= -softCm )
		return 0.f;
	const float gain = lack >= softCm ? 1.f : .5f + .5f * lack / softCm;
	const float lift = lack >= softCm ? lack : softCm * gain * gain;
	const float distance = share * lift;
	p += distance * s.radial;
	tangent += distance * s.turn + ( shareRate * lift - share * gain * s.rate ) * s.radial;
	return distance;
}
#ifndef __METAL_VERSION__
} // namespace orra
#endif
