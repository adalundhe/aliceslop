#pragma once
// Original Saint Orra Foundry code. Only the MPxCommand owner accesses Maya.
#include <maya/MDoubleArray.h>
#include <maya/MFnDagNode.h>
#include <maya/MFnDependencyNode.h>
#include <maya/MFnDoubleArrayData.h>
#include <maya/MFnNurbsCurve.h>
#include <maya/MPoint.h>
#include <maya/MVector.h>
#include <maya/MPlug.h>
#include <maya/MSelectionList.h>
#include <bit>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <zlib.h>

namespace orra::weaver {
inline void require( bool ok, const char* reason ) {
	if ( !ok )
		throw std::runtime_error( reason );
}
namespace scene {
inline MPlug plug( const std::string& name ) {
	MSelectionList list;
	MPlug value;
	require( list.add( MString( name.c_str() ) ) && list.length() == 1 && list.getPlug( 0, value ) &&
				 !value.isNull(),
			 "Missing registered Maya plug" );
	return value;
}
inline MPlug property( MFnDependencyNode& node, const char* attr ) {
	MStatus ok;
	auto result = node.findPlug( attr, false, &ok );
	require( ok && !result.isNull(), "Missing strand attribute" );
	return result;
}
inline MDoubleArray sections( MFnDependencyNode& node, const char* attr ) {
	auto obj = property( node, attr ).asMObject();
	MStatus ok;
	MFnDoubleArrayData fn( obj, &ok );
	require( ok == MS::kSuccess, "Missing diameter array" );
	auto a = fn.array( &ok );
	require( ok == MS::kSuccess, "Unreadable diameter array" );
	return a;
}
// The packet is an interchange, never authority over a later artist edit.
// Recheck every knot of the actual open scene against its serialized twin.
inline void compare( const std::string& name, std::string_view uid, std::span<const uint8_t> data ) {
	auto drawing = plug( name + ".spindleDrawing" ).source();
	require( !drawing.isNull(), "Detached drawing" );
	MObject obj = drawing.node();
	MFnDependencyNode root( obj );
	std::string id = property( root, "stockID" ).asString().asChar();
	id.erase( std::remove( id.begin(), id.end(), '-' ), id.end() );
	require( id == uid, "Incorrect drawing registration" );
	size_t cursor = 20;
	auto word = [&]() {
		require( cursor + 4 <= data.size(), "Truncated drawing" );
		uint32_t out;
		std::memcpy( &out, data.data() + cursor, sizeof( out ) );
		cursor += sizeof( out );
		return out;
	};
	auto equal = [&]( double x ) {
		float expected = std::bit_cast<float>( word() );
		require( std::abs( float( x ) - expected ) <= 2.e-6f * std::max( 1.e-4f, std::abs( expected ) ),
				 "Live yarn geometry or dye differs from reopened packet" );
	};
	auto array = property( root, "strand" );
	unsigned count = word();
	require( count && array.evaluateNumElements() == count, "Missing strand connection" );
	cursor = 32;
	const auto uidSalt = word();
	equal( plug( name + ".widthCm" ).asDouble() );
	equal( plug( name + ".heightCm" ).asDouble() );
	equal( plug( name + "Strike.bumpDepth" ).asFloat() );
	equal( plug( name + ".napMm" ).asDouble() * .1 );
	for ( int i : { 1, 2 } ) {
		auto dye = plug( name + "Dyed.color" + std::to_string( i ) );
		for ( unsigned j = 0; j < 3; ++j )
			equal( dye.child( j ).asFloat() );
	}
	for ( unsigned i = 0; i < 3; ++i ) {
		auto color = plug( name + "Scatter.colorEntryList[" + std::to_string( i ) + "].color" );
		equal( color.child( 0u ).asFloat() );
	}
	for ( unsigned index = 0; index < count; ++index ) {
		auto source = array.elementByLogicalIndex( index ).source();
		require( !source.isNull(), "Disconnected guide" );
		auto object = source.node();
		MFnDagNode guide( object );
		require( guide.childCount() == 1, "Missing or ambiguous curve" );
		auto shape = guide.child( 0 );
		MStatus ok;
		MFnNurbsCurve curve( shape, &ok );
		require( ok == MS::kSuccess, "Invalid guide type" );
		unsigned n = word();
		require( n >= 5 && unsigned( curve.numSpans() + 1 ) == n && curve.degree() == 3, "Changed knot count" );
		auto integer = [&]( const char* k ) { return property( guide, k ).asInt(); };
		require( unsigned( integer( "dyeIndex" ) ) == word() && unsigned( integer( "plies" ) ) == word() &&
					 integer( "twists" ) * integer( "twistSign" ) == std::bit_cast<int32_t>( word() ),
				 "Changed lay or dye" );
		// Tie every stochastic field to the live guide, including a
		// packet with a valid outer checksum but a transplanted salt.
		const std::string label = guide.name().asChar();
		const std::string prefix = name + "_";
		constexpr std::string_view suffix = "_Guide";
		require( label.starts_with( prefix ) && label.ends_with( suffix ) &&
					 label.size() > prefix.size() + suffix.size(),
				 "Unregistered yarn name" );
		auto key =
			std::string_view( label ).substr( prefix.size(), label.size() - prefix.size() - suffix.size() );
		require( crc32( uidSalt, reinterpret_cast<const Bytef*>( key.data() ), uInt( key.size() ) ) == word(),
				 "Wrong yarn identity" );
		for ( const char* attr : { "fuzz", "contrast", "phase", "fibreUm", "lentil" } )
			equal( property( guide, attr ).asDouble() *
				   ( std::string_view( attr ) == "fibreUm" ? .0001 : 1. ) );
		auto width = sections( guide, "widthCm" ), depth = sections( guide, "depthCm" );
		require( width.length() == n - 1 && depth.length() == n - 1, "Detached section" );
		for ( unsigned k = 0; k < n; ++k ) {
			MPoint p;
			MVector v;
			require( curve.getDerivativesAtParm( double( k ), p, v, MSpace::kObject ) == MS::kSuccess,
					 "Missing station" );
			for ( double x : { p.x, p.y, p.z, v.x, v.y, v.z, width[k % ( n - 1 )], depth[k % ( n - 1 )] } )
				equal( x );
		}
	}
	require( cursor + 4 == data.size(), "Unexpected drawing trailer" );
}
} // namespace scene
} // namespace orra::weaver
